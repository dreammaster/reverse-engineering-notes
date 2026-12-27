#include "gfx.h"
#include <string.h>

static uint32_t rd32(const uint8_t *p) {
	return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24);
}
static uint32_t rd32be(const uint8_t *p) {
	return p[3] | (p[2] << 8) | (p[1] << 16) | ((uint32_t)p[0] << 24);
}
static uint16_t rd16(const uint8_t *p) {
	return (uint16_t)(p[0] | (p[1] << 8));
}
static double rdDouble(const uint8_t *p) {
	uint64_t v = (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
	double d;
	memcpy(&d, &v, sizeof(d));
	return d;
}

/* One RLE row: s8 n; n > 0 -> n copies of next byte, n < 0 -> -n literals, 0 -> end.  Appends to out. */
static bool rleRow(const uint8_t *d, size_t size, size_t &p, std::vector<uint8_t> &out, size_t limit) {
	for (;;) {
		if (p >= size)
			return false;
		int n = (int8_t)d[p++];
		if (n == 0)
			return true;
		if (n > 0) {
			if (p >= size || out.size() + n > limit)
				return false;
			out.insert(out.end(), (size_t)n, d[p++]);
		} else {
			n = -n;
			if (p + n > size || out.size() + n > limit)
				return false;
			out.insert(out.end(), d + p, d + p + n);
			p += n;
		}
	}
}

/* w columns of h pixels to h rows of w. */
static void transpose(std::vector<uint8_t> &pix, int w, int h) {
	std::vector<uint8_t> t((size_t)w * h);
	for (int x = 0; x < w; x++)
		for (int y = 0; y < h; y++)
			t[(size_t)y * w + x] = pix[(size_t)x * h + y];
	pix.swap(t);
}

bool graDecode(const uint8_t *d, size_t size, GraImage &out, bool columnMajor) {
	if (size < 0x20C)
		return false;
	out.mode = rd32(d);
	if (out.mode > 4)
		return false;
	for (int i = 0; i < 256; i++)
		out.palette[i] = rd16(d + 8 + i * 2);
	uint32_t first = rd32(d + 0x208);
	if (first < 0x20C || first > size)
		return false;
	uint32_t nf = (first - 0x208) / 4;
	out.frames.clear();
	for (uint32_t f = 0; f < nf; f++) {
		uint32_t fo = rd32(d + 0x208 + f * 4);
		if ((uint64_t)fo + 0x1C > size)
			return false;
		GraFrame fr;
		fr.x = (int32_t)rd32(d + fo);
		fr.y = (int32_t)rd32(d + fo + 4);
		fr.w = (int32_t)rd32(d + fo + 8);
		fr.h = (int32_t)rd32(d + fo + 12);
		uint32_t ns = rd32(d + fo + 0x10);
		fr.delay = rd32(d + fo + 0x14);
		if (fr.w < 0 || fr.h < 0 || fr.w > 4096 || fr.h > 4096 || fo + 0x1C + (uint64_t)ns * 4 > size)
			return false;
		for (uint32_t s = 0; s < ns; s++) {
			size_t p = (size_t)fo + rd32(d + fo + 0x1C + s * 4);
			std::vector<uint8_t> pix;
			pix.reserve((size_t)fr.w * fr.h);
			int lines = columnMajor ? fr.w : fr.h, len = columnMajor ? fr.h : fr.w;
			std::vector<uint8_t> depth;
			if (out.mode <= 1) {
				const int bytes = out.mode == 1 ? 2 : 1;   /* an index, and in mode 1 its depth */
				size_t stride = ((size_t)len * bytes + 3) & ~(size_t)3;
				if (p + stride * lines > size)
					return false;
				for (int y = 0; y < lines; y++, p += stride)
					for (int x = 0; x < len; x++) {
						pix.push_back(d[p + (size_t)x * bytes]);
						if (bytes == 2)
							depth.push_back(d[p + (size_t)x * bytes + 1]);
					}
			} else {
				for (int y = 0; y < lines; y++) {
					std::vector<uint8_t> row;
					if (!rleRow(d, size, p, row, 65536))   /* the engine tolerates overlong rows: extra pixels are overwritten */
						return false;
					row.resize(len, GRA_TRANSPARENT);
					pix.insert(pix.end(), row.begin(), row.end());
				}
			}
			if (columnMajor) {   /* transpose to row-major */
				transpose(pix, fr.w, fr.h);
				if (!depth.empty())
					transpose(depth, fr.w, fr.h);
			}
			fr.subs.push_back(pix);
			if (out.mode == 1)
				fr.depths.push_back(depth);
		}
		out.frames.push_back(fr);
	}
	return true;
}

bool nodParse(const uint8_t *d, size_t size, NodInfo &out) {
	if (size < 0x4A8 || memcmp(d, "QFG5", 4) != 0)
		return false;
	const uint8_t *h = d + 0x58;   /* little endian copy of the big endian block at 0x08 */
	out.roomSet = rd32(h);
	out.index = rd32(h + 4);
	out.overlays = rd32(h + 8);
	out.unknown64 = rd32(h + 12);
	for (int i = 0; i < 3; i++)
		out.camera[i] = rdDouble(h + 0x20 + i * 8);
	out.unknown38 = rdDouble(h + 0x38);
	out.nearDepth = rdDouble(h + 0x40);
	out.farDepth = rdDouble(h + 0x48);
	for (int i = 0; i < 256; i++) {
		const uint8_t *c = d + 0xA8 + i * 4;
		out.palette[i] = (uint16_t)(((c[0] >> 3) << 10) | ((c[1] >> 3) << 5) | (c[2] >> 3));
	}
	return true;
}

bool imgDecode(const uint8_t *d, size_t size, ImgPano &out) {
	if (size < 0x40)
		return false;
	out.height = rd32(d + 0x20);
	out.columns = rd32(d + 0x24);
	if (out.height != rd32be(d) || out.columns != rd32be(d + 4) || out.height == 0 || out.height > 4096 || out.columns > 16384)
		return false;
	out.firstColumn = rd32be(d + 8);
	out.circumference = rd32be(d + 12);
	out.pix.clear();
	out.pix.reserve((size_t)out.height * out.columns);
	size_t p = 0x40;
	for (uint32_t c = 0; c < out.columns; c++) {
		std::vector<uint8_t> col;
		if (!rleRow(d, size, p, col, 65536) || col.size() < out.height)   /* some columns carry 1 extra pixel (engine overwrites it) */
			return false;
		out.pix.insert(out.pix.end(), col.begin(), col.begin() + out.height);
	}
	return true;
}

bool zzzDecode(const uint8_t *d, size_t size, uint32_t columns, uint32_t height, std::vector<uint8_t> &depth) {
	std::vector<uint8_t> flat;
	size_t total = (size_t)columns * height, p = 0;
	flat.reserve(total);
	if (!rleRow(d, size, p, flat, total) || flat.size() != total)
		return false;
	depth.swap(flat);
	return true;
}
