// PS5 Vault: the helper's LAN page, save / capture management and WebDAV / Telegram backup service.
//
// Namespace `captures` and StartServer() keep the names the TV app and installer already use.  This file is also
// compiled for the Linux host test (VAULT_HOST_TEST): OrbisPaths is replaced by tests/vault_host_shim.cpp and the CA
// bundle comes from VAULT_CA_FILE instead of the embedded copy.
//
// SPDX-License-Identifier: GPL-3.0-or-later

#include "VaultServer.h"
#include "JxrDecode.h"
#include "OrbisPaths.h"
#include "SaveArchive.h"

#include <curl/curl.h>

#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cerrno>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <sstream>
#include <set>
#include <string>
#include <utility>
#include <vector>

#ifndef GENPLUS_PS5_VERSION
#define GENPLUS_PS5_VERSION "1.4.0"
#endif

// The PS5 title database embedded by coreorbis/orbis-shims/titledb.S. Weak so host builds and tools that do not
// link the table keep working.
extern "C"
{
	extern const char ps5_titledb_begin[] __attribute__((weak));
	extern const char ps5_titledb_end[] __attribute__((weak));
}

namespace captures
{
namespace
{
const char kPage[] =
#include "vault_page.inc"
	;

// ---- folders -------------------------------------------------------------------------------------------------
#ifdef VAULT_HOST_TEST
std::string Env(const char* name)
{
	const char* v = getenv(name);
	return v && *v ? std::string(v) : std::string();
}
#endif

const std::string& AvRoot()
{
#ifdef VAULT_HOST_TEST
	static const std::string root = Env("VAULT_AV_ROOT").empty() ? "/user/av_contents" : Env("VAULT_AV_ROOT");
#else
	static const std::string root = "/user/av_contents";
#endif
	return root;
}

const std::string& HomeRoot()
{
#ifdef VAULT_HOST_TEST
	static const std::string root = Env("VAULT_HOME_ROOT").empty() ? "/user/home" : Env("VAULT_HOME_ROOT");
#else
	static const std::string root = "/user/home";
#endif
	return root;
}

const std::string& AppMetaRoot()
{
#ifdef VAULT_HOST_TEST
	static const std::string root = Env("VAULT_APPMETA_ROOT").empty() ? "/user/appmeta" : Env("VAULT_APPMETA_ROOT");
#else
	static const std::string root = "/user/appmeta";
#endif
	return root;
}

std::string Trim(const std::string& s)
{
	size_t a = 0, b = s.size();
	while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
		a++;
	while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
		b--;
	return s.substr(a, b - a);
}

std::string Lower(std::string s)
{
	for (char& c : s)
		c = char(tolower(uint8_t(c)));
	return s;
}

std::string BaseName(const std::string& s)
{
	const size_t p = s.find_last_of('/');
	return p == std::string::npos ? s : s.substr(p + 1);
}

bool IsTitleId(const std::string& tid)
{
	if (tid.size() != 9)
		return false;
	for (int i = 0; i < 4; i++)
		if (!isalpha(uint8_t(tid[size_t(i)])))
			return false;
	for (int i = 4; i < 9; i++)
		if (!isdigit(uint8_t(tid[size_t(i)])))
			return false;
	return true;
}

bool IsValidTid(const std::string& tid)
{
	if (tid.empty() || tid.size() > 16)
		return false;
	for (char c : tid)
		if (!(isalnum(uint8_t(c)) || c == '_' || c == '-'))
			return false;
	return true;
}

std::string IconPath(const std::string& tid)
{
	return AppMetaRoot() + "/" + tid + "/icon0.png";
}

// ---- config --------------------------------------------------------------------------------------------------
struct Config
{
	std::string webdav_url;
	std::string webdav_dir = "PS5Vault";
	std::string webdav_user, webdav_pass;
	std::string tg_token, tg_chat;
	std::string tg_api = "https://api.telegram.org";
	std::string tg_proxy;
	std::string auth_user = "admin", auth_pass;
	bool insecure_tls = false;
	int save_keep = 5;
	bool save_prompt = true;
};

std::mutex g_cfg_lock;
Config g_cfg;
bool g_cfg_loaded = false;

std::string EncVal(const std::string& s)
{
	static const char* hex = "0123456789ABCDEF";
	std::string o;
	for (unsigned char c : s)
	{
		if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
			o += char(c);
		else
		{
			o += '%';
			o += hex[c >> 4];
			o += hex[c & 15];
		}
	}
	return o;
}

std::string DecVal(const std::string& s)
{
	std::string o;
	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] == '%' && i + 2 < s.size() && isxdigit(uint8_t(s[i + 1])) && isxdigit(uint8_t(s[i + 2])))
		{
			const std::string h = s.substr(i + 1, 2);
			o += char(strtol(h.c_str(), nullptr, 16));
			i += 2;
		}
		else
			o += s[i];
	}
	return o;
}

std::string TrimSlashes(std::string s)
{
	while (!s.empty() && s.front() == '/')
		s.erase(0, 1);
	while (!s.empty() && s.back() == '/')
		s.pop_back();
	return s;
}

std::string WebDavDir(const Config& c)
{
	return TrimSlashes(c.webdav_dir);
}

Config ReadConfigUnlocked()
{
	Config c;
	FILE* f = fopen((OrbisRoot() + "/vault.conf").c_str(), "rb");
	if (!f)
		return c;
	char line[8192];
	while (fgets(line, sizeof(line), f))
	{
		std::string l = Trim(line);
		if (l.empty() || l[0] == '#')
			continue;
		const size_t eq = l.find('=');
		if (eq == std::string::npos)
			continue;
		const std::string k = l.substr(0, eq), v = DecVal(l.substr(eq + 1));
		if (k == "webdav_url")
			c.webdav_url = v;
		else if (k == "webdav_dir")
			c.webdav_dir = v.empty() ? "PS5Vault" : v;
		else if (k == "webdav_user")
			c.webdav_user = v;
		else if (k == "webdav_pass")
			c.webdav_pass = v;
		else if (k == "tg_token")
			c.tg_token = v;
		else if (k == "tg_chat")
			c.tg_chat = v;
		else if (k == "tg_api")
			c.tg_api = v.empty() ? "https://api.telegram.org" : v;
		else if (k == "tg_proxy")
			c.tg_proxy = v;
		else if (k == "auth_user")
			c.auth_user = v.empty() ? "admin" : v;
		else if (k == "auth_pass")
			c.auth_pass = v;
		else if (k == "insecure_tls")
			c.insecure_tls = v == "1" || Lower(v) == "true";
		else if (k == "save_keep")
		{
			const long n = strtol(v.c_str(), nullptr, 10);
			c.save_keep = n < 0 ? 0 : n > 100 ? 100 : int(n);
		}
		else if (k == "save_prompt")
			c.save_prompt = !(v == "0" || Lower(v) == "false");
	}
	fclose(f);
	return c;
}

void EnsureConfig()
{
	std::lock_guard<std::mutex> l(g_cfg_lock);
	if (!g_cfg_loaded)
	{
		g_cfg = ReadConfigUnlocked();
		g_cfg_loaded = true;
	}
}

Config Cfg()
{
	EnsureConfig();
	std::lock_guard<std::mutex> l(g_cfg_lock);
	return g_cfg;
}

bool SaveConfig(const Config& c, std::string& err)
{
	if (!OrbisMkdirs(OrbisRoot()))
	{
		err = "无法创建 " + OrbisRoot();
		return false;
	}
	const std::string path = OrbisRoot() + "/vault.conf";
	const std::string tmp = path + ".tmp";
	FILE* f = fopen(tmp.c_str(), "wb");
	if (!f)
	{
		err = std::string("无法写入配置: ") + strerror(errno);
		return false;
	}
	fprintf(f, "# PS5 Vault settings\n");
	fprintf(f, "webdav_url=%s\n", EncVal(c.webdav_url).c_str());
	fprintf(f, "webdav_dir=%s\n", EncVal(c.webdav_dir).c_str());
	fprintf(f, "webdav_user=%s\n", EncVal(c.webdav_user).c_str());
	fprintf(f, "webdav_pass=%s\n", EncVal(c.webdav_pass).c_str());
	fprintf(f, "tg_token=%s\n", EncVal(c.tg_token).c_str());
	fprintf(f, "tg_chat=%s\n", EncVal(c.tg_chat).c_str());
	fprintf(f, "tg_api=%s\n", EncVal(c.tg_api).c_str());
	fprintf(f, "tg_proxy=%s\n", EncVal(c.tg_proxy).c_str());
	fprintf(f, "auth_user=%s\n", EncVal(c.auth_user).c_str());
	fprintf(f, "auth_pass=%s\n", EncVal(c.auth_pass).c_str());
	fprintf(f, "insecure_tls=%d\n", c.insecure_tls ? 1 : 0);
	fprintf(f, "save_keep=%d\n", c.save_keep);
	fprintf(f, "save_prompt=%d\n", c.save_prompt ? 1 : 0);
	const bool ok = fflush(f) == 0;
	fclose(f);
	if (!ok || rename(tmp.c_str(), path.c_str()) != 0)
	{
		err = std::string("保存配置失败: ") + strerror(errno);
		unlink(tmp.c_str());
		return false;
	}
	chmod(path.c_str(), 0600);
	std::lock_guard<std::mutex> l(g_cfg_lock);
	g_cfg = c;
	g_cfg_loaded = true;
	return true;
}

// ---- captures ------------------------------------------------------------------------------------------------
std::atomic<int> g_photos{0}, g_videos{0}, g_saves{0};
std::atomic<unsigned> g_sent{0};
std::atomic<int> g_listen{-1};
std::atomic<bool> g_web_up{false};

struct Item
{
	std::string id, game;
	bool video = false;
	long long size = 0;
	long long mtime = 0;
	bool thumb = false;
};

bool SafeId(const std::string& id)
{
	if (id.size() < 10 || id.size() > 1024)
		return false;
	if (id.rfind("photo/", 0) != 0 && id.rfind("video/", 0) != 0)
		return false;
	int slashes = 0;
	char prev = 0;
	size_t segStart = 0;
	auto badSeg = [&](size_t a, size_t b) {
		return b == a || (b - a == 1 && id[a] == '.') || (b - a == 2 && id[a] == '.' && id[a + 1] == '.');
	};
	for (size_t i = 0; i < id.size(); i++)
	{
		const char c = id[i];
		if (c == '/')
		{
			if (prev == '/')
				return false;
			if (badSeg(segStart, i))
				return false;
			segStart = i + 1;
			slashes++;
		}
		else if (static_cast<unsigned char>(c) < 0x20 || c == 0x7F || c == '\\')
			return false;
		prev = c;
	}
	return slashes >= 2 && slashes <= 7 && prev != '/' && !badSeg(segStart, id.size());
}

std::string AvPath(const std::string& id)
{
	const size_t s = id.find('/');
	return id[s + 1] == '_' ? id : id.substr(0, s) + "/NPXS40087" + id.substr(s);
}

std::string FilePath(const std::string& id)
{
	return AvRoot() + "/" + AvPath(id);
}

// PS5 13.x stores gallery thumbnails next to the capture name with an extra suffix:
// "0001.jxr" -> "0001.jxr.jxr", "0001.jpg" -> "0001.jpg.jpeg", "clip.webm" -> "clip.webm.jpg".
std::vector<std::string> ThumbCandidates(const std::string& id)
{
	const std::string base = AvRoot() + "/thumbnails/" + AvPath(id);
	static const char* exts[] = {".jpg", ".jpeg", ".jxr", ".png", ".webp"};
	std::vector<std::string> out;
	for (const char* e : exts)
		out.push_back(base + e);
	return out;
}

bool ThumbExists(const std::string& id, std::string* out = nullptr)
{
	for (const std::string& p : ThumbCandidates(id))
	{
		struct stat st;
		if (stat(p.c_str(), &st) == 0 && S_ISREG(st.st_mode))
		{
			if (out)
				*out = p;
			return true;
		}
	}
	return false;
}

std::string GameOf(const std::string& id)
{
	const size_t a = id.find('/'), b = id.find('/', a + 1);
	if (a == std::string::npos || b == std::string::npos)
		return "";
	const std::string first = id.substr(a + 1, b - a - 1);
	if (first.empty() || first[0] != '_')
		return first;
	const size_t c = id.find('/', b + 1);
	return c == std::string::npos ? first : id.substr(b + 1, c - b - 1);
}

bool Ext(const std::string& n, std::initializer_list<const char*> exts)
{
	const std::string lower = Lower(n);
	for (const char* e : exts)
	{
		const size_t l = strlen(e);
		if (lower.size() > l && lower.compare(lower.size() - l, l, e) == 0)
			return true;
	}
	return false;
}

void ScanDir(const std::string& dir, const std::string& prefix, bool video, int depth, std::vector<Item>& out)
{
	DIR* d = opendir(dir.c_str());
	if (!d)
		return;
	while (struct dirent* e = readdir(d))
	{
		const std::string n = e->d_name;
		if (n[0] == '.')
			continue;
		const std::string path = dir + "/" + n;
		struct stat st;
		if (stat(path.c_str(), &st) != 0)
			continue;
		if (S_ISDIR(st.st_mode))
		{
			if (depth > 0)
				ScanDir(path, prefix + "/" + n, video, depth - 1, out);
			continue;
		}
		if (!S_ISREG(st.st_mode) || !(video ? Ext(n, {".mp4", ".webm"}) : Ext(n, {".jpg", ".jpeg", ".png", ".webp", ".jxr"})))
			continue;
		Item it;
		it.id = prefix + "/" + n;
		it.video = video;
		it.size = st.st_size;
		it.mtime = st.st_mtime;
		if (SafeId(it.id))
		{
			it.game = GameOf(it.id);
			it.thumb = ThumbExists(it.id);
			out.push_back(it);
		}
	}
	closedir(d);
}

std::vector<Item> ScanCaps()
{
	std::vector<Item> out;
	for (const char* kind : {"photo", "video"})
	{
		const std::string base = AvRoot() + "/" + kind;
		DIR* sources = opendir(base.c_str());
		if (!sources)
			continue;
		while (struct dirent* src = readdir(sources))
		{
			const std::string n = src->d_name;
			if (n == "NPXS40087")
				ScanDir(base + "/" + n, kind, kind[0] == 'v', 3, out);
			else if (n[0] == '_')
				ScanDir(base + "/" + n, std::string(kind) + "/" + n, kind[0] == 'v', 3, out);
		}
		closedir(sources);
	}
	std::sort(out.begin(), out.end(), [](const Item& a, const Item& b) { return a.mtime > b.mtime; });
	int p = 0, v = 0;
	for (const Item& it : out)
		(it.video ? v : p)++;
	g_photos = p;
	g_videos = v;
	return out;
}

uint32_t Be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
uint32_t Le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }

std::string Ps4Title(const std::string& tid)
{
	for (const char* base : {"/user/app/", "/mnt/ext0/user/app/", "/mnt/ext1/user/app/"})
	{
		const int fd = open((std::string(base) + tid + "/app.pkg").c_str(), O_RDONLY);
		if (fd < 0)
			continue;
		uint8_t h[32];
		std::string title;
		if (pread(fd, h, sizeof(h), 0) == ssize_t(sizeof(h)) && Be32(h) == 0x7F434E54)
		{
			const uint32_t count = Be32(h + 0x10), table = Be32(h + 0x18);
			std::vector<uint8_t> t(size_t(std::min<uint32_t>(count, 4096)) * 32);
			if (pread(fd, t.data(), t.size(), table) == ssize_t(t.size()))
				for (size_t i = 0; i + 32 <= t.size(); i += 32)
					if (Be32(&t[i]) == 0x1000)
					{
						const uint32_t off = Be32(&t[i + 16]), size = Be32(&t[i + 20]);
						std::vector<uint8_t> sfo(std::min<uint32_t>(size, 65536));
						if (pread(fd, sfo.data(), sfo.size(), off) != ssize_t(sfo.size()) || sfo.size() < 20 ||
							Le32(&sfo[0]) != 0x46535000)
							break;
						const uint32_t keys = Le32(&sfo[8]), data = Le32(&sfo[12]), n = Le32(&sfo[16]);
						for (uint32_t e = 0; e < n && 20 + e * 16 + 16 <= sfo.size(); e++)
						{
							const uint8_t* ix = &sfo[20 + e * 16];
							const uint32_t ko = keys + (ix[0] | ix[1] << 8), len = Le32(ix + 4),
										   dofs = data + Le32(ix + 12);
							if (ko < sfo.size() && strcmp(reinterpret_cast<const char*>(&sfo[ko]), "TITLE") == 0 &&
								dofs + len <= sfo.size())
							{
								title.assign(reinterpret_cast<const char*>(&sfo[dofs]), len);
								title = title.c_str();
							}
						}
						break;
					}
		}
		close(fd);
		if (!title.empty())
			return title;
	}
	if (FILE* f = fopen((AppMetaRoot() + "/" + tid + "/pronunciation.xml").c_str(), "rb"))
	{
		std::string x;
		char buf[4096];
		size_t r;
		while ((r = fread(buf, 1, sizeof(buf), f)) > 0 && x.size() < 65536)
			x.append(buf, r);
		fclose(f);
		size_t lang = x.find("<language id=\"01\"");
		if (lang == std::string::npos)
			lang = 0;
		const size_t a = x.find('>', x.find("<text", lang));
		const size_t b = a == std::string::npos ? a : x.find("</text>", a);
		if (b != std::string::npos)
			return x.substr(a + 1, b - a - 1);
	}
	return "";
}

