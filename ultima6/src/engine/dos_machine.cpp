#include "engine/dos_machine.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <new>

namespace Ultima6 {

namespace {

const uint16_t BIOS_SEG = 0xF000;
const uint16_t IMAGE_SEG = 0x1000;
const uint16_t ARENA_TOP = 0xA000;
const uint16_t ENV_SEG = 0x0F00;
const uint16_t BDA = 0x40;
const uint16_t AFTER_TICK = 0x7000; // a stub address (a multiple of 8) where the routine of int 1Ch returns to

inline uint8_t lo(uint16_t v) {
	return (uint8_t)v;
}
inline uint8_t hi(uint16_t v) {
	return (uint8_t)(v >> 8);
}
inline void setAL(Cpu8086 &c, uint8_t v) {
	c.ax = (uint16_t)((c.ax & 0xFF00) | v);
}
inline void setAH(Cpu8086 &c, uint8_t v) {
	c.ax = (uint16_t)((c.ax & 0x00FF) | (v << 8));
}

std::string upper(std::string s) {
	for (char &ch : s)
		ch = (char)std::toupper((unsigned char)ch);
	return s;
}

} // namespace

DosMachine::DosMachine(const std::string &dir) : _dir(dir) {
	std::memset(_dac, 0, sizeof _dac);
	_unixTime = (uint32_t)std::time(nullptr);
	setupMachine();
}

void DosMachine::setupMachine() {
	Cpu8086 &c = _cpu;
	uint8_t *m = c.memory();
	// every vector goes to its stub in the BIOS segment: the host answers there (onStep)
	for (int v = 0; v < 256; ++v) {
		c.write16(0, (uint16_t)(v * 4), (uint16_t)(v * 8));
		c.write16(0, (uint16_t)(v * 4 + 2), BIOS_SEG);
		m[Cpu8086::linear(BIOS_SEG, (uint16_t)(v * 8))] = 0xCF;
	}
	// the BIOS data area
	c.write16(BDA, 0x10, 0x0021);
	c.write16(BDA, 0x13, 640);
	m[Cpu8086::linear(BDA, 0x49)] = 3;
	c.write16(BDA, 0x4A, 80);
	c.write16(BDA, 0x63, 0x3D4);
	m[Cpu8086::linear(BDA, 0x84)] = 24;
	c.onStep = [this](const Cpu8086 &cpu) { onStep(const_cast<Cpu8086 &>(cpu)); };
	c.onIn = [this](uint16_t port, bool wide) { return in(port, wide); };
	c.onOut = [this](uint16_t port, uint16_t value, bool wide) { out(port, value, wide); };
	_handles.assign(5, Handle());
	for (int i = 0; i < 5; ++i) {
		_handles[i].open = true;
		_handles[i].std = true;
	}
}

void DosMachine::restart() {
	std::map<std::string, Bytes> files = std::move(_files);
	std::map<std::string, Bytes> cache = std::move(_cache);
	std::vector<std::string> log = std::move(openLog);
	std::string dir = _dir, fallback = _fallback;
	uint32_t unixTime = _unixTime;
	uint64_t steps = _totalSteps;
	auto opl = onOplWrite;
	this->~DosMachine();
	new (this) DosMachine(dir);
	_files = std::move(files);
	_cache = std::move(cache);
	openLog = std::move(log);
	_fallback = fallback;
	_unixTime = unixTime;
	_totalSteps = steps;
	onOplWrite = opl;
}

bool DosMachine::load(const std::string &exe, const std::string &tail) {
	Bytes raw;
	if (!readFile(joinPath(_dir, exe), raw) || raw.size() < 0x1C || raw[0] != 'M' || raw[1] != 'Z')
		return false;
	auto w = [&](size_t o) { return (uint32_t)(raw[o] | (raw[o + 1] << 8)); };
	size_t header = w(8) * 16, relocs = w(6), table = w(0x18);
	size_t total = w(2) == 0 ? (size_t)w(4) * 512 : ((size_t)w(4) - 1) * 512 + w(2);
	if (header >= raw.size() || total > raw.size() || total <= header)
		return false;
	size_t size = total - header;
	Cpu8086 &c = _cpu;
	if (Cpu8086::linear(IMAGE_SEG, 0) + size > 0xA0000)
		return false;
	std::memcpy(c.memory() + Cpu8086::linear(IMAGE_SEG, 0), &raw[header], size);
	for (size_t i = 0; i < relocs; ++i) {
		size_t at = table + 4 * i;
		if (at + 4 > raw.size())
			return false;
		uint16_t off = (uint16_t)w(at), seg = (uint16_t)w(at + 2);
		uint16_t v = c.read16((uint16_t)(seg + IMAGE_SEG), off);
		c.write16((uint16_t)(seg + IMAGE_SEG), off, (uint16_t)(v + IMAGE_SEG));
	}
	// the program segment prefix and the environment
	uint8_t *m = c.memory();
	std::memset(m + Cpu8086::linear(_pspSeg, 0), 0, 256);
	c.write8(_pspSeg, 0, 0xCD);
	c.write8(_pspSeg, 1, 0x20);
	c.write16(_pspSeg, 2, ARENA_TOP);
	c.write16(_pspSeg, 0x2C, ENV_SEG);
	for (int i = 0; i < 20; ++i)
		c.write8(_pspSeg, (uint16_t)(0x18 + i), i < 5 ? (uint8_t)i : 0xFF);
	c.write16(_pspSeg, 0x32, 20);
	c.write16(_pspSeg, 0x34, 0x18);
	c.write16(_pspSeg, 0x36, _pspSeg);
	std::string t = tail.size() > 126 ? tail.substr(0, 126) : tail;
	c.write8(_pspSeg, 0x80, (uint8_t)t.size());
	for (size_t i = 0; i < t.size(); ++i)
		c.write8(_pspSeg, (uint16_t)(0x81 + i), (uint8_t)t[i]);
	c.write8(_pspSeg, (uint16_t)(0x81 + t.size()), 13);
	std::string env = std::string("COMSPEC=C:\\COMMAND.COM") + '\0' + "PATH=C:\\" + '\0' + '\0';
	uint16_t at = 0;
	for (char ch : env)
		c.write8(ENV_SEG, at++, (uint8_t)ch);
	c.write16(ENV_SEG, at, 1);
	at = (uint16_t)(at + 2);
	std::string name = "C:\\" + upper(exe); // (the overlay manager of Borland programs opens its own file by this name)
	for (char ch : name)
		c.write8(ENV_SEG, at++, (uint8_t)ch);
	c.write8(ENV_SEG, at, 0);
	// memory: the program has it all until it gives some back (DOS does that for maxalloc 0xFFFF)
	_arena.clear();
	_arena.push_back({_pspSeg, (uint16_t)(ARENA_TOP - _pspSeg), true});
	// registers as DOS starts the program
	c.ds = c.es = _pspSeg;
	c.ss = (uint16_t)(w(0xE) + IMAGE_SEG);
	c.sp = (uint16_t)w(0x10);
	c.cs = (uint16_t)(w(0x16) + IMAGE_SEG);
	c.ip = (uint16_t)w(0x14);
	c.ax = c.bx = c.cx = c.dx = c.si = c.di = c.bp = 0;
	c.ifl = true;
	_dtaSeg = _pspSeg;
	_dtaOff = 0x80;
	_finished = false;
	_error.clear();
	_nextTimer = clockMs() + 54.9254;
	return true;
}

void DosMachine::fail(const std::string &why) {
	if (_error.empty())
		_error = why;
	_finished = true;
	_cpu.stopRequested = true;
}

// ----------------------------------------------------------------------------------------------------------------------------------------------------------
// the clock and the interrupts

void DosMachine::run(double ms) {
	if (_finished)
		return;
	Cpu8086 &c = _cpu;
	double until = clockMs() + ms;
	const uint64_t CHUNK = 250;
	while (!_finished && clockMs() < until) {
		_blocked = false;
		bool ok = c.run(0xFFFFFFFFu, CHUNK);
		_totalSteps += c.steps();
		if (!ok) {
			const char *e = c.error();
			if (!e || std::strcmp(e, "step limit") != 0) {
				char buf[96];
				std::snprintf(buf, sizeof buf, "%s at %04X:%04X", e ? e : "stopped", c.cs, c.ip);
				fail(buf);
				break;
			}
		}
		if (_blocked)
			_totalSteps += CHUNK; // a wait for a key: the time goes by
		deliverTimer();
		while (!_irqKeys.empty() && c.ifl && c.read16(0, 9 * 4 + 2) != BIOS_SEG) {
			IrqKey k = _irqKeys.front();
			_irqKeys.pop_front();
			_lastScan = k.scan;
			c.interrupt(9);
			break;
		}
	}
}

void DosMachine::deliverTimer() {
	double period = (_pitDivisor ? _pitDivisor : 65536) / 1193.182;
	if (clockMs() < _nextTimer)
		return;
	if (!_cpu.ifl) {
		if (clockMs() > _nextTimer + 4 * period)
			_nextTimer = clockMs();
		return;
	}
	_nextTimer += period;
	if (_nextTimer < clockMs())
		_nextTimer = clockMs() + period;
	_cpu.interrupt(8);
}

void DosMachine::keyPress(uint8_t ascii, uint8_t scan) {
	if (_cpu.read16(0, 9 * 4 + 2) == BIOS_SEG) {
		_keys.push_back((uint16_t)((scan << 8) | ascii));
		if (_keys.size() > 15)
			_keys.pop_front();
	} else {
		_irqKeys.push_back({scan, ascii});
		_irqKeys.push_back({(uint8_t)(scan | 0x80), ascii});
	}
}

void DosMachine::mouse(int x, int y, int buttons) {
	_mouseX = std::max(0, std::min(319, x));
	_mouseY = std::max(0, std::min(199, y));
	_mouseButtons = buttons;
}

uint16_t DosMachine::keyWord(bool remove) {
	if (_keys.empty())
		return 0;
	uint16_t k = _keys.front();
	if (remove)
		_keys.pop_front();
	return k;
}

// ----------------------------------------------------------------------------------------------------------------------------------------------------------
// the stubs

void DosMachine::onStep(Cpu8086 &c) {
	while (c.cs == BIOS_SEG && !_finished) {
		bios(c.ip / 8, c);
		if (c.stopRequested)
			return;
	}
}

void DosMachine::setCarry(Cpu8086 &c, bool carry) {
	uint16_t f = c.read16(c.ss, (uint16_t)(c.sp + 4));
	f = (uint16_t)((f & ~1) | (carry ? 1 : 0));
	c.write16(c.ss, (uint16_t)(c.sp + 4), f);
}

// the return of an interrupt service: the caller's flags come back, as the service changed them in the stacked word
void DosMachine::iretKeep(Cpu8086 &c) {
	c.ip = c.pop16();
	c.cs = c.pop16();
	c.setFlags(c.pop16());
}

void DosMachine::iretWith(Cpu8086 &c, bool carry) {
	setCarry(c, carry);
	iretKeep(c);
}

void DosMachine::block(Cpu8086 &c) {
	_blocked = true;
	c.stopRequested = true;
}

void DosMachine::bios(int vec, Cpu8086 &c) {
	switch (vec) {
	case 0x08: { // the timer: one more tick of the clock of the BIOS data area
		uint32_t t = (uint32_t)(c.read16(BDA, 0x6C) | (c.read16(BDA, 0x6E) << 16)) + 1;
		if (t >= 0x1800B0) {
			t = 0;
			c.write8(BDA, 0x70, 1);
		}
		c.write16(BDA, 0x6C, (uint16_t)t);
		c.write16(BDA, 0x6E, (uint16_t)(t >> 16));
		// then int 1Ch, the user's tick: its routine returns to the stub that ends the interrupt
		c.ip = AFTER_TICK;
		c.interrupt(0x1C);
		return;
	}
	case AFTER_TICK / 8:
		iretKeep(c);
		return;
	case 0x09: // the keyboard: a program that takes the vector over and calls this one gets nothing more than the end of the interrupt
		iretKeep(c);
		return;
	case 0x10:
		video(c);
		return;
	case 0x11:
		c.ax = c.read16(BDA, 0x10);
		iretKeep(c);
		return;
	case 0x12:
		c.ax = 640;
		iretKeep(c);
		return;
	case 0x16:
		keyboard(c);
		return;
	case 0x1A:
		clockService(c);
		return;
	case 0x20:
		_finished = true;
		_exitCode = 0;
		c.stopRequested = true;
		return;
	case 0x21:
		dos(c);
		return;
	case 0x23: // control-C and the critical error: nothing
	case 0x24:
	case 0x1B:
	case 0x1C:
	case 0x28:
	case 0x2F:
		iretKeep(c);
		return;
	case 0x33:
		mouseService(c);
		return;
	default: {
		char buf[64];
		std::snprintf(buf, sizeof buf, "interrupt %02Xh (ax %04X)", vec, c.ax);
		fail(buf);
		return;
	}
	}
}

void DosMachine::clockService(Cpu8086 &c) {
	switch (hi(c.ax)) {
	case 0: {
		uint32_t t = (uint32_t)(c.read16(BDA, 0x6C) | (c.read16(BDA, 0x6E) << 16));
		c.dx = (uint16_t)t;
		c.cx = (uint16_t)(t >> 16);
		setAL(c, c.read8(BDA, 0x70));
		c.write8(BDA, 0x70, 0);
		break;
	}
	case 2: {
		std::time_t now = (std::time_t)(_unixTime + (uint32_t)(clockMs() / 1000));
		std::tm *tm = std::localtime(&now);
		auto bcd = [](int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); };
		c.cx = (uint16_t)((bcd(tm->tm_hour) << 8) | bcd(tm->tm_min));
		c.dx = (uint16_t)(bcd(tm->tm_sec) << 8);
		setCarry(c, false);
		break;
	}
	default:
		break;
	}
	iretKeep(c);
}

