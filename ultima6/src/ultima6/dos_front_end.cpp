#include "ultima6/dos_front_end.h"

#include "files/lzw.h"
#include "engine/game_id.h"
#include "files/map_data.h"
#include "files/obj_block.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace Ultima6 {
namespace Ultima6 {

void OplSource::write(int reg, int value) {
	std::lock_guard<std::mutex> g(_lock);
	_pending.push_back(std::make_pair(reg, value));
	if (_pending.size() > 200000)
		_pending.erase(_pending.begin(), _pending.begin() + 100000);
}

void OplSource::render(int16_t *out, int count) {
	std::vector<std::pair<int, int>> todo;
	{
		std::lock_guard<std::mutex> g(_lock);
		todo.swap(_pending);
	}
	// the writes of the step are spread over the samples of this call, as they were spread over the time of the step
	size_t n = todo.size();
	int done = 0;
	for (size_t i = 0; i < n; ++i) {
		int upto = (int)((int64_t)count * (int64_t)(i + 1) / (int64_t)(n + 1));
		if (upto > done) {
			_chip.generate(out + done, upto - done);
			done = upto;
		}
		_chip.write(todo[i].first, todo[i].second);
	}
	if (count > done)
		_chip.generate(out + done, count - done);
}

Bytes DosFrontEnd::newGameObjlist(const std::string &dir) {
	Bytes lz, plain, objlist;
	if (readFile(joinPath(dir, "LZDNGBLK"), lz) && lzwDecompress(lz, 0, plain)) {
		size_t pos = 0;
		for (int level = 0; level < MapData::DUNGEON_LEVELS && pos + 2 <= plain.size(); ++level)
			pos += 2 + (size_t)get16(&plain[pos]) * 8;
		if (pos <= plain.size())
			objlist.assign(plain.begin() + pos, plain.end());
	}
	return objlist;
}

DosFrontEnd::DosFrontEnd(const std::string &dir, const Bytes &savedObjlist) : DosProgram(dir) {
	// the file the program reads and writes (savegame\objlist): the game in progress, or what the installer leaves for a new game (the tail of LZDNGBLK after the five dungeon blocks)
	Bytes objlist = savedObjlist;
	if (objlist.empty())
		objlist = newGameObjlist(dir);
	if (!objlist.empty())
		_machine.files()["SAVEGAME/OBJLIST"] = objlist;
	_ok = _machine.load("U.EXE");
}

DosSpinoffFrontEnd::DosSpinoffFrontEnd(const std::string &dir, const std::string &exe, const Bytes &savedObjlist) : DosProgram(dir) {
	_seed = savedObjlist;
	if (_seed.empty())
		readFile(joinPath(dir, "SAVEGAME/OBJLIST"), _seed);
	if (!savedObjlist.empty())
		_machine.files()["SAVEGAME/OBJLIST"] = savedObjlist;
	_ok = _machine.load(exe);
}

void DosSpinoffFrontEnd::onFinished() {
	auto it = _machine.files().find("SAVEGAME/OBJLIST");
	if (it != _machine.files().end() && it->second != _seed) {
		_objlist = it->second;
		_hasCharacter = true;
	}
}

DosSpinoffEnding::DosSpinoffEnding(const std::string &dir, const std::string &exe, const std::string &tail) : DosProgram(dir) {
	_ok = _machine.load(exe, tail);
}

std::string DosSpinoffEnding::savageTail(int days, int months, int years, char who) {
	char buf[64];
	std::snprintf(buf, sizeof buf, " D%02d B%02d Y%02d", days % 100, months % 100, years % 100);
	std::string tail = buf;
	if (who == 'A' || who == 'T')
		tail += std::string(" L") + who;
	return tail;
}

DosEnding::DosEnding(const std::string &dir, int years, int months, int days) : DosProgram(dir) {
	// the hardware string is what CONFIG.U6 holds (the program reads it again itself), then the three numbers as decimal text
	Bytes cfg;
	std::string config = "vma388";
	if (readFile(joinPath(dir, "CONFIG.U6"), cfg) && cfg.size() >= 6)
		config.assign((const char *)&cfg[0], 6);
	_ok = _machine.load("END.EXE", " " + config + " " + std::to_string(years) + " " + std::to_string(months) + " " + std::to_string(days));
}

void DosProgram::setTransferDir(const std::string &dir) {
	_machine.setFallbackDir(dir);
}

bool DosProgram::startNext() {
	if (!_chain || _machine.execName().empty() || !_machine.error().empty())
		return false;
	const std::string name = _machine.execName(), tail = _machine.execTail();
	_machine.restart();
	_ok = _machine.load(name, tail);
	_releaseAt = -1;
	return _ok;
}

static std::vector<std::string> saveFileNames() {
	std::vector<std::string> names = {"OBJLIST"};
	for (int row = 0; row < 8; ++row)
		for (int col = 0; col < 8; ++col)
			names.push_back(ObjBlock::surfaceFileName(col, row));
	for (int level = 1; level <= MapData::DUNGEON_LEVELS; ++level)
		names.push_back(ObjBlock::dungeonFileName(level));
	return names;
}

void DosProgram::seedSaves(const std::string &saveDir) {
	for (const std::string &n : saveFileNames()) {
		Bytes d;
		if (readFile(joinPath(saveDir, n), d))
			_machine.files()["SAVEGAME/" + n] = d;
	}
}

void DosProgram::writeSaves(const std::string &saveDir) const {
	for (const auto &kv : const_cast<DosProgram *>(this)->_machine.files())
		if (kv.first.compare(0, 9, "SAVEGAME/") == 0)
			writeFile(joinPath(saveDir, kv.first.substr(9)), kv.second);
	// the folder is a whole saved game: what the programs did not write is the game directory's own (the object blocks of a game just begun)
	for (const std::string &n : saveFileNames()) {
		Bytes have, d;
		if (!readFile(joinPath(saveDir, n), have) && readFile(joinPath(_dir, "SAVEGAME/" + n), d))
			writeFile(joinPath(saveDir, n), d);
	}
}

DosOriginalGame::DosOriginalGame(const std::string &dir, const std::string &saveDir) : DosProgram(dir) {
	seedSaves(saveDir);
	const GameId id = detectGame(dir);
	if (id == GameId::Ultima6 && !_machine.files().count("SAVEGAME/OBJLIST")) {
		Bytes objlist = DosFrontEnd::newGameObjlist(dir);
		if (!objlist.empty())
			_machine.files()["SAVEGAME/OBJLIST"] = objlist;
	}
	setChain(true);
	_ok = _machine.load(id == GameId::MartianDreams ? "MARTIAN.EXE" : id == GameId::SavageEmpire ? "SAVAGE.EXE" : "U.EXE");
}

void DosProgram::tick(unsigned ms) {
	if (_ok && _machine.finished())
		startNext();
	if (!_ok || _machine.finished()) {
		if (!_done) {
			_done = true;
			onFinished();
		}
		return;
	}
	if (_releaseAt >= 0 && _machine.clockMs() >= _releaseAt) { // a click lasts a little
		_machine.mouseButtons(0);
		_releaseAt = -1;
	}
	_machine.run(ms);
	if (_machine.finished() && !_done) {
		_done = true;
		onFinished();
	}
}

void DosFrontEnd::onFinished() {
	auto it = _machine.files().find("SAVEGAME/OBJLIST");
	if (it != _machine.files().end())
		_hasCharacter = characterOf(it->second, _character);
}

void DosProgram::render(Framebuffer &screen) const {
	screen.setPalette(_machine.palette());
	std::memcpy(screen.pixels(), _machine.vram(), Framebuffer::WIDTH * Framebuffer::HEIGHT);
}

bool DosProgram::keyCodes(int key, uint8_t &ascii, uint8_t &scan) {
	switch (key) {
	case KEY_ESC:
		ascii = 27;
		scan = 0x01;
		return true;
	case KEY_ENTER:
		ascii = 13;
		scan = 0x1C;
		return true;
	case KEY_BACKSPACE:
		ascii = 8;
		scan = 0x0E;
		return true;
	case KEY_SPACE:
		ascii = ' ';
		scan = 0x39;
		return true;
	case KEY_UP:
		ascii = 0;
		scan = 0x48;
		return true;
	case KEY_DOWN:
		ascii = 0;
		scan = 0x50;
		return true;
	case KEY_LEFT:
		ascii = 0;
		scan = 0x4B;
		return true;
	case KEY_RIGHT:
		ascii = 0;
		scan = 0x4D;
		return true;
	case KEY_HOME:
		ascii = 0;
		scan = 0x47;
		return true;
	case KEY_END:
		ascii = 0;
		scan = 0x4F;
		return true;
	case KEY_PGUP:
		ascii = 0;
		scan = 0x49;
		return true;
	case KEY_PGDN:
		ascii = 0;
		scan = 0x51;
		return true;
	default:
		break;
	}
	if (key >= KEY_ALT + 'A' && key <= KEY_ALT + 'Z') {
		static const uint8_t SCAN[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
		ascii = 0;
		scan = SCAN[key - KEY_ALT - 'A'];
		return true;
	}
	if (key >= KEY_F1 && key <= KEY_F10) {
		ascii = 0;
		scan = (uint8_t)(0x3B + key - KEY_F1);
		return true;
	}
	if (key >= 1 && key <= 26 && key != 8 && key != 9 && key != 13) { // control and a letter
		static const uint8_t SCAN[26] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32, 0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
		ascii = (uint8_t)key;
		scan = SCAN[key - 1];
		return true;
	}
	if (key == '\t') {
		ascii = 9;
		scan = 0x0F;
		return true;
	}
	if (key < 32 || key > 126)
		return false;
	static const char *const ROWS[] = {"1234567890-=", "qwertyuiop[]", "asdfghjkl;'", "zxcvbnm,./"};
	static const uint8_t FIRST[] = {0x02, 0x10, 0x1E, 0x2C};
	static const char *const SHIFTED[] = {"!@#$%^&*()_+", "QWERTYUIOP{}", "ASDFGHJKL:\"", "ZXCVBNM<>?"};
	for (int r = 0; r < 4; ++r) {
		const char *p = std::strchr(ROWS[r], key);
		if (!p)
			p = std::strchr(SHIFTED[r], key);
		if (p && *p) {
			const char *base = std::strchr(ROWS[r], key) ? ROWS[r] : SHIFTED[r];
			ascii = (uint8_t)key;
			scan = (uint8_t)(FIRST[r] + (p - base));
			return true;
		}
	}
	if (key == '`' || key == '~') {
		ascii = (uint8_t)key;
		scan = 0x29;
		return true;
	}
	if (key == '\\' || key == '|') {
		ascii = (uint8_t)key;
		scan = 0x2B;
		return true;
	}
	return false;
}

void DosProgram::handleKey(int key, int mouseX, int mouseY) {
	if (!_ok || _machine.finished())
		return;
	if (key == KEY_MOUSE_LEFT || key == KEY_MOUSE_RIGHT) {
		_machine.mouse(mouseX, mouseY, key == KEY_MOUSE_LEFT ? 1 : 2);
		_releaseAt = _machine.clockMs() + 120;
		return;
	}
	uint8_t ascii, scan;
	if (keyCodes(key, ascii, scan))
		_machine.keyPress(ascii, scan);
}

bool DosFrontEnd::characterOf(const Bytes &o, NewCharacter &c) {
	enum {
		OFF_STRENGTH = 0x901,
		OFF_DEXTERITY = 0xA01,
		OFF_INTELLIGENCE = 0xB01,
		OFF_EXP = 0xC02,
		OFF_HP = 0xE01,
		OFF_NAMES = 0xF00,
		OFF_LEVEL = 0xFF2,
		OFF_KARMA = 0x1BF9,
		OFF_GENDER = 0x1C71,
		OFF_PORTRAIT = 0x1C72
	};
	if (o.size() < NewCharacter::TEMPLATE_SIZE || o[OFF_PORTRAIT] == 0)
		return false;
	c.name.clear();
	for (int i = 0; i < NewCharacter::MAX_NAME + 1 && o[OFF_NAMES + i]; ++i)
		c.name += (char)o[OFF_NAMES + i];
	c.female = o[OFF_GENDER] != 0;
	c.portrait = o[OFF_PORTRAIT] - 1;
	c.stats.strength = o[OFF_STRENGTH];
	c.stats.dexterity = o[OFF_DEXTERITY];
	c.stats.intelligence = o[OFF_INTELLIGENCE];
	c.stats.karma = o[OFF_KARMA];
	c.experience = o[OFF_EXP] | (o[OFF_EXP + 1] << 8);
	c.hitPoints = o[OFF_HP];
	c.level = o[OFF_LEVEL];
	return true;
}

} // namespace Ultima6
} // namespace Ultima6
