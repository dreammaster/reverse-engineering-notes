// The original's memory and the printing services, as the translated handlers (shannara/gen) use them.
#include "shannara/game.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace Shannara {

static const uint32_t kCmdBase = 0xCD900, kCmdSize = 0x40;

// The command registers: verb dword at 0xCD918, indirect object word at 0xCD926, speaker word at 0xCD92C, direct object word at 0xCD92E.
void Game::cmdOut() {
	_cmd[0x18] = (byte)_verb; _cmd[0x19] = (byte)(_verb >> 8); _cmd[0x1A] = (byte)(_verb >> 16); _cmd[0x1B] = (byte)(_verb >> 24);
	_cmd[0x26] = (byte)_iobj; _cmd[0x27] = (byte)(_iobj >> 8);
	_cmd[0x2C] = (byte)_subject; _cmd[0x2D] = (byte)(_subject >> 8);
	_cmd[0x2E] = (byte)_dobj; _cmd[0x2F] = (byte)(_dobj >> 8);
}

void Game::cmdIn() {
	_verb = _cmd[0x18] | (_cmd[0x19] << 8) | (_cmd[0x1A] << 16) | (_cmd[0x1B] << 24);
	_iobj = (int16_t)(_cmd[0x26] | (_cmd[0x27] << 8));
	_subject = (int16_t)(_cmd[0x2C] | (_cmd[0x2D] << 8));
	_dobj = (int16_t)(_cmd[0x2E] | (_cmd[0x2F] << 8));
}

// The object table of the exe (0x20918: a type byte and a record pointer per object, 5 bytes each) says where each record lives in the original's data; the
// handlers reach record fields through those pointers, so an address inside a record is redirected to the live record.
byte *Game::recordByte(uint32_t a) {
	if (_recStart.empty() && _exe.loaded()) {
		for (int i = 0; i < _world.objectCount(); i++) {
			uint32_t p = 0;
			if (!_exe.fixupAt(0x20919 + 5 * i, p))      // the record pointers are relocated by the loader
				p = 0;
			_recStart.push_back(p);
			if (p && (p < _recLo || !_recLo))
				_recLo = p;
			if (p + _gs.objects[i].raw.size() > _recHi)
				_recHi = p + (uint32_t)_gs.objects[i].raw.size();
		}
	}
	if (a < _recLo || a >= _recHi)         // most addresses are no object record: no need to look through them all
		return NULL;
	for (size_t i = 0; i < _recStart.size(); i++) {
		if (a >= _recStart[i] && a < _recStart[i] + _gs.objects[i].raw.size())
			return &_gs.objects[i].raw[a - _recStart[i]];
	}
	return NULL;
}

static const uint32_t kStackTop = 0x7F000000u;

static const uint32_t kNamePool = 0xCD9D0u;   // where load_object_dat? puts the name / description pool

uint32_t Game::rd8(uint32_t a) {
	if (a >= kStackTop - 0x40000 && a < kStackTop + 0x1000)
		return a < kStackTop ? _stackMem[a - (kStackTop - 0x40000)] : 0;
	if (a >= kCmdBase && a < kCmdBase + kCmdSize) {
		cmdOut();
		return _cmd[a - kCmdBase];
	}
	if (const byte *p = _gs.at(a))
		return *p;
	if (const byte *p = recordByte(a))
		return *p;
	std::map<uint32_t, byte>::const_iterator it = _scratch.find(a);
	if (it != _scratch.end())
		return it->second;
	if (a >= kNamePool && a - kNamePool < _namePool.size())
		return _namePool[a - kNamePool];
	byte b = 0;
	_exe.byteAt(a, b);
	static const bool trace = getenv("SHANNARA_TRACE_EXE") != NULL;
	if (trace)
		fprintf(stderr, "exe read %X = %02X\n", a, b);
	return b;
}

// A 32-bit read; a field of the exe image that the loader relocates (tables of code and string pointers) reads as its relocated value.
uint32_t Game::rd32(uint32_t a) {
	uint32_t v = rd16(a) | (rd16(a + 2) << 16), f;
	if (_exe.fixupAt(a, f)) {
		bool live = (a >= kStackTop - 0x40000 && a < kStackTop + 0x1000) || (a >= kCmdBase && a < kCmdBase + kCmdSize) || _gs.at(a) || recordByte(a) || _scratch.count(a);
		if (!live)
			return f;
	}
	return v;
}

void Game::wr8(uint32_t a, uint32_t v) {
	static const char *tw = getenv("SHANNARA_TRACE_WR");
	if (tw && a == (uint32_t)strtoul(tw, NULL, 16))
		fprintf(stderr, "write %X = %X\n", a, v);
	if (a >= kStackTop - 0x40000 && a < kStackTop + 0x1000) {
		if (a < kStackTop)
			_stackMem[a - (kStackTop - 0x40000)] = (byte)v;
		return;
	}
	if (a >= kCmdBase && a < kCmdBase + kCmdSize) {
		cmdOut();
		_cmd[a - kCmdBase] = (byte)v;
		cmdIn();
		return;
	}
	if (byte *p = _gs.at(a)) {
		*p = (byte)v;
		return;
	}
	if (byte *p = recordByte(a)) {
		*p = (byte)v;
		return;
	}
	_scratch[a] = (byte)v;
}

