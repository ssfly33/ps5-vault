// PS5 Vault: installs the Media-page web tile from files built into the payload (ProsperoInstall.h).
//
// The tile is the same kind as the console's Web File Manager shortcut: sce_sys/param.json (category 65536 and a
// deeplink to the local web manager) plus icon0.png under /user/app/<TITLE_ID>/. There is no eboot.bin and no native
// runtime. Each file is written to <name>.part, flushed and renamed over the old one. After the files are in place
// the title is registered through the console's app installer service.
//
// Firmware 13.x no longer exports sceAppInstUtilAppInstallTitleDir. We resolve the installer functions at runtime
// after dlopen (the approach PS5Upload and PLDMGR use) and fall back to sceAppInstUtilAppInstallAll, which registers
// every staged title in /user/app. Linking libSceAppInstUtil into the payload can make some loaders hang before main,
// so keeping the import out of the ELF's DT_NEEDED list is intentional.
//
// SPDX-License-Identifier: MIT

#include "ProsperoInstall.h"

#include "OrbisPaths.h"

#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>

#ifndef VAULT_HOST_TEST
#include <dlfcn.h>
#endif

// Overridden by install_data.cpp in the build that carries the tile.
__attribute__((weak)) const EmbeddedAppFile* EmbeddedAppFiles()
{
	return nullptr;
}

// Embedded by helper_data.S in the installer build. Both are null in the helper-only ELF, which does not install.
extern "C"
{
	extern const unsigned char vault_helper_elf_begin[] __attribute__((weak));
	extern const unsigned char vault_helper_elf_end[] __attribute__((weak));
}

namespace
{
bool SameContent(const std::string& path, const unsigned char* data, size_t size)
{
	struct stat st = {};
	if (stat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode) || size_t(st.st_size) != size)
		return false;
	FILE* f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	std::vector<unsigned char> buf(1 << 16);
	size_t off = 0;
	bool same = true;
	while (same && off < size)
	{
		const size_t n = fread(buf.data(), 1, buf.size(), f);
		if (n == 0)
			break;
		same = memcmp(buf.data(), data + off, n) == 0;
		off += n;
	}
	fclose(f);
	return same && off == size;
}

bool WriteAtomically(const std::string& path, const unsigned char* data, size_t size)
{
	const std::string part = path + ".part";
	const int fd = open(part.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0777);
	if (fd < 0)
	{
		OrbisLog("[install] can't create %s", part.c_str());
		return false;
	}
	size_t off = 0;
	while (off < size)
	{
		const ssize_t n = write(fd, data + off, size - off);
		if (n <= 0)
		{
			close(fd);
			unlink(part.c_str());
			OrbisLog("[install] write failed: %s (disk full?)", part.c_str());
			return false;
		}
		off += size_t(n);
	}
	const bool synced = fsync(fd) == 0;
	const bool closed = close(fd) == 0;
	if (!synced || !closed || rename(part.c_str(), path.c_str()) != 0)
	{
		unlink(part.c_str());
		OrbisLog("[install] can't finish %s", part.c_str());
		return false;
	}
	return true;
}

// Remove files left by the 1.0 native title in our own folder. They are not part of the web shortcut, and a stale
// eboot.bin would launch the old TV screen instead of the browser. Never touches any other title's directory.
int RemoveLegacyFiles(const std::string& dir)
{
	int removed = 0;
	for (const char* rel : {"eboot.bin", "sce_module/libc.prx", "sce_sys/pic0.dds", "sce_sys/pic1.dds",
			 "sce_sys/pic0.png", "sce_sys/pic1.png"})
	{
		const std::string path = dir + "/" + rel;
		if (OrbisIsFile(path) && unlink(path.c_str()) == 0)
		{
			OrbisLog("[install] removed legacy file %s", path.c_str());
			removed++;
		}
	}
	rmdir((dir + "/sce_module").c_str());
	return removed;
}

std::string Tidy(const std::string& s)
{
	size_t a = 0, b = s.size();
	while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n'))
		a++;
	while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n'))
		b--;
	return s.substr(a, b - a);
}