// Optional per-console overrides: <OrbisRoot()>/games.tsv, one "TITLE_ID<TAB>Name" per line, # comments allowed.
// It is read lazily with the game name cache, so editing it takes effect after the helper restarts.
std::string OverrideGameName(const std::string& tid)
{
	FILE* f = fopen((OrbisRoot() + "/games.tsv").c_str(), "rb");
	if (!f)
		return "";
	std::string found;
	char line[4096];
	while (fgets(line, sizeof(line), f))
	{
		std::string s = Trim(std::string(line));
		if (s.empty() || s[0] == '#')
			continue;
		const size_t tab = s.find('\t');
		if (tab == std::string::npos)
			continue;
		if (Trim(s.substr(0, tab)) == tid)
		{
			found = Trim(s.substr(tab + 1));
			break;
		}
	}
	fclose(f);
	return found;
}

// Title names from the bundled andshrew/PlayStation-Titles snapshot (MIT). Lines are "TITLE_ID<TAB>Name".
std::string TitledbLookup(const std::string& tid)
{
	const uintptr_t begin = reinterpret_cast<uintptr_t>(ps5_titledb_begin);
	const uintptr_t end = reinterpret_cast<uintptr_t>(ps5_titledb_end);
	if (!begin || !end || end <= begin)
		return "";
	const char* p = reinterpret_cast<const char*>(begin);
	const char* const e = reinterpret_cast<const char*>(end);
	while (p < e)
	{
		const char* nl = static_cast<const char*>(memchr(p, '\n', size_t(e - p)));
		const char* line_end = nl ? nl : e;
		const char* tab = static_cast<const char*>(memchr(p, '\t', size_t(line_end - p)));
		if (tab && size_t(tab - p) == tid.size() && memcmp(p, tid.data(), tid.size()) == 0)
			return Trim(std::string(tab + 1, size_t(line_end - tab - 1)));
		if (!nl)
			break;
		p = nl + 1;
	}
	return "";
}

// A folder name that is safe on Windows, SMB and WebDAV servers. Titles are kept, path separators and Windows
// reserved characters become '_', and an empty or dot-only result falls back to "Unknown".
std::string SafeFolderName(const std::string& name)
{
	std::string out;
	out.reserve(name.size());
	for (unsigned char c : name)
	{
		if (c < 0x20 || c == 0x7f)
			out += ' ';
		else if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' ||
				 c == '|')
			out += '_';
		else
			out += char(c);
	}
	out = Trim(out);
	size_t a = 0;
	while (a < out.size() && (out[a] == ' ' || out[a] == '.'))
		a++;
	while (!out.empty() && (out.back() == ' ' || out.back() == '.'))
		out.pop_back();
	out = out.substr(a);
	if (out.size() > 180)
	{
		size_t cut = 180;
		while (cut > 0 && (uint8_t(out[cut]) & 0xC0) == 0x80)
			cut--;
		out.resize(cut);
		out = Trim(out);
		while (!out.empty() && (out.back() == ' ' || out.back() == '.'))
			out.pop_back();
	}
	if (out.empty() || out == "." || out == "..")
		out = "Unknown";
	return out;
}

std::string GameName(const std::string& tid)
{
	static std::mutex lock;
	static std::map<std::string, std::string> cache;
	{
		std::lock_guard<std::mutex> g(lock);
		auto it = cache.find(tid);
		if (it != cache.end())
			return it->second;
	}
	if (tid.empty())
		return "Unknown";
	std::string name;
	if (tid == "_QkVidEdt")
		name = "Edited videos";
	else if (tid == "_ContExpt")
		name = "Exported";
	else if (tid[0] == '_')
		name = tid.substr(1);
	else
	{
		name = tid.rfind("NPXS", 0) == 0 ? "PS5" : tid;
		const std::string override_name = OverrideGameName(tid);
		if (!override_name.empty())
			name = override_name;
		else
		{
			for (const std::string& p : {AppMetaRoot() + "/" + tid + "/param.json",
										 "/system_ex/app/" + tid + "/sce_sys/param.json"})
				if (FILE* f = fopen(p.c_str(), "rb"))
				{
					std::string j;
					char buf[8192];
					size_t n;
					while ((n = fread(buf, 1, sizeof(buf), f)) > 0 && j.size() < 262144)
						j.append(buf, n);
					fclose(f);
					const size_t k = j.find("\"titleName\"");
					if (k != std::string::npos)
					{
						const size_t q1 = j.find('"', j.find(':', k) + 1);
						const size_t q2 = q1 == std::string::npos ? q1 : j.find('"', q1 + 1);
						if (q2 != std::string::npos && q2 > q1 + 1)
						{
							name = j.substr(q1 + 1, q2 - q1 - 1);
							break;
						}
					}
				}
		}
		if ((name == tid || (tid.rfind("NPXS", 0) == 0 && name == "PS5")) && override_name.empty())
		{
			const std::string db = TitledbLookup(tid);
			if (!db.empty())
				name = db;
		}
		if (name == tid && tid.rfind("CUSA", 0) == 0)
		{
			const std::string t = Ps4Title(tid);
			if (!t.empty())
				name = t;
		}
	}
	std::lock_guard<std::mutex> g(lock);
	cache[tid] = name;
	return name;
}

// ---- saves ---------------------------------------------------------------------------------------------------
struct SaveEntry
{
	std::string id, kind, uid, tid, name;
	int files = 0;
	long long size = 0, mtime = 0;
};

struct LocalFile
{
	std::string rel, path;
	long long size = 0, mtime = 0;
};

bool ParseSaveId(const std::string& id, std::string& kind, std::string& uid, std::string& tid)
{
	if (id.rfind("save/", 0) != 0)
		return false;
	const size_t a = id.find('/', 5), b = a == std::string::npos ? a : id.find('/', a + 1);
	if (a == std::string::npos || b == std::string::npos || id.find('/', b + 1) != std::string::npos)
		return false;
	kind = id.substr(5, a - 5);
	uid = id.substr(a + 1, b - a - 1);
	tid = id.substr(b + 1);
	if (kind != "savedata_prospero" && kind != "savedata")
		return false;
	if (tid.empty() || tid.size() > 32 || uid.empty() || uid.size() > 32)
		return false;
	for (char c : uid)
		if (!(isalnum(uint8_t(c)) || c == '_' || c == '-'))
			return false;
	return IsTitleId(tid);
}

std::string SaveDirPath(const std::string& kind, const std::string& uid, const std::string& tid)
{
	return HomeRoot() + "/" + uid + "/" + kind + "/" + tid;
}

std::string SaveId(const std::string& kind, const std::string& uid, const std::string& tid)
{
	return "save/" + kind + "/" + uid + "/" + tid;
}

void SumDir(const std::string& path, int& files, long long& bytes, long long& mtime, int depth)
{
	if (depth > 12)
		return;
	struct stat st;
	if (lstat(path.c_str(), &st) != 0)
		return;
	if (S_ISREG(st.st_mode))
	{
		files++;
		bytes += st.st_size;
		if (st.st_mtime > mtime)
			mtime = st.st_mtime;
		return;
	}
	if (!S_ISDIR(st.st_mode))
		return;
	DIR* d = opendir(path.c_str());
	if (!d)
		return;
	while (struct dirent* e = readdir(d))
	{
		const std::string n = e->d_name;
		if (n == "." || n == "..")
			continue;
		SumDir(path + "/" + n, files, bytes, mtime, depth + 1);
	}
	closedir(d);
}

std::vector<SaveEntry> ScanSaves()
{
	std::vector<SaveEntry> out;
	DIR* home = opendir(HomeRoot().c_str());
	if (home)
	{
		while (struct dirent* u = readdir(home))
		{
			const std::string uid = u->d_name;
			if (uid[0] == '.')
				continue;
			struct stat ust;
			const std::string upath = HomeRoot() + "/" + uid;
			if (lstat(upath.c_str(), &ust) != 0 || !S_ISDIR(ust.st_mode))
				continue;
			bool uid_ok = uid.size() <= 32;
			for (char c : uid)
				if (!(isalnum(uint8_t(c)) || c == '_' || c == '-'))
					uid_ok = false;
			if (!uid_ok)
				continue;
			for (const char* kind : {"savedata_prospero", "savedata"})
			{
				const std::string kdir = upath + "/" + kind;
				DIR* d = opendir(kdir.c_str());
				if (!d)
					continue;
				while (struct dirent* e = readdir(d))
				{
					const std::string tid = e->d_name;
					if (!IsTitleId(tid))
						continue;
					const std::string tdir = kdir + "/" + tid;
					struct stat tst;
					if (lstat(tdir.c_str(), &tst) != 0 || !S_ISDIR(tst.st_mode))
						continue;
					SaveEntry s;
					s.kind = kind;
					s.uid = uid;
					s.tid = tid;
					s.id = SaveId(kind, uid, tid);
					s.name = GameName(tid);
					SumDir(tdir, s.files, s.size, s.mtime, 0);
					if (s.files > 0)
						out.push_back(s);
				}
				closedir(d);
			}
		}
		closedir(home);
	}
	std::sort(out.begin(), out.end(), [](const SaveEntry& a, const SaveEntry& b) {
		if (a.name != b.name)
			return a.name < b.name;
		if (a.tid != b.tid)
			return a.tid < b.tid;
		return a.id < b.id;
	});
	g_saves = int(out.size());
	return out;
}

void CollectSaveFiles(const std::string& dir, const std::string& rel, std::vector<LocalFile>& out, int depth)
{
	if (depth > 16)
		return;
	DIR* d = opendir(dir.c_str());
	if (!d)
		return;
	while (struct dirent* e = readdir(d))
	{
		const std::string n = e->d_name;
		if (n == "." || n == "..")
			continue;
		const std::string path = dir + "/" + n, r = rel.empty() ? n : rel + "/" + n;
		struct stat st;
		if (lstat(path.c_str(), &st) != 0)
			continue;
		if (S_ISDIR(st.st_mode))
			CollectSaveFiles(path, r, out, depth + 1);
		else if (S_ISREG(st.st_mode))
			out.push_back({r, path, st.st_size, st.st_mtime});
	}
	closedir(d);
}

// ---- JSON / text helpers -------------------------------------------------------------------------------------
std::string JsonEscape(const std::string& s)
{
	static const char* hex = "0123456789abcdef";
	std::string o;
	for (unsigned char c : s)
	{
		switch (c)
		{
			case '"': o += "\\\""; break;
			case '\\': o += "\\\\"; break;
			case '\n': o += "\\n"; break;
			case '\r': o += "\\r"; break;
			case '\t': o += "\\t"; break;
			case '\b': o += "\\b"; break;
			case '\f': o += "\\f"; break;
			default:
				if (c < 0x20)
				{
					o += "\\u00";
					o += hex[c >> 4];
					o += hex[c & 15];
				}
				else
					o += char(c);
		}
	}
	return o;
}

std::string JStr(const std::string& s)
{
	return "\"" + JsonEscape(s) + "\"";
}

std::string BuildCapturesJson(const std::vector<Item>& items)
{
	struct Stat
	{
		std::string name;
		int photos = 0, videos = 0;
		bool icon = false;
	};
	std::map<std::string, Stat> games;
	std::string j = "{\"items\":[";
	for (size_t i = 0; i < items.size(); i++)
	{
		const Item& it = items[i];
		Stat& s = games[it.game];
		if (s.name.empty())
		{
			s.name = GameName(it.game);
			s.icon = IsValidTid(it.game) && OrbisIsFile(IconPath(it.game));
		}
		(it.video ? s.videos : s.photos)++;
		if (i)
			j += ",";
		j += "{\"id\":" + JStr(it.id) + ",\"t\":\"" + (it.video ? "v" : "p") + "\",\"g\":" + JStr(it.game) +
			 ",\"s\":" + std::to_string(it.size) + ",\"m\":" + std::to_string(it.mtime) +
			 ",\"th\":" + (it.thumb ? "true" : "false") + "}";
	}
	j += "],\"games\":[";
	bool first = true;
	for (const auto& g : games)
	{
		const Stat& s = g.second;
		if (!first)
			j += ",";
		first = false;
		j += "{\"id\":" + JStr(g.first) + ",\"name\":" + JStr(s.name) + ",\"n\":" +
			 std::to_string(s.photos + s.videos) + ",\"p\":" + std::to_string(s.photos) +
			 ",\"v\":" + std::to_string(s.videos) + ",\"icon\":" + (s.icon ? "true" : "false") + "}";
	}
	j += "]}";
	return j;
}

std::string BuildSavesJson(const std::vector<SaveEntry>& saves)
{
	std::string j = "{\"items\":[";
	for (size_t i = 0; i < saves.size(); i++)
	{
		const SaveEntry& s = saves[i];
		if (i)
			j += ",";
		j += "{\"id\":" + JStr(s.id) + ",\"kind\":" + JStr(s.kind) + ",\"uid\":" + JStr(s.uid) +
			 ",\"tid\":" + JStr(s.tid) + ",\"name\":" + JStr(s.name) + ",\"s\":" + std::to_string(s.size) +
			 ",\"m\":" + std::to_string(s.mtime) + ",\"n\":" + std::to_string(s.files) +
			 ",\"icon\":" + ((IsValidTid(s.tid) && OrbisIsFile(IconPath(s.tid))) ? "true" : "false") + "}";
	}
	j += "]}";
	return j;
}

// ---- HTTPS trust store ----------------------------------------------------------------------------------------
#ifdef VAULT_HOST_TEST
const std::string& CaPath()
{
	static const std::string path = [] {
		const std::string e = Env("VAULT_CA_FILE");
		return e.empty() ? std::string("/etc/ssl/certs/ca-certificates.crt") : e;
	}();
	return path;
}
void EnsureCa() {}
#else
extern "C" const unsigned char vault_ca_begin[];
extern "C" const unsigned char vault_ca_end[];

// A matching-size file is taken as the same bundle (the bundle only changes with a new release of the helper).
void EnsureCa()
{
	const std::string path = OrbisRoot() + "/ca.pem";
	const size_t size = size_t(vault_ca_end - vault_ca_begin);
	struct stat st;
	if (stat(path.c_str(), &st) == 0 && st.st_size == off_t(size))
		return;
	if (!OrbisMkdirs(OrbisRoot()))
		return;
	FILE* f = fopen(path.c_str(), "wb");
	if (!f)
	{
		OrbisLog("[vault] cannot write %s: %s", path.c_str(), strerror(errno));
		return;
	}
	const bool ok = fwrite(vault_ca_begin, 1, size, f) == size && fflush(f) == 0;
	fclose(f);
	if (!ok)
		OrbisLog("[vault] writing %s failed", path.c_str());
}

const std::string& CaPath()
{
	static const std::string path = OrbisRoot() + "/ca.pem";
	return path;
}
#endif

// ---- curl helpers --------------------------------------------------------------------------------------------
size_t CurlWrite(char* p, size_t s, size_t n, void* u)
{
	const size_t bytes = s * n;
	static_cast<std::string*>(u)->append(p, bytes);
	return bytes;
}

