// PS5 Vault: save archive helpers (ZIP with DEFLATE, no encryption).
// SPDX-License-Identifier: GPL-3.0-or-later

#include "SaveArchive.h"

#include <zlib.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <vector>

namespace vault
{
namespace
{
const char kHex[] = "0123456789abcdef";

struct Sha256
{
	uint32_t h[8];
	uint64_t total = 0;
	unsigned char block[64];
	size_t used = 0;

	Sha256()
	{
		h[0] = 0x6a09e667;
		h[1] = 0xbb67ae85;
		h[2] = 0x3c6ef372;
		h[3] = 0xa54ff53a;
		h[4] = 0x510e527f;
		h[5] = 0x9b05688c;
		h[6] = 0x1f83d9ab;
		h[7] = 0x5be0cd19;
	}

	static uint32_t Rotr(uint32_t x, int n)
	{
		return (x >> n) | (x << (32 - n));
	}

	void Transform(const unsigned char* p)
	{
		static const uint32_t k[64] = {
			0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
			0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
			0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
			0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
			0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
			0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
			0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
			0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
		uint32_t w[64];
		for (int i = 0; i < 16; i++)
			w[i] = (uint32_t(p[i * 4]) << 24) | (uint32_t(p[i * 4 + 1]) << 16) | (uint32_t(p[i * 4 + 2]) << 8) |
				   uint32_t(p[i * 4 + 3]);
		for (int i = 16; i < 64; i++)
		{
			const uint32_t s0 = Rotr(w[i - 15], 7) ^ Rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
			const uint32_t s1 = Rotr(w[i - 2], 17) ^ Rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
			w[i] = w[i - 16] + s0 + w[i - 7] + s1;
		}
		uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
		for (int i = 0; i < 64; i++)
		{
			const uint32_t s1 = Rotr(e, 6) ^ Rotr(e, 11) ^ Rotr(e, 25);
			const uint32_t ch = (e & f) ^ (~e & g);
			const uint32_t t1 = hh + s1 + ch + k[i] + w[i];
			const uint32_t s0 = Rotr(a, 2) ^ Rotr(a, 13) ^ Rotr(a, 22);
			const uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
			const uint32_t t2 = s0 + maj;
			hh = g;
			g = f;
			f = e;
			e = d + t1;
			d = c;
			c = b;
			b = a;
			a = t1 + t2;
		}
		h[0] += a;
		h[1] += b;
		h[2] += c;
		h[3] += d;
		h[4] += e;
		h[5] += f;
		h[6] += g;
		h[7] += hh;
	}

	void Update(const void* data, size_t len)
	{
		const unsigned char* p = static_cast<const unsigned char*>(data);
		total += len;
		while (len)
		{
			const size_t take = std::min(len, sizeof(block) - used);
			memcpy(block + used, p, take);
			used += take;
			p += take;
			len -= take;
			if (used == sizeof(block))
			{
				Transform(block);
				used = 0;
			}
		}
	}

	std::string Hex() const
	{
		Sha256 copy = *this;
		const uint64_t bits = copy.total * 8;
		unsigned char pad = 0x80;
		copy.Update(&pad, 1);
		unsigned char zero = 0;
		while (copy.used != 56)
			copy.Update(&zero, 1);
		unsigned char lenBytes[8];
		for (int i = 0; i < 8; i++)
			lenBytes[i] = static_cast<unsigned char>(bits >> (56 - i * 8));
		copy.Update(lenBytes, 8);
		std::string out;
		out.reserve(64);
		for (int i = 0; i < 8; i++)
			for (int j = 3; j >= 0; j--)
			{
				const unsigned char b = static_cast<unsigned char>(copy.h[i] >> (j * 8));
				out += kHex[b >> 4];
				out += kHex[b & 15];
			}
		return out;
	}
};

void Put64(Sha256& sha, uint64_t v)
{
	unsigned char b[8];
	for (int i = 0; i < 8; i++)
		b[i] = static_cast<unsigned char>(v >> (56 - i * 8));
	sha.Update(b, sizeof(b));
}

bool SafeRel(const std::string& rel)
{
	if (rel.empty() || rel.size() > 65535 || rel.front() == '/' || rel.back() == '/')
		return false;
	if (rel.find('\\') != std::string::npos || rel.find('\0') != std::string::npos)
		return false;
	size_t a = 0;
	while (a <= rel.size())
	{
		const size_t b = rel.find('/', a);
		const size_t e = b == std::string::npos ? rel.size() : b;
		const size_t n = e - a;
		if (n == 0 || (n == 1 && rel[a] == '.') || (n == 2 && rel[a] == '.' && rel[a + 1] == '.'))
			return false;
		if (b == std::string::npos)
			break;
		a = b + 1;
	}
	return true;
}

bool SortAndCheck(const std::vector<SaveFile>& files, std::vector<SaveFile>& sorted, std::string& err)
{
	if (files.empty())
	{
		err = "没有可压缩的存档文件";
		return false;
	}
	sorted = files;
	std::sort(sorted.begin(), sorted.end(), [](const SaveFile& a, const SaveFile& b) { return a.rel < b.rel; });
	for (size_t i = 0; i < sorted.size(); i++)
	{
		if (!SafeRel(sorted[i].rel))
		{
			err = "存档内包含不安全的文件名: " + sorted[i].rel;
			return false;
		}
		if (i && sorted[i].rel == sorted[i - 1].rel)
		{
			err = "存档内包含重复文件名: " + sorted[i].rel;
			return false;
		}
	}
	if (sorted.size() > 0xFFFE)
	{
		err = "存档文件数量过多";
		return false;
	}
	return true;
}

void HashHeader(Sha256& sha, const SaveFile& f)
{
	Put64(sha, f.rel.size());
	sha.Update(f.rel.data(), f.rel.size());
	Put64(sha, static_cast<uint64_t>(f.size));
}

struct ZipWriter
{
	FILE* f = nullptr;
	uint64_t pos = 0;
	bool ok = true;