bool WriteIfChanged(const std::string& path, const unsigned char* data, size_t size, bool& wrote)
{
	wrote = false;
	if (SameContent(path, data, size))
		return true;
	const size_t slash = path.rfind('/');
	if (slash != std::string::npos && !OrbisMkdirs(path.substr(0, slash)))
	{
		OrbisLog("[install] can't create the folder of %s", path.c_str());
		return false;
	}
	if (!WriteAtomically(path, data, size))
		return false;
	OrbisLog("[install] wrote %s (%zu bytes)", path.c_str(), size);
	wrote = true;
	return true;
}

bool ReadSmallFile(const std::string& path, std::string& out, bool& missing)
{
	out.clear();
	missing = false;
	FILE* f = fopen(path.c_str(), "rb");
	if (!f)
	{
		if (errno == ENOENT)
		{
			missing = true;
			return true;
		}
		return false;
	}
	char buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0 && out.size() < (1u << 20))
		out.append(buf, n);
	const bool ok = !ferror(f);
	fclose(f);
	return ok;
}

bool HasAutoloadEntry(const std::string& text, const std::string& entry)
{
	size_t pos = 0;
	while (pos <= text.size())
	{
		const size_t nl = text.find('\n', pos);
		if (Tidy(text.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos)) == entry)
			return true;
		if (nl == std::string::npos)
			break;
		pos = nl + 1;
	}
	return false;
}

// Adds "local/ps5vault-helper" to PLDMGR's boot sequence once. PLDMGR parses the file as UTF-8 text of at most
// 4095 bytes; keep existing entries and append ours at the end.
bool AddAutoloadEntry(std::string& err, bool& added)
{
	added = false;
	const std::string entry = "local/ps5vault-helper";
	const std::string path = "/data/pldmgr/autoload.txt";
	std::string text;
	bool missing = false;
	if (!ReadSmallFile(path, text, missing))
	{
		err = "无法读取 " + path;
		return false;
	}
	if (HasAutoloadEntry(text, entry))
		return true;
	if (!text.empty() && text.back() != '\n')
		text += '\n';
	text += entry;
	text += '\n';
	if (text.size() > 4095)
	{
		err = "PLDMGR autoload.txt 超过 4095 字节上限";
		return false;
	}
	if (!WriteAtomically(path, reinterpret_cast<const unsigned char*>(text.data()), text.size()))
	{
		err = "无法写入 " + path;
		return false;
	}
	OrbisLog("[install] added %s to %s", entry.c_str(), path.c_str());
	added = true;
	return true;
}

