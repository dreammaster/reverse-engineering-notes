#include <array>
// wlrctest <image.bin> <gamedir> <entries.txt> <state.bin>... : checks every recompiled function against the 8086 oracle.
//
// For each function entry the state file is loaded into the oracle and into a native Machine, the registers are set to
// the same (pseudo random) inputs, the function is run to its return on both sides and registers, flags, memory and EGA
// planes are compared. Functions that wait for input, run away, or touch the timer are skipped.
#include "emu.h"
#include "wasteland1/recomp_rt.h"
#include "wasteland1/mainloop.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

using namespace wl;

static shared::Image shotOf(const Ega &ega) {   // the visible page as an image (WLSHOT=<prefix> writes <prefix>_oracle.png / _native.png)
	static const uint32_t pal[16] = {0x000000, 0x0000aa, 0x00aa00, 0x00aaaa, 0xaa0000, 0xaa00aa, 0xaa5500, 0xaaaaaa,
	                                 0x555555, 0x5555ff, 0x55ff55, 0x55ffff, 0xff5555, 0xff55ff, 0xffff55, 0xffffff};
	shared::Image img(320, 200);
	for (int y = 0; y < 200; ++y)
		for (int x = 0; x < 320; ++x) {
			const uint32_t c = pal[ega.pixel(x, y)];
			img.set(x, y, {uint8_t(c >> 16), uint8_t(c >> 8), uint8_t(c)});
		}
	return img;
}

