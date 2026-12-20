#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "AppGlobals.h"
#include "TPictureFormat.h"
#include "TPictureMEM.h"
#include "zlibShim.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

typedef std::vector<unsigned char> Bytes;

// The PNG reader of the pictures (TPicturePNG.cpp; the pictures of The Whispered World of 2009 are PNG): small files made here, the
// pixels as a picture of the engine has them (RGBA).

static void put(Bytes &out, const Bytes &more) {
	out.insert(out.end(), more.begin(), more.end());
}

static void put32(Bytes &out, unsigned long value) {
	out.push_back(static_cast<unsigned char>(value >> 24));
	out.push_back(static_cast<unsigned char>(value >> 16));
	out.push_back(static_cast<unsigned char>(value >> 8));
	out.push_back(static_cast<unsigned char>(value));
}

// (the checksums are not looked at)
static void chunk(Bytes &out, const char *type, const Bytes &data) {
	put32(out, data.size());
	out.insert(out.end(), type, type + 4);
	put(out, data);
	put32(out, 0);
}

static Bytes png(int width, int height, int depth, int colorType, const Bytes &raw, const Bytes &palette = Bytes(), const Bytes &alpha = Bytes()) {
	Bytes out = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
	Bytes header;

	put32(header, width);
	put32(header, height);
	header.push_back(static_cast<unsigned char>(depth));
	header.push_back(static_cast<unsigned char>(colorType));
	header.push_back(0);
	header.push_back(0);
	header.push_back(0);
	chunk(out, "IHDR", header);

	if (!palette.empty())
		chunk(out, "PLTE", palette);
	if (!alpha.empty())
		chunk(out, "tRNS", alpha);

	Bytes packed(raw.size() + 64);
	unsigned long packedSize = packed.size();

	zlibCompress(packed.data(), &packedSize, raw.data(), raw.size());
	packed.resize(packedSize);

	// the data in two chunks: they are one stream
	size_t half = packed.size() / 2;

	chunk(out, "IDAT", Bytes(packed.begin(), packed.begin() + half));
	chunk(out, "IDAT", Bytes(packed.begin() + half, packed.end()));
	chunk(out, "IEND", Bytes());
	return out;
}

// (a picture of the engine has the flag at +0x70, which makes the reader multiply the colours by the alpha: the expected pixels are made so)
static bool g_premultiplied = false;

static Bytes expectedPixels(const std::vector<unsigned char> &rgba) {
	Bytes out = rgba;

	for (size_t i = 0; i + 3 < out.size() && g_premultiplied; i += 4) {
		for (int c = 0; c < 3; c++)
			out[i + c] = static_cast<unsigned char>(out[i + c] * out[i + 3] / 255);
	}

	return out;
}

/** Reads the picture; `pixels` are its RGBA bytes. */
static bool read(const Bytes &file, int expectedWidth, int expectedHeight, Bytes &pixels) {
	TPicturePNG format;
	int width = 0, height = 0;

	if (!format.ReadHeader(reinterpret_cast<char *>(const_cast<unsigned char *>(file.data())), file.size(), &width, &height))
		return false;

	if (width != expectedWidth || height != expectedHeight)
		return false;

	TPictureMEM picture;

	picture.SetImageSize(width, height);

	if (!picture.InitMemory(true) || !format.ReadData(picture))
		return false;

	g_premultiplied = picture.IsField70();
	pixels.assign(picture.GetMemoryData(), picture.GetMemoryData() + width * height * 4);
	return true;
}