std::string MetaTimestamp()
{
	const time_t now = time(nullptr);
	struct tm tmv = {};
	localtime_r(&now, &tmv);
	char buf[32];
	if (strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S%z", &tmv) == 0)
		return "1970-01-01T00:00:00+0000";
	return buf;
}

// Writes the helper-only ELF where PLDMGR can launch it at boot. The helper is embedded in this installer by
// helper_data.S. If PLDMGR is not installed the standalone copy is still updated; it can be launched manually.
bool InstallHelperAndAutostart(std::string& err, bool& changed)
{
	changed = false;
	const uintptr_t begin = reinterpret_cast<uintptr_t>(vault_helper_elf_begin);
	const uintptr_t end = reinterpret_cast<uintptr_t>(vault_helper_elf_end);
	if (!begin || !end || end <= begin)
	{
		OrbisLog("[install] helper ELF is not embedded in this build; autostart setup skipped");
		return true;
	}
	const unsigned char* helper = reinterpret_cast<const unsigned char*>(begin);
	const size_t helper_size = size_t(end - begin);
	bool wrote = false;
	const std::string backup = OrbisRoot() + "/PS5Vault-helper.elf";
	if (!WriteIfChanged(backup, helper, helper_size, wrote))
	{
		err = "无法写入 " + backup;
		return false;
	}
	changed = changed || wrote;
	if (!OrbisIsDir("/data/pldmgr"))
	{
		OrbisLog("[install] PLDMGR not found at /data/pldmgr; helper saved for manual launch at %s", backup.c_str());
		return true;
	}

	const std::string slot = "/data/pldmgr/payloads/local/ps5vault-helper";
	if (!OrbisMkdirs(slot))
	{
		err = "无法创建 " + slot;
		return false;
	}
	bool slot_wrote = false;
	const std::string slot_file = slot + "/PS5Vault-helper.elf";
	if (!WriteIfChanged(slot_file, helper, helper_size, slot_wrote))
	{
		err = "无法写入 " + slot_file;
		return false;
	}
	changed = changed || slot_wrote;
	const std::string meta_path = slot + "/meta.json";
	std::string old_meta;
	bool missing = false;
	if (!ReadSmallFile(meta_path, old_meta, missing))
		missing = true;
	if (slot_wrote || missing)
	{
		const std::string meta = "{\n  \"schema\": 2,\n  \"kind\": \"local\",\n  \"filename\": \"PS5Vault-helper.elf\",\n"
			"  \"installed_at\": \"" + MetaTimestamp() + "\",\n  \"origin\": \"web_upload\",\n"
			"  \"origin_detail\": \"Installed by PS5 Vault\"\n}\n";
		bool meta_wrote = false;
		if (!WriteIfChanged(meta_path, reinterpret_cast<const unsigned char*>(meta.data()), meta.size(), meta_wrote))
		{
			err = "无法写入 " + meta_path;
			return false;
		}
		changed = changed || meta_wrote;
	}
	bool autoload_added = false;
	if (!AddAutoloadEntry(err, autoload_added))
		return false;
	changed = changed || autoload_added;
	OrbisLog("[install] helper autostart ready: %s", slot_file.c_str());
	return true;
}

// Removes the complete old native title, including the appmeta entry that kept the TV icon alive after the web
// shortcut had replaced /user/app. Only the names that this project used before the web-shortcut title id.
int RemoveTree(const std::string& path, int depth)
{
	if (depth > 16)
		return 0;
	struct stat st = {};
	if (lstat(path.c_str(), &st) != 0)
		return 0;
	if (S_ISDIR(st.st_mode))
	{
		DIR* d = opendir(path.c_str());
		if (!d)
		{
			OrbisLog("[install] can't open legacy folder %s: %s", path.c_str(), strerror(errno));
			return 0;
		}
		int removed = 0;
		while (struct dirent* e = readdir(d))
		{
			if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
				continue;
			removed += RemoveTree(path + "/" + e->d_name, depth + 1);
		}
		closedir(d);
		if (rmdir(path.c_str()) == 0)
		{
			OrbisLog("[install] removed legacy folder %s", path.c_str());
			removed++;
		}
		else if (errno != ENOENT)
			OrbisLog("[install] can't remove legacy folder %s: %s", path.c_str(), strerror(errno));
		return removed;
	}
	if (unlink(path.c_str()) == 0)
	{
		OrbisLog("[install] removed legacy file %s", path.c_str());
		return 1;
	}
	return 0;
}

int RemoveLegacyTitles()
{
	int removed = 0;
	for (const char* old_tid : {"PPSA99188"})
	{
		removed += RemoveTree(AppBaseDir() + "/" + old_tid, 0);
		removed += RemoveTree("/user/appmeta/" + std::string(old_tid), 0);
		removed += RemoveTree("/data/homebrew/" + std::string(old_tid), 0);
	}
	return removed;
}

#ifndef VAULT_HOST_TEST
using AppInstUtilInitFn = int (*)(void);
using AppInstallTitleDirFn = int (*)(const char*, const char*, void*);
using AppInstallAllFn = int (*)(void*);

// Registers the staged tile. Returns true when the console accepted the registration. On 13.x AppInstallTitleDir
// is absent and AppInstallAll is used; AppInstallAll may also register other titles already staged in /user/app.
bool RegisterTitle(const std::string& title, std::string& err)
{
	void* lib = dlopen("/system/common/lib/libSceAppInstUtil.sprx", RTLD_LAZY);
	if (!lib)
		OrbisLog("[install] dlopen libSceAppInstUtil: %s", dlerror());
	auto sym = [lib](const char* name) -> void* {
		void* p = dlsym(RTLD_DEFAULT, name);
		if (!p && lib)
			p = dlsym(lib, name);
		return p;
	};
	auto init = reinterpret_cast<AppInstUtilInitFn>(sym("sceAppInstUtilInitialize"));
	auto install_title_dir = reinterpret_cast<AppInstallTitleDirFn>(sym("sceAppInstUtilAppInstallTitleDir"));
	auto install_all = reinterpret_cast<AppInstallAllFn>(sym("sceAppInstUtilAppInstallAll"));
	if (!install_title_dir && !install_all)
	{
		err = "AppInstUtil exports are unavailable on this firmware/loader";
		return false;
	}
	if (init)
	{
		const int irc = init();
		OrbisLog("[install] sceAppInstUtilInitialize -> 0x%08x", unsigned(irc));
	}
	std::string base = AppBaseDir();
	if (base.empty() || base.back() != '/')
		base += '/';
	const char* used = install_title_dir ? "AppInstallTitleDir" : "AppInstallAll";
	const int rc = install_title_dir ? install_title_dir(title.c_str(), base.c_str(), nullptr) : install_all(nullptr);
	// Registering can take a moment on the console; do not let the helper exit or issue another install immediately.
	usleep(1000000);
	OrbisLog("[install] %s(%s) -> 0x%08x", used, title.c_str(), unsigned(rc));
	// 0 = newly installed, 0x80990002 = already installed/restored: both mean the tile is registered.
	if (rc != 0 && uint32_t(rc) != 0x80990002u)
	{
		char buf[96];
		snprintf(buf, sizeof(buf), "%s returned 0x%08x", used, unsigned(rc));
		err = buf;
		return false;
	}
	return true;
}
#else
bool RegisterTitle(const std::string&, std::string&)
{
	return true;
}
#endif
} // namespace