void DosMachine::keyboard(Cpu8086 &c) {
	switch (hi(c.ax)) {
	case 0x00:
	case 0x10:
		if (_keys.empty()) {
			block(c);
			return;
		}
		c.ax = keyWord(true);
		break;
	case 0x01:
	case 0x11: {
		uint16_t f = c.read16(c.ss, (uint16_t)(c.sp + 4));
		if (_keys.empty()) {
			f |= 0x40;
		} else {
			f &= ~0x40;
			c.ax = keyWord(false);
		}
		c.write16(c.ss, (uint16_t)(c.sp + 4), f);
		break;
	}
	case 0x02:
	case 0x12:
		setAL(c, 0);
		break;
	default:
		break;
	}
	iretKeep(c);
}

void DosMachine::mouseService(Cpu8086 &c) {
	switch (c.ax) {
	case 0x00:
		c.ax = 0xFFFF;
		c.bx = 2;
		_mouseHidden = 1;
		break;
	case 0x01:
		--_mouseHidden;
		break;
	case 0x02:
		++_mouseHidden;
		break;
	case 0x03:
		c.bx = (uint16_t)_mouseButtons;
		c.cx = (uint16_t)(_videoMode == 0x13 ? _mouseX * 2 : _mouseX);
		c.dx = (uint16_t)_mouseY;
		break;
	case 0x04:
		_mouseX = _videoMode == 0x13 ? c.cx / 2 : c.cx;
		_mouseY = c.dx;
		break;
	case 0x07:
		_mouseMinX = (int16_t)c.cx;
		_mouseMaxX = (int16_t)c.dx;
		break;
	case 0x08:
		_mouseMinY = (int16_t)c.cx;
		_mouseMaxY = (int16_t)c.dx;
		break;
	case 0x0B:
		c.cx = c.dx = 0;
		break;
	default:
		break; // the other settings (shape, speed, handlers) are of no interest
	}
	iretKeep(c);
}