size_t CurlRead(char* p, size_t s, size_t n, void* u)
{
	return fread(p, 1, s * n, static_cast<FILE*>(u));
}

struct MemReader
{
	const std::string* data;
	size_t off;
};

size_t CurlReadMem(char* p, size_t s, size_t n, void* u)
{
	MemReader* r = static_cast<MemReader*>(u);
	const size_t want = s * n;
	const size_t left = r->data->size() - r->off;
	const size_t take = want < left ? want : left;
	if (take)
		memcpy(p, r->data->data() + r->off, take);
	r->off += take;
	return take;
}

bool IsHttpUrl(const std::string& u)
{
	const std::string l = Lower(u);
	return l.rfind("http://", 0) == 0 || l.rfind("https://", 0) == 0;
}

void CurlInit(CURL* h, const Config& c, bool telegram)
{
	curl_easy_setopt(h, CURLOPT_NOSIGNAL, 1L);
	curl_easy_setopt(h, CURLOPT_CONNECTTIMEOUT, 15L);
	curl_easy_setopt(h, CURLOPT_USERAGENT, "PS5Vault/" GENPLUS_PS5_VERSION);
	curl_easy_setopt(h, CURLOPT_FOLLOWLOCATION, 0L);
	if (c.insecure_tls)
	{
		curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 0L);
		curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 0L);
	}
	else
	{
		curl_easy_setopt(h, CURLOPT_SSL_VERIFYPEER, 1L);
		curl_easy_setopt(h, CURLOPT_SSL_VERIFYHOST, 2L);
		curl_easy_setopt(h, CURLOPT_CAINFO, CaPath().c_str());
	}
	if (telegram)
	{
		if (!c.tg_proxy.empty())
			curl_easy_setopt(h, CURLOPT_PROXY, c.tg_proxy.c_str());
	}
	else if (!c.webdav_user.empty())
	{
		curl_easy_setopt(h, CURLOPT_HTTPAUTH, long(CURLAUTH_BASIC));
		curl_easy_setopt(h, CURLOPT_USERNAME, c.webdav_user.c_str());
		curl_easy_setopt(h, CURLOPT_PASSWORD, c.webdav_pass.c_str());
	}
}

CURLcode CurlPerformText(CURL* h, long& status, std::string& body, std::string& err)
{
	status = 0;
	body.clear();
	err.clear();
	curl_easy_setopt(h, CURLOPT_WRITEFUNCTION, CurlWrite);
	curl_easy_setopt(h, CURLOPT_WRITEDATA, &body);
	const CURLcode r = curl_easy_perform(h);
	if (r != CURLE_OK)
	{
		err = curl_easy_strerror(r);
		return r;
	}
	curl_easy_getinfo(h, CURLINFO_RESPONSE_CODE, &status);
	return CURLE_OK;
}

std::string CurlFail(CURLcode r, long status, const std::string& body, const std::string& err)
{
	if (r != CURLE_OK)
		return err.empty() ? std::string(curl_easy_strerror(r)) : err;
	std::string msg = "HTTP " + std::to_string(status);
	std::string b = Trim(body);
	if (!b.empty())
	{
		for (char& c : b)
			if (c == '\r' || c == '\n' || c == '\t')
				c = ' ';
		if (b.size() > 180)
			b.resize(180);
		msg += " " + b;
	}
	return msg;
}

// Unreserved URL bytes stay, everything else is percent-encoded (UTF-8 passes through byte by byte).
std::string PctEncode(const std::string& s)
{
	static const char* hex = "0123456789ABCDEF";
	std::string o;
	for (unsigned char c : s)
	{
		if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
			o += char(c);
		else
		{
			o += '%';
			o += hex[c >> 4];
			o += hex[c & 15];
		}
	}
	return o;
}

std::string EncodePath(const std::string& rel)
{
	std::string o;
	size_t a = 0;
	while (a <= rel.size())
	{
		size_t b = rel.find('/', a);
		if (b == std::string::npos)
			b = rel.size();
		const std::string seg = rel.substr(a, b - a);
		if (!seg.empty())
		{
			if (!o.empty())
				o += '/';
			o += PctEncode(seg);
		}
		if (b == rel.size())
			break;
		a = b + 1;
	}
	return o;
}

// OpenList/AList URLs are often pasted with raw Chinese (or spaces) in the path. libcurl expects a URL,
// not a raw UTF-8 path, so encode only the path bytes. Valid %HH escapes already in the URL are kept
// byte-for-byte, which means an already-encoded URL is never encoded a second time.
std::string NormalizeWebDavUrl(const std::string& raw)
{
	const std::string u = Trim(raw);
	const size_t scheme = u.find("://");
	if (scheme == std::string::npos)
		return u;
	const size_t slash = u.find('/', scheme + 3);
	if (slash == std::string::npos)
		return u;
	const size_t end = u.find_first_of("?#", slash);
	const size_t pathEnd = end == std::string::npos ? u.size() : end;
	static const char* hex = "0123456789ABCDEF";
	std::string out = u.substr(0, slash);
	for (size_t i = slash; i < pathEnd; i++)
	{
		const unsigned char c = static_cast<unsigned char>(u[i]);
		if (c == '%' && i + 2 < pathEnd &&
			isxdigit(static_cast<unsigned char>(u[i + 1])) &&
			isxdigit(static_cast<unsigned char>(u[i + 2])))
		{
			out.append(u, i, 3);
			i += 2;
			continue;
		}
		const bool literal = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
			(c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~' ||
			c == '!' || c == '$' || c == '&' || c == '\'' || c == '(' || c == ')' ||
			c == '*' || c == '+' || c == ',' || c == ';' || c == '=' || c == ':' ||
			c == '@' || c == '/';
		if (literal)
			out += char(c);
		else
		{
			out += '%';
			out += hex[c >> 4];
			out += hex[c & 15];
		}
	}
	out.append(u, pathEnd, std::string::npos);
	return out;
}

std::string TrimRightSlash(std::string s)
{
	while (!s.empty() && s.back() == '/')
		s.pop_back();
	return s;
}

std::string DavUrl(const Config& c, const std::string& effRel, bool dir)
{
	std::string u = TrimRightSlash(NormalizeWebDavUrl(c.webdav_url));
	const std::string rel = TrimSlashes(effRel);
	u += "/";
	if (!rel.empty())
	{
		u += EncodePath(rel);
		if (dir)
			u += "/";
	}
	return u;
}

struct RemoteEntry
{
	long long size = -1;
};

struct DavCache
{
	std::map<std::string, std::map<std::string, RemoteEntry>> dirs;
	std::set<std::string> ensured;
};

// WebDAV methods used here: PROPFIND (Depth: 1), MKCOL and PUT.  The XML parser below is deliberately small: it
// only needs the href, resourcetype and getcontentlength of each response, and accepts any namespace prefix.
const char kPropfindBody[] =
	"<?xml version=\"1.0\" encoding=\"utf-8\"?>"
	"<d:propfind xmlns:d=\"DAV:\"><d:prop><d:resourcetype/><d:getcontentlength/></d:prop></d:propfind>";

std::string XmlUnescape(const std::string& s)
{
	std::string o;
	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] != '&')
		{
			o += s[i];
			continue;
		}
		const size_t e = s.find(';', i + 1);
		if (e == std::string::npos || e - i > 12)
		{
			o += '&';
			continue;
		}
		const std::string ent = s.substr(i + 1, e - i - 1);
		if (ent == "amp")
			o += '&';
		else if (ent == "lt")
			o += '<';
		else if (ent == "gt")
			o += '>';
		else if (ent == "quot")
			o += '"';
		else if (ent == "apos")
			o += '\'';
		else if (ent.size() > 1 && ent[0] == '#')
		{
			const unsigned long cp = strtoul(ent.c_str() + (ent.size() > 2 && (ent[1] == 'x' || ent[1] == 'X') ? 2 : 1),
				nullptr, (ent.size() > 2 && (ent[1] == 'x' || ent[1] == 'X')) ? 16 : 10);
			if (cp > 0 && cp < 0x80)
				o += char(cp);
			else if (cp >= 0x80 && cp < 0x10000)
			{
				// UTF-8 encode BMP code points (enough for hrefs; surrogate pairs are not expected in a path).
				if (cp < 0x800)
				{
					o += char(0xC0 | (cp >> 6));
					o += char(0x80 | (cp & 0x3F));
				}
				else
				{
					o += char(0xE0 | (cp >> 12));
					o += char(0x80 | ((cp >> 6) & 0x3F));
					o += char(0x80 | (cp & 0x3F));
				}
			}
			else
				o += '?';
		}
		else
		{
			o += '&';
			o += ent;
			o += ';';
		}
		i = e;
	}
	return o;
}

std::string PercentDecode(const std::string& s)
{
	std::string o;
	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] == '%' && i + 2 < s.size() && isxdigit(uint8_t(s[i + 1])) && isxdigit(uint8_t(s[i + 2])))
		{
			const std::string h = s.substr(i + 1, 2);
			o += char(strtol(h.c_str(), nullptr, 16));
			i += 2;
		}
		else
			o += s[i];
	}
	return o;
}

size_t FindTag(const std::string& lower, const std::string& name, size_t from, bool close)
{
	size_t pos = from;
	while ((pos = lower.find('<', pos)) != std::string::npos)
	{
		size_t i = pos + 1;
		if (i >= lower.size())
			break;
		bool isClose = false;
		if (lower[i] == '/')
		{
			isClose = true;
			i++;
		}
		if (i >= lower.size())
			break;
		if (lower[i] == '?' || lower[i] == '!')
		{
			pos = i;
			continue;
		}
		size_t e = i;
		while (e < lower.size() && lower[e] != '>' && lower[e] != ' ' && lower[e] != '\t' && lower[e] != '\r' &&
			   lower[e] != '\n' && lower[e] != '/')
			e++;
		std::string tag = lower.substr(i, e - i);
		const size_t colon = tag.rfind(':');
		if (colon != std::string::npos)
			tag = tag.substr(colon + 1);
		if (isClose == close && tag == name)
		{
			if (!close || lower.find('>', e) != std::string::npos)
				return pos;
		}
		pos = i;
	}
	return std::string::npos;
}

std::string XmlInner(const std::string& block, const std::string& name)
{
	const std::string low = Lower(block);
	const size_t a = FindTag(low, name, 0, false);
	if (a == std::string::npos)
		return "";
	const size_t gt = low.find('>', a);
	if (gt == std::string::npos)
		return "";
	const size_t c = FindTag(low, name, gt + 1, true);
	if (c == std::string::npos)
		return "";
	return block.substr(gt + 1, c - gt - 1);
}

void ParsePropfind(const std::string& xml, std::map<std::string, RemoteEntry>& files)
{
	const std::string low = Lower(xml);
	size_t pos = 0;
	for (;;)
	{
		const size_t a = FindTag(low, "response", pos, false);
		if (a == std::string::npos)
			break;
		size_t e = FindTag(low, "response", a + 1, true);
		if (e == std::string::npos)
			e = low.size();
		const std::string block = xml.substr(a, e - a);
		const std::string bl = Lower(block);
		const bool isdir = FindTag(bl, "collection", 0, false) != std::string::npos;
		std::string href = XmlUnescape(Trim(XmlInner(block, "href")));
		bool href_dir = !href.empty() && href.back() == '/';
		std::string name = href.empty() ? "" : PercentDecode(BaseName(href));
		if (name.empty())
			name = XmlUnescape(Trim(XmlInner(block, "displayname")));
		if (!name.empty() && !isdir && !href_dir && name != "." && name != "..")
		{
			RemoteEntry re;
			const std::string len = Trim(XmlInner(block, "getcontentlength"));
			if (!len.empty())
				re.size = strtoll(len.c_str(), nullptr, 10);
			files[name] = re;
		}
		pos = e + 1;
	}
}

long DoMkcol(const Config& c, const std::string& effRel, std::string& err)
{
	CURL* h = curl_easy_init();
	if (!h)
	{
		err = "curl init failed";
		return 0;
	}
	CurlInit(h, c, false);
	const std::string url = DavUrl(c, effRel, true);
	curl_easy_setopt(h, CURLOPT_URL, url.c_str());
	curl_easy_setopt(h, CURLOPT_CUSTOMREQUEST, "MKCOL");
	curl_easy_setopt(h, CURLOPT_POSTFIELDS, "");
	curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE, 0L);
	long status = 0;
	std::string body, e;
	const CURLcode r = CurlPerformText(h, status, body, e);
	curl_easy_cleanup(h);
	if (r != CURLE_OK)
	{
		err = CurlFail(r, status, body, e);
		return 0;
	}
	if (status != 200 && status != 201 && status != 204 && status != 405 && status != 301 && status != 302)
		err = CurlFail(r, status, body, e);
	return status;
}

bool DoPropfind(const Config& c, const std::string& effRel, std::map<std::string, RemoteEntry>& files, std::string& err)
{
	CURL* h = curl_easy_init();
	if (!h)
	{
		err = "curl init failed";
		return false;
	}
	CurlInit(h, c, false);
	const std::string url = DavUrl(c, effRel, true);
	curl_slist* headers = nullptr;
	headers = curl_slist_append(headers, "Depth: 1");
	headers = curl_slist_append(headers, "Content-Type: application/xml; charset=utf-8");
	curl_easy_setopt(h, CURLOPT_URL, url.c_str());
	curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(h, CURLOPT_CUSTOMREQUEST, "PROPFIND");
	curl_easy_setopt(h, CURLOPT_POSTFIELDS, kPropfindBody);
	curl_easy_setopt(h, CURLOPT_POSTFIELDSIZE, long(sizeof(kPropfindBody) - 1));
	long status = 0;
	std::string body, e;
	const CURLcode r = CurlPerformText(h, status, body, e);
	curl_slist_free_all(headers);
	curl_easy_cleanup(h);
	if (r != CURLE_OK)
	{
		err = CurlFail(r, status, body, e);
		return false;
	}
	if (status != 207 && status != 200)
	{
		err = CurlFail(r, status, body, e);
		return false;
	}
	files.clear();
	ParsePropfind(body, files);
	return true;
}

bool DoDelete(const Config& c, const std::string& effRel)
{
	CURL* h = curl_easy_init();
	if (!h)
		return false;
	CurlInit(h, c, false);
	const std::string url = DavUrl(c, effRel, true);
	curl_easy_setopt(h, CURLOPT_URL, url.c_str());
	curl_easy_setopt(h, CURLOPT_CUSTOMREQUEST, "DELETE");
	long status = 0;
	std::string body, e;
	const CURLcode r = CurlPerformText(h, status, body, e);
	curl_easy_cleanup(h);
	return r == CURLE_OK && (status == 200 || status == 204 || status == 404);
}

bool EnsureDirChain(const Config& c, DavCache& cache, const std::string& effRel, std::string& err)
{
	const std::string rel = TrimSlashes(effRel);
	std::string cur;
	size_t a = 0;
	while (a < rel.size())
	{
		size_t b = rel.find('/', a);
		if (b == std::string::npos)
			b = rel.size();
		const std::string seg = rel.substr(a, b - a);
		if (!seg.empty())
		{
			if (!cur.empty())
				cur += '/';
			cur += seg;
			if (!cache.ensured.count(cur))
			{
				std::string e;
				const long code = DoMkcol(c, cur, e);
				// Existing collections answer 405; some servers answer 301/302 when the URL has no trailing slash.
				const bool existsOrMade = code == 200 || code == 201 || code == 204 || code == 405 || code == 301 ||
										  code == 302;
				if (!existsOrMade)
				{
					if (!e.empty())
						err = std::string("创建目录 ") + cur + " 失败: " + e;
					else if (code)
						err = std::string("创建目录 ") + cur + " 失败: HTTP " + std::to_string(code);
					else
						err = std::string("创建目录 ") + cur + " 失败";
					return false;
				}
				cache.ensured.insert(cur);
			}
		}
		if (b == rel.size())
			break;
		a = b + 1;
	}
	return true;
}

bool GetDirListing(const Config& c, DavCache& cache, const std::string& effRel, const std::string& baseRel,
	std::string& err)
{
	const std::string key = TrimSlashes(baseRel.empty() ? effRel : baseRel + "/" + effRel);
	if (!EnsureDirChain(c, cache, key, err))
		return false;
	auto it = cache.dirs.find(key);
	if (it != cache.dirs.end())
		return true;
	std::map<std::string, RemoteEntry> files;
	if (!DoPropfind(c, key, files, err))
		return false;
	cache.dirs[key] = files;
	return true;
}

