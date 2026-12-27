// PS5 Vault: the payloads (PS5Vault.elf and PS5Vault-helper.elf).
//
// PS5Vault.elf, sent with a payload manager, the Web File Manager or the ELF loader (port 9021), is the installer
// and helper together:
//   1. it installs or updates the web shortcut tile in /user/app/PSVL00001 (sce_sys/param.json and icon0.png,
//      built into it by install_data.cpp) and registers it on the Media page;
//   2. then it stays running as the helper that serves the web manager at http://<console-ip>:8090/ until the
//      console is turned off. Opening the tile starts the console's browser at http://127.0.0.1:8090/.
// It also installs PS5Vault-helper.elf into PLDMGR's local payload slot and adds "local/ps5vault-helper" to
// PLDMGR's autoload list, so the web page has a server after every reboot. A second copy sent while a helper runs
// only installs and then leaves.
// PS5Vault-helper.elf (GENPLUS_HELPER_ONLY) is step 2 alone.
//
// Nothing here writes outside /data/ps5vault, /data/pldmgr, /user/app and /user/appmeta (and removes the old
// PPSA99188 native app in those folders).
//
// SPDX-License-Identifier: MIT

#include "OrbisPaths.h"
#include "ProsperoJailbreak.h"
#include "ProsperoNotify.h"
#include "VaultServer.h"
#ifndef GENPLUS_HELPER_ONLY
#include "ProsperoInstall.h"
#endif

#include <cstdio>
#include <cstring>
#include <string>
#include <unistd.h>

#ifndef GENPLUS_PS5_VERSION
#define GENPLUS_PS5_VERSION "dev"
#endif

namespace
{
std::string g_ready_message;

void OnReady()
{
	if (!g_ready_message.empty())
		ProsperoNotify("%s", g_ready_message.c_str());
	ProsperoNotifyFlush();
}
} // namespace

int main()
{
	setvbuf(stdout, nullptr, _IOLBF, 0);
	const bool have_data = OrbisPathsInit();
#ifdef GENPLUS_HELPER_ONLY
	OrbisLogOpen("helper");
	OrbisLog("[helper] PS5 Vault helper %s (built %s %s), pid %d%s", GENPLUS_PS5_VERSION, __DATE__, __TIME__,
		int(getpid()), have_data ? "" : " (no /data: no log file)");
#else
	OrbisLogOpen("installer");
	OrbisLog("[installer] PS5 Vault %s (built %s %s), pid %d", GENPLUS_PS5_VERSION, __DATE__, __TIME__, int(getpid()));
	if (!have_data)
		OrbisLog("[installer] can't create %s", OrbisRoot().c_str());

	const char* open_hint = "Open the PS5 Vault tile on the Media page.";
	char msg[512];
	switch (InstallApp())
	{
		case InstallResult::Installed:
			snprintf(msg, sizeof(msg), "PS5 Vault %s installed. %s", GENPLUS_PS5_VERSION, open_hint);
			break;
		case InstallResult::Updated:
			snprintf(msg, sizeof(msg), "PS5 Vault updated to %s. %s", GENPLUS_PS5_VERSION, open_hint);
			break;
		case InstallResult::UpToDate:
			snprintf(msg, sizeof(msg), "PS5 Vault %s is ready. %s", GENPLUS_PS5_VERSION, open_hint);
			break;
		case InstallResult::Failed:
			snprintf(msg, sizeof(msg), "PS5 Vault: could not install the app in %s (see %s/logs/installer.log)",
				AppInstallDir().c_str(), OrbisRoot().c_str());
			break;
		default:
			snprintf(msg, sizeof(msg), "PS5 Vault: nothing to install");
			break;
	}
	OrbisLog("[installer] %s", msg);
	g_ready_message = msg;
#endif

	// the web manager and control port (StartServer is idempotent; a second helper finds the port taken)
	captures::StartServer();
	// the helper: runs until the console is turned off, or returns at once when one already runs
	if (!jailbreak::ServeHelper(OnReady))
	{
#ifndef GENPLUS_HELPER_ONLY
		ProsperoNotify("%s", g_ready_message.c_str());
#endif
		OrbisLog("[helper] another helper is running: leaving");
	}
	ProsperoNotifyFlush();
	OrbisLogClose();
	return 0;
}
