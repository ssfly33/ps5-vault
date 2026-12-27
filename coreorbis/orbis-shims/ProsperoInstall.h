// PS5 Vault: installs the Media-page web tile (/user/app/<TITLE_ID>/sce_sys/) from files built into the payload.
//
// The tile follows the console's own web shortcuts (for example the Web File Manager tile): param.json declares
// applicationCategoryType 65536 and a deeplinkUri, and only icon0.png is needed besides it. There is no eboot.bin.
// After writing the files the installer registers the title through Sony's app installer service. Firmware 13.x
// lacks the per-title install export, so it falls back to registering every staged app in /user/app.
//
// SPDX-License-Identifier: MIT
#pragma once

#include <cstddef>
#include <string>

#ifndef GENPLUS_TITLE_ID
#define GENPLUS_TITLE_ID "PSVL00001"
#endif

struct EmbeddedAppFile
{
	const char* rel; // path inside the app folder, e.g. "sce_sys/icon0.png"
	const unsigned char* begin;
	const unsigned char* end;
};

// The files built into this payload (nullptr-terminated list), or nullptr when the build has none.
const EmbeddedAppFile* EmbeddedAppFiles();

enum class InstallResult
{
	NothingEmbedded,
	UpToDate,
	Installed, // there was no app before
	Updated,
	Failed,
};

// /user/app (GENPLUS_PS5_APP_BASE overrides /user/app for the host tests).
std::string AppBaseDir();
// /user/app/<TITLE_ID>.
std::string AppInstallDir();
// Writes the embedded tile files and registers this title with the console. Files that are already up to date
// still get a registration retry, because a previous install may have failed after writing them.
InstallResult InstallApp();