uint32_t Game::newString(const std::string &s) {
	if (_strings.size() >= 4096)
		_strings.erase(_strings.begin(), _strings.begin() + 2048);
	_strings.push_back(s);
	return 0x80000000u | (uint32_t)(_strings.size() - 1);
}

uint32_t Game::load_string_(uint32_t eax, uint32_t, uint32_t) {
	if ((eax & 0xFF000000u) != 0xF0000000u)
		return eax;
	std::string s = str(eax);
	uint32_t at = 0x7C000000u + (_textRing++ % 64) * 512;
	for (size_t i = 0; i < s.size() && i < 510; i++)
		wr8(at + (uint32_t)i, (uint8_t)s[i]);
	wr8(at + (uint32_t)std::min<size_t>(s.size(), 510), 0);
	return at;
}

uint32_t Game::show_dialog_(uint32_t eax, uint32_t edx, uint32_t) {
	Dialog d;
	d.id = eax & 0xFFFF;
	d.flags = edx & 0xFFFF;
	if (cutRecording) {
		cutAdd(CutEvent::Dialog, "", (int)d.id, (int)d.flags);
		return 0;
	}
	if (inFight && combatHost) {          // spoken at once, as the original does
		combatHost->say(std::vector<Dialog>(1, d));
		return 0;
	}
	if (converse) {
		runConversation(d.id, d.flags);
		return 0;
	}
	queueDialog(d);
	if (getenv("SHANNARA_TRACE_DIALOG"))
		fprintf(stderr, "show_dialog %X flags %X\n", d.id, d.flags);
	return 0;
}

#ifdef SHANNARA_GEN_HANDLERS
uint32_t dispatch_by_address(Game &g, uint32_t addr, uint32_t eax, uint32_t edx, uint32_t ebx, uint32_t ecx, uint32_t argp);
#endif

// A conversation (show_dialog?, sub_26414). An id below 0x8000 is a line (the record at 0xBBA0E: speaker, text, what comes next), spoken only while bit 0 of
// its flag byte (0xBACC2) is set; bit 1 marks what has been said. From 0x8000 on it is a menu of topics (0xC1FA8: count, first entry, what to call with the
// choice); an entry (0xC0DE0) is a text and what comes next, its flags are at 0xC09D2. The conversation ends at 0xFFFF.
void Game::runConversation(uint32_t id, uint32_t speaker) {
	std::vector<Dialog> lines;                     // spoken since the last menu
	for (int guard = 0; guard < 200 && id != 0xFFFF; guard++) {
		if (id < 0x8000) {
			if (id >= rd16(0xC09D0))
				break;
			if (rd8(0xBACC2 + id) & 1) {
				wr8(0xBACC2 + id, rd8(0xBACC2 + id) | 2);
				Dialog d;
				d.id = id;
				d.flags = speaker;
				d.single = true;
				queueDialog(d);
				lines.push_back(_dialogs.back());
				if (getenv("SHANNARA_TRACE_DIALOG"))
					fprintf(stderr, "show_dialog %X flags %X\n", d.id, d.flags);
			}
			id = nextDialog(rd16(0xBBA0E + 6 * id + 4));
			continue;
		}
		const uint32_t menu = id - 0x8000;
		if (menu >= rd16(0xC252A))
			break;
		const uint32_t rec = 0xC1FA8 + 5 * menu;
		const uint32_t count = rd8(rec), first = rd16(rec + 1), call = rd16(rec + 3);
		std::vector<Topic> topics;
		std::vector<uint32_t> entries;
		for (uint32_t i = 0; i < count; i++) {
			const uint8_t flags = rd8(0xC09D2 + first + i);
			if (!(flags & 1))
				continue;
			const uint32_t entry = 0xC0DE0 + 4 * (first + i);
			Topic t;
			t.text = str(rd32(0xB66F0 + 4 * (uint32_t)rd16(entry)));
			t.said = (flags & 2) != 0;
			topics.push_back(t);
			entries.push_back(i);
		}
		if (topics.empty())
			break;
		int k = converse(lines, topics);
		for (size_t i = 0; i < lines.size() && !_dialogs.empty(); i++)
			_dialogs.pop_back();                       // (the front end has shown them)
		lines.clear();
		conversed = true;
		if (k < 0 || k >= (int)topics.size())
			k = (int)topics.size() - 1;
		const uint32_t i = entries[(size_t)k];
		wr8(0xC09D2 + first + i, rd8(0xC09D2 + first + i) | 2);
#ifdef SHANNARA_GEN_HANDLERS
		if (call) {
			const uint32_t save = sp;
			sp -= 512;
			dispatch_by_address(*this, rd32(0xC1E14 + 4 * call), id, i, 0, 0, sp + 256);
			sp = save;
		}
#else
		(void)call;
#endif
		id = nextDialog(rd16(0xC0DE0 + 4 * (first + i) + 2));
	}
}