	void Put(const void* p, size_t n)
	{
		if (!ok || n == 0)
			return;
		if (fwrite(p, 1, n, f) != n)
		{
			ok = false;
			return;
		}
		pos += n;
	}
	void U16(uint16_t v)
	{
		unsigned char b[2] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8)};
		Put(b, 2);
	}
	void U32(uint32_t v)
	{
		unsigned char b[4] = {static_cast<unsigned char>(v), static_cast<unsigned char>(v >> 8),
			static_cast<unsigned char>(v >> 16), static_cast<unsigned char>(v >> 24)};
		Put(b, 4);
	}
};

struct ZipEntry
{
	std::string name;
	uint32_t crc = 0, comp = 0, uncomp = 0, offset = 0;
	uint16_t dosTime = 0, dosDate = 0;
};

void DosTime(time_t mtime, uint16_t& dosTime, uint16_t& dosDate)
{
	struct tm t;
	memset(&t, 0, sizeof(t));
	const time_t when = mtime > 0 ? mtime : time(nullptr);
	localtime_r(&when, &t);
	int year = t.tm_year + 1900;
	if (year < 1980)
	{
		year = 1980;
		t.tm_mon = 0;
		t.tm_mday = 1;
		t.tm_hour = 0;
		t.tm_min = 0;
		t.tm_sec = 0;
	}
	if (year > 2107)
		year = 2107;
	dosDate = static_cast<uint16_t>(((year - 1980) << 9) | ((t.tm_mon + 1) << 5) | t.tm_mday);
	dosTime = static_cast<uint16_t>((t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec / 2));
}
} // namespace

std::string SaveHashFiles(const std::vector<SaveFile>& files, std::string& err)
{
	err.clear();
	std::vector<SaveFile> sorted;
	if (!SortAndCheck(files, sorted, err))
		return "";
	Sha256 sha;
	Put64(sha, sorted.size());
	unsigned char buf[65536];
	for (const SaveFile& f : sorted)
	{
		HashHeader(sha, f);
		FILE* fp = fopen(f.path.c_str(), "rb");
		if (!fp)
		{
			err = "无法打开存档文件 " + f.rel + ": " + strerror(errno);
			return "";
		}
		uint64_t read = 0;
		for (;;)
		{
			const size_t n = fread(buf, 1, sizeof(buf), fp);
			if (n)
			{
				sha.Update(buf, n);
				read += n;
				if (read > static_cast<uint64_t>(f.size))
					break;
			}
			if (n < sizeof(buf))
				break;
		}
		const bool bad = ferror(fp) || read != static_cast<uint64_t>(f.size);
		fclose(fp);
		if (bad)
		{
			err = "读取存档文件失败或大小已变化: " + f.rel;
			return "";
		}
	}
	return sha.Hex().substr(0, 16);
}

