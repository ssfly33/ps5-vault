// PS5 Vault - JPEG XR screenshot decoding
// jxrlib (New BSD, Microsoft) is vendored under deps/jxrlib. PS5 screenshots
// are HDR JPEG XR files; the browser cannot display them, so the console
// decodes and tone-maps them to JPEG for previews, thumbnails and Telegram.
#pragma once

#include <cstddef>
#include <string>

namespace vault {

// True when path starts with the JPEG XR file signature (II BC 01 / MM BC 01).
bool IsJxrFile(const std::string& path);

// True when the bytes start with the JPEG XR file signature.
bool IsJxrData(const unsigned char* data, size_t size);

// Decodes a JPEG XR file to 8-bit sRGB RGB. maxWidth > 0 downscales the
// result proportionally (box filter); maxWidth <= 0 keeps the full size.
bool DecodeJxrToRgb(const unsigned char* data, size_t size, int maxWidth, int& outW, int& outH,
	std::string& rgb, std::string& err);

// Decodes a JPEG XR file and encodes the result as a baseline JPEG.
bool JxrToJpeg(const std::string& path, int maxWidth, std::string& jpeg, std::string& err);

// Encodes packed 8-bit RGB pixels as a baseline JPEG.
bool EncodeJpeg(const unsigned char* rgb, int w, int h, int quality, std::string& jpeg, std::string& err);

} // namespace vault