// sub_25C6C: what comes next; from 0xC000 on a function of the game decides.
uint32_t Game::nextDialog(uint32_t next) {
	if (next < 0xC000)
		return next;
	uint32_t r = 0xFFFF;
#ifdef SHANNARA_GEN_HANDLERS
	if (next < 0xC000u + rd16(0xBACC0)) {
		const uint32_t save = sp;
		sp -= 512;
		r = dispatch_by_address(*this, rd32(0x8AC5C + 4 * next), next, 0, 0, 0, sp + 256) & 0xFFFF;
		sp = save;
	}
#endif
	if (r >= rd16(0xC09D0) && (r < 0x8000 || r >= 0x8000u + rd16(0xC252A)))
		r = 0xFFFF;
	return r;
}

std::string Game::str(uint32_t v) {
	if (v == 0)
		return "(null)";
	if (v >= 0xF0000000u)
		return _messages.string((size_t)((v >> 16) & 0xFF), (size_t)(v & 0xFFFF));
	if ((v & 0xC0000000u) == 0x80000000u) {
		size_t i = v & 0x3FFFFFFFu;
		return i < _strings.size() ? _strings[i] : std::string("(null)");
	}
	std::string s;
	for (uint32_t i = 0; i < 1024; i++) {
		uint32_t b = rd8(v + i);
		if (!b)
			break;
		s += (char)b;
	}
	return s;
}

std::string Game::format(const std::string &fmt, uint32_t args) {
	std::string out;
	int n = 0;
	for (size_t i = 0; i < fmt.size(); i++) {
		if (fmt[i] != '%' || i + 1 >= fmt.size()) {
			out += fmt[i];
			continue;
		}
		size_t j = i + 1;
		while (j < fmt.size() && strchr("-+ #0123456789.l", fmt[j]))
			j++;
		if (j >= fmt.size())
			break;
		char c = fmt[j];
		if (c == '%')
			out += '%';
		else if (c == 's')
			out += str(rd32(args + 4 * n++));
		else if (c == 'c')
			out += (char)rd32(args + 4 * n++);
		else if (c == 'd' || c == 'i')
			out += num((int32_t)rd32(args + 4 * n++));
		else if (c == 'u')
			out += num((int32_t)rd32(args + 4 * n++));
		else
			n++;
		i = j;
	}
	return out;
}

uint32_t Game::print_obj(uint32_t s) {
	uint32_t flags = rd32(s);
	int obj = (int16_t)rd32(s + 4);
	std::string verb, text;
	const char *vp = NULL;
	if (flags & 0x40) {
		verb = str(rd32(s + 8));
		vp = verb.c_str();
	}
	std::string shown;
	bool ok = _text.printObj(flags, obj, vp, text, &shown);
	if (flags & 0x80) {             // print at once
		if (!shown.empty())
			_output.push_back(shown);
		return 0;
	}
	return ok ? newString(text) : 0;
}

uint32_t Game::wprintf(uint32_t, uint32_t s) {
	if (getenv("SHANNARA_TRACE_PRINT")) fprintf(stderr, "wprintf %X [%s]\n", rd32(s), format(str(rd32(s)), s + 4).c_str());
	std::string out;
	if (rd32(s) == 0xF00E000Bu) {
		// The one message the original prints without the argument for its %s (sub_62860: it shows whatever the stack holds): name the actor, as its neighbours do.
		out = str(rd32(s));
		std::string who;
		const size_t at = out.find("%s");
		if (at != std::string::npos && _text.printObj(1, (int16_t)rd16(0xCD92C), NULL, who, NULL))
			out.replace(at, 2, who);
	}
	else
		out = format(str(rd32(s)), s + 4);
	_output.push_back(out);
	return 0;
}

// sprintf(dest, format, args ...): the text goes to memory (a handler then prints it as a %s argument).
uint32_t Game::sprintf_(uint32_t s) {
	std::string out = format(str(rd32(s + 4)), s + 8);
	uint32_t dest = rd32(s);
	for (size_t i = 0; i < out.size(); i++)
		wr8(dest + (uint32_t)i, (byte)out[i]);
	wr8(dest + (uint32_t)out.size(), 0);
	return (uint32_t)out.size();
}

uint32_t Game::wputchar(uint32_t eax, uint32_t) {
	_output.push_back(std::string(1, (char)eax));
	return eax;
}

} // namespace Shannara