std::string AppBaseDir()
{
	const char* env = getenv("GENPLUS_PS5_APP_BASE");
	return std::string(env && *env ? env : "/user/app");
}

std::string AppInstallDir()
{
	return AppBaseDir() + "/" GENPLUS_TITLE_ID;
}

InstallResult InstallApp()
{
	const EmbeddedAppFile* files = EmbeddedAppFiles();
	if (!files)
		return InstallResult::NothingEmbedded;

	const std::string dir = AppInstallDir();
	const bool existed = OrbisIsFile(dir + "/sce_sys/param.json");
	if (!OrbisMkdirs(dir + "/sce_sys"))
	{
		OrbisLog("[install] can't create %s", dir.c_str());
		return InstallResult::Failed;
	}

	int written = 0;
	for (const EmbeddedAppFile* f = files; f->rel; f++)
	{
		const std::string path = dir + "/" + f->rel;
		const size_t size = size_t(f->end - f->begin);
		if (SameContent(path, f->begin, size))
			continue;
		const size_t slash = path.rfind('/');
		if (slash != std::string::npos && !OrbisMkdirs(path.substr(0, slash)))
		{
			OrbisLog("[install] can't create the folder of %s", path.c_str());
			return InstallResult::Failed;
		}
		if (!WriteAtomically(path, f->begin, size))
			return InstallResult::Failed;
		OrbisLog("[install] wrote %s (%zu bytes)", path.c_str(), size);
		written++;
	}
	const int removed_files = RemoveLegacyFiles(dir);
	std::string err;
	bool helper_changed = false;
	if (!InstallHelperAndAutostart(err, helper_changed))
	{
		OrbisLog("[install] helper setup failed: %s", err.c_str());
		return InstallResult::Failed;
	}
	const int removed_legacy = RemoveLegacyTitles();
	if (!RegisterTitle(GENPLUS_TITLE_ID, err))
	{
		OrbisLog("[install] tile registration failed: %s", err.c_str());
		return InstallResult::Failed;
	}
	if (written == 0 && removed_files == 0 && removed_legacy == 0 && !helper_changed)
	{
		OrbisLog("[install] %s is up to date", dir.c_str());
		return InstallResult::UpToDate;
	}
	return existed ? InstallResult::Updated : InstallResult::Installed;
}