int main() {
	setvbuf(stdout, nullptr, _IONBF, 0);
	wxLog::loglevel = 2;

	Bytes pixels;

	// RGBA, 2 x 2: the first line as it is, the second with the filter Up (3)
	{
		Bytes raw = {0, 10, 20, 30, 255, 40, 50, 60, 128,
		             2, 1, 1, 1, 0, 2, 2, 2, 0};

		CHECK(read(png(2, 2, 8, 6, raw), 2, 2, pixels));

		Bytes expected = expectedPixels({10, 20, 30, 255, 40, 50, 60, 128, 11, 21, 31, 255, 42, 52, 62, 128});

		CHECK(pixels == expected);
	}

	// RGB, 2 x 1 with the filter Sub (1): the second pixel is the first plus (1, 2, 3)
	{
		Bytes raw = {1, 100, 50, 25, 1, 2, 3};

		CHECK(read(png(2, 1, 8, 2, raw), 2, 1, pixels));

		const unsigned char expected[8] = {100, 50, 25, 255, 101, 52, 28, 255};

		CHECK(pixels.size() == 8 && std::memcmp(pixels.data(), expected, 8) == 0);
	}

	{
		// 2 x 2 grey: the first line plain, the second Average: each is the byte plus half of (left + up); then a 1 x 3 picture, Up and Paeth
		Bytes raw = {0, 100, 200, 3, 4, 6};

		CHECK(read(png(2, 2, 8, 0, raw), 2, 2, pixels));
		// line 2: x0 = 4 + (0 + 100) / 2 = 54, x1 = 6 + (54 + 200) / 2 = 133
		CHECK(pixels.size() == 16);
		CHECK(pixels[0] == 100 && pixels[4] == 200 && pixels[3] == 255);
		CHECK(pixels[8] == 54 && pixels[9] == 54 && pixels[10] == 54 && pixels[12] == 133);

		// (the predictor of Paeth in a column of one pixel is the pixel above)
		Bytes column = {0, 10, 2, 5, 4, 6};

		CHECK(read(png(1, 3, 8, 0, column), 1, 3, pixels));
		CHECK(pixels.size() == 12 && pixels[0] == 10 && pixels[4] == 15 && pixels[8] == 21);
	}

	// a palette of three colours with 4 bits to a pixel (the indexes 0, 1, 2, 1) and the alpha of the first two
	{
		Bytes raw = {0, 0x01, 0x21};
		Bytes palette = {255, 0, 0, 0, 255, 0, 0, 0, 255};
		Bytes alpha = {200, 100};

		CHECK(read(png(4, 1, 4, 3, raw, palette, alpha), 4, 1, pixels));

		Bytes expected = expectedPixels({255, 0, 0, 200, 0, 255, 0, 100, 0, 0, 255, 255, 0, 255, 0, 100});

		CHECK(pixels == expected);
	}

	// grey with alpha, 16 bits: the high byte is kept
	{
		Bytes raw = {0, 0x80, 0x00, 0xFF, 0xFF};

		CHECK(read(png(1, 1, 16, 4, raw), 1, 1, pixels));
		CHECK(pixels.size() == 4 && pixels[0] == 127 && pixels[1] == 127 && pixels[2] == 127 && pixels[3] == 255);
	}

	// 1 bit to a pixel, 8 wide: 1 0 1 0 1 1 0 0
	{
		Bytes raw = {0, 0xAC};

		CHECK(read(png(8, 1, 1, 0, raw), 8, 1, pixels));
		CHECK(pixels.size() == 32 && pixels[0] == 255 && pixels[4] == 0 && pixels[8] == 255 && pixels[20] == 255 && pixels[24] == 0);
	}

	// the header says the size and the colour type; a file that is not a PNG, and one of a size the engine does not take, are refused
	{
		TPicturePNG format;
		int width = 0, height = 0;
		Bytes file = png(5, 7, 8, 6, Bytes(7 * 21, 0));

		CHECK(format.ReadHeader(reinterpret_cast<char *>(file.data()), file.size(), &width, &height));
		CHECK(width == 5 && height == 7 && format.GetColorType() == 6 && format.GetFormat() == 3);

		Bytes junk(100, 0x42);

		CHECK(!format.ReadHeader(reinterpret_cast<char *>(junk.data()), junk.size(), &width, &height));

		Bytes huge = png(20000, 1, 8, 6, Bytes(1, 0));

		CHECK(!format.ReadHeader(reinterpret_cast<char *>(huge.data()), huge.size(), &width, &height));
	}

	// the pixels of a file whose data are cut off are refused
	{
		Bytes file = png(4, 4, 8, 6, Bytes(4 * 17, 7));

		file.resize(file.size() - 40);

		TPicturePNG format;
		int width = 0, height = 0;

		CHECK(format.ReadHeader(reinterpret_cast<char *>(file.data()), file.size(), &width, &height));

		TPictureMEM picture;

		picture.SetImageSize(width, height);
		CHECK(picture.InitMemory(true));
		CHECK(!format.ReadData(picture));
	}

	printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
