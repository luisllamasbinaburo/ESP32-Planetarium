// Simulator export helpers adapted from ESP32-BrickBreaker (AGPL-3.0).
#pragma once
#include "M5Unified.h"
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <vector>

// Screen-only export: the sky occupies every pixel, with no illustrated enclosure.
static constexpr int SCREEN_W = SimDisplay::PANEL_W, SCREEN_H = SimDisplay::PANEL_H;
static constexpr int IMG_W = SCREEN_W, IMG_H = SCREEN_H, SCALE = 2;
static constexpr uint32_t TRANSPARENT_KEY = 0x01000000;

static uint32_t Rgb888(uint16_t c) {
    const uint32_t r=(c>>11)*255/31, g=((c>>5)&63)*255/63, b=(c&31)*255/31;
    return (r<<16)|(g<<8)|b;
}
static std::vector<uint32_t> ComposeFrame() {
    std::vector<uint32_t> image(IMG_W*IMG_H);
    for (int y=0;y<IMG_H;++y) for (int x=0;x<IMG_W;++x)
        image[y*IMG_W+x]=Rgb888(M5.Display.readPixel(x,y));
    return image;
}

// ---------------------------------------------------------------- PNG (stored deflate, no zlib needed)

static uint32_t Crc32(const uint8_t* data, size_t len, uint32_t crc = 0)
{
	crc = ~crc;
	for (size_t i = 0; i < len; i++)
	{
		crc ^= data[i];
		for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
	}
	return ~crc;
}

static void WritePng(const std::string& path, const std::vector<uint32_t>& img, int imgW, int imgH, int scale = SCALE)
{
	const int w = imgW * scale, h = imgH * scale;
	std::vector<uint8_t> raw;
	for (int y = 0; y < h; y++)
	{
		raw.push_back(0);   // filter: none
		for (int x = 0; x < w; x++)
		{
			uint32_t c = img[size_t(y / scale) * imgW + x / scale];
			bool clear = c == TRANSPARENT_KEY;
			raw.push_back(clear ? 0 : (c >> 16) & 255);
			raw.push_back(clear ? 0 : (c >> 8) & 255);
			raw.push_back(clear ? 0 : c & 255);
			raw.push_back(clear ? 0 : 255);
		}
	}

	std::vector<uint8_t> z = { 0x78, 0x01 };
	for (size_t pos = 0; pos < raw.size(); pos += 65535)
	{
		size_t n = std::min<size_t>(65535, raw.size() - pos);
		z.push_back(pos + n == raw.size() ? 1 : 0);
		z.push_back(uint8_t(n & 255)); z.push_back(uint8_t(n >> 8));
		z.push_back(uint8_t(~n & 255)); z.push_back(uint8_t((~n >> 8) & 255));
		z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
	}
	uint32_t a = 1, b = 0;
	for (uint8_t v : raw) { a = (a + v) % 65521; b = (b + a) % 65521; }
	uint32_t adler = (b << 16) | a;
	for (int i = 3; i >= 0; i--) z.push_back((adler >> (i * 8)) & 255);

	FILE* f = fopen(path.c_str(), "wb");
	if (!f) { printf("Cannot write %s\n", path.c_str()); return; }
	auto be32 = [&](uint32_t v) { uint8_t t[4] = { uint8_t(v >> 24), uint8_t(v >> 16), uint8_t(v >> 8), uint8_t(v) }; fwrite(t, 1, 4, f); };
	auto chunk = [&](const char* type, const std::vector<uint8_t>& data) {
		be32((uint32_t)data.size());
		std::vector<uint8_t> td(type, type + 4);
		td.insert(td.end(), data.begin(), data.end());
		fwrite(td.data(), 1, td.size(), f);
		be32(Crc32(td.data(), td.size()));
	};
	fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
	std::vector<uint8_t> ihdr = { uint8_t(w >> 24), uint8_t(w >> 16), uint8_t(w >> 8), uint8_t(w),
		uint8_t(h >> 24), uint8_t(h >> 16), uint8_t(h >> 8), uint8_t(h), 8, 6, 0, 0, 0 };
	chunk("IHDR", ihdr);
	chunk("IDAT", z);
	chunk("IEND", {});
	fclose(f);
	if (scale == SCALE) printf("Wrote %s\n", path.c_str());
}

// ---------------------------------------------------------------- GIF

// The dithered nebula has thousands of colors, so ImageMagick quantizes the GIF.
static bool WriteGif(const std::string& path, const std::vector<std::vector<uint32_t>>& frames, int delayCs)
{
	const std::filesystem::path folder = std::filesystem::path(path).parent_path() / "gif_frames";
	std::filesystem::create_directories(folder);
	char name[32];
	for (size_t i = 0; i < frames.size(); i++)
	{
		snprintf(name, sizeof(name), "%04zu.png", i);
		WritePng((folder / name).string(), frames[i], IMG_W, IMG_H, 1);
	}
	const std::string command = "magick -delay " + std::to_string(delayCs) + " -loop 0 \"" +
		(folder / "*.png").string() + "\" -filter point -resize 200% -dither None -colors 128 -fuzz 3% "
		"-layers OptimizeTransparency \"" + path + "\"";
	const bool ok = std::system(command.c_str()) == 0;
	std::filesystem::remove_all(folder);
	if (ok) printf("Wrote %s (%zu frames)\n", path.c_str(), frames.size());
	return ok;
}