void DosMachine::video(Cpu8086 &c) {
	uint8_t *m = c.memory();
	switch (hi(c.ax)) {
	case 0x00: {
		_videoMode = lo(c.ax) & 0x7F;
		if (!(lo(c.ax) & 0x80)) {
			if (_videoMode == 0x13)
				std::memset(m + 0xA0000, 0, 64000);
			else if (_videoMode == 3 || _videoMode == 1)
				for (int i = 0; i < 2000; ++i)
					c.write16(0xB800, (uint16_t)(2 * i), 0x0720);
		}
		m[Cpu8086::linear(BDA, 0x49)] = (uint8_t)_videoMode;
		c.write16(BDA, 0x4A, _videoMode == 0x13 ? 40 : 80);
		break;
	}
	case 0x0F:
		setAL(c, (uint8_t)_videoMode);
		setAH(c, _videoMode == 0x13 ? 40 : 80);
		c.bx = (uint16_t)(c.bx & 0xFF);
		break;
	case 0x01:
	case 0x02:
	case 0x05:
	case 0x06:
	case 0x07:
	case 0x09:
	case 0x0A:
	case 0x0B:
	case 0x0C:
	case 0x0E:
		break;
	case 0x03:
		c.cx = 0x0607;
		c.dx = 0;
		break;
	case 0x08:
		c.ax = 0x0720;
		break;
	case 0x10:
		switch (lo(c.ax)) {
		case 0x10: // one register
			_dac[c.bx & 255][0] = hi(c.dx) & 63;
			_dac[c.bx & 255][1] = hi(c.cx) & 63;
			_dac[c.bx & 255][2] = lo(c.cx) & 63;
			break;
		case 0x12: // a block of registers: es:dx = (red, green, blue) * cx
			for (int i = 0; i < c.cx; ++i)
				for (int k = 0; k < 3; ++k)
					_dac[(c.bx + i) & 255][k] = c.read8(c.es, (uint16_t)(c.dx + 3 * i + k)) & 63;
			break;
		case 0x15:
			c.dx = (uint16_t)((_dac[c.bx & 255][0] << 8) | (c.dx & 0xFF));
			c.cx = (uint16_t)((_dac[c.bx & 255][1] << 8) | _dac[c.bx & 255][2]);
			break;
		case 0x17:
			for (int i = 0; i < c.cx; ++i)
				for (int k = 0; k < 3; ++k)
					c.write8(c.es, (uint16_t)(c.dx + 3 * i + k), _dac[(c.bx + i) & 255][k]);
			break;
		default:
			break;
		}
		break;
	case 0x1A:
		setAL(c, 0x1A);
		c.bx = 0x0008;
		break;
	case 0x11: // the character generator: the size of the cell and the rows
		if (lo(c.ax) == 0x30) {
			c.cx = 16;
			c.dx = (uint16_t)((c.dx & 0xFF00) | 24);
			c.es = BIOS_SEG;
			c.bp = 0x7000;
		}
		break;
	case 0x12:
		if (lo(c.bx) == 0x10) {
			c.bx = 0x0003;
			c.cx = 0;
		}
		break;
	case 0x4F:
		c.ax = 0x014F;
		break;
	default: {
		char buf[64];
		std::snprintf(buf, sizeof buf, "int 10h ax %04X", c.ax);
		fail(buf);
		return;
	}
	}
	iretKeep(c);
}