void JobSetSpeed(long long bps);

struct UploadMeter
{
	long long lastBytes = 0;
	long long lastMs = 0;
};

long long UploadNowMs()
{
	struct timeval tv;
	gettimeofday(&tv, nullptr);
	return (long long)tv.tv_sec * 1000LL + (long long)tv.tv_usec / 1000LL;
}

int CurlUploadProgress(void* data, curl_off_t dltotal, curl_off_t dlnow, curl_off_t ultotal, curl_off_t ulnow)
{
	(void)dltotal;
	(void)dlnow;
	(void)ultotal;
	UploadMeter* m = static_cast<UploadMeter*>(data);
	const long long up = (long long)ulnow;
	const long long now = UploadNowMs();
	if (m->lastMs == 0)
	{
		m->lastMs = now;
		m->lastBytes = up;
		return 0;
	}
	const long long dt = now - m->lastMs;
	if (dt >= 200)
	{
		const long long db = up >= m->lastBytes ? up - m->lastBytes : 0;
		JobSetSpeed(db > 0 ? db * 1000 / dt : 0);
		m->lastBytes = up;
		m->lastMs = now;
	}
	return 0;
}

void AttachUploadMeter(CURL* h, UploadMeter& meter)
{
	curl_easy_setopt(h, CURLOPT_NOPROGRESS, 0L);
	curl_easy_setopt(h, CURLOPT_XFERINFOFUNCTION, CurlUploadProgress);
	curl_easy_setopt(h, CURLOPT_XFERINFODATA, &meter);
}

bool DavPutFile(const Config& c, const std::string& effRel, const LocalFile& f, std::string& err)
{
	FILE* fp = fopen(f.path.c_str(), "rb");
	if (!fp)
	{
		err = std::string("无法打开本地文件: ") + strerror(errno);
		return false;
	}
	CURL* h = curl_easy_init();
	if (!h)
	{
		fclose(fp);
		err = "curl init failed";
		return false;
	}
	CurlInit(h, c, false);
	const std::string url = DavUrl(c, effRel, false);
	curl_slist* headers = nullptr;
	headers = curl_slist_append(headers, "Expect:");
	headers = curl_slist_append(headers, "Content-Type: application/octet-stream");
	curl_easy_setopt(h, CURLOPT_URL, url.c_str());
	curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(h, CURLOPT_UPLOAD, 1L);
	curl_easy_setopt(h, CURLOPT_READFUNCTION, CurlRead);
	curl_easy_setopt(h, CURLOPT_READDATA, fp);
	curl_easy_setopt(h, CURLOPT_INFILESIZE_LARGE, curl_off_t(f.size));
	curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1L);
	curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 90L);
	UploadMeter meter;
	AttachUploadMeter(h, meter);
	long status = 0;
	std::string body, e;
	const CURLcode r = CurlPerformText(h, status, body, e);
	curl_slist_free_all(headers);
	curl_easy_cleanup(h);
	fclose(fp);
	if (r != CURLE_OK || (status != 200 && status != 201 && status != 204))
	{
		err = CurlFail(r, status, body, e);
		return false;
	}
	return true;
}

// Uploads bytes already in memory. Used for JPEGs converted from JXR captures, so the upload has the same dedup
// and atomic WebDAV semantics as an ordinary file.
bool DavPutMemory(const Config& c, const std::string& effRel, const std::string& data, std::string& err)
{
	CURL* h = curl_easy_init();
	if (!h)
	{
		err = "curl init failed";
		return false;
	}
	CurlInit(h, c, false);
	const std::string url = DavUrl(c, effRel, false);
	curl_slist* headers = nullptr;
	headers = curl_slist_append(headers, "Expect:");
	headers = curl_slist_append(headers, "Content-Type: application/octet-stream");
	MemReader reader{&data, 0};
	curl_easy_setopt(h, CURLOPT_URL, url.c_str());
	curl_easy_setopt(h, CURLOPT_HTTPHEADER, headers);
	curl_easy_setopt(h, CURLOPT_UPLOAD, 1L);
	curl_easy_setopt(h, CURLOPT_READFUNCTION, CurlReadMem);
	curl_easy_setopt(h, CURLOPT_READDATA, &reader);
	curl_easy_setopt(h, CURLOPT_INFILESIZE_LARGE, curl_off_t(data.size()));
	curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1L);
	curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 90L);
	UploadMeter meter;
	AttachUploadMeter(h, meter);
	long status = 0;
	std::string body, e;
	const CURLcode r = CurlPerformText(h, status, body, e);
	curl_slist_free_all(headers);
	curl_easy_cleanup(h);
	if (r != CURLE_OK || (status != 200 && status != 201 && status != 204))
	{
		err = CurlFail(r, status, body, e);
		return false;
	}
	return true;
}

bool TestWebDav(const Config& c, std::string& message)
{
	if (!IsHttpUrl(c.webdav_url))
	{
		message = "请填写以 http:// 或 https:// 开头的 WebDAV 地址";
		return false;
	}
	std::map<std::string, RemoteEntry> root;
	std::string err;
	if (!DoPropfind(c, "", root, err))
	{
		message = "连接 WebDAV 失败: " + err;
		return false;
	}
	DavCache cache;
	const std::string base = WebDavDir(c);
	if (!base.empty() && !EnsureDirChain(c, cache, base, err))
	{
		message = "WebDAV: " + err;
		return false;
	}
	char stamp[64];
	snprintf(stamp, sizeof(stamp), "_ps5vault_test_%lld", (long long)time(nullptr));
	const std::string testRel = base.empty() ? std::string(stamp) : base + "/" + stamp;
	const long code = DoMkcol(c, testRel, err);
	if (code != 200 && code != 201 && code != 204)
	{
		message = "WebDAV 目录可读，但无法创建测试目录（请检查 OpenList 的 WebDAV 权限和写权限）: " +
				  (err.empty() ? "HTTP " + std::to_string(code) : err);
		return false;
	}
	const bool deleted = DoDelete(c, testRel);
	message = deleted ? "WebDAV 连接成功，读写权限正常" : "WebDAV 连接成功，但测试目录未能自动删除（不影响备份）";
	return true;
}

// ---- Telegram ------------------------------------------------------------------------------------------------
std::string Utf8Cut(const std::string& s, size_t maxBytes)
{
	if (s.size() <= maxBytes)
		return s;
	size_t n = maxBytes;
	while (n > 0 && (uint8_t(s[n]) & 0xC0) == 0x80)
		n--;
	return s.substr(0, n);
}