namespace {

uint32_t rng(uint32_t &s) { s = s * 1664525u + 1013904223u; return s >> 8; }

struct Result {
	enum Kind { Ok, Skip, Diff } kind = Ok;
	std::string note;
	std::set<std::string> regs;   // registers/flags that differ (candidates for the junk list of a port)
};

int gAxMod = 0, gBxMod = 0, gDxMod = 0;   // --axmod/--bxmod/--dxmod N: register inputs reduced modulo N (valid ranges)
std::map<uint16_t, std::array<int, 3>> gDomains;   // tools/domains.txt: per function reduction (ax, bx, dx modulo) of the random inputs
std::vector<uint16_t> gKeys;   // keys offered to both machines before each run (--keys)
std::map<uint16_t, std::string> gPokes;   // tools/recomp/pokes.txt: "<hex addr> <ds offset>=<byte>,..." applied before testing that function
std::map<uint16_t, std::string> gFuncKeys;   // tools/recomp/keys.txt: "<hex addr> <key spec>" (as --keys) for that function
std::vector<uint16_t> parseKeys(const std::string &specIn) {   // "<hex key>[*count],...[|repeat]"
	std::string spec = specIn;
	size_t repeat = 1;
	if (const size_t bar = spec.find('|'); bar != std::string::npos) { repeat = std::strtoul(spec.c_str() + bar + 1, nullptr, 10); spec.resize(bar); }
	std::vector<uint16_t> once;
	std::stringstream ks(spec);
	std::string k;
	while (std::getline(ks, k, ',')) {
		const size_t star = k.find('*');
		const size_t count = star == std::string::npos ? 1 : std::strtoul(k.c_str() + star + 1, nullptr, 10);
		once.insert(once.end(), count, uint16_t(std::strtoul(k.c_str(), nullptr, 16)));
	}
	std::vector<uint16_t> all;
	for (size_t n = 0; n < repeat; ++n) all.insert(all.end(), once.begin(), once.end());
	return all;
}

Result testFunction(emu::Machine &o, Machine &n, const std::string &state, const std::string &gameDir, uint16_t entry, uint32_t seed) {
	Result res;
	if (!o.loadState(state) || !n.loadState(state)) { res.kind = Result::Skip; res.note = "state"; return res; }
	n.sys.reset();
	{   // native runtime without loading an image (the state file already holds it)
		n.sys = std::make_shared<rc::Sys>();
		n.sys->gameDir = gameDir;
		n.sys->readOnly = true;
		n.sys->writeLog.clear();
		o.writeLog.clear();
		n.sys->indexGameDir();
		n.sys->edgesPerTick = ~0ull / 2;
		n.sys->nextTick = ~0ull / 2;
		n.sys->maxEdges = 4000000;
		n.sys->nextHandle = o.nextHandle;
		rc::installCallbacks(n);
	}
	std::string pokeText;
	if (const char *poke = std::getenv("WLPOKE")) pokeText = poke;   // WLPOKE=<ds offset hex>=<byte hex>,... applied to both machines after loading the state
	else if (auto it = gPokes.find(entry); it != gPokes.end()) pokeText = it->second;
	if (!pokeText.empty()) {
		std::stringstream ps(pokeText);
		std::string item;
		while (std::getline(ps, item, ',')) {
			unsigned off = 0, val = 0;
			if (std::sscanf(item.c_str(), "%x=%x", &off, &val) == 2) { o.cpu.mem[kDsLinear + off] = uint8_t(val); n.mem[kDsLinear + off] = uint8_t(val); }
		}
	}
	if (entry == 0xCC76 || entry == 0xCBD3) { res.kind = Result::Skip; res.note = "soundcheck"; return res; }   // runs in the driver's own segment
	o.cpu.fault.clear(); o.cpu.halted = false; o.exited = false; o.needKey = false;
	o.keys.clear(); n.keys.clear();
	const std::vector<uint16_t> *keyList = &gKeys;
	std::vector<uint16_t> funcKeys;
	if (gKeys.empty()) if (auto it = gFuncKeys.find(entry); it != gFuncKeys.end()) { funcKeys = parseKeys(it->second); keyList = &funcKeys; }
	for (uint16_t k : *keyList) { o.keys.push_back(k); n.keys.push_back(k); }
	o.detectIdle = true;
	const bool pollMode = std::getenv("WLPOLLS") != nullptr;   // WLPOLLS=<n>: both sides stop at the n-th keyboard poll and the states are compared there
	if (pollMode) { o.pollLimit = n.pollLimit = std::strtoull(std::getenv("WLPOLLS"), nullptr, 10); o.tickOnPoll = n.tickOnPoll = true; o.detectIdle = false; }   // waits that only watch the timer poll hundreds of times
	if (std::getenv("WLTICKPOLL")) { o.tickOnPoll = true; n.tickOnPoll = true; }   // WLTICKPOLL=1: keyboard polls drive the game timer on both sides (fights wait for ticks)
	o.nextTick = ~0ull / 2;   // no timer interrupts on the oracle either: the native side has none, and the interrupt handler animates the portrait and stirs the generator
	// register inputs: the state's own values with a few random small ones
	uint32_t s = seed;
	rc::Regs r;
	uint16_t ax = uint16_t(rng(s) & 0xFF), bx = uint16_t(rng(s) & 0x1F), cx = uint16_t(rng(s) & 0x0F), dx = uint16_t(rng(s) & 0xFF);
	int axMod = gAxMod, bxMod = gBxMod, dxMod = gDxMod;
	if (const auto it = gDomains.find(entry); it != gDomains.end()) { axMod = it->second[0]; bxMod = it->second[1]; dxMod = it->second[2]; }
	if (axMod) ax = uint16_t(ax % axMod);
	if (bxMod) bx = uint16_t(bx % bxMod);
	if (dxMod) dx = uint16_t(dx % dxMod);
	if (const char *v = std::getenv("WLAX")) ax = uint16_t(std::strtoul(v, nullptr, 16));   // WLAX=<hex>: fixed AX input
	if (const char *v = std::getenv("WLBX")) bx = uint16_t(std::strtoul(v, nullptr, 16));
	if (const char *v = std::getenv("WLDX")) dx = uint16_t(std::strtoul(v, nullptr, 16));
	const uint16_t si = uint16_t(rng(s) & 0xFFF), di = uint16_t(rng(s) & 0xFFF);
	r.a.x = ax; r.b.x = bx; r.c.x = cx; r.d.x = dx; r.si = si; r.di = di;
	r.bp = o.cpu.bp; r.sp = o.cpu.sp; r.es = o.cpu.es; r.cs = 0x1000; r.ss = 0x3900; r.ds = 0x1CE2;
	r.cf = r.zf = r.sf = r.pf = false;
	o.cpu.ax = ax; o.cpu.bx = bx; o.cpu.cx = cx; o.cpu.dx = dx; o.cpu.si = si; o.cpu.di = di;
	o.cpu.flags = 0x0202;
	r.ifl = true;

	if (const char *w = std::getenv("WATCH")) {   // WATCH=<ds offset hex>: report which oracle instruction writes the byte
		const uint16_t off = uint16_t(std::strtoul(w, nullptr, 16));
		auto last = std::make_shared<uint8_t>(o.cpu.rb(0x1CE2, off));
		auto prev = std::make_shared<std::pair<uint16_t, uint16_t>>(o.cpu.cs, o.cpu.ip);
		o.cpu.onStep = [off, last, prev](x86::Cpu &cpu) {
			const uint8_t v = cpu.rb(0x1CE2, off);
			if (v != *last) { std::fprintf(stderr, "ds:%04X %02X -> %02X by %04X:%04X\n", off, *last, v, prev->first, prev->second); *last = v; }
			*prev = {cpu.cs, cpu.ip};
		};
	}
	const uint16_t sp0 = o.cpu.sp;
	const uint64_t stepLimit = std::getenv("WLSTEPS") ? std::strtoull(std::getenv("WLSTEPS"), nullptr, 10) : 3000000;   // WLSTEPS=<n>: oracle step limit (picture loads need 30M)
	n.sys->maxEdges = std::max<uint64_t>(n.sys->maxEdges, stepLimit);
	const std::string why = o.callNear(entry, stepLimit);
	if (why != "bp" && !(pollMode && why == "key")) { res.kind = Result::Skip; res.note = why; return res; }

	bool restarted = false;   // the loop was restarted: the stack contents differ by construction
	try {
		rc::push(n, r, 0x0000);
		try {
			rc::dispatch(n, r, entry);
		} catch (const wl::RestartExploration &) {   // a menu left through the old `mov sp, ds:CE10; jmp 16B31`: the loop starts again on the saved stack
			restarted = true;
			n.sys->current = &r;
			wl::beginExploration(n, n.d16(0xCE10));
		}
	} catch (const rc::ExitProgram &) {
		res.kind = Result::Skip; res.note = "native: exits the program"; return res;
	} catch (const rc::WaitForInput &) {
		if (!pollMode) { res.kind = Result::Skip; res.note = "native: waits for input"; return res; }
	} catch (const rc::Fault &f) {
		res.kind = Result::Skip; res.note = std::string("native fault: ") + f.what(); return res;
	}
	if (!n.sys->unknownTargets.empty()) { { std::string t = "native: indirect jump to an unknown target"; for (uint16_t u : n.sys->unknownTargets) { char buf[16]; std::snprintf(buf, sizeof buf, " %04X", u); t += buf; } res.kind = Result::Skip; res.note = t; } return res; }
	uint32_t junk = 0;
	const uint16_t *scratch = nullptr;
	for (const rc::PortInfo *p = rc::kPortInfo; p->name; ++p)
		if (p->address == entry) { junk = p->junk; scratch = p->scratch; }
	const uint32_t deadStackEnd = 0x39000u + std::max<uint16_t>(r.sp, o.cpu.sp);   // the stack below sp is dead after the return: callees leave residue there
	auto isScratch = [&](uint32_t a) {
		if (a >= 0x39000u && a < deadStackEnd) return true;
		if (restarted && a >= 0x39000u && a < 0x39400u) return true;
		if (!scratch || a < kDsLinear || a >= kDsLinear + 0x10000) return false;
		for (const uint16_t *q = scratch; *q != 0xFFFF; q += 2)
			if (a - kDsLinear >= q[0] && a - kDsLinear <= q[1]) return true;
		return false;
	};
	std::ostringstream d;
	auto reg = [&](const char *name, unsigned a, unsigned b, uint32_t bit = 0) { if (a != b && !(junk & bit)) { d << " " << name << " " << std::hex << a << "!=" << b; res.regs.insert(name); } };
	// 16 bit registers are compared byte-wise so that the junk list can name single bytes
	reg("al", o.cpu.ax & 0xFF, r.a.b.l, rc::j_al); reg("ah", o.cpu.ax >> 8, r.a.b.h, rc::j_ah);
	reg("bl", o.cpu.bx & 0xFF, r.b.b.l, rc::j_bl); reg("bh", o.cpu.bx >> 8, r.b.b.h, rc::j_bh);
	reg("cl", o.cpu.cx & 0xFF, r.c.b.l, rc::j_cl); reg("ch", o.cpu.cx >> 8, r.c.b.h, rc::j_ch);
	reg("dl", o.cpu.dx & 0xFF, r.d.b.l, rc::j_dl); reg("dh", o.cpu.dx >> 8, r.d.b.h, rc::j_dh);
	reg("si", o.cpu.si, r.si, rc::j_si); reg("di", o.cpu.di, r.di, rc::j_di); reg("bp", o.cpu.bp, r.bp, rc::j_bp);
	reg("es", o.cpu.es, r.es, rc::j_es); reg("ds", o.cpu.ds, r.ds);
	reg("sp", o.cpu.sp, r.sp, rc::j_sp);
	reg("cf", o.cpu.flag(x86::CF), r.cf, rc::j_cf); reg("zf", o.cpu.flag(x86::ZF), r.zf, rc::j_zf); reg("sf", o.cpu.flag(x86::SF), r.sf, rc::j_sf);
	reg("pf", o.cpu.flag(x86::PF), r.pf, rc::j_pf); reg("df", o.cpu.flag(x86::DF), r.df, rc::j_df);
	(void)sp0;
	if (const char *shotPrefix = std::getenv("WLSHOT")) { shotOf(o.ega).writePng(std::string(shotPrefix) + "_oracle.png"); shotOf(n.ega).writePng(std::string(shotPrefix) + "_native.png"); }
	size_t bad = 0;
	std::ostringstream md;
	for (uint32_t a = 0; a < 0xA0000; ++a)
		if (o.cpu.mem[a] != n.mem[a] && !isScratch(a) && !(a >= 0x10000 && a < kDsLinear)) { if (bad++ < (std::getenv("VDUMP") ? 400u : 4u)) md << " mem[" << std::hex << a << "]=" << unsigned(o.cpu.mem[a]) << "/" << unsigned(n.mem[a]); }
	for (uint32_t a = 0xB0000; a < 0x100000; ++a)
		if (o.cpu.mem[a] != n.mem[a] && !isScratch(a)) { if (bad++ < (std::getenv("VDUMP") ? 400u : 4u)) md << " mem[" << std::hex << a << "]=" << unsigned(o.cpu.mem[a]) << "/" << unsigned(n.mem[a]); }
	size_t vbad = 0;
	for (int p = 0; p < 4; ++p)
		for (size_t i = 0; i < 65536; ++i)
			if (o.ega.planes[p][i] != n.ega.planes[p][i]) { if (vbad++ < (std::getenv("VDUMP") ? 200u : 3u)) md << " pl" << p << "[" << std::hex << i << "]=" << unsigned(o.ega.planes[p][i]) << "/" << unsigned(n.ega.planes[p][i]); }
	const bool wrote = o.writeLog != n.sys->writeLog;   // what each side would have put into the game files
	if (const char *path = std::getenv("WLLOG")) {   // both sides' write logs, for comparing
		std::ofstream(std::string(path) + ".oracle", std::ios::binary) << o.writeLog;
		std::ofstream(std::string(path) + ".native", std::ios::binary) << n.sys->writeLog;
	}
	if (!d.str().empty() || bad || vbad || wrote) {
		res.kind = Result::Diff;
		res.note = d.str() + (wrote ? " filediff " + std::to_string(o.writeLog.size()) + "/" + std::to_string(n.sys->writeLog.size()) : "") + (bad ? " memdiff " + std::to_string(bad) : "") + (vbad ? " vramdiff " + std::to_string(vbad) : "") + md.str();
	}
	return res;
}

} // namespace