// ----------------------------------------------------------------------------------------------------------------------------------------------------------
// DOS

std::string DosMachine::path(const Cpu8086 &c, uint16_t seg, uint16_t off) const {
	std::string s;
	for (int i = 0; i < 260; ++i) {
		uint8_t ch = c.read8(seg, (uint16_t)(off + i));
		if (!ch)
			break;
		s += (char)ch;
	}
	for (char &ch : s)
		if (ch == '\\')
			ch = '/';
	if (s.size() >= 2 && s[1] == ':')
		s = s.substr(2);
	while (!s.empty() && s[0] == '/')
		s.erase(0, 1);
	while (s.compare(0, 2, "./") == 0)
		s.erase(0, 2);
	return upper(s);
}

bool DosMachine::fileData(const std::string &name, Bytes *&data, bool forWrite) {
	auto it = _files.find(name);
	if (it != _files.end()) {
		data = &it->second;
		return true;
	}
	auto ct = _cache.find(name);
	if (ct == _cache.end()) {
		Bytes raw;
		if (!readFile(joinPath(_dir, name), raw)) {
			size_t slash = name.rfind('/');
			if (_fallback.empty() || (!readFile(joinPath(_fallback, name), raw) && (slash == std::string::npos || !readFile(joinPath(_fallback, name.substr(slash + 1)), raw))))
				return false;
		}
		ct = _cache.insert(std::make_pair(name, raw)).first;
	}
	if (forWrite) { // the disk is not changed: the program's version lives in memory from now on
		data = &(_files[name] = ct->second);
		return true;
	}
	data = &ct->second;
	return true;
}