bool JsonFindString(const std::string& json, const std::string& key, std::string& out)
{
	const std::string k = "\"" + key + "\"";
	const size_t p = json.find(k);
	if (p == std::string::npos)
		return false;
	size_t i = json.find(':', p + k.size());
	if (i == std::string::npos)
		return false;
	i++;
	while (i < json.size() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n'))
		i++;
	if (i >= json.size() || json[i] != '"')
		return false;
	i++;
	out.clear();
	while (i < json.size() && json[i] != '"')
	{
		if (json[i] == '\\' && i + 1 < json.size())
		{
			const char n = json[i + 1];
			if (n == 'n')
				out += '\n';
			else if (n == 't')
				out += '\t';
			else if (n == 'r')
				out += '\r';
			else if (n == 'u' && i + 5 < json.size())
			{
				const unsigned cp = strtoul(json.substr(i + 2, 4).c_str(), nullptr, 16);
				if (cp > 0 && cp < 0x80)
					out += char(cp);
				else
					out += '?';
				i += 4;
			}
			else
				out += n;
			i += 2;
		}
		else
			out += json[i++];
	}
	return i < json.size();
}

bool JsonOk(const std::string& json)
{
	const size_t p = json.find("\"ok\"");
	if (p == std::string::npos)
		return false;
	size_t i = json.find(':', p + 4);
	if (i == std::string::npos)
		return false;
	i++;
	while (i < json.size() && (json[i] == ' ' || json[i] == '\t' || json[i] == '\r' || json[i] == '\n'))
		i++;
	return json.compare(i, 4, "true") == 0;
}

std::string TgApiBase(const Config& c)
{
	return TrimRightSlash(Trim(c.tg_api)) + "/bot" + Trim(c.tg_token);
}

std::string TgDescription(const std::string& body)
{
	std::string d;
	if (JsonFindString(body, "description", d) && !d.empty())
		return d;
	return Trim(body).substr(0, 180);
}

bool TgGet(const Config& c, const std::string& method, const std::string& query, std::string& out, std::string& err)
{
	CURL* h = curl_easy_init();
	if (!h)
	{
		err = "curl init failed";
		return false;
	}
	CurlInit(h, c, true);
	const std::string url = TgApiBase(c) + "/" + method + (query.empty() ? "" : "?" + query);
	curl_easy_setopt(h, CURLOPT_URL, url.c_str());
	curl_easy_setopt(h, CURLOPT_TIMEOUT, 30L);
	long status = 0;
	std::string body, e;
	const CURLcode r = CurlPerformText(h, status, body, e);
	curl_easy_cleanup(h);
	out = body;
	if (r != CURLE_OK)
	{
		err = CurlFail(r, status, body, e);
		return false;
	}
	if (status != 200 || !JsonOk(body))
	{
		err = "HTTP " + std::to_string(status) + ": " + TgDescription(body);
		return false;
	}
	return true;
}

bool TestTelegram(const Config& c, std::string& message)
{
	if (Trim(c.tg_token).empty())
	{
		message = "请先填写 Telegram 机器人令牌";
		return false;
	}
	if (Trim(c.tg_chat).empty())
	{
		message = "请先填写接收消息的 Chat ID";
		return false;
	}
	if (!IsHttpUrl(c.tg_api))
	{
		message = "Telegram API 地址必须以 http:// 或 https:// 开头";
		return false;
	}
	std::string out, err;
	if (!TgGet(c, "getMe", "", out, err))
	{
		message = "Telegram 机器人校验失败: " + err;
		return false;
	}
	std::string bot;
	JsonFindString(out, "username", bot);
	std::string chatOut;
	if (!TgGet(c, "getChat", "chat_id=" + PctEncode(Trim(c.tg_chat)), chatOut, err))
	{
		message = "机器人可用（@" + bot + "），但 Chat ID 校验失败: " + err;
		return false;
	}
	std::string title;
	if (!JsonFindString(chatOut, "title", title))
		JsonFindString(chatOut, "first_name", title);
	message = "Telegram 连接成功：@" + bot + (title.empty() ? "" : "，会话 " + title);
	return true;
}

bool TgSendFile(const Config& c, const LocalFile& f, const std::string& game, std::string& err)
{
	const std::string origName = BaseName(f.path);
	std::string name = origName;
	std::string jxrJpeg;
	const bool fromJxr = Ext(origName, {".jxr"});
	if (fromJxr)
	{
		// Telegram does not render JPEG XR as a photo. Decode it here so the user receives a normal
		// image it can preview in chat; original files are left untouched for WebDAV backup.
		std::string je;
		if (!vault::JxrToJpeg(f.path, 2560, jxrJpeg, je))
		{
			err = "JXR 截图转码失败: " + je;
			return false;
		}
		name = origName.substr(0, origName.size() - 4) + ".jpg";
	}
	const long long sendSize = fromJxr ? (long long)jxrJpeg.size() : f.size;
	static const long long kPhotoLimit = 10LL * 1024 * 1024;
	static const long long kLimit = 50LL * 1024 * 1024;
	std::string method, field;
	if (Ext(name, {".jpg", ".jpeg", ".png"}))
	{
		if (sendSize <= kPhotoLimit)
		{
			method = "sendPhoto";
			field = "photo";
		}
		else
		{
			method = "sendDocument";
			field = "document";
		}
	}
	else if (Ext(name, {".mp4"}))
	{
		if (sendSize > kLimit)
		{
			err = "文件超过 Telegram Bot API 的 50MB 上传上限";
			return false;
		}
		method = "sendVideo";
		field = "video";
	}
	else
	{
		if (sendSize > kLimit)
		{
			err = "文件超过 Telegram Bot API 的 50MB 上传上限";
			return false;
		}
		method = "sendDocument";
		field = "document";
	}
	CURL* h = curl_easy_init();
	if (!h)
	{
		err = "curl init failed";
		return false;
	}
	CurlInit(h, c, true);
	const std::string url = TgApiBase(c) + "/" + method;
	curl_mime* form = curl_mime_init(h);
	curl_mimepart* part = curl_mime_addpart(form);
	curl_mime_name(part, "chat_id");
	curl_mime_data(part, Trim(c.tg_chat).c_str(), CURL_ZERO_TERMINATED);
	part = curl_mime_addpart(form);
	curl_mime_name(part, "caption");
	const std::string caption = Utf8Cut(game + " · " + name, 800);
	curl_mime_data(part, caption.c_str(), CURL_ZERO_TERMINATED);
	if (field == "video")
	{
		part = curl_mime_addpart(form);
		curl_mime_name(part, "supports_streaming");
		curl_mime_data(part, "true", CURL_ZERO_TERMINATED);
	}
	part = curl_mime_addpart(form);
	curl_mime_name(part, field.c_str());
	curl_mime_filename(part, name.c_str());
	if (fromJxr)
		curl_mime_data(part, jxrJpeg.data(), jxrJpeg.size());
	else
		curl_mime_filedata(part, f.path.c_str());
	curl_easy_setopt(h, CURLOPT_URL, url.c_str());
	curl_easy_setopt(h, CURLOPT_MIMEPOST, form);
	curl_easy_setopt(h, CURLOPT_LOW_SPEED_LIMIT, 1L);
	curl_easy_setopt(h, CURLOPT_LOW_SPEED_TIME, 120L);
	long status = 0;
	std::string body, e;
	const CURLcode r = CurlPerformText(h, status, body, e);
	curl_mime_free(form);
	curl_easy_cleanup(h);
	if (r != CURLE_OK)
	{
		err = CurlFail(r, status, body, e);
		return false;
	}
	if (status != 200 || !JsonOk(body))
	{
		err = "HTTP " + std::to_string(status) + ": " + TgDescription(body);
		return false;
	}
	return true;
}

// ---- background jobs -----------------------------------------------------------------------------------------
std::string JoinRel(const std::string& a, const std::string& b)
{
	const std::string x = TrimSlashes(a), y = TrimSlashes(b);
	if (x.empty())
		return y;
	if (y.empty())
		return x;
	return x + "/" + y;
}

std::string DirOf(const std::string& rel)
{
	const std::string r = TrimSlashes(rel);
	const size_t p = r.find_last_of('/');
	return p == std::string::npos ? std::string() : r.substr(0, p);
}

std::string SizeStr(long long b)
{
	char buf[64];
	if (b < 1024)
		snprintf(buf, sizeof(buf), "%lld B", b);
	else if (b < 1024LL * 1024)
		snprintf(buf, sizeof(buf), "%.1f KB", double(b) / 1024.0);
	else if (b < 1024LL * 1024 * 1024)
		snprintf(buf, sizeof(buf), "%.1f MB", double(b) / (1024.0 * 1024.0));
	else
		snprintf(buf, sizeof(buf), "%.2f GB", double(b) / (1024.0 * 1024.0 * 1024.0));
	return buf;
}

struct Job
{
	bool running = false;
	std::string kind = "none"; // backup-captures | backup-saves | telegram
	std::string state = "idle"; // idle | running | done | partial | error
	std::string message;
	std::string current;
	int total = 0, done = 0, uploaded = 0, skipped = 0, failed = 0;
	long long bytes = 0;
	long long speed = 0;
	int confirmId = 0;
	int confirmAnswer = -1;
	std::string confirmMessage;
	std::vector<std::string> confirmArchives;
	std::vector<std::string> logs;
};

std::mutex g_job_lock;
std::condition_variable g_job_cv;
int g_confirm_seq = 0;
Job g_job;

void JobSetSpeed(long long bps)
{
	std::lock_guard<std::mutex> l(g_job_lock);
	g_job.speed = bps > 0 ? bps : 0;
}

void JobLog(const std::string& line)
{
	{
		std::lock_guard<std::mutex> l(g_job_lock);
		g_job.logs.push_back(line);
		if (g_job.logs.size() > 200)
			g_job.logs.erase(g_job.logs.begin());
		g_job.message = line;
	}
	OrbisLog("[vault] %s", line.c_str());
}

void JobProgress(int total, int done, int uploaded, int skipped, int failed, long long bytes)
{
	std::lock_guard<std::mutex> l(g_job_lock);
	g_job.total = total;
	g_job.done = done;
	g_job.uploaded = uploaded;
	g_job.skipped = skipped;
	g_job.failed = failed;
	g_job.bytes = bytes;
}

void JobSetCurrent(const std::string& cur)
{
	std::lock_guard<std::mutex> l(g_job_lock);
	g_job.current = cur;
	g_job.speed = 0;
}

void JobEnd(const std::string& state, const std::string& message)
{
	{
		std::lock_guard<std::mutex> l(g_job_lock);
		g_job.state = state;
		g_job.message = message;
		g_job.current.clear();
		g_job.running = false;
		g_job.speed = 0;
		g_job.confirmId = 0;
		g_job.confirmAnswer = -1;
		g_job.confirmMessage.clear();
		g_job.confirmArchives.clear();
	}
	OrbisLog("[vault] job %s: %s", state.c_str(), message.c_str());
}

std::string JobJson()
{
	std::lock_guard<std::mutex> l(g_job_lock);
	char nums[256];
	snprintf(nums, sizeof(nums), "\"total\":%d,\"done\":%d,\"uploaded\":%d,\"skipped\":%d,\"failed\":%d,"
								 "\"bytes\":%lld,\"speed\":%lld,",
		g_job.total, g_job.done, g_job.uploaded, g_job.skipped, g_job.failed, g_job.bytes, g_job.speed);
	std::string j = std::string("{\"running\":") + (g_job.running ? "true" : "false") + ",\"kind\":" +
					JStr(g_job.kind) + ",\"state\":" + JStr(g_job.state) + ",\"message\":" + JStr(g_job.message) +
					",\"current\":" + JStr(g_job.current) + "," + nums;
	if (g_job.state == "confirm" && g_job.confirmId > 0)
	{
		j += "\"confirm\":{\"id\":" + std::to_string(g_job.confirmId) + ",\"message\":" + JStr(g_job.confirmMessage) +
			 ",\"archives\":[";
		for (size_t i = 0; i < g_job.confirmArchives.size(); i++)
		{
			if (i)
				j += ",";
			j += JStr(g_job.confirmArchives[i]);
		}
		j += "]},";
	}
	else
		j += "\"confirm\":null,";
	j += "\"logs\":[";
	for (size_t i = 0; i < g_job.logs.size(); i++)
	{
		if (i)
			j += ",";
		j += JStr(g_job.logs[i]);
	}
	j += "]}";
	return j;
}

bool JobAskConfirm(const std::string& message, const std::vector<std::string>& archives, bool& timedOut)
{
	timedOut = false;
	std::unique_lock<std::mutex> l(g_job_lock);
	g_job.confirmId = ++g_confirm_seq;
	g_job.confirmMessage = message;
	g_job.confirmArchives = archives;
	g_job.confirmAnswer = -1;
	g_job.speed = 0;
	g_job.state = "confirm";
	g_job.message = message;
	const bool answered = g_job_cv.wait_for(l, std::chrono::seconds(300),
		[] { return g_job.confirmAnswer != -1; });
	const int answer = g_job.confirmAnswer;
	g_job.confirmId = 0;
	g_job.confirmMessage.clear();
	g_job.confirmArchives.clear();
	g_job.confirmAnswer = -1;
	g_job.state = "running";
	g_job.message = "正在继续备份存档…";
	if (!answered)
	{
		timedOut = true;
		return false;
	}
	return answer == 1;
}

struct CaptureTask
{
	Item item;
	LocalFile file;
};

bool JobCollectCaptures(const std::vector<std::string>& ids, std::vector<CaptureTask>& out)
{
	std::set<std::string> wanted(ids.begin(), ids.end());
	const std::vector<Item> all = ScanCaps();
	for (const Item& it : all)
	{
		if (!wanted.count(it.id))
			continue;
		struct stat st;
		if (stat(FilePath(it.id).c_str(), &st) != 0 || !S_ISREG(st.st_mode))
			continue;
		CaptureTask t;
		t.item = it;
		t.file.rel = it.id;
		t.file.path = FilePath(it.id);
		t.file.size = st.st_size;
		t.file.mtime = st.st_mtime;
		out.push_back(t);
	}
	return !out.empty();
}

// Common part of an upload task: look at the directory listing first.  A remote file with the same name and the same
// size (when the server reports a size) is considered already backed up; a different size is overwritten.
bool JobUploadOne(const Config& c, DavCache& cache, const std::string& remoteRel, const LocalFile& f, bool& skipped,
	std::string& err)
{
	skipped = false;
	JobSetSpeed(0);
	const std::string dir = DirOf(remoteRel), name = BaseName(remoteRel);
	if (!GetDirListing(c, cache, dir, "", err))
		return false;
	std::map<std::string, RemoteEntry>& files = cache.dirs[dir];
	const auto it = files.find(name);
	if (it != files.end() && (it->second.size < 0 || it->second.size == f.size))
	{
		skipped = true;
		return true;
	}
	if (!DavPutFile(c, remoteRel, f, err))
		return false;
	files[name].size = f.size;
	return true;
}

bool JobUploadOneMem(const Config& c, DavCache& cache, const std::string& remoteRel, const std::string& data,
	bool& skipped, std::string& err)
{
	skipped = false;
	JobSetSpeed(0);
	const std::string dir = DirOf(remoteRel), name = BaseName(remoteRel);
	if (!GetDirListing(c, cache, dir, "", err))
		return false;
	std::map<std::string, RemoteEntry>& files = cache.dirs[dir];
	const auto it = files.find(name);
	if (it != files.end() && (it->second.size < 0 || it->second.size == (long long)data.size()))
	{
		skipped = true;
		return true;
	}
	if (!DavPutMemory(c, remoteRel, data, err))
		return false;
	files[name].size = (long long)data.size();
	return true;
}

// Remote image names contain a content-hash suffix before the extension. The same source bytes always produce the
// same suffix, so identical photos can be recognized from the directory listing alone, without downloading or
// converting anything.
std::string ImageBackupName(const std::string& name, bool is_jxr, const std::string& hash)
{
	const size_t dot = name.find_last_of('.');
	const std::string stem = dot == std::string::npos ? name : name.substr(0, dot);
	const std::string ext = is_jxr ? ".jpg" : (dot == std::string::npos ? "" : name.substr(dot));
	return stem + "_" + hash + ext;
}

// Returns true when this image already exists in the remote game folder. matched_hash is true when a name with
// the same content-hash suffix was found. Old backups (original name, or <stem>.jpg for JXR) are also recognized:
// non-JXR files keep the old name + size rule, while a legacy JXR output is accepted as-is to avoid decoding it.
bool RemoteImageBackedUp(const std::map<std::string, RemoteEntry>& files, const std::string& legacy_name, bool is_jxr,
	long long source_size, const std::string& hash, bool& matched_hash)
{
	matched_hash = false;
	const std::string suffix = "_" + hash;
	for (const auto& kv : files)
	{
		const std::string& n = kv.first;
		const size_t dot = n.find_last_of('.');
		const std::string stem = dot == std::string::npos ? n : n.substr(0, dot);
		if (stem.size() >= suffix.size() && Lower(stem.substr(stem.size() - suffix.size())) == suffix)
		{
			matched_hash = true;
			return true;
		}
	}
	const auto old = files.find(legacy_name);
	if (old == files.end())
		return false;
	return is_jxr || old->second.size < 0 || old->second.size == source_size;
}

void JobBackupCaptures(const std::vector<std::string>& ids)
{
	Config c = Cfg();
	if (!IsHttpUrl(c.webdav_url))
	{
		JobEnd("error", "请先在设置中填写 WebDAV 地址");
		return;
	}
	DavCache cache;
	std::string err;
	if (!GetDirListing(c, cache, "", "", err))
	{
		JobEnd("error", "WebDAV 连接失败: " + err);
		return;
	}
	std::vector<CaptureTask> tasks;
	if (!JobCollectCaptures(ids, tasks))
	{
		JobProgress(0, 0, 0, 0, 0, 0);
		JobEnd("done", "没有找到可备份的截图或视频");
		return;
	}
	const std::string base = WebDavDir(c);
	int total = int(tasks.size()), done = 0, uploaded = 0, skipped = 0, failed = 0;
	long long bytes = 0;
	JobProgress(total, 0, 0, 0, 0, 0);
	for (const CaptureTask& t : tasks)
	{
		JobSetSpeed(0);
		const std::string name = BaseName(t.file.rel);
		const bool is_jxr = Ext(name, {".jxr"});
		std::string out_name = is_jxr ? name.substr(0, name.size() - 4) + ".jpg" : name;
		// One folder per game (named, not a title id), directly under the chosen WebDAV root. No captures/, date
		// or hex-id folders: <root>/<Game Name>/<file>.
		const std::string game_dir = JoinRel(base, SafeFolderName(GameName(t.item.game)));
		JobSetCurrent(out_name);
		bool sk = false;
		bool matched_hash = false;
		std::string e;
		bool ok = false;
		long long sent = t.file.size;
		if (!t.item.video)
		{
			std::string hash;
			hash = vault::FileHash16(t.file.path, e);
			if (hash.empty())
			{
				ok = false;
			}
			else
			{
				const std::string legacy_name = out_name;
				out_name = ImageBackupName(name, is_jxr, hash);
				JobSetCurrent(out_name);
				if (!GetDirListing(c, cache, game_dir, "", e))
				{
					ok = false;
				}
				else if (RemoteImageBackedUp(cache.dirs[game_dir], legacy_name, is_jxr, t.file.size, hash,
					matched_hash))
				{
					ok = true;
					sk = true;
				}
				else
				{
					const std::string rel = JoinRel(game_dir, out_name);
					if (is_jxr)
					{
						std::string jpeg;
						if (!vault::JxrToJpeg(t.file.path, 3840, jpeg, e))
						{
							ok = false;
							if (e.empty())
								e = "JXR 转码失败";
							else
								e = "JXR 转码失败: " + e;
						}
						else
						{
							sent = (long long)jpeg.size();
							ok = JobUploadOneMem(c, cache, rel, jpeg, sk, e);
						}
					}
					else
						ok = JobUploadOne(c, cache, rel, t.file, sk, e);
				}
			}
		}
		else
			ok = JobUploadOne(c, cache, JoinRel(game_dir, out_name), t.file, sk, e);
		if (!ok)
		{
			failed++;
			JobLog("上传失败: " + out_name + ": " + e);
		}
		else if (sk)
		{
			skipped++;
			if (t.item.video)
				JobLog("网盘已存在，跳过: " + out_name);
			else if (matched_hash)
				JobLog("网盘已存在相同内容，跳过: " + out_name);
			else
				JobLog("网盘已存在旧备份，跳过: " + out_name);
		}
		else
		{
			uploaded++;
			bytes += sent;
			JobLog("上传完成: " + out_name + " (" + SizeStr(sent) + ")" + (is_jxr ? " [JXR 转 JPG]" : ""));
		}
		done++;
		JobProgress(total, done, uploaded, skipped, failed, bytes);
	}
	char msg[256];
	snprintf(msg, sizeof(msg), "完成：上传 %d 个，已存在跳过 %d 个，失败 %d 个（共 %s）", uploaded, skipped, failed,
		SizeStr(bytes).c_str());
	JobEnd(failed ? "partial" : "done", msg);
}

struct SaveTask
{
	SaveEntry save;
	std::vector<LocalFile> files;
	std::string uid, kind, tid;
};

struct RemoteArchive
{
	std::string name, hash, stamp;
};

// Archive names are "<TITLE_ID>_<16 位内容哈希>_<YYYYMMDD_HHMMSS>.zip".  Keeping the content hash in the
// name lets the backup compare save content with the remote directory listing alone: no download is needed.
bool ParseSaveArchiveName(const std::string& name, const std::string& tid, std::string& hash, std::string& stamp)
{
	const size_t p = tid.size();
	if (name.size() != p + 37 || name.compare(0, p, tid) != 0 || name[p] != '_')
		return false;
	if (name.compare(name.size() - 4, 4, ".zip") != 0 || name[p + 17] != '_')
		return false;
	hash = name.substr(p + 1, 16);
	for (char& ch : hash)
	{
		if (!isxdigit((unsigned char)ch))
			return false;
		ch = char(tolower((unsigned char)ch));
	}
	stamp = name.substr(p + 18, 15);
	for (size_t i = 0; i < stamp.size(); i++)
	{
		if (i == 8)
		{
			if (stamp[i] != '_')
				return false;
		}
		else if (!isdigit((unsigned char)stamp[i]))
			return false;
	}
	return true;
}

void JobBackupSaves(const std::vector<std::string>& ids)
{
	Config c = Cfg();
	if (!IsHttpUrl(c.webdav_url))
	{
		JobEnd("error", "请先在设置中填写 WebDAV 地址");
		return;
	}
	DavCache cache;
	std::string err;
	if (!GetDirListing(c, cache, "", "", err))
	{
		JobEnd("error", "WebDAV 连接失败: " + err);
		return;
	}
	const std::string base = WebDavDir(c);
	const std::vector<SaveEntry> saves = ScanSaves();
	std::map<std::string, SaveEntry> byId;
	for (const SaveEntry& s : saves)
		byId[s.id] = s;
	std::vector<SaveTask> tasks;
	int invalid = 0;
	for (const std::string& id : ids)
	{
		std::string kind, uid, tid;
		if (!ParseSaveId(id, kind, uid, tid))
		{
			invalid++;
			JobLog("无效存档: " + id);
			continue;
		}
		const auto it = byId.find(id);
		if (it == byId.end())
		{
			invalid++;
			JobLog("存档不存在: " + id);
			continue;
		}
		std::vector<LocalFile> files;
		CollectSaveFiles(SaveDirPath(kind, uid, tid), "", files, 0);
		if (files.empty())
		{
			invalid++;
			JobLog("存档目录为空: " + it->second.name);
			continue;
		}
		SaveTask t;
		t.save = it->second;
		t.files = files;
		t.uid = uid;
		t.kind = kind;
		t.tid = tid;
		tasks.push_back(t);
	}
	if (tasks.empty())
	{
		JobProgress(invalid, invalid, 0, 0, invalid, 0);
		JobEnd(invalid ? "partial" : "done", "没有可压缩的存档文件");
		return;
	}
	const std::string tmpdir = OrbisRoot() + "/tmp";
	if (!OrbisMkdirs(tmpdir))
	{
		JobEnd("error", "无法创建临时目录: " + tmpdir);
		return;
	}
	int total = int(tasks.size()) + invalid, done = invalid, uploaded = 0, skipped = 0, failed = invalid, deleted = 0;
	int deleteFailed = 0;
	long long bytes = 0;
	JobProgress(total, done, 0, 0, failed, 0);
	for (const SaveTask& t : tasks)
	{
		const SaveEntry& s = t.save;
		JobSetCurrent(s.name + " / " + t.kind);
		std::vector<vault::SaveFile> archiveFiles;
		long long originalBytes = 0;
		for (const LocalFile& f : t.files)
		{
			vault::SaveFile sf;
			sf.rel = f.rel;
			sf.path = f.path;
			sf.size = f.size;
			sf.mtime = f.mtime;
			archiveFiles.push_back(sf);
			originalBytes += f.size;
		}
		std::string e;
		std::string hashErr;
		const std::string hash = vault::SaveHashFiles(archiveFiles, hashErr);
		if (hash.empty())
		{
			failed++;
			JobLog("存档读取失败: " + s.name + ": " + hashErr);
			done++;
			JobProgress(total, done, uploaded, skipped, failed, bytes);
			continue;
		}
		const std::string dir = JoinRel(JoinRel(JoinRel(JoinRel(base, "saves"), t.uid), t.kind), t.tid);
		if (!GetDirListing(c, cache, dir, "", e))
		{
			failed++;
			JobLog("读取网盘存档目录失败: " + s.name + ": " + e);
			done++;
			JobProgress(total, done, uploaded, skipped, failed, bytes);
			continue;
		}
		std::vector<RemoteArchive> archives;
		for (const auto& kv : cache.dirs[dir])
		{
			RemoteArchive a;
			if (!ParseSaveArchiveName(kv.first, t.tid, a.hash, a.stamp))
				continue;
			a.name = kv.first;
			archives.push_back(a);
		}
		std::sort(archives.begin(), archives.end(), [](const RemoteArchive& a, const RemoteArchive& b) {
			if (a.stamp != b.stamp)
				return a.stamp < b.stamp;
			return a.name < b.name;
		});
		bool duplicate = false;
		for (const RemoteArchive& a : archives)
			if (a.hash == hash)
			{
				duplicate = true;
				break;
			}
		if (duplicate)
		{
			skipped++;
			JobLog("网盘已有相同内容的存档，跳过: " + s.name);
			done++;
			JobProgress(total, done, uploaded, skipped, failed, bytes);
			continue;
		}
		std::vector<std::string> oldNames;
		if (c.save_keep > 0 && int(archives.size()) + 1 > c.save_keep)
		{
			const int removeCount = int(archives.size()) + 1 - c.save_keep;
			for (int i = 0; i < removeCount && i < int(archives.size()); i++)
				oldNames.push_back(archives[i].name);
		}
		bool deleteOld = !oldNames.empty();
		if (deleteOld && c.save_prompt)
		{
			std::string prompt = "（" + s.name + "）游戏存档即将超出限制（每个存档最多保留 " +
								 std::to_string(c.save_keep) + " 个），是否删除以下最早的存档？\n";
			for (const std::string& n : oldNames)
				prompt += "  · " + n + "\n";
			prompt += "\n选择“确定”将删除这些旧存档并上传新存档；选择“取消”会保留全部旧存档，并依然正常上传新存档。";
			JobLog("等待确认是否删除旧存档: " + s.name);
			bool timedOut = false;
			const bool yes = JobAskConfirm(prompt, oldNames, timedOut);
			if (timedOut)
			{
				JobLog("等待确认超时，保留旧存档并继续上传: " + s.name);
				deleteOld = false;
			}
			else if (yes)
				JobLog("已确认删除最早的旧存档并继续上传: " + s.name);
			else
			{
				JobLog("选择保留旧存档，继续正常上传: " + s.name);
				deleteOld = false;
			}
		}
		const time_t now = time(nullptr);
		const std::string archiveName = t.tid + "_" + hash + "_" + vault::SaveTimestamp(now) + ".zip";
		const std::string tmpPath = tmpdir + "/" + t.tid + "_" + hash + ".zip.tmp";
		long long zipSize = 0;
		std::string zipErr;
		if (!vault::SaveBuildZip(archiveFiles, tmpPath, hash, zipSize, zipErr))
		{
			failed++;
			JobLog("存档压缩失败: " + s.name + ": " + zipErr);
			unlink(tmpPath.c_str());
			done++;
			JobProgress(total, done, uploaded, skipped, failed, bytes);
			continue;
		}
		LocalFile zf;
		zf.rel = archiveName;
		zf.path = tmpPath;
		zf.size = zipSize;
		zf.mtime = (long long)now;
		bool sk = false;
		e.clear();
		const bool ok = JobUploadOne(c, cache, JoinRel(dir, archiveName), zf, sk, e);
		unlink(tmpPath.c_str());
		if (!ok)
		{
			failed++;
			JobLog("存档上传失败: " + s.name + " (" + archiveName + "): " + e);
			done++;
			JobProgress(total, done, uploaded, skipped, failed, bytes);
			continue;
		}
		if (sk)
		{
			skipped++;
			JobLog("网盘已存在，跳过: " + archiveName);
			done++;
			JobProgress(total, done, uploaded, skipped, failed, bytes);
			continue;
		}
		uploaded++;
		bytes += zipSize;
		JobLog("上传完成: " + s.name + " / " + archiveName + " (" + SizeStr(zipSize) + "，原始 " +
			   SizeStr(originalBytes) + ") [ZIP 无加密]");
		if (deleteOld)
		{
			for (const std::string& n : oldNames)
			{
				if (DoDelete(c, JoinRel(dir, n)))
				{
					deleted++;
					JobLog("已删除旧存档: " + n);
					cache.dirs[dir].erase(n);
				}
				else
				{
					deleteFailed++;
					JobLog("旧存档删除失败: " + n);
				}
			}
		}
		done++;
		JobProgress(total, done, uploaded, skipped, failed, bytes);
	}
	char msg[384];
	if (deleteFailed)
		snprintf(msg, sizeof(msg),
			"完成：上传 %d 个存档，已存在跳过 %d 个，失败 %d 个，删除旧存档 %d 个，另有 %d 个旧存档删除失败（共 %s，压缩包不含加密）",
			uploaded, skipped, failed, deleted, deleteFailed, SizeStr(bytes).c_str());
	else
		snprintf(msg, sizeof(msg),
			"完成：上传 %d 个存档，已存在跳过 %d 个，失败 %d 个，删除旧存档 %d 个（共 %s，压缩包不含加密）",
			uploaded, skipped, failed, deleted, SizeStr(bytes).c_str());
	JobEnd(failed || deleteFailed ? "partial" : "done", msg);
}

void JobTelegram(const std::vector<std::string>& ids)
{
	Config c = Cfg();
	if (Trim(c.tg_token).empty() || Trim(c.tg_chat).empty())
	{
		JobEnd("error", "请先在设置中填写 Telegram 机器人令牌和 Chat ID");
		return;
	}
	if (!IsHttpUrl(c.tg_api))
	{
		JobEnd("error", "Telegram API 地址无效");
		return;
	}
	std::vector<CaptureTask> tasks;
	if (!JobCollectCaptures(ids, tasks))
	{
		JobProgress(0, 0, 0, 0, 0, 0);
		JobEnd("done", "没有找到可发送的截图或视频");
		return;
	}
	int total = int(tasks.size()), done = 0, sent = 0, failed = 0;
	long long bytes = 0;
	JobProgress(total, 0, 0, 0, 0, 0);
	for (const CaptureTask& t : tasks)
	{
		const std::string name = BaseName(t.file.rel);
		JobSetCurrent(name);
		std::string e;
		if (TgSendFile(c, t.file, GameName(t.item.game), e))
		{
			sent++;
			bytes += t.file.size;
			g_sent++;
			JobLog("Telegram 发送成功: " + name);
		}
		else
		{
			failed++;
			JobLog("Telegram 发送失败: " + name + ": " + e);
		}
		done++;
		JobProgress(total, done, sent, 0, failed, bytes);
	}
	char msg[256];
	snprintf(msg, sizeof(msg), "完成：发送 %d 个，失败 %d 个（共 %s）", sent, failed, SizeStr(bytes).c_str());
	JobEnd(failed ? "partial" : "done", msg);
}

void JobThread(const std::string& kind, const std::vector<std::string>& ids)
{
	try
	{
		if (kind == "backup-captures")
			JobBackupCaptures(ids);
		else if (kind == "backup-saves")
			JobBackupSaves(ids);
		else if (kind == "telegram")
			JobTelegram(ids);
		else
			JobEnd("error", "未知任务类型");
	}
	catch (const std::exception& e)
	{
		JobEnd("error", std::string("任务异常: ") + e.what());
	}
	catch (...)
	{
		JobEnd("error", "任务异常");
	}
}

struct JobArgs
{
	std::string kind;
	std::vector<std::string> ids;
};

void* JobThreadEntry(void* p)
{
	std::unique_ptr<JobArgs> a(static_cast<JobArgs*>(p));
	JobThread(a->kind, a->ids);
	return nullptr;
}

bool StartJob(const std::string& kind, const std::vector<std::string>& ids, std::string& err)
{
	if (kind != "backup-captures" && kind != "backup-saves" && kind != "telegram")
	{
		err = "未知任务类型";
		return false;
	}
	if (ids.empty())
	{
		err = "没有选择任何项目";
		return false;
	}
	{
		std::lock_guard<std::mutex> l(g_job_lock);
		if (g_job.running)
		{
			err = "已有任务正在运行，请等待它完成";
			return false;
		}
		g_job = Job();
		g_job.running = true;
		g_job.kind = kind;
		g_job.state = "running";
		g_job.message = kind == "telegram" ? "正在发送到 Telegram…" : "正在备份到 WebDAV…";
	}
	JobArgs* args = new (std::nothrow) JobArgs{kind, ids};
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setstacksize(&attr, 4 * 1024 * 1024);
	pthread_t t;
	const int rc = args ? pthread_create(&t, &attr, JobThreadEntry, args) : ENOMEM;
	pthread_attr_destroy(&attr);
	if (rc != 0)
	{
		delete args;
		{
			std::lock_guard<std::mutex> l(g_job_lock);
			g_job.running = false;
			g_job.state = "error";
			g_job.message = "无法启动后台任务";
		}
		err = "无法启动后台任务";
		return false;
	}
	pthread_detach(t);
	return true;
}
// ---- HTTP server ---------------------------------------------------------------------------------------------
std::string LanAddress()
{
	const int s = socket(AF_INET, SOCK_DGRAM, 0);
	if (s < 0)
		return "";
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_port = htons(53);
	inet_pton(AF_INET, "192.168.1.1", &a.sin_addr);
	std::string ip;
	if (connect(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) == 0)
	{
		sockaddr_in me = {};
		socklen_t len = sizeof(me);
		if (getsockname(s, reinterpret_cast<sockaddr*>(&me), &len) == 0)
		{
			char buf[32];
			inet_ntop(AF_INET, &me.sin_addr, buf, sizeof(buf));
			ip = buf;
		}
	}
	close(s);
	return ip == "0.0.0.0" ? "" : ip;
}

std::string StatusJson()
{
	const Config c = Cfg();
	const std::string lan = LanAddress();
	std::string j = "{\"ok\":true";
	j += ",\"version\":" + JStr(GENPLUS_PS5_VERSION);
	j += ",\"photos\":" + std::to_string(g_photos.load());
	j += ",\"videos\":" + std::to_string(g_videos.load());
	j += ",\"saves\":" + std::to_string(g_saves.load());
	j += ",\"sent\":" + std::to_string(g_sent.load());
	j += ",\"web\":" + std::string(g_web_up.load() ? "true" : "false");
	j += ",\"url_base\":" + JStr(lan.empty() ? "" : "http://" + lan + ":" + std::to_string(kWebPort));
	j += ",\"job\":" + JobJson();
	j += ",\"webdav\":{\"url\":" + JStr(c.webdav_url) + ",\"dir\":" + JStr(c.webdav_dir) +
		 ",\"user\":" + JStr(c.webdav_user) + ",\"pass_set\":" + (c.webdav_pass.empty() ? "false" : "true") + "}";
	j += ",\"telegram\":{\"chat\":" + JStr(c.tg_chat) + ",\"token_set\":" + (c.tg_token.empty() ? "false" : "true") +
		 ",\"api\":" + JStr(c.tg_api) + ",\"proxy\":" + JStr(c.tg_proxy) + "}";
	j += ",\"auth\":{\"user\":" + JStr(c.auth_user) + ",\"pass_set\":" + (c.auth_pass.empty() ? "false" : "true") + "}";
	j += ",\"insecure_tls\":" + std::string(c.insecure_tls ? "true" : "false");
	j += ",\"save_settings\":{\"keep\":" + std::to_string(c.save_keep) + ",\"prompt\":" +
		 (c.save_prompt ? "true" : "false") + "}";
	j += "}";
	return j;
}

const char* HttpReason(int code)
{
	switch (code)
	{
		case 200: return "OK";
		case 206: return "Partial Content";
		case 400: return "Bad Request";
		case 401: return "Unauthorized";
		case 403: return "Forbidden";
		case 404: return "Not Found";
		case 405: return "Method Not Allowed";
		case 408: return "Request Timeout";
		case 409: return "Conflict";
		case 411: return "Length Required";
		case 413: return "Payload Too Large";
		case 416: return "Range Not Satisfiable";
		case 431: return "Request Header Fields Too Large";
		case 500: return "Internal Server Error";
		case 503: return "Service Unavailable";
		default: return "Error";
	}
}

int SendFlags()
{
#ifdef MSG_NOSIGNAL
	return MSG_NOSIGNAL;
#else
	return 0;
#endif
}

bool SendAll(int fd, const void* p, size_t n)
{
	const char* b = static_cast<const char*>(p);
	while (n)
	{
		const ssize_t w = send(fd, b, n, SendFlags());
		if (w <= 0)
			return false;
		b += w;
		n -= size_t(w);
	}
	return true;
}

void NoSigPipe(int fd)
{
#ifdef SO_NOSIGPIPE
	int one = 1;
	setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#else
	(void)fd;
#endif
}

struct HttpReq
{
	std::string method, target, path, query, version;
	std::map<std::string, std::string> headers;
	std::string body;
};

std::string UrlDecode(const std::string& s, bool plusAsSpace)
{
	std::string t = s;
	if (plusAsSpace)
		for (char& c : t)
			if (c == '+')
				c = ' ';
	return PercentDecode(t);
}

std::string Base64Decode(const std::string& in)
{
	auto val = [](unsigned char c) -> int {
		if (c >= 'A' && c <= 'Z')
			return c - 'A';
		if (c >= 'a' && c <= 'z')
			return c - 'a' + 26;
		if (c >= '0' && c <= '9')
			return c - '0' + 52;
		if (c == '+')
			return 62;
		if (c == '/')
			return 63;
		return -1;
	};
	std::string out;
	int acc = 0, bits = -8;
	for (unsigned char c : in)
	{
		if (c == '=')
			break;
		if (isspace(c))
			continue;
		const int v = val(c);
		if (v < 0)
			continue;
		acc = (acc << 6) | v;
		bits += 6;
		if (bits >= 0)
		{
			out += char((acc >> bits) & 0xFF);
			bits -= 8;
		}
	}
	return out;
}

bool SameStr(const std::string& a, const std::string& b)
{
	if (a.size() != b.size())
		return false;
	unsigned char d = 0;
	for (size_t i = 0; i < a.size(); i++)
		d |= uint8_t(a[i] ^ b[i]);
	return d == 0;
}

const size_t kMaxBody = 4 * 1024 * 1024;

bool ReadHttpRequest(int fd, HttpReq& req, int& errCode, std::string& errMsg)
{
	errCode = 0;
	errMsg.clear();
	std::string data;
	char buf[8192];
	size_t headEnd = std::string::npos;
	while (headEnd == std::string::npos)
	{
		if (data.size() > 64 * 1024)
		{
			errCode = 431;
			errMsg = "请求头过大";
			return false;
		}
		const ssize_t n = recv(fd, buf, sizeof(buf), 0);
		if (n <= 0)
		{
			if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
			{
				errCode = 408;
				errMsg = "请求超时";
			}
			return false;
		}
		data.append(buf, size_t(n));
		headEnd = data.find("\r\n\r\n");
	}
	if (headEnd > 64 * 1024)
	{
		errCode = 431;
		errMsg = "请求头过大";
		return false;
	}
	const std::string head = data.substr(0, headEnd);
	std::string rest = data.substr(headEnd + 4);
	std::vector<std::string> lines;
	size_t l0 = 0;
	for (;;)
	{
		const size_t nl = head.find("\r\n", l0);
		if (nl == std::string::npos)
		{
			lines.push_back(head.substr(l0));
			break;
		}
		lines.push_back(head.substr(l0, nl - l0));
		l0 = nl + 2;
	}
	if (lines.empty())
	{
		errCode = 400;
		errMsg = "空请求";
		return false;
	}
	{
		std::istringstream iss(lines[0]);
		if (!(iss >> req.method >> req.target >> req.version))
		{
			errCode = 400;
			errMsg = "请求行无效";
			return false;
		}
		req.method = [&] {
			std::string m = req.method;
			for (char& c : m)
				c = char(toupper(uint8_t(c)));
			return m;
		}();
	}
	if (req.version.rfind("HTTP/", 0) != 0)
	{
		errCode = 400;
		errMsg = "协议版本无效";
		return false;
	}
	for (size_t i = 1; i < lines.size(); i++)
	{
		const size_t colon = lines[i].find(':');
		if (colon == std::string::npos)
			continue;
		const std::string k = Lower(Trim(lines[i].substr(0, colon)));
		const std::string v = Trim(lines[i].substr(colon + 1));
		if (!k.empty())
			req.headers[k] = v;
	}
	{
		const auto te = req.headers.find("transfer-encoding");
		if (te != req.headers.end() && Lower(te->second) != "identity")
		{
			errCode = 411;
			errMsg = "请提供 Content-Length";
			return false;
		}
	}
	size_t contentLength = 0;
	{
		const auto cl = req.headers.find("content-length");
		if (cl != req.headers.end())
		{
			char* end = nullptr;
			errno = 0;
			const long long v = strtoll(cl->second.c_str(), &end, 10);
			if (errno != 0 || end == cl->second.c_str() || *end != 0 || v < 0)
			{
				errCode = 400;
				errMsg = "Content-Length 无效";
				return false;
			}
			if (static_cast<unsigned long long>(v) > kMaxBody)
			{
				errCode = 413;
				errMsg = "请求体过大（上限 4MB）";
				return false;
			}
			contentLength = size_t(v);
		}
	}
	{
		const auto ex = req.headers.find("expect");
		if (ex != req.headers.end() && Lower(ex->second).find("100-continue") != std::string::npos)
			SendAll(fd, "HTTP/1.1 100 Continue\r\n\r\n", 25);
	}
	while (rest.size() < contentLength)
	{
		const ssize_t n = recv(fd, buf, sizeof(buf), 0);
		if (n <= 0)
			return false;
		rest.append(buf, size_t(n));
	}
	req.body = rest.substr(0, contentLength);
	std::string target = req.target;
	{
		const size_t q = target.find('?');
		if (q != std::string::npos)
		{
			req.query = target.substr(q + 1);
			target = target.substr(0, q);
		}
		if (target.empty() || target[0] != '/')
		{
			errCode = 400;
			errMsg = "请求路径无效";
			return false;
		}
		req.path = UrlDecode(target, false);
	}
	return true;
}

bool SendResponse(int fd, int code, const char* type, const std::string& body, const std::string& extra = "",
	bool noStore = true, bool sendBody = true)
{
	char head[1024];
	const int n = snprintf(head, sizeof(head),
		"HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: %s\r\n"
		"X-Content-Type-Options: nosniff\r\nConnection: close\r\n%s\r\n",
		code, HttpReason(code), type, body.size(), noStore ? "no-store" : "private, max-age=600", extra.c_str());
	if (n <= 0 || size_t(n) >= sizeof(head))
		return false;
	return SendAll(fd, head, size_t(n)) && (!sendBody || SendAll(fd, body.data(), body.size()));
}

void SendJson(int fd, int code, const std::string& json)
{
	SendResponse(fd, code, "application/json; charset=utf-8", json);
}

std::string ApiError(const std::string& message)
{
	return "{\"ok\":false,\"error\":" + JStr(message) + "}";
}

std::string ApiOk(const std::string& message)
{
	return "{\"ok\":true,\"message\":" + JStr(message) + "}";
}

using FormFields = std::vector<std::pair<std::string, std::string>>;

FormFields ParseForm(const std::string& body)
{
	FormFields out;
	size_t a = 0;
	while (a <= body.size())
	{
		size_t b = body.find('&', a);
		if (b == std::string::npos)
			b = body.size();
		const std::string part = body.substr(a, b - a);
		if (!part.empty())
		{
			const size_t eq = part.find('=');
			if (eq == std::string::npos)
				out.emplace_back(UrlDecode(part, true), "");
			else
				out.emplace_back(UrlDecode(part.substr(0, eq), true), UrlDecode(part.substr(eq + 1), true));
		}
		if (b == body.size())
			break;
		a = b + 1;
	}
	return out;
}

const std::string* FormFirst(const FormFields& f, const char* key)
{
	for (const auto& kv : f)
		if (kv.first == key)
			return &kv.second;
	return nullptr;
}

bool FormHas(const FormFields& f, const char* key)
{
	return FormFirst(f, key) != nullptr;
}

std::vector<std::string> FormAll(const FormFields& f, const char* key)
{
	std::vector<std::string> out;
	for (const auto& kv : f)
		if (kv.first == key)
			out.push_back(kv.second);
	return out;
}

bool ValidRelDir(const std::string& dir)
{
	if (dir.empty())
		return true;
	size_t a = 0;
	while (a <= dir.size())
	{
		size_t b = dir.find('/', a);
		if (b == std::string::npos)
			b = dir.size();
		const std::string seg = dir.substr(a, b - a);
		if (seg.empty() || seg == "." || seg == "..")
			return false;
		for (unsigned char c : seg)
			if (c < 0x20 || c == '\\')
				return false;
		if (b == dir.size())
			break;
		a = b + 1;
	}
	return true;
}

bool AuthOk(const HttpReq& req, const Config& c)
{
	if (c.auth_pass.empty())
		return true;
	const auto it = req.headers.find("authorization");
	if (it == req.headers.end())
		return false;
	const std::string h = Trim(it->second);
	if (h.size() < 6 || Lower(h.substr(0, 6)) != "basic ")
		return false;
	const std::string got = Base64Decode(Trim(h.substr(6)));
	const std::string want = (c.auth_user.empty() ? std::string("admin") : c.auth_user) + ":" + c.auth_pass;
	return SameStr(got, want);
}

std::string MimeFor(const std::string& name)
{
	if (Ext(name, {".jpg", ".jpeg"}))
		return "image/jpeg";
	if (Ext(name, {".png"}))
		return "image/png";
	if (Ext(name, {".webp"}))
		return "image/webp";
	if (Ext(name, {".jxr"}))
		return "image/jxr";
	if (Ext(name, {".mp4"}))
		return "video/mp4";
	if (Ext(name, {".webm"}))
		return "video/webm";
	return "application/octet-stream";
}

bool IsMediaName(const std::string& name)
{
	return Ext(name, {".jpg", ".jpeg", ".png", ".webp", ".jxr", ".mp4", ".webm"});
}

bool ParseRange(const std::string& header, long long size, long long& from, long long& to)
{
	const std::string h = Trim(header);
	if (h.rfind("bytes=", 0) != 0 || size <= 0)
		return false;
	const std::string spec = Trim(h.substr(6));
	if (spec.empty() || spec.find(',') != std::string::npos)
		return false;
	const size_t dash = spec.find('-');
	if (dash == std::string::npos)
		return false;
	const std::string a = Trim(spec.substr(0, dash)), b = Trim(spec.substr(dash + 1));
	char* end = nullptr;
	if (a.empty())
	{
		if (b.empty())
			return false;
		errno = 0;
		const long long suffix = strtoll(b.c_str(), &end, 10);
		if (errno != 0 || end == b.c_str() || *end != 0 || suffix <= 0)
			return false;
		from = std::max<long long>(0, size - suffix);
		to = size - 1;
		return true;
	}
	errno = 0;
	from = strtoll(a.c_str(), &end, 10);
	if (errno != 0 || end == a.c_str() || *end != 0 || from < 0)
		return false;
	if (b.empty())
		to = size - 1;
	else
	{
		errno = 0;
		to = strtoll(b.c_str(), &end, 10);
		if (errno != 0 || end == b.c_str() || *end != 0 || to < 0)
			return false;
		if (to >= size)
			to = size - 1;
	}
	return from < size && from <= to;
}

void SendRangeNotSatisfiable(int fd, long long size)
{
	char head[256];
	const int n = snprintf(head, sizeof(head),
		"HTTP/1.1 416 Range Not Satisfiable\r\nContent-Range: bytes */%lld\r\nContent-Length: 0\r\n"
		"Connection: close\r\n\r\n", size);
	if (n > 0)
		SendAll(fd, head, size_t(n));
}

bool SendFileReq(int fd, const HttpReq& req, const std::string& path, const std::string& cache)
{
	const int f = open(path.c_str(), O_RDONLY);
	if (f < 0)
	{
		SendJson(fd, 404, ApiError("文件不存在"));
		return false;
	}
	struct stat st;
	if (fstat(f, &st) != 0 || !S_ISREG(st.st_mode))
	{
		close(f);
		SendJson(fd, 404, ApiError("文件不存在"));
		return false;
	}
	const long long size = st.st_size;
	long long from = 0, to = size > 0 ? size - 1 : 0;
	bool partial = false;
	const auto rh = req.headers.find("range");
	if (rh != req.headers.end() && !Trim(rh->second).empty())
	{
		if (!ParseRange(rh->second, size, from, to))
		{
			close(f);
			SendRangeNotSatisfiable(fd, size);
			return false;
		}
		partial = true;
	}
	const long long length = size > 0 ? to - from + 1 : 0;
	const std::string mime = MimeFor(path);
	char head[1024];
	int n = snprintf(head, sizeof(head),
		"HTTP/1.1 %d %s\r\nContent-Type: %s\r\nContent-Length: %lld\r\nAccept-Ranges: bytes\r\n"
		"Cache-Control: %s\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n",
		partial ? 206 : 200, HttpReason(partial ? 206 : 200), mime.c_str(), length, cache.c_str());
	if (partial)
		n += snprintf(head + n, sizeof(head) - size_t(n), "Content-Range: bytes %lld-%lld/%lld\r\n", from, to, size);
	n += snprintf(head + n, sizeof(head) - size_t(n), "\r\n");
	bool ok = n > 0 && SendAll(fd, head, size_t(n));
	if (ok && req.method != "HEAD" && length > 0)
	{
		char buf[64 * 1024];
		long long left = length, off = from;
		while (left > 0)
		{
			const size_t want = size_t(std::min<long long>(left, sizeof(buf)));
			const ssize_t r = pread(f, buf, want, off_t(off));
			if (r <= 0)
			{
				ok = false;
				break;
			}
			if (!SendAll(fd, buf, size_t(r)))
			{
				ok = false;
				break;
			}
			off += r;
			left -= r;
		}
	}
	close(f);
	return ok;
}

bool SendBytesReq(int fd, const HttpReq& req, const std::string& data, const char* mime, const std::string& cache)
{
	char head[1024];
	const int n = snprintf(head, sizeof(head),
		"HTTP/1.1 200 OK\r\nContent-Type: %s\r\nContent-Length: %zu\r\nCache-Control: %s\r\n"
		"X-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n",
		mime, data.size(), cache.c_str());
	if (n <= 0 || n >= int(sizeof(head)) || !SendAll(fd, head, size_t(n)))
		return false;
	return req.method == "HEAD" || data.empty() || SendAll(fd, data.data(), data.size());
}

// Decoded JPEG previews are cached in memory (LRU by last use). JXR files are only a few MB on disk,
// but decoding a 4K HDR frame takes long enough that a thumbnail grid should not decode every image twice.
struct PreviewCacheEntry
{
	std::string jpeg;
	uint64_t used = 0;
};

std::mutex g_preview_lock;
std::map<std::string, PreviewCacheEntry> g_preview_cache;
uint64_t g_preview_clock = 0;
size_t g_preview_cache_bytes = 0;
const size_t kPreviewCacheLimit = 64u * 1024u * 1024u;

bool JxrPreviewJpeg(const std::string& path, int maxWidth, std::string& jpeg, std::string& err)
{
	struct stat st;
	if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
	{
		err = "JXR 文件不存在";
		return false;
	}
	const std::string key = path + "|" + std::to_string((long long)st.st_mtime) + "|" +
		std::to_string((long long)st.st_size) + "|" + std::to_string(maxWidth);
	{
		std::lock_guard<std::mutex> lk(g_preview_lock);
		auto it = g_preview_cache.find(key);
		if (it != g_preview_cache.end())
		{
			it->second.used = ++g_preview_clock;
			jpeg = it->second.jpeg;
			return true;
		}
	}
	if (!vault::JxrToJpeg(path, maxWidth, jpeg, err))
		return false;
	if (jpeg.size() > kPreviewCacheLimit)
		return true;
	{
		std::lock_guard<std::mutex> lk(g_preview_lock);
		auto old = g_preview_cache.find(key);
		if (old != g_preview_cache.end())
		{
			old->second.used = ++g_preview_clock;
			old->second.jpeg = jpeg;
			return true;
		}
		while (g_preview_cache_bytes + jpeg.size() > kPreviewCacheLimit && !g_preview_cache.empty())
		{
			auto victim = g_preview_cache.begin();
			for (auto it = g_preview_cache.begin(); it != g_preview_cache.end(); ++it)
				if (it->second.used < victim->second.used)
					victim = it;
			g_preview_cache_bytes -= victim->second.jpeg.size();
			g_preview_cache.erase(victim);
		}
		PreviewCacheEntry e;
		e.jpeg = jpeg;
		e.used = ++g_preview_clock;
		g_preview_cache_bytes += jpeg.size();
		g_preview_cache.emplace(key, std::move(e));
	}
	return true;
}

bool SendJxrPreview(int fd, const HttpReq& req, const std::string& path, int maxWidth, const std::string& cache)
{
	std::string jpeg, e;
	if (!JxrPreviewJpeg(path, maxWidth, jpeg, e))
	{
		OrbisLog("[vault] JXR preview failed for %s: %s", path.c_str(), e.c_str());
		SendJson(fd, 500, ApiError("无法显示 JXR 截图: " + e));
		return false;
	}
	return SendBytesReq(fd, req, jpeg, "image/jpeg", cache);
}

void SaveSettingsFromForm(const FormFields& f, std::string& err)
{
	Config old = Cfg();
	Config nc = old;
	if (const std::string* v = FormFirst(f, "webdav_url"))
	{
		nc.webdav_url = Trim(*v);
		if (!nc.webdav_url.empty() && !IsHttpUrl(nc.webdav_url))
		{
			err = "WebDAV 地址必须以 http:// 或 https:// 开头";
			return;
		}
	}
	if (const std::string* v = FormFirst(f, "webdav_dir"))
	{
		std::string dir = TrimSlashes(Trim(*v));
		if (dir.empty())
			dir = "PS5Vault";
		if (!ValidRelDir(dir))
		{
			err = "网盘目录不能包含空段、.、.. 或反斜杠";
			return;
		}
		nc.webdav_dir = dir;
	}
	if (const std::string* v = FormFirst(f, "webdav_user"))
		nc.webdav_user = Trim(*v);
	if (const std::string* v = FormFirst(f, "webdav_pass"))
	{
		if (!v->empty())
			nc.webdav_pass = *v;
	}
	if (FormHas(f, "clear_webdav_pass"))
		nc.webdav_pass.clear();
	if (const std::string* v = FormFirst(f, "tg_token"))
	{
		const std::string token = Trim(*v);
		if (!token.empty())
		{
			bool ok = token.size() <= 256;
			for (unsigned char ch : token)
				if (ch <= ' ' || ch == 0x7F)
					ok = false;
			if (!ok)
			{
				err = "Telegram 令牌格式无效";
				return;
			}
			nc.tg_token = token;
		}
	}
	if (FormHas(f, "clear_tg_token"))
		nc.tg_token.clear();
	if (const std::string* v = FormFirst(f, "tg_chat"))
	{
		const std::string chat = Trim(*v);
		for (unsigned char ch : chat)
			if (ch <= ' ' || ch == 0x7F)
			{
				err = "Chat ID 不能包含空白字符";
				return;
			}
		nc.tg_chat = chat;
	}
	if (const std::string* v = FormFirst(f, "tg_api"))
	{
		const std::string api = Trim(*v);
		if (!api.empty() && !IsHttpUrl(api))
		{
			err = "Telegram API 地址必须以 http:// 或 https:// 开头";
			return;
		}
		nc.tg_api = api.empty() ? "https://api.telegram.org" : api;
	}
	if (const std::string* v = FormFirst(f, "tg_proxy"))
	{
		const std::string proxy = Trim(*v);
		if (!proxy.empty() && proxy.find("://") == std::string::npos)
		{
			err = "Telegram 代理需要带协议，例如 http:// 或 socks5://";
			return;
		}
		nc.tg_proxy = proxy;
	}
	if (const std::string* v = FormFirst(f, "auth_user"))
		nc.auth_user = Trim(*v).empty() ? "admin" : Trim(*v);
	if (const std::string* v = FormFirst(f, "auth_pass"))
	{
		if (!v->empty())
			nc.auth_pass = *v;
	}
	if (FormHas(f, "clear_auth_pass"))
		nc.auth_pass.clear();
	if (const std::string* v = FormFirst(f, "save_keep"))
	{
		const std::string t = Trim(*v);
		char* end = nullptr;
		const long n = t.empty() ? -1 : strtol(t.c_str(), &end, 10);
		if (t.empty() || n < 0 || n > 100 || !end || *end)
		{
			err = "每个存档最多保留数量必须是 0 到 100 的整数（0 表示不限制）";
			return;
		}
		nc.save_keep = int(n);
	}
	if (const std::string* v = FormFirst(f, "save_prompt"))
	{
		const std::string t = Lower(Trim(*v));
		if (t == "1" || t == "true" || t == "on")
			nc.save_prompt = true;
		else if (t == "0" || t == "false" || t.empty())
			nc.save_prompt = false;
		else
		{
			err = "存档保留提示开关的取值无效";
			return;
		}
	}
	nc.insecure_tls = FormHas(f, "insecure_tls");
	if (!SaveConfig(nc, err))
		return;
	err.clear();
}

void HandlePost(int fd, const HttpReq& req, const FormFields& f)
{
	if (req.path == "/api/settings")
	{
		std::string err;
		SaveSettingsFromForm(f, err);
		if (!err.empty())
			SendJson(fd, 200, ApiError(err));
		else
			SendJson(fd, 200, ApiOk("设置已保存"));
		return;
	}
	if (req.path == "/api/test/webdav")
	{
		std::string msg;
		const bool ok = TestWebDav(Cfg(), msg);
		SendJson(fd, 200, std::string("{\"ok\":") + (ok ? "true" : "false") + ",\"message\":" + JStr(msg) + "}");
		return;
	}
	if (req.path == "/api/test/telegram")
	{
		std::string msg;
		const bool ok = TestTelegram(Cfg(), msg);
		SendJson(fd, 200, std::string("{\"ok\":") + (ok ? "true" : "false") + ",\"message\":" + JStr(msg) + "}");
		return;
	}
	if (req.path == "/api/backup/captures" || req.path == "/api/backup/saves" || req.path == "/api/telegram")
	{
		const std::vector<std::string> ids = FormAll(f, "ids");
		if (ids.empty())
		{
			SendJson(fd, 200, ApiError("没有选择任何项目"));
			return;
		}
		const std::string kind = req.path == "/api/backup/captures" ? "backup-captures"
								 : req.path == "/api/backup/saves"   ? "backup-saves"
																	 : "telegram";
		std::string err;
		if (!StartJob(kind, ids, err))
			SendJson(fd, 200, ApiError(err));
		else
			SendJson(fd, 200, ApiOk(req.path == "/api/telegram" ? "已开始发送到 Telegram" : "已开始后台备份"));
		return;
	}
	if (req.path == "/api/job/confirm")
	{
		const std::string* idv = FormFirst(f, "id");
		const std::string* av = FormFirst(f, "answer");
		char* end = nullptr;
		const long id = idv ? strtol(idv->c_str(), &end, 10) : 0;
		bool accepted = false, keepOld = false;
		std::string msg;
		{
			std::lock_guard<std::mutex> l(g_job_lock);
			if (g_job.state != "confirm" || g_job.confirmId == 0)
				msg = "当前没有待确认的存档删除提示";
			else if (!idv || !end || *end || id != g_job.confirmId)
				msg = "确认请求已过期，请刷新后重试";
			else if (!av)
				msg = "缺少确认选项";
			else
			{
				const std::string a = Lower(Trim(*av));
				if (a == "1" || a == "true" || a == "yes")
				{
					g_job.confirmAnswer = 1;
					g_job.state = "running";
					g_job.message = "已确认删除旧存档，上传新存档后执行";
					accepted = true;
				}
				else if (a == "0" || a == "false" || a == "no")
				{
					g_job.confirmAnswer = 0;
					g_job.state = "running";
					g_job.message = "已选择保留旧存档，继续上传新存档";
					accepted = true;
					keepOld = true;
				}
				else
					msg = "确认选项无效";
			}
			if (accepted)
				g_job_cv.notify_all();
		}
		if (accepted)
			SendJson(fd, 200, ApiOk(keepOld ? "将保留旧存档并继续上传" : "将删除旧存档并继续上传"));
		else
			SendJson(fd, 200, ApiError(msg));
		return;
	}
	if (req.path == "/api/delete")
	{
		const std::vector<std::string> ids = FormAll(f, "ids");
		if (ids.empty())
		{
			SendJson(fd, 200, ApiError("没有选择任何项目"));
			return;
		}
		int deleted = 0, failed = 0;
		std::vector<std::string> errors;
		{
			std::lock_guard<std::mutex> l(g_job_lock);
			if (g_job.running)
			{
				SendJson(fd, 200, ApiError("后台任务进行中，请等待完成后再删除"));
				return;
			}
			for (const std::string& id : ids)
			{
				const std::string name = BaseName(id);
				if (!SafeId(id) || !IsMediaName(name))
				{
					failed++;
					if (errors.size() < 20)
						errors.push_back("无效项目: " + id);
					continue;
				}
				const std::string path = FilePath(id);
				struct stat st;
				if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode))
				{
					failed++;
					if (errors.size() < 20)
						errors.push_back("文件不存在: " + name);
					continue;
				}
				if (unlink(path.c_str()) != 0)
				{
					failed++;
					if (errors.size() < 20)
						errors.push_back("删除失败: " + name + ": " + strerror(errno));
					continue;
				}
				for (const std::string& t : ThumbCandidates(id))
					unlink(t.c_str());
				deleted++;
			}
			if (deleted > 0)
				ScanCaps();
		}
		std::string j = "{\"ok\":";
		j += failed == 0 ? "true" : "false";
		j += ",\"deleted\":" + std::to_string(deleted) + ",\"failed\":" + std::to_string(failed) + ",\"errors\":[";
		for (size_t i = 0; i < errors.size(); i++)
		{
			if (i)
				j += ",";
			j += JStr(errors[i]);
		}
		j += "],\"message\":" + JStr(deleted ? "已删除 " + std::to_string(deleted) + " 个文件" : "没有文件被删除") + "}";
		SendJson(fd, 200, j);
		return;
	}
	SendJson(fd, 404, ApiError("接口不存在"));
}

