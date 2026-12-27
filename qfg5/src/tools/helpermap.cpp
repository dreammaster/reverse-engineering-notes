// helpermap <QfG5.exe> [-o src/roomvm_helpers.inc]
//
// The QGScript slots that rooms build cutscenes with are small functions of the engine that each fill one step ("atom") through AddAtom. Instead of
// reading them one by one, this runs every one of them in the interpreter with marker arguments and records where the markers end up:
// {slot, step type, where the five parameters of the step come from}. A parameter is an argument of the helper, a constant, or something computed,
// which src/roomengine.cpp has to know about.
#include "../x86.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#define VM_SLOTS_ONLY
struct VmSlot {
	const char *name;
	int nargs;
};
struct VmClass {
	const char *name;
	const VmSlot *slots;
	int count;
};
#include "../roomvm_slots.inc"

namespace {

const uint32_t kImage = 0x400000, kScratch = 0x02000000, kStack = 0x020F0000, kEnd = 0x02100000;
const uint32_t kThis = kScratch + 0x10, kVtable = kScratch + 0x100, kAtom = kScratch + 0x800;
const uint32_t kTrapAddAtom = 0xE0000000, kTrapOther = 0xE0000004;
const uint32_t kScriptVtable = 0x50F0E0;
const int kAddAtomSlot = 0x3C / 4;

/* The two subclasses of QGScript have further helpers. They may call one another, write more of the step than AddAtom takes, and name the
   characters the script was made for, so for them the whole step is recorded, word by word. The second subclass's table has both sets. */
const uint32_t kSubVtable = 0x508F40, kAddAtom = 0x4B77D0, kAngleUnit = 0x5665B0;
const int kSubSlots = 214;
const uint32_t kTrapRepeat = 0xE0000008, kActor = 0x71000000, kOther = 0x72000000, kEndOfSteps = 0x73000000, kAtomVtable = kScratch + 0x600;

struct Probe : X86::Host {
	bool added;
	bool external(X86 &cpu) override {
		if (cpu.eip != kTrapAddAtom)
			return false;
		const uint32_t ra = cpu.pop();
		uint32_t a[8];
		for (int i = 0; i < 8; i++)
			a[i] = cpu.pop();
		cpu.write32(kAtom + 0x18, a[0]);
		cpu.write32(kAtom + 0x08, a[0]);
		cpu.write32(kAtom + 0x0C, a[1]);
		cpu.write32(kAtom + 0x3C, a[2]);
		cpu.write32(kAtom + 0x48, a[3]);
		cpu.write32(kAtom + 0x50, a[4]);
		cpu.write32(kAtom + 0x58, a[5]);
		cpu.write32(kAtom + 0x68, a[6]);
		cpu.write32(kAtom + 0x70, a[7]);
		cpu.reg[X86::kEax] = kAtom;
		cpu.eip = ra;
		added = true;
		return true;
	}
};

uint32_t marker(int run, int arg) {
	return kScratch + 0x1000 + run * 0x2000 + arg * 0x100 + 0x11;
}

/* The words of a step: time, delay, type, the two of SetRepeat, then +0x48 to +0x74. */
const int kWords = 17;

struct SubProbe : Probe {
	uint32_t repeat[2];
	bool external(X86 &cpu) override {
		if (cpu.eip == kTrapRepeat) {
			const uint32_t ra = cpu.pop();
			repeat[0] = cpu.pop();
			repeat[1] = cpu.pop();
			cpu.reg[X86::kEax] = 0;
			cpu.eip = ra;
			return true;
		}
		return Probe::external(cpu);
	}
};

uint32_t derefMarker(int run, int arg, int word) {
	return 0x51000000u | run << 16 | arg << 8 | word;
}

struct Source {
	char kind;        // see the comment the table is written with
	int arg;
	uint32_t value;   // the constant, or which word
};

bool mapSubSlot(X86 &cpu, SubProbe &probe, std::vector<uint8_t> &memory, uint32_t fn, int nargs, Source *out) {
	uint32_t word[2][kWords];
	for (int run = 0; run < 2; run++) {
		memset(&memory[kScratch - kImage], 0, kStack - kScratch);
		for (int i = 0; i < kSubSlots; i++)
			cpu.write32(kVtable + 4 * i, i == kAddAtomSlot ? kTrapAddAtom : cpu.read32(kSubVtable + 4 * i));
		cpu.write32(kThis, kVtable);
		cpu.write32(kThis + 0x3C, kActor);
		cpu.write32(kThis + 0x40, kActor);
		cpu.write32(kThis + 0xA0, kOther);
		cpu.write32(kThis + 0x2C, kEndOfSteps);   // no steps: a search for one of a type gives the end
		for (int i = 0; i < 16; i++)
			cpu.write32(kAtomVtable + 4 * i, i == 3 ? kTrapRepeat : kTrapOther);
		cpu.write32(kAtom, kAtomVtable);
		for (int i = 0; i < nargs; i++)
			for (int k = 0; k < 16; k++)
				cpu.write32(marker(run, i) + 4 * k, derefMarker(run, i, k));
		cpu.reg[X86::kEsp] = kStack + 0xF000;
		std::vector<uint32_t> args(nargs);
		for (int i = 0; i < nargs; i++)
			args[i] = marker(run, i);
		probe.added = false;
		probe.repeat[0] = probe.repeat[1] = 0;
		cpu.call(fn, &args[0], nargs, kThis);
		const bool ok = cpu.ok() && probe.added;
		cpu.clearError();
		if (!ok)
			return false;
		word[run][0] = cpu.read32(kAtom + 0x18);
		word[run][1] = cpu.read32(kAtom + 0x0C);
		word[run][2] = cpu.read32(kAtom + 0x3C);
		word[run][3] = probe.repeat[0];
		word[run][4] = probe.repeat[1];
		for (int k = 0; k < 12; k++)
			word[run][5 + k] = cpu.read32(kAtom + 0x48 + 4 * k);
	}
	for (int w = 0; w < kWords; w++) {
		const uint32_t v = word[0][w], u = word[1][w];
		Source s = {'?', 0, 0};
		if (v == u) {
			s.kind = v == kActor || v == kOther ? 's' : '0';
			s.value = s.kind == '0' ? v : 0;
			if (v == kThis + 0x3C) {
				s.kind = 'm';
				s.value = 0x3C;
			}
			if (v - kEndOfSteps < 0x200) {
				s.kind = 'l';
				s.arg = 4;
				s.value = v - kEndOfSteps;
			}
		}
		for (int i = 0; i < nargs; i++) {
			if (v == marker(0, i) && u == marker(1, i)) {
				s.kind = 'a';
				s.arg = i;
				s.value = 0;
			}
			for (int k = 0; k < 16; k++)
				if (v == derefMarker(0, i, k) && u == derefMarker(1, i, k)) {
					s.kind = 'p';
					s.arg = i;
					s.value = (uint32_t)k;
				}
		}
		for (int i = 0; s.kind == '?' && i < nargs; i++)
			if (v - marker(0, i) < 0x100 && u - marker(1, i) == v - marker(0, i)) {
				s.kind = '+';
				s.arg = i;
				s.value = v - marker(0, i);
			}
		out[w] = s;
	}
	// numbers made into the 8-byte kind, and one divided by them
	for (int w = 5; w + 1 < kWords; w += 2)
		for (int i = 0; i < nargs; i++)
			for (int inverse = 0; inverse < 2; inverse++) {
				bool same = true;
				for (int run = 0; run < 2; run++) {
					double d = (double)(int32_t)marker(run, i);
					if (inverse)
						d = 1.0 / d;
					uint32_t half[2];
					memcpy(half, &d, 8);
					same = same && word[run][w] == half[0] && word[run][w + 1] == half[1];
				}
				for (int h = 0; same && h < 2; h++) {
					out[w + h].kind = inverse ? 'r' : 'd';
					out[w + h].arg = i;
					out[w + h].value = (uint32_t)h;
				}
			}
	return true;
}

} // End of anonymous namespace