int DosMachine::newHandle() {
	for (size_t i = 5; i < _handles.size(); ++i)
		if (!_handles[i].open)
			return (int)i;
	_handles.push_back(Handle());
	return (int)_handles.size() - 1;
}

uint16_t DosMachine::allocate(uint16_t paragraphs, uint16_t &largest) {
	largest = 0;
	for (size_t i = 0; i < _arena.size(); ++i) {
		if (_arena[i].used)
			continue;
		largest = std::max(largest, _arena[i].size);
		if (_arena[i].size >= paragraphs) {
			uint16_t seg = _arena[i].seg;
			if (_arena[i].size > paragraphs) {
				Block rest = {(uint16_t)(seg + paragraphs), (uint16_t)(_arena[i].size - paragraphs), false};
				_arena[i].size = paragraphs;
				_arena.insert(_arena.begin() + i + 1, rest);
			}
			_arena[i].used = true;
			return seg;
		}
	}
	return 0;
}

bool DosMachine::freeBlock(uint16_t seg) {
	for (size_t i = 0; i < _arena.size(); ++i)
		if (_arena[i].seg == seg && _arena[i].used) {
			_arena[i].used = false;
			// join with free neighbours
			for (size_t j = 0; j + 1 < _arena.size();) {
				if (!_arena[j].used && !_arena[j + 1].used) {
					_arena[j].size = (uint16_t)(_arena[j].size + _arena[j + 1].size);
					_arena.erase(_arena.begin() + j + 1);
				} else {
					++j;
				}
			}
			return true;
		}
	return false;
}

bool DosMachine::resize(uint16_t seg, uint16_t paragraphs, uint16_t &largest) {
	for (size_t i = 0; i < _arena.size(); ++i) {
		if (_arena[i].seg != seg || !_arena[i].used)
			continue;
		uint16_t have = _arena[i].size;
		if (paragraphs <= have) {
			if (paragraphs < have) {
				Block rest = {(uint16_t)(seg + paragraphs), (uint16_t)(have - paragraphs), false};
				_arena[i].size = paragraphs;
				_arena.insert(_arena.begin() + i + 1, rest);
				// join the rest with a free block behind it
				if (i + 2 < _arena.size() && !_arena[i + 2].used) {
					_arena[i + 1].size = (uint16_t)(_arena[i + 1].size + _arena[i + 2].size);
					_arena.erase(_arena.begin() + i + 2);
				}
			}
			return true;
		}
		uint16_t room = have;
		if (i + 1 < _arena.size() && !_arena[i + 1].used)
			room = (uint16_t)(room + _arena[i + 1].size);
		largest = room;
		if (room < paragraphs)
			return false;
		uint16_t extra = (uint16_t)(paragraphs - have);
		_arena[i + 1].seg = (uint16_t)(_arena[i + 1].seg + extra);
		_arena[i + 1].size = (uint16_t)(_arena[i + 1].size - extra);
		_arena[i].size = paragraphs;
		if (_arena[i + 1].size == 0)
			_arena.erase(_arena.begin() + i + 1);
		return true;
	}
	largest = 0;
	return false;
}