void HandleRequest(int fd, const HttpReq& req)
{
	const Config c = Cfg();
	if (!c.auth_pass.empty() && !AuthOk(req, c))
	{
		SendResponse(fd, 401, "application/json; charset=utf-8",
			"{\"ok\":false,\"error\":\"需要登录\"}",
			"WWW-Authenticate: Basic realm=\"PS5 Vault\", charset=\"UTF-8\"\r\n");
		return;
	}
	const bool get = req.method == "GET" || req.method == "HEAD";
	if (!get && req.method != "POST")
	{
		SendJson(fd, 405, ApiError("不支持的请求方法"));
		return;
	}
	if (req.method == "POST")
	{
		const auto act = req.headers.find("x-vault-action");
		if (act == req.headers.end() || act->second != "1")
		{
			SendJson(fd, 403, ApiError("缺少操作标识"));
			return;
		}
		HandlePost(fd, req, ParseForm(req.body));
		return;
	}
	if (req.path == "/" || req.path == "/index.html")
	{
		SendResponse(fd, 200, "text/html; charset=utf-8", std::string(kPage), "", true, req.method != "HEAD");
		return;
	}
	if (req.method == "GET")
	{
		if (req.path == "/api/captures")
		{
			SendJson(fd, 200, BuildCapturesJson(ScanCaps()));
			return;
		}
		if (req.path == "/api/saves")
		{
			SendJson(fd, 200, BuildSavesJson(ScanSaves()));
			return;
		}
		if (req.path == "/api/status")
		{
			SendJson(fd, 200, StatusJson());
			return;
		}
		if (req.path == "/api/job")
		{
			SendJson(fd, 200, JobJson());
			return;
		}
		if (req.path.rfind("/f/", 0) == 0)
		{
			const std::string id = req.path.substr(3);
			if (!SafeId(id) || !IsMediaName(BaseName(id)))
			{
				SendJson(fd, 404, ApiError("文件不存在"));
				return;
			}
			SendFileReq(fd, req, FilePath(id), "private, max-age=600");
			return;
		}
		if (req.path.rfind("/v/", 0) == 0)
		{
			// Browser-viewable photo for the lightbox. JPEG/PNG/WebP originals are sent untouched;
			// JPEG XR captures are decoded and tone-mapped to JPEG on the console.
			const std::string id = req.path.substr(3);
			if (!SafeId(id) || id.rfind("photo/", 0) != 0 || !IsMediaName(BaseName(id)))
			{
				SendJson(fd, 404, ApiError("照片不存在"));
				return;
			}
			const std::string path = FilePath(id);
			if (!OrbisIsFile(path))
			{
				SendJson(fd, 404, ApiError("Not found"));
				return;
			}
			if (Ext(BaseName(id), {".jxr"}) || vault::IsJxrFile(path))
				SendJxrPreview(fd, req, path, 2560, "private, max-age=3600");
			else
				SendFileReq(fd, req, path, "private, max-age=600");
			return;
		}
		if (req.path.rfind("/t/", 0) == 0)
		{
			const std::string id = req.path.substr(3);
			if (!SafeId(id))
			{
				SendJson(fd, 404, ApiError("缩略图不存在"));
				return;
			}
			std::string thumb;
			if (ThumbExists(id, &thumb))
			{
				if (Ext(BaseName(id), {".jxr"}) || vault::IsJxrFile(thumb))
					SendJxrPreview(fd, req, thumb, 640, "private, max-age=3600");
				else
					SendFileReq(fd, req, thumb, "private, max-age=3600");
			}
			else if (id.rfind("photo/", 0) == 0)
			{
				const std::string path = FilePath(id);
				if (!OrbisIsFile(path))
				{
					SendJson(fd, 404, ApiError("Not found"));
					return;
				}
				if (Ext(BaseName(id), {".jxr"}) || vault::IsJxrFile(path))
					SendJxrPreview(fd, req, path, 640, "private, max-age=3600");
				else
					SendFileReq(fd, req, path, "private, max-age=3600");
			}
			else
				SendJson(fd, 404, ApiError("缩略图不存在"));
			return;
		}
		if (req.path.rfind("/icon/", 0) == 0)
		{
			const std::string tid = req.path.substr(6);
			if (!IsValidTid(tid) || !OrbisIsFile(IconPath(tid)))
			{
				SendJson(fd, 404, ApiError("图标不存在"));
				return;
			}
			SendFileReq(fd, req, IconPath(tid), "private, max-age=3600");
			return;
		}
	}
	SendJson(fd, 404, ApiError("页面不存在"));
}

