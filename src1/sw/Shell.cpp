#include "sw/Shell.h"

#include "prog0/Prog0.h"
#include "prog1/Prog1.h"
#include "prog2/Prog2.h"
#include "prog3/Prog3.h"
#include "prog5/Prog5.h"
#include "prog6/Prog6.h"
#include "shared/GeneratedProgram.h"
#include "gen/Prog4Gen.h"
#include "gen/Prog5Gen.h"
#include "gen/Prog6Gen.h"
#include "gen/Prog7Gen.h"
#include "gen/Prog8Gen.h"
#include "gen/Prog9Gen.h"
#include "gen/Prog10Gen.h"
#include "gen/Prog11Gen.h"
#include "gen/Prog12Gen.h"
#include "gen/Prog13Gen.h"
#include "gen/Prog14Gen.h"
#include "gen/Prog15Gen.h"
#include "gen/Prog16Gen.h"
#include "gen/Prog17Gen.h"
#include "gen/Prog18Gen.h"

#include <stdio.h>
#include <string.h>

namespace Yendor1 {
namespace Sw {

namespace {

// SW.EXE's data segment starts 19A0h bytes into its load image
const uint32_t kSwDataBase = 0x19A0;

// DS offsets of the texts SW.EXE prints (the strings stay in the original executable)
const uint32_t kMessageA = 0x108E;        // 21 lines of the shareware message, shown at start-up
const uint32_t kMessageB = 0x14FC;        // 24 lines shown after the PROG16 cutscene

enum Program {
	kProg0 = 0, kProg1 = 1, kProg2 = 2, kProg3 = 3, kProg4 = 4, kProg5 = 5, kProg6 = 6, kProg10 = 10, kProg16 = 16, kProg17 = 17, kProg18 = 18
};

std::string join(const std::string &dir, const char *name) {
	if (dir.empty())
		return name;
	const char last = dir[dir.size() - 1];
	return dir + ((last == '/' || last == '\\') ? "" : "/") + name;
}

} // namespace

// ---------------------------------------------------------------------------------------------
// DefaultLauncher
// ---------------------------------------------------------------------------------------------

int DefaultLauncher::run(int program, Shared::Params &params, Shared::Runtime &rt) {
	const bool generated = program >= 4 && program != kProg5
		|| (program == kProg5 && (params.raw[0x02] == 1 || params.raw[0x02] == 2));
	rt.system.programStarted(program, generated);
	const int code = runProgram(program, params, rt);
	rt.system.programEnded();
	return code;
}

int DefaultLauncher::runProgram(int program, Shared::Params &params, Shared::Runtime &rt) {
	switch (program) {
	case kProg0: {
		Prog0::Prog0 p(rt, params);
		return p.run();
	}
	case kProg1: {
		Prog1::Prog1 p(rt, params);
		return p.run();
	}
	case kProg2: {
		Prog2::Prog2 p(rt, params);
		return p.run();
	}
	case kProg3: {
		Prog3::Prog3 p(rt, params, *this);
		return p.run();
	}
	case kProg5: {
		// the variants the game starts (choosing a member, rearranging the party) are not in the port: the translation runs them
		if (params.raw[0x02] == 1 || params.raw[0x02] == 2)
			return Shared::runGenerated<Gen::Prog5Gen>(rt, this, params, "PROG5.EXE");
		Prog5::Prog5 p(rt, params);
		return p.run();
	}
	case kProg6:
		// the hand port (Prog6, verified save/restore dialogs) lacks the party strip a restored game redraws: the translation does it all
		return Shared::runGenerated<Gen::Prog6Gen>(rt, this, params, "PROG6.EXE");
	case 4:
		return Shared::runGenerated<Gen::Prog4Gen>(rt, this, params, "PROG4.EXE");
	case 7:
		return Shared::runGenerated<Gen::Prog7Gen>(rt, this, params, "PROG7.EXE");
	case 8:
		return Shared::runGenerated<Gen::Prog8Gen>(rt, this, params, "PROG8.EXE");
	case 9:
		return Shared::runGenerated<Gen::Prog9Gen>(rt, this, params, "PROG9.EXE");
	case 10:
		return Shared::runGenerated<Gen::Prog10Gen>(rt, this, params, "PROG10.EXE");
	case 11:
		return Shared::runGenerated<Gen::Prog11Gen>(rt, this, params, "PROG11.EXE");
	case 12:
		return Shared::runGenerated<Gen::Prog12Gen>(rt, this, params, "PROG12.EXE");
	case 13:
		return Shared::runGenerated<Gen::Prog13Gen>(rt, this, params, "PROG13.EXE");
	case 14:
		return Shared::runGenerated<Gen::Prog14Gen>(rt, this, params, "PROG14.EXE");
	case 15:
		return Shared::runGenerated<Gen::Prog15Gen>(rt, this, params, "PROG15.EXE");
	case 16:
		return Shared::runGenerated<Gen::Prog16Gen>(rt, this, params, "PROG16.EXE");
	case 17:
		return Shared::runGenerated<Gen::Prog17Gen>(rt, this, params, "PROG17.EXE");
	case 18:
		return Shared::runGenerated<Gen::Prog18Gen>(rt, this, params, "PROG18.EXE");
	default:
		return kNotImplemented;
	}
}

// ---------------------------------------------------------------------------------------------
// Shell
// ---------------------------------------------------------------------------------------------

Shell::Shell(Shared::Runtime &rt, Launcher &launcher, const Config &config)
	: _rt(rt), _launcher(launcher), _config(config), _stopped(false),
	  _tileFile(0), _tileIndex(0), _scratchX(0), _scratchY(0), _destX(0), _destY(0), _portraitTile(0), _weaponA(0), _weaponB(0), _weaponShift(0), _stripInit(false) {
	memset(_header.raw, 0, sizeof(_header.raw));
}

bool Shell::loadHeader() {
	Shared::RecordFile f;
	if (!f.open(join(_config.workDir, "CURRGAME/PARTY.DAT").c_str(), 100, false))
		return false;
	return f.read(0, _header.raw);
}

bool Shell::saveHeader() {
	Shared::RecordFile f;
	if (!f.open(join(_config.workDir, "CURRGAME/PARTY.DAT").c_str(), 100, true))
		return false;
	return f.write(0, _header.raw);
}

// sub_10873: EXEC VID16.DRV + VIDP16.DRV, then fn00 and the image size defaults
bool Shell::startVideoDriver() {
	_rt.video.init(true);
	Vid::Context &c = _rt.video.ctx;
	c.imgRows = 0x20;
	c.imgBytes = 4;
	c.imgMask = 0xFF;
	return true;
}

// sub_10B08: the CPU class picks the busy-wait counts programs use (8088 is the slowest machine)
void Shell::calibrateDelays() {
	Vid::Context &c = _rt.video.ctx;
	c.drawPage = 0;
	c.cpuClass = _rt.system.cpuClass();
	c.delayStep = 0x1388; c.delayWipe = 0x0BB8; c.delayCpu = 0x05DC;
	if (c.cpuClass == 0x88)
		return;
	c.delayStep = 0x1F40; c.delayWipe = 0x1B58; c.delayCpu = 0x0FA0;
	if (c.cpuClass == 0x286)
		return;
	c.delayStep = 0x55F0; c.delayWipe = 0x2328; c.delayCpu = 0x189C;
}

// sub_105AF: open the data files (the tile files here) and clear both video pages
void Shell::openDataFilesAndClear() {
	_rt.openGameFiles(_config.dataDir.c_str());
	Vid::Context &c = _rt.video.ctx;
	_rt.sendPaletteCommand(5);
	c.y2 = 0x15D;
	c.y1 = 0; c.x1 = 0; c.x2 = 0x27F;
	c.colour = c.colourMap[0];
	c.drawPage = 1;
	_rt.vid(0x07);
	c.drawPage = 0;
	_rt.vid(0x07);
	if (_header.gameState() != 2)
		flushPartyAndRefresh();
}

// SW.EXE's data segment, initial contents: a word at a DS offset
uint16 Shell::exeWord(uint32_t dsOffset) const {
	const byte *p = _exe.bytesAt(dsOffset, 2);
	return p ? (uint16)(p[0] | (p[1] << 8)) : 0;
}

// sub_1082E: BATPIC.DAT is emptied, the party members' pictures are redrawn (drawPartyStrip renders each one and stores its portrait in
// BATPIC.DAT again, then the member's record goes back to PARTY.DAT), page 1 is shown
void Shell::flushPartyAndRefresh() {
	const std::string batpic = join(_config.workDir, "CURRGAME/BATPIC.DAT");
	if (FILE *f = fopen(batpic.c_str(), "rb")) {
		fclose(f);
		if (FILE *t = fopen(batpic.c_str(), "wb"))      // write 0 bytes: truncate
			fclose(t);
	}
	if (!_stripInit) {                                  // the strip code's variables start with the data segment's contents
		_portraitTile = exeWord(0x1DAE);
		_weaponA = exeWord(0x1DB0);
		_weaponB = exeWord(0x1DB2);
		_weaponShift = exeWord(0x1DB4);
		_stripInit = true;
	}
	Shared::RecordFile party;
	party.open(join(_config.workDir, "CURRGAME/PARTY.DAT").c_str(), 100, true);
	// up to six party member records are drawn with the party strip; an empty slot ends the list
	for (int i = 0; i < 6; i++) {
		const uint16 record = _header.member(i);
		if (record == 0)
			break;
		byte rec[100];
		memset(rec, 0, sizeof(rec));
		party.read(record, rec);
		drawPartyStrip(rec);
		party.write(record, rec);
	}
	_rt.vid(0x1E);
}

static uint16 recWord(const byte *rec, int off) {
	return (uint16)(rec[off] | (rec[off + 1] << 8));
}

// drawPartyStrip: render the character (body, armour and weapon layers) and keep its 5x4 tiles in BATPIC.DAT for the party strip.
// `rec` is the member's record (ds:46Eh): +1Bh status, +21h picture file, +22h body tiles, +24h head tiles, +26h BATPIC.DAT record,
// +35h flags (40h: portrait needs rendering), +40h armour, +42h weapon. Header byte 32h (ds:0B8h) is the party flags.
void Shell::drawPartyStrip(byte *rec) {
	Vid::Context &c = _rt.video.ctx;
	const byte status = rec[0x1B];
	if (status >= 0x0E || status == 6) {
		composeSimple(rec);
	} else {
		composeCharacter(rec);
		copyLayers(rec);
		c.x1 = 0;
		c.y1 = 0;
		_destX = 0x10;
		_destY = 0x0E;
		shieldTile(rec, 3);
		for (int i = 0; i < 4; i++) { _destX = (uint16)(_destX + 0x20); drawStripTile(); }
		_destX = 0x10;
		_destY = 0x2E;
		shieldTile(rec, 0x0D);
		for (int i = 0; i < 4; i++) { _destX = (uint16)(_destX + 0x20); drawStripTile(); }
		_destX = 0x10;
		_destY = 0x4E;
		shieldTile(rec, 0x17);
		for (int i = 0; i < 4; i++) { _destX = (uint16)(_destX + 0x20); drawStripTile(); }
		_destX = 0x10;
		_destY = 0x6E;
		shieldTile(rec, 0x21);
		for (int i = 0; i < 3; i++) { _destX = (uint16)(_destX + 0x20); drawStripTile(); }
		_destX = 0x90;
		_destY = 0x6E;
		if (!(_header.raw[0x32] & 0x10)) {
			_tileIndex = (uint16)(recWord(rec, 0x22) + 0x23);
			_tileFile = rec[0x21];
			drawStripTile();
		}
		if (_portraitTile != 0) {
			_tileIndex = _portraitTile;
			_tileFile = rec[0x21];
			drawStripTile();
		}
		if (recWord(rec, 0x42) != 0) {
			weaponTables(rec);
			if (_weaponA != 0) {
				_destY = 0x0E;
				for (int row = 0; row < 4; row++) {
					_destX = 0x30;
					drawWeaponTile(exeWord(_weaponA));
					for (int i = 0; i < 2; i++) { _destX = (uint16)(_destX + 0x20); drawKeyed(); }
					_destX = (uint16)(_destX + 0x20);
					drawWeaponTile(exeWord(_weaponB));
					_destX = (uint16)(_destX + 0x20);
					drawWeaponTile(exeWord((uint16)(_weaponB + 2)));
					_destY = (uint16)(_destY + 0x20);
					_weaponA = (uint16)(_weaponA + 2);
					_weaponB = (uint16)(_weaponB + 4);
				}
			}
		}
	}
	// store the picture: 4 rows of 5 tiles from the screen into BATPIC.DAT (each stored tile leaves the tile cache)
	byte image[512];
	const Vid::ImagePtr savedImage = c.image;
	c.image.set(image, sizeof(image), 0);
	uint16 record = recWord(rec, 0x26);
	_tileIndex = record;
	_tileFile = Shared::Runtime::kBatpicFile;
	c.y1 = 0x0E;
	for (int row = 0; row < 4; row++) {
		c.x1 = 0x30;
		for (int col = 0; col < 5; col++) {
			_rt.vid(0x09);
			_rt.writeBatpic(record, image);
			record++;
			c.x1 = (uint16)(c.x1 + 0x20);
			_rt.dropTile(_tileFile, _tileIndex);
			_tileIndex++;
		}
		c.y1 = (uint16)(c.y1 + 0x20);
	}
	c.image = savedImage;
	// drawBackdropTile
	c.x1 = 0;
	c.y1 = 0;
	_tileFile = 0;
	_tileIndex = 0xD5;
	_rt.drawTile(_tileFile, _tileIndex);
	rec[0x35] &= 0xBF;
}

// sub_10F33: a defeated or absent member: the plain 4x4 picture
void Shell::composeSimple(const byte *rec) {
	Vid::Context &c = _rt.video.ctx;
	c.y1 = 0x0E;
	_tileFile = rec[0x21];
	_tileIndex = (uint16)(recWord(rec, 0x22) + 7);
	for (int row = 0; row < 4; row++) {
		c.x1 = 0x30;
		for (int col = 0; col < 4; col++) {
			_rt.drawTile(_tileFile, _tileIndex);
			c.x1 = (uint16)(c.x1 + 0x20);
		}
		c.y1 = (uint16)(c.y1 + 0x20);
	}
	c.x1 = 0xB0;
	c.y1 = 0x0E;
	_tileFile = 3;
	_tileIndex = 0x30;
	for (int i = 0; i < 4; i++) {
		_rt.drawTile(_tileFile, _tileIndex);
		c.y1 = (uint16)(c.y1 + 0x20);
	}
}

// sub_10D3B: the body in four rows of tiles from the member's picture set
void Shell::composeCharacter(const byte *rec) {
	Vid::Context &c = _rt.video.ctx;
	if (_header.raw[0x32] & 0x10) {
		c.x1 = 0x30; c.y1 = 0x0E; c.x2 = 0xD0; c.y2 = 0x8E;
		c.colour = c.colourMap[0];
		_rt.vid(0x07);
		c.x1 = 0x90; c.y1 = 0x6E;
		shieldTile(rec, 0x21);
		_rt.drawTile(_tileFile, _tileIndex);
		return;
	}
	const uint16 base = recWord(rec, 0x22), head = recWord(rec, 0x24);
	_tileFile = rec[0x21];
	auto draw = [&](uint16 x, uint16 y, uint16 tile) {
		c.x1 = x;
		c.y1 = y;
		_tileIndex = tile;
		_rt.drawTile(_tileFile, _tileIndex);
	};
	draw(0x30, 0x0E, (uint16)(base + 4));
	draw(0x50, 0x0E, (uint16)(head + 8));
	draw(0x70, 0x0E, (uint16)(head + 9));
	draw(0x90, 0x0E, (uint16)(base + 5));
	draw(0x30, 0x2E, (uint16)(base + 0x0E));
	draw(0x50, 0x2E, (uint16)(head + 0x0A));
	draw(0x70, 0x2E, (uint16)(head + 0x0B));
	draw(0x90, 0x2E, (uint16)(base + 0x0F));
	draw(0x30, 0x4E, (uint16)(base + 0x18));
	draw(0x50, 0x4E, (uint16)(head + 0x0C));
	draw(0x70, 0x4E, (uint16)(head + 0x0D));
	draw(0x90, 0x4E, (uint16)(base + 0x19));
	draw(0x30, 0x6E, (uint16)(base + 0x22));
	draw(0x50, 0x6E, (uint16)(head + 0x0E));
	draw(0x70, 0x6E, (uint16)(head + 0x0F));
	c.x1 = 0x90;
	shieldTile(rec, 0x21);
	_rt.drawTile(_tileFile, _tileIndex);
	c.x1 = 0xB0; c.y1 = 0x0E;
	_tileFile = 3;
	_tileIndex = 0x30;
	for (int i = 0; i < 4; i++) {
		_rt.drawTile(_tileFile, _tileIndex);
		c.y1 = (uint16)(c.y1 + 0x20);
	}
}

// sub_11078: lay the equipment and body layers over the picture (keyed copies from tiles in the member's file, drawn at (0, 0), to the 4x4
// area on the left); the tile after the last one becomes _portraitTile
void Shell::copyLayers(const byte *rec) {
	Vid::Context &c = _rt.video.ctx;
	_scratchX = 0;
	_scratchY = 0;
	_destY = 0xFFEE;
	_tileFile = rec[0x21];
	uint16 tile;
	const byte flags = _header.raw[0x32];
	if (flags & 0x10) {
		tile = (flags & 0x20) ? 0x57F : 0x56F;
	} else if (flags & 0x20) {
		tile = 0x57F;
	} else {
		_portraitTile = 0;
		const byte status = rec[0x1B];
		if ((int8_t)status < 7 || (int8_t)status >= 0x0E)
			return;
		tile = (uint16)(((status - 7) << 4) + 0x4FF);
	}
	_tileIndex = tile;
	auto layer = [&]() {
		c.x3 = _destX;
		c.y3 = _destY;
		c.x1 = _scratchX;
		c.x2 = (uint16)(_scratchX + 0x20);
		c.y1 = _scratchY;
		c.y2 = (uint16)(_scratchY + 0x20);
		_tileIndex++;
		_rt.drawTile(_tileFile, _tileIndex);
		_rt.vid(0x13);
	};
	for (int row = 0; row < 3; row++) {
		_destY = (uint16)(_destY + 0x20);
		_destX = 0x10;
		for (int col = 0; col < 4; col++) {
			_destX = (uint16)(_destX + 0x20);
			layer();
		}
	}
	_destY = (uint16)(_destY + 0x20);
	_destX = 0x10;
	for (int col = 0; col < 3; col++) {
		_destX = (uint16)(_destX + 0x20);
		layer();
	}
	_tileIndex++;
	_portraitTile = _tileIndex;
}

// sub_10F9D: the tile for the armour in the third equipment slot: row `row` (3, 0Dh, 17h, 21h) of the table at DS:1D86h; the tile stays
// (file 3, index 30h: blank) when the item is not one of the armours
void Shell::shieldTile(const byte *rec, int row) {
	_tileIndex = 0x30;
	_tileFile = 3;
	const int armour = (int16_t)recWord(rec, 0x40);
	static const int kBase[6] = {0x15, 0x3E, 0x67, 0x90, 0xB9, 0xE2};
	for (int i = 0; i < 6; i++) {
		const int bx = armour - kBase[i];
		if (bx < 0)
			return;
		if (bx <= 4) {
			uint16 t = exeWord((uint32_t)(0x1D86 + 2 * bx + (row - 3)));
			if (armour >= 0x3E)
				t = (uint16)(t + 0xA0);
			_tileIndex = t;
			return;
		}
	}
}

// sub_1101D: the sprite table entry for the weapon in the first equipment slot: (item, pointer) pairs at DS:1B14h, 0-terminated; sets
// _weaponA (the rows' left tiles) and _weaponB (the pairs, 8 bytes on)
bool Shell::weaponTables(const byte *rec) {
	_weaponShift = 0;
	_weaponA = 0;
	_tileFile = 3;
	const uint16 weapon = recWord(rec, 0x42);
	uint32_t bx = 0x1B14;
	for (;;) {
		const uint16 item = exeWord(bx);
		if (item == weapon)
			break;
		if (item == 0)
			return false;
		bx += 4;
	}
	const uint16 ptr = exeWord(bx + 2);
	_weaponA = ptr;
	_weaponB = (uint16)(ptr + 8);
	if ((int16_t)weapon >= 0x3E)
		_weaponShift = 0xA0;
	return true;
}

// sub_10D1F: draw the tile (_tileFile, _tileIndex) at (0, 0), then copy it with the colour key to (_destX, _destY)
void Shell::drawStripTile() {
	Vid::Context &c = _rt.video.ctx;
	c.x1 = 0;
	c.y1 = 0;
	_rt.drawTile(_tileFile, _tileIndex);
	drawKeyed();
}

// sub_1105E
void Shell::drawWeaponTile(uint16 tile) {
	if (tile != 0x30)
		tile = (uint16)(tile + _weaponShift);
	_tileIndex = tile;
	_rt.drawTile(_tileFile, _tileIndex);
	drawKeyed();
}

// drawTileKeyed: a colour-keyed copy of the 32x32 area at (_scratchX, _scratchY) to (_destX, _destY); the caller's rectangle is kept
void Shell::drawKeyed() {
	Vid::Context &c = _rt.video.ctx;
	const uint16 x1 = c.x1, y1 = c.y1, x2 = c.x2, y2 = c.y2, x3 = c.x3, y3 = c.y3;
	c.x1 = _scratchX;
	c.x2 = (uint16)(_scratchX + 0x20);
	c.y1 = _scratchY;
	c.y2 = (uint16)(_scratchY + 0x20);
	c.x3 = _destX;
	c.y3 = _destY;
	c.keyColour = c.colourMap[0];
	_rt.vid(0x13);
	c.x3 = x3; c.y3 = y3; c.y2 = y2; c.y1 = y1; c.x2 = x2; c.x1 = x1;
}

// sub_10984 / sub_10A46: a text screen with the shareware message; Enter (or a click) dismisses it
void Shell::showSharewareMessage(bool afterPlay) {
	Vid::Context &c = _rt.video.ctx;
	c.x1 = 0; c.y1 = 0; c.x2 = 0x27F; c.y2 = 0x15D;
	if (c.videoKind == 2)
		c.y2 = 0x18F;
	c.colour = c.colourMap[0];
	_rt.vid(0x07);
	_rt.sendPaletteCommand(5);
	_rt.vid(0x12, 0);
	_rt.system.speaker((uint16)(1193180 / 0x1F4));
	if (!afterPlay) {
		c.textBg = c.colourMap[2];
		c.textFg = c.videoKind == 1 ? c.colourMap[3] : c.colourMap[11];
	} else {
		c.textFg = c.colourMap[2];
		c.textBg = c.videoKind == 1 ? c.colourMap[3] : c.colourMap[11];
	}
	_rt.delayTicks(3);
	_rt.system.speaker(0);
	c.textCol = 0x0F;
	c.textRow = 1;
	const int lines = afterPlay ? 0x18 : 0x15;
	uint32_t off = afterPlay ? kMessageB : kMessageA;
	for (int i = 0; i < lines; i++) {
		const char *s = _exe.stringAt(off);
		if (!s)
			break;
		_rt.drawString(s);
		c.textRow++;
		off += (uint32_t)strlen(s) + 1;
	}
	if (c.videoKind != 2) {
		_rt.sendPaletteCommand(1);
		_rt.waitInput();
		_rt.sendPaletteCommand(5);
	}
}

// sub_103AB: the closing "thank you" tile screen (not yet verified against a trace of the original)
void Shell::showEndScreen() {
	Vid::Context &c = _rt.video.ctx;
	_rt.vid(0x14);
	c.x1 = 0; c.y1 = 0; c.x2 = 0x27F; c.y2 = 0x15D;
	if (c.videoKind == 2)
		c.y2 = 0x18F;
	c.colour = 0;
	c.drawPage = 0;
	_rt.vid(0x07);
	if (_params.parm(0x0D) == 2) {
		_rt.sendPaletteCommand(0x0A);
		_rt.sendPaletteCommand(c.videoKind == 2 ? 4 : 5);
		return;
	}
	// the title lettering: two rows of FILE00 tiles
	c.x1 = 0x50; c.y1 = 0x87;
	_rt.drawTileRun(0, 0x1EB, 7);
	static const uint16 row1[5] = {0x1F2, 0x1EC, 0x1F0, 0x1F3, 0x1FF};
	c.x1 = 0x170;
	for (int i = 0; i < 5; i++) {
		_rt.drawTile(0, row1[i]);
		c.x1 = (uint16)(c.x1 + 0x20);
	}
	_rt.drawTileRun(0, 0x226, 2);
	c.x1 = 0xD0; c.y1 = 0xB7;
	static const uint16 row2[6] = {0x228, 0x1FF, 0x226};
	for (int i = 0; i < 3; i++) {
		_rt.drawTile(0, row2[i]);
		c.x1 = (uint16)(c.x1 + 0x20);
	}
	c.x1 = (uint16)(c.x1 + 0x20);
	static const uint16 row3[3] = {0x1F0, 0x1FF, 0x229};
	for (int i = 0; i < 3; i++) {
		_rt.drawTile(0, row3[i]);
		c.x1 = (uint16)(c.x1 + 0x20);
	}
	_rt.vid(0x17);
	_rt.sendPaletteCommand(0x0A);
	if (c.videoKind != 2)
		_rt.sendPaletteCommand(5);
	_rt.delayTicks(0x14);
}

int Shell::runProgram(int program) {
	_params.setParm(0, 0x0D);
	return _launcher.run(program, _params, _rt);
}

// sub_10571: the prologue; afterwards the game state becomes "prologue seen"
int Shell::runPrologue() {
	const int code = runProgram(kProg2);
	_params.setParm(3, 0);
	_params.setParm(4, 0);
	_header.setGameState(1);
	saveHeader();
	return code;
}

int Shell::endPath() {
	_rt.vid(0x29);
	showEndScreen();
	showSharewareMessage(false);
	return 0;
}

int Shell::run() {
	if (!_exe.load(join(_config.dataDir, "SW.EXE").c_str(), kSwDataBase)) {
		_message = "Unable to open one of the data files.";
		return 0xFF;
	}
	_rt.setWorkDir(_config.workDir);
	_params.setParm(0, 0x0D);
	_params.raw[0x58] = 0x34;
	_params.raw[0x59] = 0x12;
	if (!loadHeader()) {
		_message = "Please run the install program first.";
		return 0xFF;
	}
	if (_header.gameState() != 2) {
		// choose the party: PROG0 in mode 1
		_params.setParm(0x0E, 1);
		const int code = runProgram(kProg0);
		_params.setParm(0x0E, 0);
		if (code == 0x21) {
			_message = "Please run the install program first.";
			return 0xFF;
		}
		if (code == 0x20) {
			_message = "No party was selected.";
			return 0;
		}
		if (code != 0) {
			_message = "Problems with loading a party.";
			return code < 0 ? 0xFF : code;
		}
	}
	if (!loadHeader()) {
		_message = "Please run the install program first.";
		return 0xFF;
	}
	if (_header.videoKind() == 1) {
		startVideoDriver();
	} else {
		_message = _header.videoKind() == 2 ? "The required VESA driver is not loaded." : "Please run the install program first.";
		return 0xFF;
	}
	calibrateDelays();
	const byte state = _header.gameState();
	_params.setParm(0x0D, state);
	_params.setParm(3, state == 2 ? 3 : (state == 1 ? 1 : 0));
	_rt.vid(0x02);
	openDataFilesAndClear();
	showSharewareMessage(false);

	Vid::Context &c = _rt.video.ctx;
	c.x1 = 0; c.y1 = 0; c.x2 = 0x270; c.y2 = c.videoKind == 2 ? 0x180 : 0x14E;
	_rt.vid(0x2A);
	c.x1 = 0x1F4; c.y1 = 0x118;
	_rt.vid(0x2C);
	byte intro = _header.introFlag();
	if (intro != 0 && c.mousePresent == 0)
		intro = 0;
	_params.setParm(2, intro);

	int code = runProgram(kProg1);
	if (code == Launcher::kNotImplemented)
		return 0xFF;
	if (code == 1)
		return endPath();

	if (_header.gameState() == 2)
		return bookMenuLoop();
	if (_header.gameState() == 0) {
		code = runPrologue();
		if (code == Launcher::kNotImplemented)
			return 0xFF;
		return bookMenuLoop();
	}
	_params.setParm(3, 1);
	if (_header.resumeFlag() == 0)
		return bookMenuLoop();
	return gameLoop();
}

// loc_101B9: the book menu (PROG3) and what each of its exit codes starts
int Shell::bookMenuLoop() {
	for (;;) {
		const int code = runProgram(kProg3);
		if (code == Launcher::kNotImplemented)
			return 0xFF;
		switch (code) {
		case 9:
			_rt.vid(0x14);
			return endPath();
		case 8:
			_params.setParm(3, 1);
			_params.setParm(4, 1);
			if (runPrologue() == Launcher::kNotImplemented)
				return 0xFF;
			break;
		case 7:
			_params.setParm(3, 2);
			if (runProgram(kProg1) == Launcher::kNotImplemented)
				return 0xFF;
			_params.setParm(3, 0);
			break;
		case 5:
			_params.setParm(3, 0);
			return gameLoop();
		case 1:
			return endPath();
		default:
			_message = "Errors have been encountered.";
			return code;
		}
	}
}

// loc_1021E: the game (PROG4) and the programs it hands over to
int Shell::gameLoop() {
	for (;;) {
		const int code = runProgram(kProg4);
		if (code == Launcher::kNotImplemented)
			return 0xFF;
		_params.setParm(3, 0);
		switch (code) {
		case 0:
			return bookMenuLoop();
		case 1:
			return endPath();
		case 2:
			if (runProgram(kProg16) == Launcher::kNotImplemented)
				return 0xFF;
			showSharewareMessage(true);
			return 0;
		case 3: {
			const int sub = runProgram(kProg10);
			if (sub == Launcher::kNotImplemented)
				return 0xFF;
			if (sub != 1) {
				_rt.vid(0x14);
				_params.setParm(3, 0);
				break;
			}
		}
		// fall through: a PROG10 exit code of 1 saves and restores through PROG0, like exit code 4
		case 4: {
			loadHeader();
			_params.setParm(0x0E, 3);
			_params.setParm(0x10, _header.raw[0x21]);
			const int r = runProgram(kProg0);
			_params.setParm(0x0E, 0);
			_params.setParm(0x10, 0);
			if (r != 0)
				return 0;
			_rt.vid(0x14);
			flushPartyAndRefresh();
			_params.setParm(3, 0);
			break;
		}
		case 5:
			if (runProgram(kProg17) == Launcher::kNotImplemented)
				return 0xFF;
			showEndScreen();
			showSharewareMessage(false);
			return 0;
		case 6:
			if (runProgram(kProg18) == Launcher::kNotImplemented)
				return 0xFF;
			_rt.vid(0x14);
			_params.setParm(3, 0);
			break;
		default:
			return 0;
		}
	}
}

} // namespace Sw
} // namespace Yendor1