void DosMachine::dos(Cpu8086 &c) {
	uint8_t ah = hi(c.ax), al = lo(c.ax);
	auto err = [&](uint16_t code) {
		c.ax = code;
		iretWith(c, true);
	};
	switch (ah) {
	case 0x00:
		_finished = true;
		c.stopRequested = true;
		return;
	case 0x01: // keyboard input with echo
	case 0x07:
	case 0x08: {
		if (_extWaiting) {
			setAL(c, _extPending);
			_extWaiting = false;
			break;
		}
		if (_keys.empty()) {
			block(c);
			return;
		}
		uint16_t k = keyWord(true);
		if (lo(k) == 0) {
			_extWaiting = true;
			_extPending = hi(k);
		}
		setAL(c, lo(k));
		break;
	}
	case 0x02:
		_console += (char)lo(c.dx);
		break;
	case 0x06:
		if (lo(c.dx) == 0xFF) {
			uint16_t f = c.read16(c.ss, (uint16_t)(c.sp + 4));
			if (_keys.empty() && !_extWaiting) {
				f |= 0x40;
				setAL(c, 0);
			} else {
				f &= ~0x40;
				if (_extWaiting) {
					setAL(c, _extPending);
					_extWaiting = false;
				} else {
					uint16_t k = keyWord(true);
					if (lo(k) == 0) {
						_extWaiting = true;
						_extPending = hi(k);
					}
					setAL(c, lo(k));
				}
			}
			c.write16(c.ss, (uint16_t)(c.sp + 4), f);
		} else {
			_console += (char)lo(c.dx);
		}
		break;
	case 0x09:
		for (int i = 0; i < 4096; ++i) {
			char ch = (char)c.read8(c.ds, (uint16_t)(c.dx + i));
			if (ch == '$')
				break;
			_console += ch;
		}
		break;
	case 0x0B:
		setAL(c, _keys.empty() && !_extWaiting ? 0 : 0xFF);
		break;
	case 0x0C:
		_keys.clear();
		_extWaiting = false;
		if (al == 1 || al == 6 || al == 7 || al == 8) {
			setAH(c, al);
			c.ip = (uint16_t)c.ip; // run the function asked for
			dos(c);
			return;
		}
		break;
	case 0x0E:
		setAL(c, 3);
		break;
	case 0x19:
		setAL(c, 2);
		break;
	case 0x1A:
		_dtaSeg = c.ds;
		_dtaOff = c.dx;
		break;
	case 0x25:
		c.write16(0, (uint16_t)(al * 4), c.dx);
		c.write16(0, (uint16_t)(al * 4 + 2), c.ds);
		break;
	case 0x29: { // parse a file name into an FCB: ds:si the text, es:di the control block
		uint16_t si = c.si;
		auto peek = [&](uint16_t at) { return (char)c.read8(c.ds, at); };
		if (al & 1)
			while (peek(si) == ' ' || peek(si) == '\t')
				++si;
		uint8_t drive = 0;
		if (peek((uint16_t)(si + 1)) == ':') {
			drive = (uint8_t)(std::toupper((unsigned char)peek(si)) - 'A' + 1);
			si = (uint16_t)(si + 2);
		}
		c.write8(c.es, c.di, drive);
		bool wild = false;
		for (int part = 0; part < 2; ++part) {
			int width = part == 0 ? 8 : 3;
			uint16_t at = (uint16_t)(c.di + 1 + (part == 0 ? 0 : 8));
			for (int i = 0; i < width; ++i)
				c.write8(c.es, (uint16_t)(at + i), ' ');
			if (part == 1) {
				if (peek(si) != '.')
					break;
				++si;
			}
			int n = 0;
			for (;;) {
				char ch = peek(si);
				if (!ch || ch == '.' || ch == '\\' || ch == '/' || ch == ' ' || ch == ':' || ch == ',' || ch == ';' || ch == '=' || ch == '+' || ch == '<' || ch == '>' || ch == '|' || ch == '"' || ch == '[' || ch == ']' || ch == 13)
					break;
				if (n < width) {
					if (ch == '*') {
						wild = true;
						for (; n < width; ++n)
							c.write8(c.es, (uint16_t)(at + n), '?');
					} else {
						if (ch == '?')
							wild = true;
						c.write8(c.es, (uint16_t)(at + n), (uint8_t)std::toupper((unsigned char)ch));
						++n;
					}
				}
				++si;
			}
		}
		c.si = si;
		setAL(c, wild ? 1 : 0);
		break;
	}
	case 0x2A: {
		std::time_t now = (std::time_t)(_unixTime + (uint32_t)(clockMs() / 1000));
		std::tm *tm = std::localtime(&now);
		c.cx = (uint16_t)(tm->tm_year + 1900);
		c.dx = (uint16_t)(((tm->tm_mon + 1) << 8) | tm->tm_mday);
		setAL(c, (uint8_t)tm->tm_wday);
		break;
	}
	case 0x2C: {
		double t = clockMs();
		std::time_t now = (std::time_t)(_unixTime + (uint32_t)(t / 1000));
		std::tm *tm = std::localtime(&now);
		c.cx = (uint16_t)((tm->tm_hour << 8) | tm->tm_min);
		c.dx = (uint16_t)((tm->tm_sec << 8) | (uint8_t)((int)(t / 10) % 100));
		break;
	}
	case 0x2F:
		c.es = _dtaSeg;
		c.bx = _dtaOff;
		break;
	case 0x30:
		c.ax = 0x0005;
		c.bx = 0;
		c.cx = 0;
		break;
	case 0x33:
		if (al == 0)
			c.dx = (uint16_t)(c.dx & 0xFF00);
		else if (al == 5)
			c.dx = 3;
		break;
	case 0x35:
		c.bx = c.read16(0, (uint16_t)(al * 4));
		c.es = c.read16(0, (uint16_t)(al * 4 + 2));
		break;
	case 0x3B:
		break;
	case 0x3C: { // create
		std::string name = path(c, c.ds, c.dx);
		int h = newHandle();
		_files[name].clear();
		_handles[h].open = true;
		_handles[h].std = false;
		_handles[h].name = name;
		_handles[h].writable = true;
		_handles[h].pos = 0;
		c.ax = (uint16_t)h;
		iretWith(c, false);
		return;
	}
	case 0x3D: { // open
		std::string name = path(c, c.ds, c.dx);
		Bytes *data;
		bool writable = (al & 3) != 0;
		openLog.push_back(name);
		if (!fileData(name, data, false)) {
			openLog.back() += " (missing)";
			err(2);
			return;
		}
		int h = newHandle();
		_handles[h].open = true;
		_handles[h].std = false;
		_handles[h].name = name;
		_handles[h].writable = writable;
		_handles[h].pos = 0;
		c.ax = (uint16_t)h;
		iretWith(c, false);
		return;
	}
	case 0x3E:
		if (c.bx >= _handles.size() || !_handles[c.bx].open) {
			err(6);
			return;
		}
		if (c.bx >= 5)
			_handles[c.bx].open = false;
		iretWith(c, false);
		return;
	case 0x3F: { // read
		if (c.bx >= _handles.size() || !_handles[c.bx].open) {
			err(6);
			return;
		}
		Handle &h = _handles[c.bx];
		if (h.std) {
			c.ax = 0;
			iretWith(c, false);
			return;
		}
		Bytes *data;
		if (!fileData(h.name, data, false)) {
			err(5);
			return;
		}
		size_t n = 0;
		while (n < c.cx && h.pos < data->size()) {
			c.write8(c.ds, (uint16_t)(c.dx + n), (*data)[h.pos]);
			++n;
			++h.pos;
		}
		c.ax = (uint16_t)n;
		iretWith(c, false);
		return;
	}
	case 0x40: { // write
		if (c.bx >= _handles.size() || !_handles[c.bx].open) {
			err(6);
			return;
		}
		Handle &h = _handles[c.bx];
		if (h.std) {
			if (c.bx == 1 || c.bx == 2)
				for (int i = 0; i < c.cx; ++i)
					_console += (char)c.read8(c.ds, (uint16_t)(c.dx + i));
			c.ax = c.cx;
			iretWith(c, false);
			return;
		}
		if (!h.writable) {
			err(5);
			return;
		}
		Bytes *copy;
		if (!fileData(h.name, copy, true)) { // the first write to a file of the disk: the program's version lives in memory from now on
			err(5);
			return;
		}
		Bytes &data = *copy;
		if (h.pos + c.cx > data.size())
			data.resize(h.pos + c.cx);
		for (int i = 0; i < c.cx; ++i)
			data[h.pos + i] = c.read8(c.ds, (uint16_t)(c.dx + i));
		h.pos += c.cx;
		c.ax = c.cx;
		iretWith(c, false);
		return;
	}
	case 0x41: {
		std::string name = path(c, c.ds, c.dx);
		_files.erase(name);
		break;
	}
	case 0x42: { // seek
		if (c.bx >= _handles.size() || !_handles[c.bx].open) {
			err(6);
			return;
		}
		Handle &h = _handles[c.bx];
		int32_t off = (int32_t)(((uint32_t)c.cx << 16) | c.dx);
		int64_t base = 0;
		if (al == 1) {
			base = (int64_t)h.pos;
		} else if (al == 2) {
			Bytes *data;
			base = fileData(h.name, data, false) ? (int64_t)data->size() : 0;
		}
		int64_t np = std::max<int64_t>(0, base + off);
		h.pos = (size_t)np;
		c.dx = (uint16_t)(np >> 16);
		c.ax = (uint16_t)np;
		iretWith(c, false);
		return;
	}
	case 0x43:
		if (al == 0)
			c.cx = 0x20;
		break;
	case 0x44:
		if (al == 0) { // device information of a handle: the standard handles are devices
			c.dx = c.bx < 5 ? 0x80D3 : 0x0002;
		}
		break;
	case 0x45: {
		if (c.bx >= _handles.size() || !_handles[c.bx].open) {
			err(6);
			return;
		}
		int h = newHandle();
		_handles[h] = _handles[c.bx];
		c.ax = (uint16_t)h;
		break;
	}
	case 0x47: // current directory
		c.write8(c.ds, c.si, 0);
		break;
	case 0x48: {
		uint16_t largest;
		uint16_t seg = allocate(c.bx, largest);
		if (!seg) {
			c.ax = 8;
			c.bx = largest;
			iretWith(c, true);
			return;
		}
		c.ax = seg;
		iretWith(c, false);
		return;
	}
	case 0x49:
		if (!freeBlock(c.es)) {
			err(9);
			return;
		}
		break;
	case 0x4A: {
		uint16_t largest;
		if (!resize(c.es, c.bx, largest)) {
			c.ax = 8;
			c.bx = largest;
			iretWith(c, true);
			return;
		}
		break;
	}
	case 0x4B: { // exec
		_execName = path(c, c.ds, c.dx);
		_execTail.clear();
		uint16_t pb = c.bx, ps = c.es;
		uint16_t toff = c.read16(ps, (uint16_t)(pb + 2)), tseg = c.read16(ps, (uint16_t)(pb + 4));
		int n = c.read8(tseg, toff);
		for (int i = 0; i < n; ++i)
			_execTail += (char)c.read8(tseg, (uint16_t)(toff + 1 + i));
		_finished = true;
		c.stopRequested = true;
		return;
	}
	case 0x4C:
		_exitCode = al;
		_finished = true;
		c.stopRequested = true;
		return;
	case 0x4E: // find first: the file is there or not
	case 0x4F: {
		if (ah == 0x4F) {
			err(18);
			return;
		}
		std::string name = path(c, c.ds, c.dx);
		Bytes *data;
		if (name.find('*') != std::string::npos || name.find('?') != std::string::npos || !fileData(name, data, false)) {
			err(2);
			return;
		}
		for (int i = 0; i < 0x2B; ++i)
			c.write8(_dtaSeg, (uint16_t)(_dtaOff + i), 0);
		c.write16(_dtaSeg, (uint16_t)(_dtaOff + 0x1A), (uint16_t)data->size());
		c.write16(_dtaSeg, (uint16_t)(_dtaOff + 0x1C), (uint16_t)(data->size() >> 16));
		{
			size_t slash = name.rfind('/');
			std::string base = slash == std::string::npos ? name : name.substr(slash + 1);
			for (size_t i = 0; i < base.size() && i < 12; ++i)
				c.write8(_dtaSeg, (uint16_t)(_dtaOff + 0x1E + i), (uint8_t)base[i]);
		}
		break;
	}
	case 0x56: {
		std::string from = path(c, c.ds, c.dx), to = path(c, c.es, c.di);
		Bytes *data;
		if (!fileData(from, data, false)) {
			err(2);
			return;
		}
		Bytes copy = *data;
		_files.erase(from);
		_files[to] = copy;
		break;
	}
	case 0x62:
		c.bx = _pspSeg;
		break;
	default: {
		char buf[64];
		std::snprintf(buf, sizeof buf, "int 21h ax %04X", c.ax);
		fail(buf);
		return;
	}
	}
	iretWith(c, false);
}

