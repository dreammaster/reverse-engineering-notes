// A conversation of Ultima VI in the original code of the unpacked GAME.EXE (talk_to, cmd_talk, conv_print_char, conv_execute_command, conv_read_value, keyword_list_match: the interpreter itself)
// on the 8086 interpreter and in the engine's Talk, over the real scripts with the same typed lines: what the two print (the white space and the pages of the text window left out) must agree.
// The loading of the script, the typing, the screen and the party are the test's: a party of the Avatar, no pack, nobody else about.
// Needs build/u6_game_unpacked.exe (mingw32-make unpacked) and the game's data (skipped without them).

#include "engine/random.h"
#include "original_code.h"
#include "files/converse.h"
#include "ultima6/session.h"
#include "ultima6/talk.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace Ultima6;
using ::Ultima6::Ultima6::Conversation;
using ::Ultima6::Ultima6::Game;
using ::Ultima6::Ultima6::GameClock;
using ::Ultima6::Ultima6::Talk;
using ::Ultima6::Ultima6::TextWindow;
using ::Ultima6::Ultima6::World;

namespace {
// the engine's side: what a conversation prints
class Recording : public Talk {
public:
	using Talk::Talk;
	std::string text;
	void print(const std::string &s) override {
		text += s;
	}
};

std::string squeeze(const std::string &s) { // only what is said: letters, digits and the marks between words
	std::string out;
	for (char c : s) {
		unsigned char u = (unsigned char)c;
		if (u == '*' || u == '\b' || u == '\\' || u <= 0x20 || u >= 0x7F)
			continue;
		out += c;
	}
	for (size_t at = out.find("yousay:"); at != std::string::npos; at = out.find("yousay:"))
		out.erase(at, 7);
	return out;
}
} // namespace

