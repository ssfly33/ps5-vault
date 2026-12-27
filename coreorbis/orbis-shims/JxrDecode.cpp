// PS5 Vault - JPEG XR decoding and JPEG preview encoding.
// The tone mapping mirrors ps5upload's desktop converter (MIT) and the
// reference jxrlib API.
#include "JxrDecode.h"

// Include all C++ headers before the legacy jxrlib headers: they define SAL
// macros such as __valid which clash with libstdc++ internals.
#include <algorithm>
#include <cmath>
#include <csetjmp>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <mutex>
#include <vector>

#include <windowsmediaphoto.h>
#include <JXRGlue.h>

// jxrlib's legacy headers define lowercase min/max macros which break the
// std::min/max calls below.
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif

#include <jpeglib.h>

namespace vault
{
namespace
{
std::mutex g_decodeLock;

const size_t kMaxFile = 64u * 1024 * 1024;
const int kMaxDim = 16384;
const size_t kMaxPixels = 80u * 1000u * 1000u;

int AtI32(int v)
{
	if (v < -1000000)
		v = -1000000;
	if (v > 1000000000)
		v = 1000000000;
	return v;
}

bool DecodeBuffer(const unsigned char* data, size_t size, int maxWidth, int& outW, int& outH,
	std::string& rgb, std::string& err)
{
	if (!data || size < 8)
	{
		err = "JXR 文件不完整";
		return false;
	}
	if (size > kMaxFile)
	{
		err = "JXR 文件过大";
		return false;
	}
	const bool le = data[0] == 'I' && data[1] == 'I' && data[2] == 0xBC && data[3] == 0x01;
	const bool be = data[0] == 'M' && data[1] == 'M' && data[2] == 0xBC && data[3] == 0x01;
	if (!le && !be)
	{
		err = "不是 JPEG XR 文件";
		return false;
	}

	WMPStream* ws = nullptr;
	PKImageDecode* dec = nullptr;
	ERR hr = CreateWS_Memory(&ws, const_cast<unsigned char*>(data), size);
	if (hr != WMP_errSuccess || !ws)
	{
		err = "无法读取 JXR 数据流";
		return false;
	}
	hr = PKImageDecode_Create_WMP(&dec);
	if (hr != WMP_errSuccess || !dec)
	{
		CloseWS_Memory(&ws);
		err = "JXR 解码器初始化失败";
		return false;
	}
	auto cleanup = [&]() {
		if (dec)
			dec->Release(&dec);
		if (ws)
			CloseWS_Memory(&ws);
	};
	hr = dec->Initialize(dec, ws);
	if (hr != WMP_errSuccess)
	{
		cleanup();
		err = "JXR 文件头无效";
		return false;
	}
	I32 w = 0, h = 0;
	hr = dec->GetSize(dec, &w, &h);
	if (hr != WMP_errSuccess || w <= 0 || h <= 0)
	{
		cleanup();
		err = "JXR 图像尺寸无效";
		return false;
	}
	if (w > kMaxDim || h > kMaxDim || size_t(w) * size_t(h) > kMaxPixels)
	{
		cleanup();
		err = "JXR 图像尺寸超出限制";
		return false;
	}
	PKPixelFormatGUID fmt;
	memset(&fmt, 0, sizeof(fmt));
	hr = dec->GetPixelFormat(dec, &fmt);
	if (hr != WMP_errSuccess)
	{
		cleanup();
		err = "无法读取 JXR 像素格式";
		return false;
	}
	PKPixelInfo info;
	memset(&info, 0, sizeof(info));
	info.pGUIDPixFmt = &fmt;
	hr = PixelFormatLookup(&info, LOOKUP_FORWARD);
	if (hr != WMP_errSuccess || info.cbitUnit == 0 || info.cbitUnit % 8 != 0)
	{
		cleanup();
		err = "不支持的 JXR 像素格式";
		return false;
	}

	// kind: 0 = 8-bit sRGB, 1 = PQ HDR integer, 2 = linear scRGB float/half.
	int kind = -1;
	bool bgr = false;
	bool half = false;
	int channels = int(info.cChannel);
	int bits = 0;
	auto is = [&](const GUID& g) { return memcmp(&fmt, &g, sizeof(GUID)) == 0; };
	if (is(GUID_PKPixelFormat24bppRGB) || is(GUID_PKPixelFormat32bppRGB) || is(GUID_PKPixelFormat32bppRGBA) ||
		is(GUID_PKPixelFormat32bppPRGBA))
	{
		kind = 0;
		bgr = false;
	}
	else if (is(GUID_PKPixelFormat24bppBGR) || is(GUID_PKPixelFormat32bppBGR) || is(GUID_PKPixelFormat32bppBGRA) ||
		is(GUID_PKPixelFormat32bppPBGRA))
	{
		kind = 0;
		bgr = true;
	}
	else if (is(GUID_PKPixelFormat32bppRGB101010))
	{
		kind = 1;
		bits = 10;
		channels = 3;
	}
	else if (is(GUID_PKPixelFormat48bppRGB))
	{
		kind = 1;
		bits = 16;
		channels = 3;
	}
	else if (is(GUID_PKPixelFormat64bppRGBA))
	{
		kind = 1;
		bits = 16;
		channels = 4;
	}
	else if (is(GUID_PKPixelFormat96bppRGBFloat) || is(GUID_PKPixelFormat128bppRGBFloat) ||
		is(GUID_PKPixelFormat128bppRGBAFloat) || is(GUID_PKPixelFormat128bppPRGBAFloat))
	{
		kind = 2;
		half = false;
	}
	else if (is(GUID_PKPixelFormat48bppRGBHalf) || is(GUID_PKPixelFormat64bppRGBHalf) ||
		is(GUID_PKPixelFormat64bppRGBAHalf))
	{
		kind = 2;
		half = true;
	}
	if (kind < 0)
	{
		cleanup();
		err = "不支持的 JXR 色彩格式";
		return false;
	}
	const int bytesPer = int(info.cbitUnit) / 8;
	// jxrlib reports cChannel = the three colour channels for RGB-only formats, but some of those
	// formats (64bppRGBHalf, 128bppRGBFloat, ...) pad every pixel to 32 bits per channel. Only the
	// colour channels are read; the trailing padding is stepped over via bytesPer.
	const int needed = kind == 0 ? 3 : kind == 1 ? channels * 2 : channels * (half ? 2 : 4);
	if (bytesPer < 3 || bytesPer < needed || (kind == 1 && bits == 10 && bytesPer != 4))
	{
		cleanup();
		err = "JXR 像素排列不受支持";
		return false;
	}
	const size_t stride = size_t(w) * size_t(bytesPer);
	if (stride > 0xFFFFFFFFu || stride * size_t(h) > 512u * 1024u * 1024u)
	{
		cleanup();
		err = "JXR 图像内存超出限制";
		return false;
	}
	std::vector<unsigned char> raw(stride * size_t(h));
	PKRect rect;
	rect.X = 0;
	rect.Y = 0;
	rect.Width = w;
	rect.Height = h;
	hr = dec->Copy(dec, &rect, raw.data(), U32(stride));
	if (hr != WMP_errSuccess)
	{
		cleanup();
		err = "JXR 解码失败";
		return false;
	}
	cleanup();

	auto pqEotf = [](float n) {
		static const float M1 = 2610.0f / 16384.0f;
		static const float M2 = 2523.0f / 4096.0f * 128.0f;
		static const float C1 = 3424.0f / 4096.0f;
		static const float C2 = 2413.0f / 4096.0f * 32.0f;
		static const float C3 = 2392.0f / 4096.0f * 32.0f;
		n = std::max(0.0f, std::min(1.0f, n));
		const float np = powf(n, 1.0f / M2);
		const float num = std::max(np - C1, 0.0f);
		const float den = C2 - C3 * np;
		return den <= 0.0f ? 0.0f : powf(num / den, 1.0f / M1);
	};
	auto linearPixel = [&](size_t off, float out[3]) {
		const unsigned char* px = raw.data() + off;
		if (kind == 0)
		{
			if (bgr)
			{
				out[0] = px[2] / 255.0f;
				out[1] = px[1] / 255.0f;
				out[2] = px[0] / 255.0f;
			}
			else
			{
				out[0] = px[0] / 255.0f;
				out[1] = px[1] / 255.0f;
				out[2] = px[2] / 255.0f;
			}
			return;
		}
		if (kind == 1)
		{
			float r, g, b;
			if (bits == 10)
			{
				const uint32_t v = uint32_t(px[0]) | (uint32_t(px[1]) << 8) | (uint32_t(px[2]) << 16) |
					(uint32_t(px[3]) << 24);
				r = float((v >> 20) & 0x3FF) / 1023.0f;
				g = float((v >> 10) & 0x3FF) / 1023.0f;
				b = float(v & 0x3FF) / 1023.0f;
			}
			else
			{
				r = float(uint16_t(px[0]) | (uint16_t(px[1]) << 8)) / 65535.0f;
				g = float(uint16_t(px[2]) | (uint16_t(px[3]) << 8)) / 65535.0f;
				b = float(uint16_t(px[4]) | (uint16_t(px[5]) << 8)) / 65535.0f;
			}
			r = pqEotf(r) * 100.0f;
			g = pqEotf(g) * 100.0f;
			b = pqEotf(b) * 100.0f;
			out[0] = 1.6605f * r - 0.5876f * g - 0.0728f * b;
			out[1] = -0.1246f * r + 1.1329f * g - 0.0083f * b;
			out[2] = -0.0182f * r - 0.1006f * g + 1.1187f * b;
			return;
		}
		auto readF = [&](int i) -> float {
			if (half)
			{
				const uint16_t hbits = uint16_t(px[i * 2]) | (uint16_t(px[i * 2 + 1]) << 8);
				const uint32_t sign = (hbits >> 15) & 1u;
				const uint32_t exp = (hbits >> 10) & 0x1Fu;
				uint32_t mant = hbits & 0x3FFu;
				uint32_t f = 0;
				if (exp == 0)
				{
					if (mant)
					{
						int e = -1;
						while (!(mant & 0x400u))
						{
							mant <<= 1;
							e++;
						}
						const uint32_t exp32 = uint32_t(127 - 15 - e);
						f = (exp32 << 23) | ((mant & 0x3FFu) << 13);
					}
				}
				else if (exp == 0x1F)
				{
					f = (0xFFu << 23) | (mant << 13);
				}
				else
				{
					f = ((exp + (127 - 15)) << 23) | (mant << 13);
				}
				const uint32_t u = (sign << 31) | f;
				float v;
				memcpy(&v, &u, sizeof(v));
				return v;
			}
			const uint32_t u = uint32_t(px[i * 4]) | (uint32_t(px[i * 4 + 1]) << 8) |
				(uint32_t(px[i * 4 + 2]) << 16) | (uint32_t(px[i * 4 + 3]) << 24);
			float v;
			memcpy(&v, &u, sizeof(v));
			return v;
		};
		out[0] = readF(0);
		out[1] = readF(1);
		out[2] = readF(2);
	};
	auto oetf = [](float c) {
		c = std::max(0.0f, std::min(1.0f, c));
		return c <= 0.0031308f ? 12.92f * c : 1.055f * powf(c, 1.0f / 2.4f) - 0.055f;
	};
	auto to8 = [](float c) {
		if (!(c > 0.0f))
			return (unsigned char)0;
		if (c >= 1.0f)
			return (unsigned char)255;
		return (unsigned char)(c * 255.0f + 0.5f);
	};

	const size_t npix = size_t(w) * size_t(h);
	float peak = 1.0f;
	if (kind != 0)
	{
		for (size_t i = 0; i < npix; i++)
		{
			float c[3];
			linearPixel(i * size_t(bytesPer), c);
			peak = std::max(peak, std::max(c[0], std::max(c[1], c[2])));
		}
		if (!(peak > 1.0f) || !std::isfinite(peak))
			peak = 1.0f;
	}
	std::vector<unsigned char> full(npix * 3);
	const float w2 = peak * peak;
	for (size_t i = 0; i < npix; i++)
	{
		float c[3];
		linearPixel(i * size_t(bytesPer), c);
		unsigned char* d = full.data() + i * 3;
		if (kind == 0)
		{
			d[0] = to8(c[0]);
			d[1] = to8(c[1]);
			d[2] = to8(c[2]);
		}
		else
		{
			for (int k = 0; k < 3; k++)
			{
				const float v = std::max(0.0f, c[k]);
				const float tm = (v * (1.0f + v / w2)) / (1.0f + v);
				d[k] = to8(oetf(tm));
			}
		}
	}

	int tw = w, th = h;
	if (maxWidth > 0 && maxWidth < w)
	{
		tw = maxWidth;
		th = int(std::max(1LL, (long long)h * tw / w));
	}
	rgb.resize(size_t(tw) * size_t(th) * 3);
	if (tw == w && th == h)
	{
		rgb.assign(full.begin(), full.end());
	}
	else
	{
		// Box filter downscale, separable in float.
		std::vector<float> tmp(size_t(tw) * size_t(h) * 3);
		for (int y = 0; y < h; y++)
		{
			for (int x = 0; x < tw; x++)
			{
				const int x0 = int((long long)x * w / tw);
				int x1 = int((long long)(x + 1) * w / tw);
				if (x1 <= x0)
					x1 = x0 + 1;
				if (x1 > w)
					x1 = w;
				for (int k = 0; k < 3; k++)
				{
					float sum = 0;
					for (int sx = x0; sx < x1; sx++)
						sum += full[(size_t(y) * w + sx) * 3 + k];
					tmp[(size_t(y) * tw + x) * 3 + k] = sum / float(x1 - x0);
				}
			}
		}
		for (int y = 0; y < th; y++)
		{
			const int y0 = int((long long)y * h / th);
			int y1 = int((long long)(y + 1) * h / th);
			if (y1 <= y0)
				y1 = y0 + 1;
			if (y1 > h)
				y1 = h;
			for (int x = 0; x < tw; x++)
			{
				for (int k = 0; k < 3; k++)
				{
					float sum = 0;
					for (int sy = y0; sy < y1; sy++)
						sum += tmp[(size_t(sy) * tw + x) * 3 + k];
					float v = sum / float(y1 - y0);
					rgb[(size_t(y) * tw + x) * 3 + k] = (unsigned char)std::max(0.0f, std::min(255.0f, v + 0.5f));
				}
			}
		}
	}
	outW = tw;
	outH = th;
	return true;
}

struct JpegErr
{
	jpeg_error_mgr pub;
	jmp_buf jb;
	char msg[JMSG_LENGTH_MAX];
};

void JpegErrorExit(j_common_ptr cinfo)
{
	JpegErr* e = reinterpret_cast<JpegErr*>(cinfo->err);
	(*cinfo->err->format_message)(cinfo, e->msg);
	longjmp(e->jb, 1);
}

bool EncodeJpegRaw(const unsigned char* rgb, int w, int h, int quality, std::string& out, std::string& err)
{
	if (!rgb || w <= 0 || h <= 0)
	{
		err = "无效的图像尺寸";
		return false;
	}
	jpeg_compress_struct cinfo;
	JpegErr jerr;
	memset(&cinfo, 0, sizeof(cinfo));
	memset(&jerr, 0, sizeof(jerr));
	cinfo.err = jpeg_std_error(&jerr.pub);
	jerr.pub.error_exit = JpegErrorExit;
	unsigned char* buf = nullptr;
	unsigned long bufSize = 0;
	if (setjmp(jerr.jb))
	{
		jpeg_destroy_compress(&cinfo);
		if (buf)
			free(buf);
		err = std::string("JPEG 编码失败: ") + jerr.msg;
		return false;
	}
	jpeg_create_compress(&cinfo);
	jpeg_mem_dest(&cinfo, &buf, &bufSize);
	cinfo.image_width = JDIMENSION(w);
	cinfo.image_height = JDIMENSION(h);
	cinfo.input_components = 3;
	cinfo.in_color_space = JCS_RGB;
	jpeg_set_defaults(&cinfo);
	jpeg_set_quality(&cinfo, std::max(40, std::min(95, quality)), TRUE);
	jpeg_start_compress(&cinfo, TRUE);
	const size_t stride = size_t(w) * 3;
	while (cinfo.next_scanline < cinfo.image_height)
	{
		JSAMPROW row = const_cast<JSAMPROW>(rgb + size_t(cinfo.next_scanline) * stride);
		jpeg_write_scanlines(&cinfo, &row, 1);
	}
	jpeg_finish_compress(&cinfo);
	jpeg_destroy_compress(&cinfo);
	if (!buf || !bufSize)
	{
		if (buf)
			free(buf);
		err = "JPEG 输出为空";
		return false;
	}
	out.assign(reinterpret_cast<const char*>(buf), size_t(bufSize));
	free(buf);
	return true;
}

} // namespace

bool IsJxrData(const unsigned char* data, size_t size)
{
	if (!data || size < 4)
		return false;
	return (data[0] == 'I' && data[1] == 'I' && data[2] == 0xBC && data[3] == 0x01) ||
		(data[0] == 'M' && data[1] == 'M' && data[2] == 0xBC && data[3] == 0x01);
}

bool IsJxrFile(const std::string& path)
{
	std::ifstream f(path.c_str(), std::ios::binary);
	unsigned char b[4];
	if (!f.read(reinterpret_cast<char*>(b), 4))
		return false;
	return IsJxrData(b, 4);
}

bool DecodeJxrToRgb(const unsigned char* data, size_t size, int maxWidth, int& outW, int& outH,
	std::string& rgb, std::string& err)
{
	std::lock_guard<std::mutex> lock(g_decodeLock);
	return DecodeBuffer(data, size, maxWidth, outW, outH, rgb, err);
}

bool JxrToJpeg(const std::string& path, int maxWidth, std::string& jpeg, std::string& err)
{
	std::ifstream f(path.c_str(), std::ios::binary);
	if (!f)
	{
		err = "无法打开 JXR 文件";
		return false;
	}
	f.seekg(0, std::ios::end);
	const std::streamoff sz = f.tellg();
	f.seekg(0, std::ios::beg);
	if (sz <= 0 || sz > std::streamoff(kMaxFile))
	{
		err = "JXR 文件大小无效";
		return false;
	}
	std::vector<unsigned char> data;
	data.resize(static_cast<size_t>(sz));
	if (!f.read(reinterpret_cast<char*>(data.data()), sz))
	{
		err = "读取 JXR 文件失败";
		return false;
	}
	int w = 0, h = 0;
	std::string rgb;
	if (!DecodeJxrToRgb(data.data(), data.size(), maxWidth, w, h, rgb, err))
		return false;
	return EncodeJpeg(reinterpret_cast<const unsigned char*>(rgb.data()), w, h, 86, jpeg, err);
}

bool EncodeJpeg(const unsigned char* rgb, int w, int h, int quality, std::string& jpeg, std::string& err)
{
	return EncodeJpegRaw(rgb, w, h, quality, jpeg, err);
}

} // namespace vault