std::atomic<int> g_conns{0};
const int kMaxConns = 32;

void* ConnThread(void* p)
{
	const int fd = int(intptr_t(p));
	timeval rtv = {30, 0}, stv = {120, 0};
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &rtv, sizeof(rtv));
	setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &stv, sizeof(stv));
	NoSigPipe(fd);
	int errCode = 0;
	std::string errMsg;
	HttpReq req;
	try
	{
		if (ReadHttpRequest(fd, req, errCode, errMsg))
			HandleRequest(fd, req);
		else if (errCode)
			SendJson(fd, errCode, ApiError(errMsg));
	}
	catch (...)
	{
		SendJson(fd, 500, ApiError("服务器内部错误"));
	}
	close(fd);
	g_conns--;
	return nullptr;
}

std::mutex g_web_start_lock;
bool g_web_started = false;

void* WebThread(void*)
{
	for (;;)
	{
		const int s = socket(AF_INET, SOCK_STREAM, 0);
		if (s < 0)
		{
			g_web_up = false;
			sleep(3);
			continue;
		}
		int one = 1;
		setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
		sockaddr_in a = {};
		a.sin_family = AF_INET;
		a.sin_port = htons(kWebPort);
		a.sin_addr.s_addr = htonl(INADDR_ANY);
		if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0 || listen(s, 16) != 0)
		{
			OrbisLog("[vault] web port %d: %s", kWebPort, strerror(errno));
			g_web_up = false;
			close(s);
			sleep(3);
			continue;
		}
		g_listen = s;
		g_web_up = true;
		{
			const std::string ip = LanAddress();
			OrbisLog("[vault] web UI listening on http://%s:%d", ip.empty() ? "-" : ip.c_str(), kWebPort);
		}
		for (;;)
		{
			const int c = accept(s, nullptr, nullptr);
			if (c < 0)
			{
				if (errno == EINTR)
					continue;
				usleep(100000);
				continue;
			}
			if (g_conns.fetch_add(1) >= kMaxConns)
			{
				g_conns--;
				SendAll(c, "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", 72);
				close(c);
				continue;
			}
			pthread_attr_t attr;
			pthread_attr_init(&attr);
			pthread_attr_setstacksize(&attr, 1024 * 1024);
			pthread_t t;
			const int rc = pthread_create(&t, &attr, ConnThread, reinterpret_cast<void*>(intptr_t(c)));
			pthread_attr_destroy(&attr);
			if (rc != 0)
			{
				g_conns--;
				close(c);
			}
			else
				pthread_detach(t);
		}
	}
}