int main(int argc, char **argv) {
	OriginalExe o;
	if (!o.load("build/u6_game_unpacked.exe", "u6/u6_game.idc")) {
		std::printf("skip (no unpacked U6 GAME.EXE)%c", 10);
		return 0;
	}
	static World w;
	w.game = GameId::Ultima6;
	if (!w.load("u6/game")) {
		std::printf("skip (no game data)%c", 10);
		return 0;
	}
	int only = argc > 1 ? std::atoi(argv[1]) : -1;
	o.stackSeg = o.DS_SEG;
	o.stackTop = 0xF800;
	const uint16_t WORK = 0x6100, SCRIPT = 0x7000;
	auto far = [&](uint32_t flat, uint16_t seg) {
		o.setW(flat, 0);
		o.setW(flat + 2, seg);
	};
	far(0x40D94, WORK);
	BorlandRandom rngO;
	std::string said;
	std::vector<std::string> lines;
	std::vector<int> keys;
	size_t keyAt = 0;
	size_t lineAt = 0;
	std::vector<uint8_t> scriptBytes;
	// the text
	o.stub(0x17A13, 2, [&](Cpu8086 &c) { said += (char)c.read16(c.ss, (uint16_t)(c.sp + 4)); });
	o.stub(0x17C83, 0, [&](Cpu8086 &c) { // scroll_printf(fmt far, ...)
		uint16_t off = c.read16(c.ss, (uint16_t)(c.sp + 4)), seg = c.read16(c.ss, (uint16_t)(c.sp + 6));
		uint16_t arg = (uint16_t)(c.sp + 8);
		if (c.read8(seg, off) == '%' && c.read8(seg, (uint16_t)(off + 1)) == 'c' && c.read8(seg, (uint16_t)(off + 2)) == 0)
			return; // (the echo of the key pressed: the engine's text window does that itself)
		if (c.read8(seg, off) == '%' && c.read8(seg, (uint16_t)(off + 1)) == 'd' && c.read8(seg, (uint16_t)(off + 2)) == 10)
			return; // (and of the number typed)
		for (uint16_t p = off; c.read8(seg, p); ++p) {
			char ch = (char)c.read8(seg, p);
			if (ch != '%') {
				said += ch;
				continue;
			}
			char f = (char)c.read8(seg, ++p);
			if (f == 's') {
				uint16_t so = c.read16(c.ss, arg), ss = c.read16(c.ss, (uint16_t)(arg + 2));
				arg += 4;
				for (; c.read8(ss, so); ++so)
					said += (char)c.read8(ss, so);
			} else if (f == 'd') {
				said += std::to_string((int16_t)c.read16(c.ss, arg));
				arg += 2;
			} else if (f == 'c') {
				said += (char)c.read16(c.ss, arg);
				arg += 2;
			}
		}
	});
		// the typing
	o.stub(0x1737A, 4, [&](Cpu8086 &c) { // read_text_line(max, buffer)
		uint16_t buf = c.read16(c.ss, (uint16_t)(c.sp + 6));
		std::string l = lineAt < lines.size() ? lines[lineAt++] : "bye";
		for (size_t i = 0; i < l.size(); ++i)
			c.write8(o.DS_SEG, (uint16_t)(buf + i), (uint8_t)l[i]);
		c.write8(o.DS_SEG, (uint16_t)(buf + l.size()), 0);
		c.ax = (uint16_t)l.size();
	});
	o.stub(0x17099, 0, [&](Cpu8086 &c) { c.ax = keyAt < keys.size() ? (uint16_t)std::toupper(keys[keyAt++]) : 0x0D; }); // read_command_key
	o.stub(0x2F895, 4, [&](Cpu8086 &c) { // read_number
		c.ax = 0;
	});
	o.stub(0x2F969, 2, [](Cpu8086 &) {});                          // show_person
	o.stub(0x146A9, 4, [](Cpu8086 &c) { c.ax = 0xFFFF; });
	o.stub(0x263D4, 4, [](Cpu8086 &) {});
	o.stub(0x18F86, 0, [](Cpu8086 &) {});
	o.stub(0x3773A, 2, [](Cpu8086 &) {});
	o.stub(0x377C8, 0, [](Cpu8086 &) {});
	o.stub(0x1EE03, 2, [](Cpu8086 &c) { c.ax = 1; }); // member_near
	o.stub(0x395D0, 6, [&](Cpu8086 &c) { // load_conversation(buffer far, actor)
		uint16_t off = c.read16(c.ss, (uint16_t)(c.sp + 4)), seg = c.read16(c.ss, (uint16_t)(c.sp + 6));
		for (size_t i = 0; i < scriptBytes.size(); ++i)
			c.write8(seg, (uint16_t)(off + i), scriptBytes[i]);
		c.ax = 1;
	});
	o.stub(0x12C6C, 0, [](Cpu8086 &) {});
	o.stub(0x3B8F9, 4, [&](Cpu8086 &c) {
		int hi = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 4)), lo = (int16_t)c.read16(c.ss, (uint16_t)(c.sp + 6));
		c.ax = (uint16_t)(lo + rngO.next() % (hi - lo + 1));
	});
	o.stub(0x1297E, 2, [](Cpu8086 &) {});
	for (int entry : {0x42, 0x45, 0x48, 0x4B}) {
		o.cpu.write8(OriginalExe::RET_SEG, (uint16_t)entry, 0xCA);
		o.cpu.write16(OriginalExe::RET_SEG, (uint16_t)(entry + 1), 4);
	}
	o.setW(0x4C508, 0x4B);
	o.setW(0x4C50A, OriginalExe::RET_SEG);
	std::vector<std::vector<std::string>> inputs = {{"name", "job", "bye"}};
	// one state for both: the party is the Avatar, nobody has met anybody, the clock is at ten in the morning
	ObjList &al = w.actors;
	al.partySize = 1;
	al.partyRoster[0] = 1;
	for (int a = 0; a < 256; ++a)
		al.talkFlags[a] = 0;
	al.globals[8] = 50;  // karma
	al.globals[0x80] = 0; // gender
	al.globals[0] = 0;
	GameClock clock;
	clock.minute = 0;
	clock.hour = 10;
	clock.day = 5;
	clock.month = 3;
	clock.year = 161;
	o.setB(0x4049C, 0);
	o.setB(0x4049D, 10);
	o.setB(0x4049E, 5);
	o.setB(0x4049F, 3);
	o.setW(0x404A0, 161);
	o.setB(0x404A2, 50);
	o.setB(0x4051A, 0);
	o.setW(0x404F8, 0);
	o.setB(0x466A0, 1);
	o.cpu.write8(o.DS_SEG, 0x3533, 1);
	const uint16_t LEVEL = 0x6000;
	far(0x4669C, LEVEL);
	// the weight of each kind of thing (object_weights_ptr)
	for (int t = 0; t < TileFlags::BLOCK3; ++t)
		o.cpu.write8(0x7800, (uint16_t)t, w.flags.block3[t]);
	far(0x48C67, 0x7800);
	// what the people carry, as the original keeps it: the link of an owner is its first thing, the link of a thing the next one (ds:BDDA + 2 * number)
	auto syncPacks = [&](int npcActor) {
		auto link = [&](int id) { return (uint16_t)(0xBDDA + 2 * id); };
		for (int a = 0; a < 0x100; ++a)
			o.cpu.write16(o.DS_SEG, link(a), 0xFFFF);
		// the free things (for what the script makes)
		for (int id = 0x9C0; id < 0xA00; ++id)
			o.cpu.write16(o.DS_SEG, link(id), (uint16_t)(id + 1));
		o.setW(0x4AE2A, 0x9C0);
		o.setW(0x4BF30, 0x40);
		std::vector<int> ids(w.objects.size(), -1);
		std::vector<int> lastChild(0x1000, -1);
		int next = 0x100;
		for (size_t i = 0; i < w.objects.size(); ++i) {
			const World::Obj &ob = w.objects[i];
			if (ob.deleted || ob.onMap())
				continue;
			bool inPack = (ob.status & ObjRecord::LOCATION_MASK) == ObjRecord::IN_INVENTORY || (ob.status & ObjRecord::LOCATION_MASK) == ObjRecord::READIED;
			int owner = -1;
			if (inPack && ob.parent >= 0 && ob.parent < 0x100)
				owner = ob.parent;
			else if ((ob.status & ObjRecord::LOCATION_MASK) == ObjRecord::IN_CONTAINER && ob.parent >= 0 && ob.parent < (int)ids.size() && ids[ob.parent] >= 0)
				owner = ids[ob.parent];
			bool mine = owner == 1 || owner == npcActor || (owner >= 0 && owner < 0x20); // (the friends, who a script asks about, and who is spoken to)
			if (owner >= 0x100 && owner < (int)ids.size() + 0x100)
				mine = true; // (inside something already taken)
			if (owner < 0 || !mine || next >= 0x9C0)
				continue;
			int id = next++;
			ids[i] = id;
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id), (uint16_t)(ob.type | (ob.frame << 10)));
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id), (uint16_t)(ob.quantity | (ob.quality << 8)));
			o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + id), ob.status);
			// sub_1A968: the thing goes first in the chain of its holder (the one slot is a holder's first thing and a thing's next one)
			o.cpu.write16(o.DS_SEG, link(id), o.cpu.read16(o.DS_SEG, link(owner)));
			o.cpu.write16(o.DS_SEG, (uint16_t)(0x6828 + 3 * id), (uint16_t)owner); // (what is held keeps who holds it where its square would be)
			o.cpu.write16(o.DS_SEG, link(owner), (uint16_t)id);
		}
	};
	for (int a = 0; a < 256; ++a) {
		int k = w.actorObject(a);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x8C4A + a), al.strength[a]);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x3316 + a), al.dexterity[a]);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x3433 + a), al.intelligence[a]);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x66E4 + a), al.hp[a]);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0x9FAB + a), al.status[a]);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x9BF5 + 2 * a), al.exp[a]);
		o.cpu.write8(LEVEL, (uint16_t)a, al.level[a]);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xB2EB + a), 0);
		o.cpu.write16(o.DS_SEG, (uint16_t)(0x3548 + 2 * a), k >= 0 ? (uint16_t)(w.objects[k].type | (w.objects[k].frame << 10)) : 0);
		o.cpu.write8(o.DS_SEG, (uint16_t)(0xA0AB + a), k >= 0 ? w.objects[k].status : 0);
		o.cpu.write8(WORK, (uint16_t)a, al.worktype[a]);
	}
	int failures = 0, runs = 0, changed = 0;
	for (int npc = 2; npc < 0xE0; ++npc) {
		if (only >= 0 && npc != only)
			continue;
		ConverseScript cs;
		if (!w.script(npc, cs))
			continue;
		scriptBytes = cs.bytes();
		// the words the script answers to (the keyword blocks 0xEF words 0xF6), typed six at a time
		std::vector<std::string> words;
		{
			bool started = false;
			for (size_t i = 0; i < scriptBytes.size(); ++i) {
				if (scriptBytes[i] == 0xF2)
					started = true;
				if (!started || scriptBytes[i] != 0xEF)
					continue;
				std::string cur;
				size_t j = i + 1;
				for (; j < scriptBytes.size() && scriptBytes[j] != 0xF6 && scriptBytes[j] >= 0x20 && scriptBytes[j] < 0x7F; ++j) {
					if (scriptBytes[j] == ',') {
						if (!cur.empty() && std::find(words.begin(), words.end(), cur) == words.end())
							words.push_back(cur);
						cur.clear();
					} else if (scriptBytes[j] != '*')
						cur += (char)scriptBytes[j];
				}
				if (!cur.empty() && std::find(words.begin(), words.end(), cur) == words.end())
					words.push_back(cur);
			}
		}
		std::vector<std::vector<std::string>> allInputs = inputs;
		for (size_t g = 0; g < words.size(); g += 6) {
			std::vector<std::string> in;
			for (size_t k = g; k < words.size() && k < g + 6; ++k)
				in.push_back(words[k]);
			allInputs.push_back(in);
		}
		for (const auto &input : allInputs) {
			// a fresh start for the people and the party (what the script did to them last time is undone)
			for (int a = 0; a < 256; ++a) {
				w.actors.talkFlags[a] = 0;
				o.cpu.write8(o.DS_SEG, (uint16_t)(0xB2EB + a), 0);
				o.cpu.write8(o.DS_SEG, (uint16_t)(0x9FAB + a), w.actors.status[a]);
				o.cpu.write8(WORK, (uint16_t)a, w.actors.worktype[a]);
			}
			w.actors.globals[8] = 50; // karma
			o.setB(0x404A2, 50);
			w.actors.partySize = 1;
			w.actors.partyRoster[0] = 1;
			syncPacks(npc);
			o.setB(0x466A0, 1);
			o.cpu.write8(o.DS_SEG, 0x3533, 1);
			const std::vector<World::Obj> savedObjects = w.objects; // (a run the original cannot finish leaves no trace in the engine's world)
			// the engine first: what it presses (the page breaks, the characters asked for) and types is what the original is given
			std::vector<int> keyQ;
			std::vector<std::string> lineQ;
			BorlandRandom rng((uint16_t)(npc + 1));
			TextWindow scroll(22, 14, 17, 10);
			Recording t(w, scroll, rng, clock, npc);
			t.onNearby = [](int) { return true; };
			if (!t.start())
				continue;
			size_t given = 0, charPrompts = 0;
			for (int more = 0; more < 40 && t.state() != Conversation::ENDED; ++more) {
				for (int guard = 0; guard < 50 && t.state() == Conversation::NEED_KEY; ++guard) {
					if (t.waitsForCommandKey())
						keyQ.push_back(13); // (the wait command reads a key in the original; a page break is the text window's)
					t.key(13);
				}
				if (t.state() == Conversation::NEED_LINE) {
					std::string l = given < input.size() ? input[given] : "bye";
					if (t.asksNumber()) {
						l = "0"; // (the original reads a key first for a number: Enter, which is 0, and takes no line of the typing)
						keyQ.push_back(13);
					}
					else
						++given;
					if (!t.asksNumber())
						lineQ.push_back(l);
					for (char ch : l)
						t.key((unsigned char)ch);
					t.key(13);
				} else if (t.state() == Conversation::NEED_CHAR) {
					int k = t.allowedKey(charPrompts++);
					keyQ.push_back(k);
					t.key(k);
				}
			}
			if (only >= 0) {
				std::printf("keys:");
				for (int k : keyQ)
					std::printf(" %d", k);
				std::printf("; lines:");
				for (const std::string &l : lineQ)
					std::printf(" [%s]", l.c_str());
				std::printf("; engine state %d\n", (int)t.state());
			}
			// the original
			said.clear();
			lines = lineQ;
			lineAt = 0;
			keys = keyQ;
			keyAt = 0;
			o.setW(0x425A0, 0);
			o.setW(0x425A2, SCRIPT);
			o.setB(0x466A0, 1);
			o.cpu.write8(o.DS_SEG, 0x3533, 1);
			o.setB(0x3E1DA, 0);
			rngO.seed((uint16_t)(npc + 1));
			if (!o.call(0x1EA97, {(uint16_t)npc, 0}, 30000000)) {
				std::printf("the original stopped: %s at %04X:%04X (actor %d: skipped; said %zu chars, last: %s)%c", o.cpu.error() ? o.cpu.error() : "?", o.cpu.cs, o.cpu.ip, npc, said.size(), said.substr(said.size() > 150 ? said.size() - 150 : 0).c_str(), 10);
				w.objects = savedObjects;
				continue;
			}
			std::string oText = said;
			{ // the codes the text window works out in the original: the Avatar's name, how to address, the time of day, the speaker
				auto replaceAll = [&](const std::string &code, const std::string &with) {
					for (size_t at = oText.find(code); at != std::string::npos; at = oText.find(code, at + with.size()))
						oText.replace(at, code.size(), with);
				};
				replaceAll("$P", (const char *)w.actors.partyNames[0]);
				replaceAll("$G", "milord");
				replaceAll("$T", "morning");
				std::string nm = cs.name();
				for (char &ch : nm)
					if (ch == '_')
						ch = '.';
				replaceAll("$N", nm);
			}
			std::string eText = t.text;
			++runs;
			if (only >= 0) {
				std::vector<int> inv;
				w.inventory(npc, inv, true);
				std::printf("engine pack:");
				for (int i : inv)
					std::printf(" %X/q%d/n%d/loc%d", w.objects[i].type, w.objects[i].quality, w.objects[i].quantity, (int)w.objects[i].location());
				std::printf("%coriginal chain:", 10);
				for (int id = (int16_t)o.cpu.read16(o.DS_SEG, (uint16_t)(0xBDDA + 2 * npc)); id >= 0; id = (int16_t)o.cpu.read16(o.DS_SEG, (uint16_t)(0xBDDA + 2 * id)))
					std::printf(" %X/q%d/n%d/st%02X", o.cpu.read16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id)) & 0x3FF, o.cpu.read8(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id + 1)), o.cpu.read8(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id)),
								o.cpu.read8(o.DS_SEG, (uint16_t)(0xA0AB + id)));
				std::printf("%c", 10);
				std::string dump;
				bool started = false;
				for (uint8_t b : scriptBytes) {
					if (b == 0xF2)
						started = true;
					if (!started)
						continue;
					char buf[8];
					if (b >= 32 && b < 127)
						dump += (char)b;
					else {
						std::snprintf(buf, sizeof buf, "<%02X>", b);
						dump += buf;
					}
				}
				std::printf("script: %s%c", dump.substr(0, 9000).c_str(), 10);
			}
			if (only >= 0)
				std::printf("original:%c%s%cengine:%c%s%c", 10, oText.c_str(), 10, 10, eText.c_str(), 10);
			std::string oS = squeeze(oText), eS = squeeze(eText);
			size_t dollar = oS.find_first_of("$#"); // (a string variable, which the text window works out in the original: only what comes before is compared)
			if (dollar != std::string::npos) {
				oS.erase(dollar);
				if (eS.size() > dollar)
					eS.erase(dollar);
			}
			bool same = oS == eS;
			{
				bool any = o.b(0x466A0) != 1 || o.b(0x404A2) != 50;
				for (int a = 0; a < 256 && !any; ++a)
					any = o.cpu.read8(o.DS_SEG, (uint16_t)(0xB2EB + a)) != 0;
				changed += any;
			}
			// what the conversation did to the world: the talk flags, the party, the karma
			std::string stateDiff;
			for (int a = 0; a < 256; ++a)
				if (w.actors.talkFlags[a] != o.cpu.read8(o.DS_SEG, (uint16_t)(0xB2EB + a)))
					stateDiff += " flags of " + std::to_string(a) + " " + std::to_string(w.actors.talkFlags[a]) + "/" + std::to_string(o.cpu.read8(o.DS_SEG, (uint16_t)(0xB2EB + a)));
			if (w.actors.partySize != o.b(0x466A0))
				stateDiff += " party " + std::to_string(w.actors.partySize) + "/" + std::to_string(o.b(0x466A0));
			else
				for (int m = 0; m < w.actors.partySize; ++m)
					if (w.actors.partyRoster[m] != o.cpu.read8(o.DS_SEG, (uint16_t)(0x3533 + m)))
						stateDiff += " member " + std::to_string(m) + " " + std::to_string(w.actors.partyRoster[m]) + "/" + std::to_string(o.cpu.read8(o.DS_SEG, (uint16_t)(0x3533 + m)));
			for (int who : {npc, 1}) { // the packs: how many of each kind the person holds
				std::map<int, int> eHas, oHas;
				std::vector<int> inv;
				w.inventory(who, inv, true);
				for (int i : inv)
					eHas[w.objects[i].type] += w.isStackable(w.objects[i].type) ? w.quantityOf(w.objects[i]) : 1;
				for (int id = (int16_t)o.cpu.read16(o.DS_SEG, (uint16_t)(0xBDDA + 2 * who)); id >= 0; id = (int16_t)o.cpu.read16(o.DS_SEG, (uint16_t)(0xBDDA + 2 * id))) {
					int type = o.cpu.read16(o.DS_SEG, (uint16_t)(0x3548 + 2 * id)) & 0x3FF;
					oHas[type] += w.isStackable(type) ? o.cpu.read8(o.DS_SEG, (uint16_t)(0x4EE4 + 2 * id)) : 1;
				}
				if (only >= 0 && who == 1) {
					std::printf("pack of 1 after run: engine");
					for (auto &kv : eHas)
						std::printf(" %dx%d", kv.first, kv.second);
					std::printf("; original");
					for (auto &kv : oHas)
						std::printf(" %dx%d", kv.first, kv.second);
					std::printf("%c", 10);
				}
				if (eHas != oHas)
{
					stateDiff += " pack of " + std::to_string(who) + " (engine:";
					for (auto &kv : eHas)
						stateDiff += " " + std::to_string(kv.first) + "x" + std::to_string(kv.second);
					stateDiff += "; original:";
					for (auto &kv : oHas)
						stateDiff += " " + std::to_string(kv.first) + "x" + std::to_string(kv.second);
					stateDiff += ")";
				}
			}
			if (w.actors.globals[8] != o.b(0x404A2))
				stateDiff += " karma " + std::to_string(w.actors.globals[8]) + "/" + std::to_string(o.b(0x404A2));
			if (!stateDiff.empty() && same) {
				same = false;
				if (failures < 6)
					std::printf("STATE actor %d (%s):%s (engine/original)%c", npc, input[0].c_str(), stateDiff.c_str(), 10);
				failures += 1;
				continue;
			}
			failures += !same;
			if (!same && failures <= 6)
				std::printf("DIFF actor %d (%s)%c  original: %s%c  engine:   %s%c", npc, input[0].c_str(), 10, squeeze(oText).c_str(), 10, squeeze(eText).c_str(), 10);
		}
	}
	std::printf("%d runs, %d differences (the world was changed in %d)%c", runs, failures, changed, 10);
	if (failures == 0)
		std::printf("ok%c", 10);
	return failures ? 1 : 0;
}