// ----------------------------------------------------------------------------------------------------------------------------------------------------------
// the ports

uint16_t DosMachine::in(uint16_t port, bool wide) {
	if (wide)
		return (uint16_t)(in(port, false) | (in((uint16_t)(port + 1), false) << 8));
	switch (port) {
	case 0x3C9: {
		uint8_t v = _dac[_dacRead & 255][_dacReadPhase];
		if (++_dacReadPhase == 3) {
			_dacReadPhase = 0;
			++_dacRead;
		}
		return v;
	}
	case 0x3DA: { // the status: bit 3 the vertical retrace (the last 1.2 ms of each 70th of a second), bit 0 the display's rest, which flickers
		double t = std::fmod(clockMs(), 1000.0 / 70.0);
		uint8_t v = t >= 1000.0 / 70.0 - 1.2 ? 0x09 : 0;
		if (!(v & 8))
			v |= (uint8_t)((_totalSteps / 16) & 1);
		return v;
	}
	case 0x40: {
		unsigned div = _pitDivisor ? _pitDivisor : 65536;
		uint16_t counter;
		if (_pitHaveLatch) {
			counter = _pitLatched;
		} else {
			uint64_t ticks = (uint64_t)(clockMs() * 1193.182);
			counter = (uint16_t)(div - (ticks % div));
		}
		uint8_t v = _pitReadHigh ? hi(counter) : lo(counter);
		if (_pitReadHigh)
			_pitHaveLatch = false;
		_pitReadHigh = !_pitReadHigh;
		return v;
	}
	case 0x60:
		return _lastScan;
	case 0x61:
		return _speaker;
	case 0x64:
		return 0;
	case 0x388: {
		// the AdLib's timers: a timer that was started reports its overflow after its period (timer 1 counts 80 microseconds, timer 2 320)
		uint8_t st = 0;
		for (int k = 0; k < 2; ++k)
			if (_oplTimerAt[k] >= 0 && clockMs() >= _oplTimerAt[k])
				st |= k == 0 ? 0xC0 : 0xA0;
		return (uint8_t)(st | _oplStatus);
	}
	default:
		return 0xFF;
	}
}