void EnsureWebStart()
{
	std::lock_guard<std::mutex> l(g_web_start_lock);
	if (g_web_started)
		return;
	pthread_attr_t attr;
	pthread_attr_init(&attr);
	pthread_attr_setstacksize(&attr, 2 * 1024 * 1024);
	pthread_t t;
	const int rc = pthread_create(&t, &attr, WebThread, nullptr);
	pthread_attr_destroy(&attr);
	if (rc == 0)
	{
		pthread_detach(t);
		g_web_started = true;
	}
	else
		OrbisLog("[vault] cannot start web thread: %s", strerror(rc));
}

void* ScanThread(void*)
{
	for (;;)
	{
		ScanCaps();
		ScanSaves();
		sleep(10);
	}
}

void* ControlThread(void*)
{
	const int s = socket(AF_INET, SOCK_STREAM, 0);
	if (s < 0)
		return nullptr;
	int one = 1;
	setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
	sockaddr_in a = {};
	a.sin_family = AF_INET;
	a.sin_port = htons(kControlPort);
	a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0 || listen(s, 1) != 0)
	{
		OrbisLog("[vault] control port %d: %s (another helper serves it)", kControlPort, strerror(errno));
		close(s);
		return nullptr;
	}
	for (;;)
	{
		const int c = accept(s, nullptr, nullptr);
		if (c < 0)
		{
			usleep(200000);
			continue;
		}
		NoSigPipe(c);
		timeval stv = {10, 0};
		setsockopt(c, SOL_SOCKET, SO_SNDTIMEO, &stv, sizeof(stv));
		OrbisLog("[vault] the app connected");
		ScanCaps();
		ScanSaves();
		for (;;)
		{
			char line[256];
			const std::string ip = LanAddress();
			const int n = snprintf(line, sizeof(line),
				"IP %s PORT %d PHOTOS %d VIDEOS %d SENT %u WEB %d SAVES %d\n", ip.empty() ? "-" : ip.c_str(), kWebPort,
				g_photos.load(), g_videos.load(), g_sent.load(), g_web_up.load() ? 1 : 0, g_saves.load());
			if (n <= 0 || !SendAll(c, line, size_t(n)))
				break;
			sleep(1);
		}
		close(c);
		OrbisLog("[vault] the app closed (web stays available)");
	}
}
} // namespace
} // namespace captures

namespace captures
{
void StartServer()
{
	static std::once_flag once;
	std::call_once(once, [] {
		OrbisPathsInit();
		OrbisMkdirs(OrbisRoot());
		curl_global_init(CURL_GLOBAL_DEFAULT);
		EnsureCa();
		EnsureConfig();
		EnsureWebStart();
		pthread_attr_t attr;
		pthread_attr_init(&attr);
		pthread_attr_setstacksize(&attr, 4 * 1024 * 1024);
		pthread_t t;
		if (pthread_create(&t, &attr, ScanThread, nullptr) == 0)
			pthread_detach(t);
		else
			OrbisLog("[vault] cannot start scan thread");
		pthread_attr_setstacksize(&attr, 512 * 1024);
		if (pthread_create(&t, &attr, ControlThread, nullptr) == 0)
			pthread_detach(t);
		else
			OrbisLog("[vault] cannot start control thread");
		pthread_attr_destroy(&attr);
	});
}
} // namespace captures