int main(int argc, char **argv) {
	if (argc < 2) {
		fprintf(stderr, "usage: helpermap <QfG5.exe> [-o file]\n");
		return 2;
	}
	FILE *f = fopen(argv[1], "rb");
	if (!f) {
		fprintf(stderr, "cannot open %s\n", argv[1]);
		return 1;
	}
	std::vector<uint8_t> file;
	uint8_t chunk[65536];
	for (size_t n; (n = fread(chunk, 1, sizeof chunk, f)) > 0;)
		file.insert(file.end(), chunk, chunk + n);
	fclose(f);

	std::vector<uint8_t> memory(kEnd - kImage, 0);
	auto u32 = [&file](size_t o) {
		uint32_t v;
		memcpy(&v, &file[o], 4);
		return v;
	};
	const size_t pe = u32(0x3C);
	const int sections = u32(pe + 6) & 0xFFFF, optional = u32(pe + 20) & 0xFFFF;
	uint32_t codeLo = 0, codeHi = 0;
	for (int i = 0; i < sections; i++) {
		const size_t h = pe + 24 + optional + 40 * i;
		const uint32_t vsize = u32(h + 8), va = u32(h + 12), rawSize = u32(h + 16), raw = u32(h + 20);
		const uint32_t n = rawSize < vsize ? rawSize : vsize;
		if (n && va + n <= memory.size() && raw + n <= file.size())
			memcpy(&memory[va], &file[raw], n);
		if (u32(h + 36) & 0x20) {
			codeLo = kImage + va;
			codeHi = codeLo + vsize;
		}
	}

	Probe probe;
	X86 cpu(&probe);
	cpu.base = (uintptr_t)&memory[0] - kImage;
	cpu.memLo = kImage;
	cpu.memSize = (uint32_t)memory.size();
	cpu.codeLo = codeLo;
	cpu.codeHi = codeHi;
	cpu.maxSteps = 100000;

	FILE *out = stdout;
	if (argc > 3 && !strcmp(argv[2], "-o"))
		out = fopen(argv[3], "wb");
	if (!out) {
		fprintf(stderr, "cannot write %s\n", argv[3]);
		return 1;
	}
	fprintf(out, "/* Generated by src/tools/helpermap.cpp from QfG5.exe - do not edit.\n"
	        "   {slot of QGScript, step type, sources of p48 p50 p58 p68 p70}: an argument index, or kConst with the value in `constant`, or kComputed. */\n");
	const VmClass *script = NULL;
	for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); i++)
		if (!strcmp(kClasses[i].name, "QGScript")) {
			script = &kClasses[i];
			break;
		}
	int rows = 0, failed = 0;
	for (int slot = 0; script && slot < script->count; slot++) {
		const int nargs = script->slots[slot].nargs;
		const uint32_t fn = cpu.read32(kScriptVtable + 4 * slot);
		if (slot == kAddAtomSlot || nargs < 2 || fn < codeLo || fn >= codeHi)
			continue;
		uint32_t field[2][5], type[2], timeCode[2], delay[2];
		bool ok = true;
		for (int run = 0; run < 2 && ok; run++) {
			memset(&memory[kScratch - kImage], 0, kStack - kScratch);
			for (int i = 0; i < 256; i++)
				cpu.write32(kVtable + 4 * i, i == kAddAtomSlot ? kTrapAddAtom : kTrapOther);
			cpu.write32(kThis, kVtable);
			cpu.reg[X86::kEsp] = kStack + 0xF000;
			std::vector<uint32_t> args(nargs);
			for (int i = 0; i < nargs; i++)
				args[i] = marker(run, i);
			// the first argument is the timing code and the second the delay
			probe.added = false;
			cpu.call(fn, &args[0], nargs, kThis);
			ok = cpu.ok() && probe.added;
			cpu.clearError();
			timeCode[run] = cpu.read32(kAtom + 0x18);
			delay[run] = cpu.read32(kAtom + 0x0C);
			type[run] = cpu.read32(kAtom + 0x3C);
			static const int offsets[5] = {0x48, 0x50, 0x58, 0x68, 0x70};
			for (int k = 0; k < 5; k++)
				field[run][k] = cpu.read32(kAtom + offsets[k]);
		}
		if (!ok || type[0] != type[1] || type[0] > 0x62 || timeCode[0] != marker(0, 0) || delay[0] != marker(0, 1)) {
			failed++;
			continue;
		}
		std::string sources, constants;
		for (int k = 0; k < 5; k++) {
			int source = -2;   // computed
			uint32_t constant = 0;
			for (int i = 0; i < nargs; i++)
				if (field[0][k] == marker(0, i) && field[1][k] == marker(1, i))
					source = i;
			if (source == -2 && field[0][k] == field[1][k]) {
				source = -1;
				constant = field[0][k];
			}
			char text[32];
			snprintf(text, sizeof text, "%s%d", k ? ", " : "", source);
			sources += text;
			snprintf(text, sizeof text, "%s0x%X", k ? ", " : "", constant);
			constants += text;
		}
		fprintf(out, "{0x%03X, 0x%02X, {%s}, {%s}},   // %s\n", slot * 4, type[0], sources.c_str(), constants.c_str(), script->slots[slot].name);
		rows++;
	}
	// the subclasses' helpers
	const VmClass *sub = NULL;
	for (size_t i = 0; i < sizeof(kClasses) / sizeof(kClasses[0]); i++)
		if (kClasses[i].count == kSubSlots && !strcmp(kClasses[i].name, "QGScript"))
			sub = &kClasses[i];
	static const uint8_t jumpToTrap[] = {0x68, 0x00, 0x00, 0x00, 0xE0, 0xC3};   // push kTrapAddAtom; ret: for direct calls
	memcpy(&memory[kAddAtom - kImage], jumpToTrap, sizeof jumpToTrap);
	SubProbe subProbe;
	X86 cpu2(&subProbe);
	cpu2.base = cpu.base;
	cpu2.memLo = cpu.memLo;
	cpu2.memSize = cpu.memSize;
	cpu2.codeLo = codeLo;
	cpu2.codeHi = codeHi;
	cpu2.maxSteps = 100000;
	const uint64_t twoPi = 0x401921FB54442D18ull;   // what the game's start-up puts there
	cpu2.write32(kAngleUnit, (uint32_t)twoPi);
	cpu2.write32(kAngleUnit + 4, (uint32_t)(twoPi >> 32));

	// their table goes to a file of its own beside the other one
	FILE *subOut = stdout;
	if (out != stdout) {
		std::string path = argv[3];
		const size_t name = path.find("helpers.inc");
		if (name != std::string::npos)
			path.insert(name, "sub");
		subOut = fopen(path.c_str(), "wb");
		if (!subOut) {
			fprintf(stderr, "cannot write %s\n", path.c_str());
			return 1;
		}
	}
	fprintf(subOut, "/* Generated by src/tools/helpermap.cpp from QfG5.exe - do not edit.\n"
	        "   The helpers of QGScript's subclasses: {slot, {time, delay, type, repeat, repeat, +0x48 to +0x74}}. Each word is {kind, argument, value}:\n"
	        "   '0' the constant, 'a' the argument, '+' the argument plus `value`, 'p' word `value` of what the argument points at, 's' the script's\n"
	        "   character, 'm' the address `value` in the script, 'l' the address of the last step of the type the argument gives, plus `value`, 'd' half `value` of the argument as an 8-byte\n"
	        "   number, 'r' of one divided by it (0 for 0), '?' computed. */\n");
	int subRows = 0;
	std::string others;
	for (int slot = 135; sub && slot < kSubSlots; slot++) {
		const uint32_t fn = cpu2.read32(kSubVtable + 4 * slot);
		Source words[kWords];
		if (fn < codeLo || fn >= codeHi || !mapSubSlot(cpu2, subProbe, memory, fn, sub->slots[slot].nargs, words)) {
			char text[16];
			snprintf(text, sizeof text, " 0x%03X", slot * 4);
			others += text;
			continue;
		}
		fprintf(subOut, "{0x%03X, {", slot * 4);
		for (int w = 0; w < kWords; w++)
			fprintf(subOut, "%s{'%c', %d, 0x%X}", w ? ", " : "", words[w].kind, words[w].arg, words[w].value);
		fprintf(subOut, "}},\n");
		subRows++;
	}
	if (subOut != stdout)
		fclose(subOut);
	fprintf(stderr, "%d subclass helpers mapped; not helpers:%s\n", subRows, others.c_str());

	if (out != stdout)
		fclose(out);
	fprintf(stderr, "%d helpers mapped, %d are something else\n", rows, failed);
	return 0;
}
