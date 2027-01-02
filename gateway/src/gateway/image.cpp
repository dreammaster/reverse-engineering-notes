#include "gateway/image.h"

#include "gateway/rt.h"

#include <stdio.h>
#include <string>

namespace GW {

static uint16 rd16(const Common::Bytes &d, size_t o) {
	return (uint16)(d[o] | (d[o + 1] << 8));
}

bool loadImage(const Common::Bytes &d) {
	if (d.size() < 0x20 || d[0] != 'M' || d[1] != 'Z')
		return false;
	size_t headerBytes = (size_t)rd16(d, 8) * 16;
	size_t nrel = rd16(d, 6), relOff = rd16(d, 0x18);
	if (headerBytes >= d.size() || relOff + nrel * 4 > d.size())
		return false;
	size_t bodySize = d.size() - headerBytes;
	size_t base = (size_t)kLoadParagraph * 16;
	if (base + bodySize > 0xD8000u)
		return false;
	::memset(g_mem, 0, sizeof g_mem);
	::memcpy(&g_mem[base], &d[headerBytes], bodySize);
	for (size_t i = 0; i < nrel; i++) {
		size_t at = base + (size_t)rd16(d, relOff + 4 * i + 2) * 16 + rd16(d, relOff + 4 * i);
		if (at + 2 > base + bodySize)
			return false;
		uint16 v = (uint16)(g_mem[at] | (g_mem[at + 1] << 8));
		v = (uint16)(v + kLoadParagraph);
		g_mem[at] = (byte)(v & 0xFF);
		g_mem[at + 1] = (byte)(v >> 8);
	}
#ifdef GW_GAME2
	// The same flattening problem as Gateway's (below): words of the data segment that name the data segment of an overlay hold a paragraph of the resident code area.
	// Most overlays have their data in the segment that follows their code in the disassembly; some have it at the end of the code segment itself (found by the
	// message ids stored there, which are those the overlay's code uses). Each word is named after its linear address.
	static const struct { uint32_t at; uint16 paragraph; } kDataSegments[] = {
		{0xAC384, 0x710B}, {0xAC386, 0x710B}, {0xAC392, 0x72DC}, {0xAC394, 0x72DC}, {0xAC39A, 0x7674}, {0xAC39C, 0x7B77}, {0xAC3AC, 0x81FB},
		{0xAC3B4, 0x8521}, {0xAC3B6, 0x87C0}, {0xAC3B8, 0x89BF}, {0xAC3BE, 0x8C26}, {0xAC3C0, 0x8F9C}, {0xAC3C2, 0x8F9C}, {0xAC3C6, 0x8F9C},
		{0xAC3CA, 0x90D7}, {0xAC3CC, 0x90D7}, {0xAC3CE, 0x90D7}, {0xAC3D0, 0x90D7}, {0xAC3D2, 0x90EB}, {0xAC3D6, 0x9417}, {0xAC3D8, 0x9417},
		{0xAC3DE, 0x9700}, {0xAC3E0, 0x9700}, {0xAC3E2, 0x9974}, {0xAC3EE, 0x9D18}, {0xAC3F0, 0xA087}, {0xAC3F2, 0xA087}, {0xAC3F6, 0xA087},
		{0xAC3FA, 0xA3FC}, {0xAC3FC, 0xA3FC}, {0xAC3FE, 0xA3FC}, {0xAC400, 0xA3FC}, {0xAC402, 0xA3FC}, {0xAC404, 0xA3FC}, {0xAC406, 0xA3FC},
		{0xAC408, 0xA4F7},
		// more of them point to empty segments: each module's data is where the tables its code reads are
		{0xAC2F2, 0x5D60}, {0xAC2F6, 0x5D60}, {0xAC2F8, 0x5D60},          // Scene: directions, button rectangles, button labels (after the code of the module)
		{0xAC312, 0x60E3},                                                  // HelpScreen_Show
		{0xAC338, 0x653E}, {0xAC33A, 0x653E},                               // number words
		{0xAC344, 0x6730}, {0xAC346, 0x6742}, {0xAC348, 0x6742},
		{0xAC36C, 0x6997}, {0xAC36E, 0x6997}, {0xAC370, 0x6997}, {0xAC37C, 0x6C2C}
	};
	for (size_t i = 0; i < sizeof kDataSegments / sizeof kDataSegments[0]; i++) {
		g_mem[kDataSegments[i].at] = (byte)(kDataSegments[i].paragraph & 0xFF);
		g_mem[kDataSegments[i].at + 1] = (byte)(kDataSegments[i].paragraph >> 8);
	}
#else
	// Known flattening problem: seg_D1286 (word at 0xD1286) refers to seg094 (0x4569), whose bytes are code; the number word table that sub_651B3 reads through it
	// (27 records of word index, value, 0) is at 0x65D7C - 0x6C, so the paragraph of the table is 0x65D1.
	g_mem[0xD1286] = 0xD1;
	g_mem[0xD1287] = 0x65;
	// seg_D1322 / the word behind it refer to seg099 (0x4A07, 0xA3 bytes of code); the weekday and month name pointer tables (7 + 12 far pointers) that sub_6B2B0 reads
	// through them are at 0x6DA00, so the paragraph is 0x6DA0.
	g_mem[0xD1322] = 0xA0;
	g_mem[0xD1323] = 0x6D;
	g_mem[0xD1324] = 0xA0;
	g_mem[0xD1325] = 0x6D;
	// More of the same: the words in the data segment that name the data segment of an overlay point into the resident code area (paragraphs 0x4643..0x4D8F), not to the data.
	// The data of an overlay (class UNK in the disassembly) is the segment that follows the code segment of the functions using the word (confirmed by the tables found
	// at 0xB0464 (D1876), 0xB13B0 (D187C) and 0x6DA00 (D1322)); a segment before them is used when the next one is code. The tables are in the order of the words.
	static const struct { uint32_t at; uint16 paragraph; } kDataSegments[] = {
	{0xD124E, 0x641B},      // prompt_for_filename: the result record (47 bytes at 0x254) is copied to seg144 and returned as a pointer into it (seg144 = 0x641B)
	{0xD116A, 0x5E6F},      // Scene_draw: the button layout table (positions of the buttons of the main screen, seg130)
	{0xD11A4, 0x5E97},      // sub_5E4AA: records of (id, dword) at +0x9B0 (seg131)
	{0xD11AE, 0x5F3A},      // HelpScreen_Show: the table of the help lines (records of two far pointers at +0x33, seg132)
	{0xD14F4, 0x8107},      // sub_80E90: 12 message ids at the end of seg176 (the table starts at paragraph 0x8107)
	{0xD135C, 0x7099},
	{0xD13A0, 0x0800},      // scratch buffer of the commset text line (the segment word seg098, see SEG_FIXES in gen_cpp.py), in unused low memory
	{0xD13B8, 0x73D6},
	{0xD1412, 0x7567},
	{0xD1472, 0x7853},
	{0xD14B0, 0x7A9E},
	{0xD1524, 0x859F},
	{0xD1542, 0x859F},
	{0xD1584, 0x88B8},
	{0xD1598, 0x89FD},
	{0xD15EC, 0x8D80},
	{0xD161C, 0x93C8},
	{0xD167A, 0x973B},
	{0xD169C, 0x992A},
	{0xD1700, 0x9ECD},
	{0xD1746, 0xA1FF},
	{0xD1776, 0xA38A},
	{0xD181C, 0xAB07},
	{0xD1876, 0xB035},
	{0xD187C, 0xB13B},
	{0xD18E6, 0xB501},
	{0xD1918, 0xB6F1},
	{0xD194E, 0xB91E},
	{0xD1970, 0xBA7C},
	{0xD1980, 0xBD3F},
	{0xD19F4, 0xBE32},
	{0xD1A88, 0xC690}
	};
	for (size_t i = 0; i < sizeof kDataSegments / sizeof kDataSegments[0]; i++) {
		g_mem[kDataSegments[i].at] = (byte)(kDataSegments[i].paragraph & 0xFF);
		g_mem[kDataSegments[i].at + 1] = (byte)(kDataSegments[i].paragraph >> 8);
	}
#endif
	g_sp = kStackTop;   // Gateway: top of the emulated stack segment (0x100..0x7FFF); the scratch buffer of seg098 follows at 0x8000, the message cache at 0x8800, the heap is 0xD8000..0x10FFE0
	return true;
}

bool loadImageFromFolder(const char *folder) {
	const std::string dir(folder);
	FILE *manifest = fopen((dir + "/segments.txt").c_str(), "r");
	if (!manifest)
		return false;
	::memset(g_mem, 0, sizeof g_mem);
	char line[512];
	unsigned loaded = 0;
	while (fgets(line, sizeof line, manifest)) {
		char name[64], cls[64], file[256];
		unsigned paragraph, size;
		if (sscanf(line, "%63s %x %x %63s %255s", name, &paragraph, &size, cls, file) != 5)
			continue;
		const size_t at = (size_t)paragraph * 16;
		if (at + size > sizeof g_mem) {
			fclose(manifest);
			return false;
		}
		FILE *f = fopen((dir + "/" + file).c_str(), "rb");
		if (!f) {
			fclose(manifest);
			return false;
		}
		const size_t got = fread(&g_mem[at], 1, size, f);
		fclose(f);
		if (got != size) {
			fclose(manifest);
			return false;
		}
		loaded++;
	}
	fclose(manifest);
	g_sp = kStackTop;          // (as loadImage)
	return loaded != 0;
}

} // namespace GW