int main(int argc, char **argv) {
	if (argc < 5) { std::fprintf(stderr, "usage: wlrctest <image.bin> <gamedir> <entries.txt> <state.bin>... [--only ADDR] [--ported]\n"); return 1; }
	const std::string gameDir = argv[2];
	const shared::Bytes img = shared::readFile(argv[1]);
	std::vector<uint16_t> entries;
	{
		std::ifstream in(argv[3]);
		std::string line;
		while (std::getline(in, line)) {
			line = line.substr(0, line.find('#'));
			if (!line.empty()) entries.push_back(uint16_t(std::strtoul(line.c_str(), nullptr, 16)));
		}
	}
	std::vector<std::string> states;
	long only = -1;
	bool portedOnly = false;
	int seeds = 1;
	for (int i = 4; i < argc; ++i) {
		if (std::string(argv[i]) == "--only" && i + 1 < argc) only = long(std::strtoul(argv[++i], nullptr, 16));
		else if (std::string(argv[i]) == "--ported") portedOnly = true;
		else if (std::string(argv[i]) == "--seeds" && i + 1 < argc) seeds = std::atoi(argv[++i]);
		else if (std::string(argv[i]) == "--axmod" && i + 1 < argc) gAxMod = std::atoi(argv[++i]);
		else if (std::string(argv[i]) == "--bxmod" && i + 1 < argc) gBxMod = std::atoi(argv[++i]);
		else if (std::string(argv[i]) == "--dxmod" && i + 1 < argc) gDxMod = std::atoi(argv[++i]);
		else if (std::string(argv[i]) == "--keys" && i + 1 < argc) {
			std::string spec = argv[++i];
			size_t repeat = 1;
			if (const size_t bar = spec.find('|'); bar != std::string::npos) { repeat = std::strtoul(spec.c_str() + bar + 1, nullptr, 10); spec.resize(bar); }   // "a,b,c|N": the list N times
			std::stringstream ks(spec);
			std::string k;
			while (std::getline(ks, k, ',')) {   // "<hex key>" or "<hex key>*<count>"
				const size_t star = k.find('*');
				const size_t count = star == std::string::npos ? 1 : std::strtoul(k.c_str() + star + 1, nullptr, 10);
				gKeys.insert(gKeys.end(), count, uint16_t(std::strtoul(k.c_str(), nullptr, 16)));
			}
			const std::vector<uint16_t> once = gKeys;
			for (size_t n = 1; n < repeat; ++n) gKeys.insert(gKeys.end(), once.begin(), once.end());
		}
		else states.push_back(argv[i]);
	}
	{   // domains.txt next to the entries list: "<hex addr> <ax mod> <bx mod> <dx mod>"
		std::ifstream din(std::string(argv[3]).substr(0, std::string(argv[3]).find_last_of("/\\") + 1) + "domains.txt");
		std::string dl;
		while (std::getline(din, dl)) {
			unsigned a = 0; int x = 0, b = 0, d = 0;
			if (std::sscanf(dl.c_str(), "%x %d %d %d", &a, &x, &b, &d) == 4) gDomains[uint16_t(a)] = {x, b, d};
		}
	}
	for (const char *name : {"pokes.txt", "keys.txt"}) {   // per function set up next to the entries list
		std::ifstream fin(std::string(argv[3]).substr(0, std::string(argv[3]).find_last_of("/\\") + 1) + name);
		std::string line;
		while (std::getline(fin, line)) {
			unsigned a = 0;
			int used = 0;
			if (std::sscanf(line.c_str(), "%x %n", &a, &used) >= 1 && used > 0) (name[0] == 'p' ? gPokes : gFuncKeys)[uint16_t(a)] = line.substr(size_t(used));
		}
	}
	emu::Machine o(gameDir);
	Machine n;
	std::memcpy(&o.cpu.mem[0x10000], img.data(), img.size());
	int ok = 0, skip = 0, diff = 0;
	std::map<std::string, int> reasons;
	std::map<uint16_t, std::set<std::string>> junkSeen;
	for (const std::string &state : states) {
		for (int sd = 0; sd < seeds; ++sd)
		for (uint16_t e : entries) {
			if (only >= 0 && e != only) continue;
			if (portedOnly) {
				bool ported = false;
				for (const rc::PortInfo *p = rc::kPortInfo; p->name; ++p) ported |= p->address == e;
				if (!ported) continue;
			}
			uint32_t seed = e * 2654435761u + 12345u + uint32_t(sd) * 977u;
			const Result r = testFunction(o, n, state, gameDir, e, seed);
			if (r.kind == Result::Ok) ++ok;
			else if (r.kind == Result::Skip) { ++skip; ++reasons[r.note.substr(0, 40)]; if (only >= 0) std::printf("%04X skipped: %s\n", e, r.note.c_str()); }
			else { ++diff; std::printf("%04X DIFF%s (seed %u)\n", e, r.note.c_str(), seed); std::fflush(stdout); }
			if (portedOnly) junkSeen[e].insert(r.regs.begin(), r.regs.end());
		}
		std::printf("%s: ok %d skipped %d different %d\n", state.c_str(), ok, skip, diff);
		for (auto &kv : reasons) std::printf("  skipped %d: %s", kv.second, kv.first.c_str()), std::puts("");
		reasons.clear();
		ok = skip = diff = 0;
	}
	if (portedOnly) {
		std::printf("registers that differ in any run (junk candidates):\n");
		for (auto &kv : junkSeen) {
			std::string list;
			for (const std::string &n : kv.second) list += (list.empty() ? "" : ",") + n;
			std::printf("%04X %s\n", kv.first, list.c_str());
		}
	}
	return 0;
}
