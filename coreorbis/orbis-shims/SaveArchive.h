// PS5 Vault: content hashing and save archive helpers (ZIP with DEFLATE, no encryption).
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <ctime>
#include <string>
#include <vector>

namespace vault
{
struct SaveFile
{
	std::string rel, path;
	long long size = 0, mtime = 0;
};

// First 16 lowercase hex chars of the SHA-256 of a file's bytes. Used to recognize identical photos by content,
// without converting a JXR or downloading a remote copy.
std::string FileHash16(const std::string& path, std::string& err);

// SHA-256 of the canonical save content (sorted relative paths, sizes and bytes), as 16 lowercase hex chars.
// The same save content produces the same value even if file modification times changed.
std::string SaveHashFiles(const std::vector<SaveFile>& files, std::string& err);

// Writes a standard ZIP archive (DEFLATE, UTF-8 names, no encryption). expectedHash, when non-empty, is compared to
// the content hash computed while reading the files; a mismatch means the save changed during the backup.
bool SaveBuildZip(const std::vector<SaveFile>& files, const std::string& outPath, const std::string& expectedHash,
	long long& outSize, std::string& err);

// Local time formatted as YYYYMMDD_HHMMSS, used at the end of archive names.
std::string SaveTimestamp(time_t when);
} // namespace vault
