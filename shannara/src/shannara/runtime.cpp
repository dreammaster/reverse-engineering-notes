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
	_dialogs.push_back(d);
	if (getenv("SHANNARA_TRACE_DIALOG"))
		fprintf(stderr, "show_dialog %X flags %X\n", d.id, d.flags);
	return 0;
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
	_output.push_back(format(str(rd32(s)), s + 4));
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