std::string FileHash16(const std::string& path, std::string& err)
{
	err.clear();
	FILE* fp = fopen(path.c_str(), "rb");
	if (!fp)
	{
		err = "无法打开文件: " + std::string(strerror(errno));
		return "";
	}
	Sha256 sha;
	unsigned char buf[65536];
	for (;;)
	{
		const size_t n = fread(buf, 1, sizeof(buf), fp);
		if (n)
			sha.Update(buf, n);
		if (n < sizeof(buf))
			break;
	}
	const bool bad = ferror(fp) != 0;
	fclose(fp);
	if (bad)
	{
		err = "读取文件失败: " + path;
		return "";
	}
	return sha.Hex().substr(0, 16);
}

bool SaveBuildZip(const std::vector<SaveFile>& files, const std::string& outPath, const std::string& expectedHash,
	long long& outSize, std::string& err)
{
	err.clear();
	outSize = 0;
	std::vector<SaveFile> sorted;
	if (!SortAndCheck(files, sorted, err))
		return false;
	ZipWriter w;
	w.f = fopen(outPath.c_str(), "wb");
	if (!w.f)
	{
		err = "无法创建临时存档: " + std::string(strerror(errno));
		return false;
	}
	Sha256 sha;
	Put64(sha, sorted.size());
	std::vector<ZipEntry> entries;
	entries.reserve(sorted.size());
	unsigned char inbuf[65536], outbuf[65536];
	bool good = true;

	for (const SaveFile& f : sorted)
	{
		if (f.size < 0 || static_cast<uint64_t>(f.size) > 0xFFFFFFFEULL)
		{
			err = "存档文件过大: " + f.rel;
			good = false;
			break;
		}
		FILE* fp = fopen(f.path.c_str(), "rb");
		if (!fp)
		{
			err = "无法打开存档文件 " + f.rel + ": " + strerror(errno);
			good = false;
			break;
		}
		HashHeader(sha, f);
		const uint64_t offset = w.pos;
		if (offset > 0xFFFFFFFFULL)
		{
			fclose(fp);
			err = "存档归档过大（超过 4GB）";
			good = false;
			break;
		}
		ZipEntry e;
		e.name = f.rel;
		e.offset = static_cast<uint32_t>(offset);
		DosTime(static_cast<time_t>(f.mtime), e.dosTime, e.dosDate);
		const uint16_t flags = 0x0808; // UTF-8 names + data descriptor
		// Local file header; sizes/CRC are in the data descriptor after the DEFLATE stream.
		w.U32(0x04034b50);
		w.U16(20);
		w.U16(flags);
		w.U16(8);
		w.U16(e.dosTime);
		w.U16(e.dosDate);
		w.U32(0);
		w.U32(0);
		w.U32(0);
		w.U16(static_cast<uint16_t>(e.name.size()));
		w.U16(0);
		w.Put(e.name.data(), e.name.size());

		z_stream zs;
		memset(&zs, 0, sizeof(zs));
		int zr = deflateInit2(&zs, Z_DEFAULT_COMPRESSION, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY);
		if (zr != Z_OK)
		{
			fclose(fp);
			err = "初始化压缩器失败";
			good = false;
			break;
		}
		uint32_t crc = static_cast<uint32_t>(crc32(0L, Z_NULL, 0));
		uint64_t read = 0, comp = 0;
		while (good)
		{
			const size_t n = fread(inbuf, 1, sizeof(inbuf), fp);
			if (n)
			{
				sha.Update(inbuf, n);
				read += n;
				if (read > static_cast<uint64_t>(f.size))
				{
					err = "存档文件在压缩期间发生变化: " + f.rel;
					good = false;
					break;
				}
				crc = static_cast<uint32_t>(crc32(crc, inbuf, static_cast<uInt>(n)));
				zs.next_in = inbuf;
				zs.avail_in = static_cast<uInt>(n);
				while (zs.avail_in > 0)
				{
					zs.next_out = outbuf;
					zs.avail_out = sizeof(outbuf);
					zr = deflate(&zs, Z_NO_FLUSH);
					if (zr == Z_STREAM_ERROR)
					{
						err = "压缩存档失败";
						good = false;
						break;
					}
					const size_t produced = sizeof(outbuf) - zs.avail_out;
					comp += produced;
					if (comp > 0xFFFFFFFEULL)
					{
						err = "存档归档压缩后过大";
						good = false;
						break;
					}
					w.Put(outbuf, produced);
					if (!w.ok)
					{
						err = "写入临时存档失败";
						good = false;
						break;
					}
				}
				if (!good)
					break;
			}
			if (n < sizeof(inbuf))
				break;
		}
		if (good && ferror(fp))
		{
			err = "读取存档文件失败: " + f.rel;
			good = false;
		}
		if (good && read != static_cast<uint64_t>(f.size))
		{
			err = "存档文件在压缩期间发生变化: " + f.rel;
			good = false;
		}
		if (good)
		{
			for (;;)
			{
				zs.next_out = outbuf;
				zs.avail_out = sizeof(outbuf);
				zr = deflate(&zs, Z_FINISH);
				if (zr != Z_OK && zr != Z_STREAM_END)
				{
					err = "压缩存档失败";
					good = false;
					break;
				}
				const size_t produced = sizeof(outbuf) - zs.avail_out;
				comp += produced;
				if (comp > 0xFFFFFFFEULL)
				{
					err = "存档归档压缩后过大";
					good = false;
					break;
				}
				w.Put(outbuf, produced);
				if (!w.ok)
				{
					err = "写入临时存档失败";
					good = false;
					break;
				}
				if (zr == Z_STREAM_END)
					break;
			}
		}
		deflateEnd(&zs);
		fclose(fp);
		if (!good)
			break;
		e.crc = crc;
		e.comp = static_cast<uint32_t>(comp);
		e.uncomp = static_cast<uint32_t>(read);
		entries.push_back(e);
		// Data descriptor: signature, CRC-32, compressed size, uncompressed size.
		w.U32(0x08074b50);
		w.U32(e.crc);
		w.U32(e.comp);
		w.U32(e.uncomp);
		if (!w.ok)
		{
			err = "写入临时存档失败";
			good = false;
			break;
		}
	}

	if (good)
	{
		const uint64_t centralOffset = w.pos;
		for (const ZipEntry& e : entries)
		{
			w.U32(0x02014b50);
			w.U16(0x031E); // made by UNIX, ZIP 3.0
			w.U16(20);
			w.U16(0x0808);
			w.U16(8);
			w.U16(e.dosTime);
			w.U16(e.dosDate);
			w.U32(e.crc);
			w.U32(e.comp);
			w.U32(e.uncomp);
			w.U16(static_cast<uint16_t>(e.name.size()));
			w.U16(0); // extra
			w.U16(0); // comment
			w.U16(0); // disk start
			w.U16(0); // internal attributes
			w.U32(0); // external attributes
			w.U32(e.offset);
			w.Put(e.name.data(), e.name.size());
		}
		const uint64_t centralEnd = w.pos;
		const uint64_t centralSize = centralEnd - centralOffset;
		if (centralEnd > 0xFFFFFFFFULL)
		{
			err = "存档归档过大（超过 4GB）";
			good = false;
		}
		else
		{
			w.U32(0x06054b50);
			w.U16(0);
			w.U16(0);
			w.U16(static_cast<uint16_t>(entries.size()));
			w.U16(static_cast<uint16_t>(entries.size()));
			w.U32(static_cast<uint32_t>(centralSize));
			w.U32(static_cast<uint32_t>(centralOffset));
			w.U16(0);
			if (!w.ok)
			{
				err = "写入临时存档失败";
				good = false;
			}
		}
	}
	if (!good || fflush(w.f) != 0)
	{
		if (err.empty())
			err = "保存临时存档失败";
		fclose(w.f);
		unlink(outPath.c_str());
		return false;
	}
	outSize = static_cast<long long>(w.pos);
	const int cr = fclose(w.f);
	if (cr != 0)
	{
		err = "保存临时存档失败";
		unlink(outPath.c_str());
		return false;
	}
	if (expectedHash.size() == 16)
	{
		const std::string got = sha.Hex().substr(0, 16);
		if (got != expectedHash)
		{
			err = "存档在备份期间发生变化，请重试";
			unlink(outPath.c_str());
			return false;
		}
	}
	return true;
}

std::string SaveTimestamp(time_t when)
{
	struct tm t;
	memset(&t, 0, sizeof(t));
	localtime_r(&when, &t);
	char buf[32];
	strftime(buf, sizeof(buf), "%Y%m%d_%H%M%S", &t);
	return buf;
}
} // namespace vault
