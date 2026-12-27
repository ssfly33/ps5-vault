// Host-side replacements for the small OrbisPaths/OrbisLog surface used by VaultServer.
// Only linked by tests/host_server.cpp; never part of the PS5 ELF.
#include "OrbisPaths.h"

#include <cerrno>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace
{
std::string EnvPath(const char* name, const std::string& fallback)
{
	const char* v = std::getenv(name);
	return (v && *v) ? std::string(v) : fallback;
}

std::mutex g_logMutex;
FILE* g_logFile = nullptr;
bool g_logEnabled = true;
} // namespace

const std::string& OrbisRoot()
{
	static const std::string root = EnvPath("VAULT_HOST_ROOT", "/tmp/ps5vault-host");
	return root;
}

std::string OrbisDir(const char* sub)
{
	std::string s = OrbisRoot();
	if (sub && *sub)
	{
		if (sub[0] == '/')
			return std::string(sub);
		s += "/";
		s += sub;
	}
	return s;
}

std::vector<std::string> OrbisRomRoots()
{
	return {};
}

std::string OrbisBiosDir()
{
	return "";
}

bool OrbisIsDir(const std::string& path)
{
	struct stat st;
	return stat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
}

bool OrbisIsFile(const std::string& path)
{
	struct stat st;
	return stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode);
}

bool OrbisMkdirs(const std::string& path)
{
	if (path.empty())
		return false;
	std::string cur;
	size_t i = 0;
	if (path[0] == '/')
	{
		cur = "/";
		i = 1;
	}
	while (i <= path.size())
	{
		const size_t slash = path.find('/', i);
		const size_t end = slash == std::string::npos ? path.size() : slash;
		if (end > i)
		{
			if (!cur.empty() && cur.back() != '/')
				cur += "/";
			cur += path.substr(i, end - i);
			if (mkdir(cur.c_str(), 0755) != 0 && errno != EEXIST)
				return false;
		}
		if (slash == std::string::npos)
			break;
		i = slash + 1;
	}
	return OrbisIsDir(path);
}

bool OrbisPathsInit()
{
	if (!OrbisMkdirs(OrbisRoot()))
		return false;
	return OrbisMkdirs(OrbisDir("logs")) && OrbisMkdirs(OrbisDir("tmp"));
}

bool OrbisLogOpen(const char* name)
{
	std::lock_guard<std::mutex> lock(g_logMutex);
	if (g_logFile)
		return true;
	std::string path = OrbisDir("logs");
	path += "/";
	path += (name && *name) ? name : "host";
	path += ".log";
	g_logFile = std::fopen(path.c_str(), "a");
	return g_logFile != nullptr;
}

void OrbisLog(const char* fmt, ...)
{
	std::lock_guard<std::mutex> lock(g_logMutex);
	if (!g_logEnabled)
		return;
	va_list args;
	va_start(args, fmt);
	std::vfprintf(stderr, fmt, args);
	va_end(args);
	if (!g_logFile)
	{
		std::string path = OrbisDir("logs");
		path += "/host.log";
		g_logFile = std::fopen(path.c_str(), "a");
	}
	if (g_logFile)
	{
		va_start(args, fmt);
		std::vfprintf(g_logFile, fmt, args);
		va_end(args);
		std::fflush(g_logFile);
	}
}

void OrbisLogClose()
{
	std::lock_guard<std::mutex> lock(g_logMutex);
	if (g_logFile)
	{
		std::fclose(g_logFile);
		g_logFile = nullptr;
	}
}

void OrbisLogSetEnabled(bool enabled)
{
	std::lock_guard<std::mutex> lock(g_logMutex);
	g_logEnabled = enabled;
}

void OrbisLogRefresh()
{
}

bool OrbisLogEnabled()
{
	std::lock_guard<std::mutex> lock(g_logMutex);
	return g_logEnabled;
}

int OrbisLogFd()
{
	return -1;
}