void DosMachine::out(uint16_t port, uint16_t value, bool wide) {
	if (wide) {
		out(port, (uint8_t)value, false);
		out((uint16_t)(port + 1), (uint8_t)(value >> 8), false);
		return;
	}
	uint8_t v = (uint8_t)value;
	switch (port) {
	case 0x3C7:
		_dacRead = v;
		_dacReadPhase = 0;
		break;
	case 0x3C8:
		_dacWrite = v;
		_dacPhase = 0;
		break;
	case 0x3C9:
		_dac[_dacWrite & 255][_dacPhase] = v & 63;
		if (++_dacPhase == 3) {
			_dacPhase = 0;
			++_dacWrite;
		}
		break;
	case 0x43:
		if (((v >> 6) & 3) == 0 && ((v >> 4) & 3) == 0) { // latch channel 0
			unsigned div = _pitDivisor ? _pitDivisor : 65536;
			uint64_t ticks = (uint64_t)(clockMs() * 1193.182);
			_pitLatched = (uint16_t)(div - (ticks % div));
			_pitHaveLatch = true;
			_pitReadHigh = false;
		} else if (((v >> 6) & 3) == 0) {
			_pitLatch = 0;
		}
		break;
	case 0x40:
		if (_pitLatch == 0) {
			_pitLow = v;
			_pitLatch = 1;
		} else {
			_pitDivisor = (unsigned)(_pitLow | (v << 8));
			_pitLatch = 0;
		}
		break;
	case 0x61:
		_speaker = v;
		break;
	case 0x388:
		_oplIndex = v;
		break;
	case 0x389:
		if (_oplIndex == 2 || _oplIndex == 3) {
			_oplTimerCount[_oplIndex - 2] = v;
		} else if (_oplIndex == 4) { // the timers' control: 0x80 resets the flags, 0x01 / 0x02 start timer 1 / 2
			if (v & 0x80) {
				_oplTimerAt[0] = _oplTimerAt[1] = -1;
			} else {
				if (v & 1)
					_oplTimerAt[0] = clockMs() + 0.08 * (256 - _oplTimerCount[0]);
				if (v & 2)
					_oplTimerAt[1] = clockMs() + 0.32 * (256 - _oplTimerCount[1]);
			}
		}
		if (onOplWrite)
			onOplWrite(_oplIndex, v);
		break;
	default:
		break;
	}
}

} // namespace Ultima6
