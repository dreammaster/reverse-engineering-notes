#include "fod/game.h"
#include <cstdio>
#include "fod/combat.h"
#include "fod/party.h"
#include "fod/charsheet.h"
#include "fod/savegame.h"
#include "fod/sound.h"
#include "fod/creator.h"
#include "fod/progress.h"
#include "fod/lzss.h"
#include "fod/archive.h"
#include <algorithm>
#include <cstring>

namespace fod {

namespace {
const int kDx[6] = {0, 0, 0, 1, -1, 0};
const int kDy[6] = {0, -1, 1, 0, 0, 0};
}

Disk1 Game::defaultParty(const GameData &data) {
	Disk1 d = Disk1::newGame();
	d.gfxMode = 3;   // VGA, as the party creator starts a new game
	const char *names[4] = {"Lena", "Ross", "Maya", "Dutch"};
	const auto &profs = data.archetypes.professions();
	for (int i = 0; i < 4; ++i) {
		Member &m = d.roster[i];
		const Profession &p = profs[size_t(i) % profs.size()];
		std::memcpy(m.b.data(), names[i], std::strlen(names[i]));
		m.u8(0x48) = uint8_t(i % profs.size());
		m.u8(0x4A) = 0xFF;   // nothing readied
		int points = p.attrPoints;
		for (int a = 0; a < 7; ++a) m.attr(a) = p.attrMin[a];
		for (int a = 0; points > 0; a = (a + 1) % 7) {
			if (m.attr(a) < p.attrMax[a]) { ++m.attr(a); --points; }
			bool any = false;
			for (int k = 0; k < 7; ++k) if (m.attr(k) < p.attrMax[k]) any = true;
			if (!any) break;
		}
		for (int k = 0; k < 16; ++k) { m.activeSkill(k) = p.activeSkills[k]; m.passiveSkill(k) = p.passiveSkills[k]; }
		const int hp = (p.hpMin + p.hpMax) / 2;
		m.setHpMax(hp); m.setHp(hp); m.setU16(0x122, uint16_t(hp));
	}
	d.partyCount = 4;
	finishNewParty(d);
	return d;
}

Game::Game(const GameData &data, const Assets &assets, Platform &platform, Disk1 disk,
           std::vector<std::pair<int, Bytes>> maps, std::string saveDir)
    : _data(data), _assets(assets), _platform(platform), _w(data, std::move(disk)), _vm(_w, *this), _saveDir(std::move(saveDir)) {
	_screen.mode = VideoMode(_w.disk.gfxMode & 3);
	_w.onHourChange = [this]() { checkTimedEffects(_w, *this); };
	_w.importMaps(maps);
	_w.loadMap(_w.disk.maps[_w.disk.mapIndex]);
}

// ---------------------------------------------------------------- drawing
void Game::redraw() {
	// a conversation has a screen of its own, with the party's status below the portrait and the text
	const bool talking = _npcMode && !_combatView && _portraits.size() == 1 && !_rosterActive && !_sheetActive;
	if (_shop.open) { _info.clear(); drawShop(); _platform.present(_screen); return; }
	if (combatScreen() && !_whichWay) { _info.clear(); drawCombat(); _platform.present(_screen); return; }
	if (talking) {
		int first = 0;
		while (first + 1 < _w.partyCount() && World::conState(_w.party(first)) >= 1) ++first;
		renderEncounterScreen(_screen, _assets, _w, first);
	}
	else if (_rosterActive) {
		drawRoster(_screen, _assets, _w, _reordering ? &_rosterRows : nullptr);
		if (!_rosterBox.empty()) {   // between the lines above and below the fourth and fifth members
			for (int y = 21 * 8; y < 24 * 8; ++y)   // the footer goes
				for (int x = 20 * 8; x < 39 * 8; ++x) _screen.put(x, y, 0);
			for (int y = 17; y <= 23; ++y) {
				for (int x = 8 * 8; x < 32 * 8; ++x)
					for (int py = 0; py < 8; ++py) _screen.put(x, y * 8 + py, 0);
				const int bar = y == 17 || y == 23 ? 0x82 : 0x83;
				drawGlyph(_screen, _assets, 7 * 8, y * 8, bar);
				drawGlyph(_screen, _assets, 32 * 8, y * 8, bar);
			}
			int line = 17;
			size_t at = 0;
			while (at <= _rosterBox.size()) {
				const size_t end = std::min(_rosterBox.find('\r', at), _rosterBox.size());
				drawText(_screen, _assets, 8, line++, _rosterBox.substr(at, end - at));
				at = end + 1;
			}
		}
	}
	else if (_sheetActive && !_whichWay && _sheetMember < _w.partyCount()) drawCharacterSheet(_screen, _assets, _w, _sheetMember, _sheet);
	else renderMainScreen(_screen, _assets, _w, infoLines());
	if ((_sheetActive && !_whichWay) || _rosterActive || talking) _info.clear();
	if (_lootTaker >= 0) drawText(_screen, _assets, 3 + 7 * _lootTaker, 0, "F" + std::to_string(_lootTaker + 1), true);
	// dialog frame (KEH _dialogBorder*): corners 84, edges 80/81 (top/bottom), 82/B5 (sides)
	auto drawFrame = [&](int fx0, int fy0, int fx1, int fy1) {
		for (int y = fy0; y <= fy1; ++y)
			for (int x = fx0; x <= fx1; ++x) {
				const bool edgeX = x == fx0 || x == fx1, edgeY = y == fy0 || y == fy1;
				int g = 0;
				if (edgeX && edgeY) g = 0x84;
				else if (edgeY) g = (x == fx0 + 1 || x == fx1 - 1) ? 0x80 : 0x81;
				else if (edgeX) g = (y == fy0 + 1 || y == fy1 - 1) ? 0x82 : 0xB5;
				if (g) drawGlyph(_screen, _assets, x * 8, y * 8, g);
				else for (int py = 0; py < 8; ++py) for (int px = 0; px < 8; ++px) _screen.put(x * 8 + px, y * 8 + py, 0);
			}
	};
	// the pictures stay loaded while a full screen or the map takes their place
	const bool pictures = !_sheetActive && !_rosterActive && !_whichWay;
	if (_whichWay) {   // KEH drawWhichWayPrompt, in the window beside the clock
		drawText(_screen, _assets, 8, 23, "Which way?");
		drawText(_screen, _assets, 23, 22, "^");
		drawText(_screen, _assets, 19, 23, "< space >");
		drawText(_screen, _assets, 23, 24, "v");
	}
	for (const Portrait &p : _portraits) {
		if (!pictures) break;
		if (p.inWindow) continue;
		if (!talking) drawFrame(p.ox / 8 - 1, 0, p.ox / 8 + 11, 13);
		for (int y = 0; y < 96; ++y)
			for (int x = 0; x < 96; ++x) _screen.put(p.ox + x, p.oy + y, _portraitCanvas.get(p.ox + x, p.oy + y));
	}
	if (talking) drawPortraitName(_screen, _assets, _npcName);
	if (_dialogOpen) {
		const bool side = _portraits.size() == 1 && !_portraits[0].inWindow && !_combatView;
		const bool low = _combatView && !_sheetActive;   // over the sheet it is the usual window
		const int fx0 = side ? 13 : low ? 0 : 7, fy0 = side ? 0 : low ? 14 : 5, fx1 = side ? 39 : low ? 39 : 32, fy1 = side ? 13 : low ? 24 : 18;
		const int tx = side ? 14 : low ? 1 : 8, ty = side ? 1 : low ? 15 : 6, tw = side ? 25 : low ? 38 : 24, th = side ? 12 : low ? 9 : 12;
		if (!talking) drawFrame(fx0, fy0, fx1, fy1);
		int row = 0, col = 0;
		std::string word;
		auto flushWord = [&]() {
			if (word.empty()) return;
			if (col + int(word.size()) > tw) { col = 0; ++row; }
			if (row < th) drawText(_screen, _assets, tx + col, ty + row, word);
			col += int(word.size());
			word.clear();
		};
		for (char c : _dialog) {
			if (c == '\r') { flushWord(); col = 0; ++row; }
			else if (c == ' ') { flushWord(); if (col < tw) ++col; }
			else word += c;
		}
		flushWord();
		if (_footer && !low) {   // KEH writes these on the window's last row, under the menu
			if (_footer == 2) drawText(_screen, _assets, tx, ty + 11, "H)ire A)ttack U)se");
			drawText(_screen, _assets, tx + (_footer == 2 ? 19 : 1), ty + 11, "L)eave");
		}
	}
	for (const Portrait &p : _portraits) {
		if (!p.inWindow || !pictures) continue;
		for (int y = p.oy; y < p.oy + 96 && y < Screen::H; ++y)
			for (int x = p.ox; x < p.ox + 96; ++x)
				if (_portraitCanvas.get(x, y)) _screen.put(x, y, _portraitCanvas.get(x, y));
	}
	_platform.present(_screen);
}

// wraps at the window's 33 columns; its three rows show the end of the text, the last one being the cursor's
std::vector<std::string> Game::wrapInfo() const {
	std::vector<std::string> lines(1);
	for (size_t at = 0; at < _info.size();) {
		if (_info[at] == '\r') { lines.emplace_back(); ++at; continue; }
		size_t end = _info.find_first_of(" \r", at);
		if (end == std::string::npos) end = _info.size();
		if (!lines.back().empty() && lines.back().size() + (end - at) > 33) lines.emplace_back();
		lines.back() += _info.substr(at, end - at);
		if (end < _info.size() && _info[end] == ' ') { if (lines.back().size() < 33) lines.back() += ' '; ++end; }
		at = end;
	}
	return lines;
}

std::vector<std::string> Game::infoLines() const {
	std::vector<std::string> lines = wrapInfo();
	if (lines.size() > 3) lines.erase(lines.begin(), lines.end() - 3);
	return lines;
}

void Game::openDialog() {
	if (!_dialogOpen || _dialogStale) { _dialogOpen = true; _dialogStale = false; _dialog.clear(); _footer = 0; }
}

// ---------------------------------------------------------------- Host
void Game::sound(int n) { _platform.playPcm(renderSoundEffect(n), 22050); }

void Game::print(const std::string &text) {
	if (combatScreen()) { logPrint(text); return; }
	openDialog();
	_dialog += text;
}

void Game::scriptPrint(const std::string &text) {
	if (!_printToStrip || _npcMode || combatScreen()) { print("\r\r" + text); return; }
	_info += "\r\r";
	const size_t first = wrapInfo().size() - 1;   // the line the text begins on
	_info += text;
	const std::vector<std::string> lines = wrapInfo();
	const std::string whole = _info;
	// the strip pauses for a key after every third line of one text (KEH newLine with _pageOnOverflow)
	for (size_t shown = first + 3; shown < lines.size() && !_quit; shown += 3) {
		_info = lines[0];
		for (size_t i = 1; i < shown; ++i) _info += "\r" + lines[i];
		readKey();
		_info = whole;
	}
	redraw();
}

void Game::message(const std::string &text) {
	if (combatScreen()) logPrint(text);
	else { openDialog(); _dialog += text; }
	redraw();
	for (;;) {
		const int k = nextKey();
		if (k < 0) { _quit = true; break; }
		if (k == 0xFE || k == 0xFF) break;
	}
	_dialogOpen = false;
	redraw();
}

void Game::notice(const std::string &text) {
	clearWindow();
	openDialog();
	_dialog = "\r" + text;
	readKey();
	clearWindow();
}

int Game::readKey() {
	redraw();
	const int k = nextKey();
	if (k < 0) { _quit = true; return 0xFF; }
	return k;
}

bool Game::yesNo(const std::string &prompt) {
	if (combatScreen()) logPrint(prompt + "\rY)es  N)o");
	else { openDialog(); _dialog += prompt + "\r\rY)es  N)o"; }
	redraw();
	for (;;) {
		const int k = nextKey();
		if (k < 0) { _quit = true; return false; }
		if (k == 'Y') return true;
		if (k == 'N' || k == 0xFF) return false;
	}
}

std::string Game::readLine() {
	std::string line;
	for (;;) {
		openDialog();
		redraw();
		const int k = nextKey();
		if (k < 0) { _quit = true; break; }
		if (k == 0xFE) break;
		if (k == 8 && !line.empty()) line.pop_back();
		else if (k >= 32 && k < 127 && line.size() < 10) line += char(k);
	}
	return line;
}

void Game::showMenu(const std::string &text, bool) {
	openDialog();
	_dialog += text;
	redraw();
}

// ---------------------------------------------------------------- game logic
std::string Game::skillLine(const std::string &member, int skill, int level) const {
	const char *name = reinterpret_cast<const char *>(_data.hdspct.data() + 0x126 + 22 * size_t(skill));
	return member + " now has a " + std::string(name, strnlen(name, 22)) + " level of " + std::to_string(level) + ".";
}

void Game::skillRaised(const std::string &member, int skill, int level) {
	if (combatScreen()) { print(skillLine(member, skill, level) + "\r\r"); return; }
	clearWindow();
	openDialog();
	_dialog = skillLine(member, skill, level);
	readKey();
	clearWindow();
}

void Game::scriptSkillRaised(const std::string &member, int skill, int level) {
	if (combatScreen()) { skillRaised(member, skill, level); return; }
	_printToStrip = true;   // KEH leaves the message strip as the current window
	info("\r\r" + skillLine(member, skill, level));
}

void Game::gameOver() {
	if (_quit) return;
	clearWindow();
	message("Florida bids you a fond farewell!");
	_quit = true;
}

void Game::passTime() {
	if (!_w.passTime(false)) { gameOver(); return; }
	if (_w.hazard.interval > 0 && _w.timeTicks % _w.hazard.interval == 0) _vm.applyRepeatingHazard();
}

void Game::beginEncounter(int monsterIndex) {
	_npcMode = true;
	openDialog();
	_npcName.clear();
	if (size_t(monsterIndex) >= _w.map->monsters().size()) return;
	const Monster &m = _w.map->monsters()[size_t(monsterIndex)];
	_npcName = m.name();
	_npcPicture = m.raw[0x63];
	showPortrait(_npcPicture);
}

// ---------------------------------------------------------------- shop and service screens
void Game::openShop(int pictureId, const std::string &name) {
	_dialogOpen = false;
	showPortrait(pictureId);
	_shop = ShopView{};
	_shop.open = true;
	_shop.name = name;
}

void Game::closeShop() {
	_shop = ShopView{};
	hidePortrait();
	if (_npcMode && _npcPicture >= 0) showPortrait(_npcPicture);
}

void Game::drawShop() {
	renderEncounterScreen(_screen, _assets, _w, _shop.member);
	for (const Portrait &p : _portraits)
		for (int y = 0; y < 96; ++y)
			for (int x = 0; x < 96; ++x) _screen.put(p.ox + x, p.oy + y, _portraitCanvas.get(p.ox + x, p.oy + y));
	drawPortraitName(_screen, _assets, _shop.name);
	// window10 (rows 14-17): a message, or the cash line and the menu
	auto centred = [&](int row, const std::string &t) {
		drawTextAt(_screen, _assets, std::max(0, (40 - int(t.size())) / 2) * 8, (14 + row) * 8, t);
	};
	if (!_shop.message.empty()) {
		if (_shop.message.size() < 39) centred(1, _shop.message);
		else {   // longer messages start at the left and wrap by words
			std::string rest = _shop.message;
			for (int row = 1; !rest.empty() && row < 4; ++row) {
				size_t cut = rest.size() <= 40 ? rest.size() : rest.rfind(' ', 40);
				if (cut == std::string::npos || cut == 0) cut = 40;
				drawTextAt(_screen, _assets, 0, (14 + row) * 8, rest.substr(0, cut));
				rest.erase(0, std::min(rest.size(), cut + 1));
			}
		}
	} else if (!_shop.cash.empty()) {
		centred(_shop.menu ? 0 : 1, _shop.cash);
		if (_shop.menu) centred(2, "B)uy    S)ell    L)eave");
	}
	// window7: the list beside the portrait
	const ShopList *l = _shop.list;
	if (!l) return;
	const int wx = 14, wy = 1, count = int(l->rows.size()), top = _shop.top, shown = std::min(8, count - top);
	if (count > 8) drawGlyph(_screen, _assets, wx * 8, wy * 8, top == 0 ? 0x19 : top + shown >= count ? 0x18 : 0x1A);
	int col = 2, row = 0;
	for (char c : l->title) {
		if (c == '\r') { col = 0; ++row; continue; }
		drawGlyph(_screen, _assets, (wx + col++) * 8, (wy + row) * 8, uint8_t(c));
	}
	for (int i = 0; i < shown; ++i) {
		const std::string &t = l->rows[size_t(top + i)];
		const std::string number = std::to_string(i + 1) + ">";
		const bool inverse = size_t(top + i) < l->inverse.size() && l->inverse[size_t(top + i)];
		const size_t plain = l->equippedColumn ? 1 : 0;   // the marker is never highlighted
		drawText(_screen, _assets, wx, wy + l->firstRow + i, number + t.substr(0, plain));
		drawText(_screen, _assets, wx + 2 + int(plain), wy + l->firstRow + i, t.substr(plain), inverse);
	}
}

int Game::shopMenu(const std::string &cash, int member) {
	_shop.cash = cash;
	_shop.member = member;
	_shop.menu = true;
	_shop.list = nullptr;
	return readKey();
}

int Game::shopPick(const std::string &cash, int member, const ShopList &list, int &top) {
	const int count = int(list.rows.size());
	if (top >= count) top = std::max(0, top - 8);
	_shop.cash = cash;
	_shop.member = member;
	_shop.menu = false;
	for (;;) {
		_shop.list = &list;
		_shop.top = top;
		const int k = readKey();
		int pick = -100;
		if (k >= '1' && k <= '8' && top + (k - '1') < count) pick = top + (k - '1');
		else if (k == 0xFD && top >= 8) top -= 8;
		else if (k == 0xFC && top + 8 < count) top += 8;
		else if (k >= 0x3B && k <= 0x3F) pick = shopFKey(k - 0x3B);
		else if (k == 0xFF || _quit) pick = kShopCancel;
		if (pick == -100) continue;
		if (pick == kShopCancel) _shop.list = nullptr, _shop.cash.clear();
		return pick;   // the list stays on screen behind a message
	}
}

void Game::shopMessage(const std::string &text, int member) {
	_shop.member = member;
	_shop.message = text;
	redraw();
	const int k = nextKey();   // any key
	if (k < 0) _quit = true;
	_shop.message.clear();
	_shop.cash.clear();
	redraw();
}

// KEH's list menus clear the window and put the title two columns in
void Game::openList(const std::string &title, int firstRow) {
	clearWindow();
	openDialog();
	const int used = int(std::count(title.begin(), title.end(), '\r'));
	_dialog = "  " + title + std::string(size_t(std::max(1, firstRow - used)), '\r');
}

int Game::pickFromList(const std::string &title, const std::vector<std::string> &items) {
	openList(title, int(std::count(title.begin(), title.end(), '\r')) + 2);   // one blank line under the title
	for (size_t i = 0; i < items.size() && i < 9; ++i) _dialog += std::to_string(i + 1) + "> " + items[i] + "\r";
	for (;;) {
		const int k = readKey();
		if (k >= '1' && k < '1' + int(std::min<size_t>(items.size(), 9))) { clearWindow(); return k - '1'; }
		if (k >= 0x3B && k <= 0x3F) { clearWindow(); return shopFKey(k - 0x3B); }
		if (k == 0xFF) { clearWindow(); return -1; }
	}
}

void Game::showList(const std::string &title, const std::vector<std::string> &items) {
	openList(title, 2);
	for (size_t i = 0; i < items.size() && i < 9; ++i) _dialog += std::to_string(i + 1) + "> " + items[i] + "\r";
	readKey();
	clearWindow();
}

int Game::pickMember(const std::string &title, const std::vector<std::pair<int, std::string>> &rows, bool untilFKey) {
	openList(title, 3);
	for (const auto &r : rows) _dialog += "F" + std::to_string(r.first + 1) + "> " + r.second + "\r";
	for (;;) {
		const int k = readKey();
		if (k >= 0x3B && k <= 0x3F) { clearWindow(); return k - 0x3B; }
		if (k == 0xFF || _quit) { clearWindow(); return -1; }
		if (!untilFKey) { clearWindow(); return -2; }
	}
}

// KEH doScript U)se: the character sheet, where an item (or skill) to use on the NPC is picked
int Game::chooseUseItem(int member, int &slot) {
	_dialogOpen = false;   // the sheet takes the whole screen
	const int picked = characterInfo(member, false);
	if (picked < 0) return -1;
	slot = _w.party(picked).b[0x145];
	return picked;
}

void Game::startPendingFight(int monsterIndex) {
	_npcMode = false;
	hidePortrait();
	auto &ms = _w.map->monsters();
	if (size_t(monsterIndex) >= ms.size()) return;
	Monster &mo = ms[size_t(monsterIndex)];
	mo.raw[0x60] = mo.raw[0x5B];
	mo.raw[0x61] = mo.raw[0x5C];
	Combat cb(_w, *this);
	Combatant c;
	c.type = 1; c.index = uint8_t(monsterIndex); c.sub = 0;
	c.speed = uint8_t(mo.raw[0x1A] * 2);
	c.attacks = 1;
	c.b11 = mo.raw[0x63];
	c.command = 0x0E;
	c.distance = uint8_t(cb.distanceToParty(int8_t(mo.raw[0x60]), int8_t(mo.raw[0x61])));
	cb.list.push_back(c);
	const unsigned speedAttr = _data.hdspct.at(0x3E8) | (_data.hdspct.at(0x3E9) << 8);
	cb.maxSpeed = mo.raw.at(0x18 + speedAttr);
	const Combat::Outcome o = runFight(cb, false);
	if (o.wiped) gameOver();
	redraw();
}

void Game::handleScriptResult(const ScriptResult &r) {
	if (r.request == 8) startPendingFight(r.monsterIndex);
	else if (r.request == 6) runScriptChain(r.chainScript, kEvMonster, r.monsterIndex);
}

void Game::runScriptChain(int script, int event, int arg8) {
	int curScript = script, curEvent = event, curArg = arg8;
	for (int guard = 0; guard < 32 && !_quit; ++guard) {
		ScriptCall c;
		c.cellScript = curScript;
		c.event = curEvent;
		c.member = 0;
		c.arg8 = curArg;
		const ScriptResult r = _vm.run(c);
		if (r.request == 8) { startPendingFight(r.monsterIndex); break; }
		if (r.request == 6) {
			curScript = r.chainScript;
			curEvent = kEvMonster;
			curArg = r.monsterIndex;
			continue;
		}
		break;
	}
	if (_npcMode) _dialogOpen = false;   // KEH redraws the game screen when a conversation ends
	_npcMode = false;
	hidePortrait();
}

// KEH useUpAmmo (0x11A55): fire one round / spend a one-shot item, re-readying a second copy if there is one.
void Game::useUpAmmoFor(int slot, int itemSlot) {
	Member &m = _w.party(slot);
	const WeaponDef &wd = _w.weaponOf(m.itemId(itemSlot));
	if (!(wd.flags() & 2)) return;
	if (wd.flags() & 1) {
		if (m.itemAmmo(itemSlot) > 0) --m.itemAmmo(itemSlot);
		return;
	}
	const int readiedItem = m.readied() == 0xFF ? 0xFF : m.itemId(m.readied());
	_w.removeItemSlot(m, itemSlot, 0xFF);
	if (readiedItem == 0xFF) return;
	for (int i = 0; i < m.itemCount(); ++i)
		if (m.itemId(i) == readiedItem) { m.readied() = uint8_t(i); break; }
}

// KEH endOfTurn: time always passes; monsters then move and may attack unless the caller says otherwise.
void Game::endOfTurn(bool skipMonsters) {
	passTime();
	if (!skipMonsters && !_quit) moveMonstersAndCheckEncounter();
}

void Game::moveMonstersAndCheckEncounter() {
	Combat cb(_w, *this);
	_w.moveMapEntities();
	_w.placeEntitiesOnMap();
	int n = cb.buildCombatants(false);
	if (n <= 0 && _w.tryRandomEncounter()) {
		message("\r\rUh oh! Here comes trouble!");
		n = cb.buildCombatants(false);
	}
	if (n <= 0) return;
	const Combat::Outcome o = runFight(cb, false);
	if (o.wiped) gameOver();
}

bool Game::askDirection(int &dx, int &dy) {
	_dialogOpen = false;
	_info.clear();
	_printToStrip = true;
	_whichWay = true;
	struct Done { bool &flag; ~Done() { flag = false; } } done{_whichWay};
	for (;;) {
		const int k = readKey();
		if (k == 0xFF) return false;
		int d = -1;
		if (k == 0xFD) d = 1; else if (k == 0xFC) d = 2; else if (k == 0xFA) d = 3; else if (k == 0xFB) d = 4; else if (k == 0xFE) d = 5;
		if (d < 0) continue;
		dx = kDx[d]; dy = kDy[d];
		const int x = _w.disk.mapX + dx, y = _w.disk.mapY + dy;
		if (!_w.map->inBounds(x, y)) continue;
		return true;
	}
}

bool Game::pickMapCell(int &x, int &y) {
	_dialogOpen = false;
	_info.clear();
	_printToStrip = true;
	_whichWay = true;
	struct Done { bool &flag; ~Done() { flag = false; } } done{_whichWay};
	int cx = _w.disk.mapX, cy = _w.disk.mapY;
	_w.map->cell(cx, cy).flags |= 0x40;
	bool ok = false;
	for (;;) {
		redraw();
		const int k = readKey();
		_w.map->cell(cx, cy).flags &= 0xBF;
		if (k == 0xFF) break;
		if (k == 0xFE) { ok = true; break; }
		int d = -1;
		if (k == 0xFD) d = 1; else if (k == 0xFC) d = 2; else if (k == 0xFA) d = 3; else if (k == 0xFB) d = 4;
		if (d > 0 && _w.map->inBounds(cx + kDx[d], cy + kDy[d])) { cx += kDx[d]; cy += kDy[d]; }
		_w.map->cell(cx, cy).flags |= 0x40;
	}
	_w.map->cell(cx, cy).flags &= 0xBF;
	x = cx; y = cy;
	return ok;
}

bool Game::chooseCommandTarget(int slot) {
	if (_npcMode) return true;
	Member &m = _w.party(slot);
	int x, y;
	if (m.b[0x144] == 0x0B && (_w.item(m.b[0x147]).flags & 1)) {
		if (!pickMapCell(x, y)) return false;
	} else {
		int dx, dy;
		if (!askDirection(dx, dy)) return false;
		x = _w.disk.mapX + dx; y = _w.disk.mapY + dy;
	}
	_targetX[slot] = x; _targetY[slot] = y;
	return true;
}

void Game::useItemScriptOnCell(int slot, int event, bool inCombat) {
	const int x = _targetX[slot], y = _targetY[slot];
	if (!_w.map->inBounds(x, y)) return;
	Member &m = _w.party(slot);
	ScriptCall c;
	c.cellScript = _w.map->cell(x, y).script;
	c.event = event;
	c.member = slot;
	c.arg8 = m.b[0x145];
	const ScriptResult r = _vm.run(c);
	if (!r.ran) {
		info("\rThat has no effect.\r");
		return;
	}
	handleScriptResult(r);
	if (!inCombat) endOfTurn();
}

void Game::useWeaponOnCell(int slot, bool inCombat) {
	Member &m = _w.party(slot);
	const int x = _targetX[slot], y = _targetY[slot];
	if (!_w.map->inBounds(x, y)) return;
	MapCell &cell = _w.map->cell(x, y);
	const int item = m.b[0x147];
	const WeaponDef &wd = _w.weaponOf(item);
	const FireMode &fm = wd.modes.at(std::min<size_t>(m.b[0x63 + 6 * m.b[0x145]], wd.modes.size() - 1));
	// KEH rollWeaponVsObject
	int result;
	if (cell.script == 0xFFFF || !_w.scripts || !_w.scripts->has(cell.script) || !(_w.scripts->block(cell.script).eventMask & 0x10)) result = 5;
	else if (cell.w4 == 0) result = 4;
	else {
		const int armor = cell.b3;
		if (armor * 1 >= fm.dmgMax) result = 4;
		else if (100 < _w.rng.range(1, 100)) result = 3;
		else {
			int absorb = _w.rng.range(armor * 1, armor * 2);
			int dmg = std::max(0, _w.rng.range(fm.dmgMin, fm.dmgMax) - absorb);
			cell.w4 = uint16_t(std::max(0, cell.w4 - dmg));
			result = dmg == 0 ? 0 : (cell.w4 == 0 ? 1 : 2);
		}
	}
	const std::string verb = wd.verb();
	auto usesLine = [&]() { info("\r" + m.name() + " " + verb + "..."); };
	switch (result) {
	case 0: case 3:
		usesLine();
		info("\rand misses!\r");
		useUpAmmoFor(slot, m.b[0x145]);
		endOfTurn();
		break;
	case 1: case 2: {
		usesLine();
		ScriptCall c;
		c.cellScript = cell.script;
		c.event = 4;
		c.member = slot;
		c.arg8 = m.b[0x145];
		c.argA = result == 1 ? 1 : 0;
		const ScriptResult r = _vm.run(c);
		if (r.ran) {
			handleScriptResult(r);
			useUpAmmoFor(slot, m.b[0x145]);
			if (!inCombat) endOfTurn();
		} else {
			info("\rYou decide that it wouldn't work.\r");
		}
		break;
	}
	default:
		info("\rYou decide that it wouldn't work.\r");
		break;
	}
}

void Game::useCommandOnCell(int slot, bool inCombat) {
	Member &m = _w.party(slot);
	switch (m.b[0x144]) {
	case 0x0A: useItemScriptOnCell(slot, 3, inCombat); break;
	case 0x0B:
		if (_w.item(m.b[0x147]).flags & 1) useWeaponOnCell(slot, inCombat);
		else useItemScriptOnCell(slot, 2, inCombat);
		break;
	case 0x0E: endOfTurn(); break;
	default: break;
	}
}

void Game::afterRosterScreen(int result) {
	_sheetActive = false;
	if (result < 0) { redraw(); return; }
	_w.lootFlag = false;
	useCommandOnCell(result, false);
	if (_w.lootFlag) lootCell(_w.disk.mapX, _w.disk.mapY);
	redraw();
}

int Game::characterInfo(int partyNum, bool inCombat) {
	const bool npc = inCombat || _npcMode;
	int member = -1;
	_sheetActive = true;
	_sheet = SheetState{};
	int result = -1;
	auto finish = [&](int r) { _sheetActive = false; result = r; };
	while (_sheetActive && !_quit) {
		if (member != partyNum) { member = partyNum; _sheet = SheetState{}; }
		_sheetMember = partyNum;
		Member &m = _w.party(partyNum);
		const int total = m.itemCount();
		const auto active = learnedSkills(_w, m, false), passive = learnedSkills(_w, m, true);
		const int key = readKey();
		auto pageKeys = [&](int k, int leftTo, int rightTo) {
			if (k == 0xFA) { _sheet.page = rightTo; return true; }
			if (k == 0xFB) { _sheet.page = leftTo; return true; }
			return false;
		};
		auto fkey = [&](int k) {
			const int s = k - 0x3B;
			if (s < 0 || s >= _w.partyCount()) return false;
			partyNum = s;
			return true;
		};
		if (key == 0xFF) { finish(-1); break; }
		if (_sheet.page == 0) {
			m.b[0x144] = 0x0A;
			static const char kLetters[] = "SIDWACL";
			const char *p = key < 128 && key > 0 ? std::strchr(kLetters, key) : nullptr;
			if (key == 'V') {
				if (m.b[0x58]) {
					_sheet.showConditions = true;
					readKey();
					_sheet.showConditions = false;
				}
			} else if (p && *p) {
				m.b[0x145] = uint8_t(p - kLetters);
				if (!m.hp() || m.hp() < 1) { message(m.name() + " is incapacitated."); continue; }
				finish(chooseCommandTarget(partyNum) ? partyNum : -1);
			} else if (key == 0xFC) {
				const int shown = std::min(8, total - _sheet.invOffset);
				if (total - _sheet.invOffset > shown) _sheet.invOffset += 8;
			} else if (key == 0xFD) {
				if (_sheet.invOffset >= 8) _sheet.invOffset -= 8;
			} else if (key >= 0x3B && key <= 0x3F) {
				fkey(key);
			} else if (pageKeys(key, 2, 1)) {
			} else if (key >= '1' && key <= '8') {
				const int shown = std::min(8, total - _sheet.invOffset);
				const int n = key - '0';
				if (n > shown) continue;
				const int slot = _sheet.invOffset + n - 1;
				m.b[0x145] = uint8_t(slot);
				if (_npcMode) { finish(partyNum); break; }
				const bool chosen = itemActionMenu(_w, *this, partyNum, slot, inCombat);
				_dialogOpen = false;   // the sheet is redrawn whole
				if (!chosen) continue;
				if (inCombat && (m.b[0x144] == 0x0D || m.b[0x144] == 0x0C)) { finish(partyNum); break; }
				if (m.b[0x144] == 6) { finish(partyNum); break; }
				finish(chooseCommandTarget(partyNum) ? partyNum : -1);
			}
		} else if (_sheet.page == 1) {
			if (key >= 0x3B && key <= 0x3F) { fkey(key); continue; }
			if (pageKeys(key, 0, 2)) continue;
			if (key == 0xFC) { if (int(active.size()) - _sheet.activeOffset > 8) _sheet.activeOffset += 8; continue; }
			if (key == 0xFD) { if (_sheet.activeOffset >= 8) _sheet.activeOffset -= 8; continue; }
			if (key >= '1' && key <= '8') {
				const int n = key - '0';
				if (n > std::min(8, int(active.size()) - _sheet.activeOffset)) continue;
				const int skill = active[size_t(_sheet.activeOffset + n - 1)];
				if (m.hp() < 1) { message(m.name() + " is incapacitated."); continue; }
				m.b[0x145] = uint8_t(skill);
				if (skill == 0 || skill == 0x0B || skill == 4) {
					if (_npcMode) continue;
					if (doctorTreat(_w, *this, partyNum, true, !inCombat)) finish(partyNum);
					continue;
				}
				m.b[0x144] = 0x0A;
				m.b[0x145] = uint8_t(skill + 0x0C);
				if (!inCombat) { finish(chooseCommandTarget(partyNum) ? partyNum : -1); continue; }
				if (m.b[0x145] == 0x1A || m.b[0x145] == 0x19) { finish(partyNum); continue; }
				finish(chooseCommandTarget(partyNum) ? partyNum : -1);
			}
		} else {
			if (key >= 0x3B && key <= 0x3F) { fkey(key); continue; }
			pageKeys(key, 1, 0);
		}
	}
	_sheetActive = false;
	return result;
}

// every member keeps their number and line; those already picked leave theirs blank
void Game::rosterList(const std::string &title, const std::vector<bool> &shown) {
	_rosterBox = "  " + title + "\r";
	for (int i = 0; i < _w.partyCount(); ++i)
		_rosterBox += "\r" + (shown[size_t(i)] ? std::to_string(i + 1) + "> " + _w.party(i).name() : std::string());
}

int Game::rosterPick(const std::vector<bool> &shown) {
	for (;;) {
		const int k = readKey();
		if (k == 0xFF || _quit) return -1;
		const int i = k - '1';
		if (i >= 0 && i < int(shown.size()) && shown[size_t(i)]) return i;
	}
}

void Game::reorderRoster() {
	if (_w.partyCount() < 2) return;
	std::vector<bool> remaining(size_t(_w.partyCount()), true);
	_rosterRows.clear();
	_reordering = true;
	while (int(_rosterRows.size()) < _w.partyCount() - 1) {   // the last one needs no choosing
		rosterList("Pick a Player:", remaining);
		const int pick = rosterPick(remaining);
		if (pick < 0) break;
		_rosterRows.push_back(pick);
		remaining[size_t(pick)] = false;
	}
	if (int(_rosterRows.size()) == _w.partyCount() - 1) {   // Esc leaves the order alone
		for (int i = 0; i < _w.partyCount(); ++i)
			if (remaining[size_t(i)]) _rosterRows.push_back(i);
		uint8_t ids[5];
		for (size_t i = 0; i < _rosterRows.size(); ++i) ids[i] = _w.disk.partyIds[_rosterRows[i]];
		for (size_t i = 0; i < _rosterRows.size(); ++i) _w.disk.partyIds[i] = ids[i];
	}
	_reordering = false;
	_rosterBox.clear();
}

void Game::banishMember() {
	if (_w.partyCount() == 1) { message("Hey! I'm all you've got!!"); return; }
	const std::vector<bool> all(size_t(_w.partyCount()), true);
	rosterList("Banish whom:", all);
	const int pick = rosterPick(all);
	if (pick >= 0) {
		_rosterBox = "Really banish\r" + _w.party(pick).name() + "?\r\r   Y)es  N)o";
		for (;;) {
			const int k = readKey();
			if (k == 'Y') _w.removeMemberFromParty(pick);
			if (k == 'Y' || k == 'N' || k == 0xFF || _quit) break;
		}
	}
	_rosterBox.clear();
}

int Game::rosterScreen() {
	_rosterActive = true;
	int result = -1;
	while (!_quit) {
		const int k = readKey();
		if (k == 0xFF || k == 'L') break;
		if (k >= 0x3B && k <= 0x3F) {
			const int slot = k - 0x3B;
			if (slot >= _w.partyCount()) continue;
			_rosterActive = false;
			result = characterInfo(slot, false);
			break;
		}
		if (k == 'R') reorderRoster();
		else if (k == 'B') banishMember();
	}
	_rosterActive = false;
	return result;
}

void Game::quitMenu() {
	for (;;) {
		openDialog();
		_dialog = "Your choice?\r\r\r1. Quit (without saving)\r3. Quit (save game)\r5. Just save!\r\rN)evermind";
		redraw();
		int k = readKey();
		if (k >= 'a' && k <= 'z') k -= 32;
		if (k == 0xFF || k == 'N') break;
		if (k != '1' && k != '3' && k != '5') continue;
		if (k != '1') {
			if (_saveDir.empty() || !saveGame(_w, _saveDir, _saveSlot)) message("Unable to save the game.");
		}
		if (k != '5') _quit = true;
		break;
	}
	_dialogOpen = false;
	redraw();
}

// eight to a page; the corner shows which way there is more
int Game::lootPick(const std::vector<std::string> &rows, int &top) {
	const int count = int(rows.size());
	if (top >= count) top = std::max(0, top - 8);
	for (;;) {
		const int shown = std::min(8, count - top);
		clearWindow();
		openDialog();
		const char marker = count <= 8 ? ' ' : char(top == 0 ? 0x19 : top + shown >= count ? 0x18 : 0x1A);
		_dialog = std::string(1, marker) + " You find these items:\r\r";
		for (int i = 0; i < shown; ++i)
			_dialog += (std::to_string(i + 1) + "> " + rows[size_t(top + i)]).substr(0, 24) + "\r";
		const int k = readKey();
		if (k >= '1' && k < '1' + shown) { clearWindow(); return top + k - '1'; }
		if (k >= 0x3B && k <= 0x3F) { clearWindow(); return shopFKey(k - 0x3B); }
		if (k == 0xFF || _quit) { clearWindow(); return -1; }
		if (k == 0xFD && top >= 8) top -= 8;
		else if (k == 0xFC && top + 8 < count) top += 8;
	}
}

void Game::lootCell(int x, int y) {
	if (!_w.map->inBounds(x, y) || !(_w.map->cell(x, y).flags & 0x80)) return;
	int member = 0;
	for (int i = 0; i < _w.partyCount(); ++i)
		if (World::conState(_w.party(i)) < 1) { member = i; break; }
	bool emptied = false;
	int top = 0;
	for (;;) {
		auto &items = _w.map->groundItems();
		std::vector<size_t> here;
		for (size_t i = 0; i < items.size(); ++i)
			if (items[i].x == x && items[i].y == y) here.push_back(i);
		if (here.empty()) { emptied = true; break; }
		std::vector<std::string> names;
		for (size_t i : here) {
			const GroundItem &g = items[i];
			char row[48];
			if (g.item == 1) std::snprintf(row, sizeof row, "%4u Dollars", unsigned(g.qty));
			else std::snprintf(row, sizeof row, "%2u %s", unsigned(g.qty), _w.item(g.item).name.c_str());
			names.push_back(row);
		}
		_lootTaker = member;
		const int pick = lootPick(names, top);
		if (pick <= shopFKey(0)) {   // F1-F5: who takes the next item
			const int n = shopFKey(0) - pick;
			if (n < _w.partyCount()) {
				if (World::conState(_w.party(n)) < 1) member = n;
				else message(_w.party(n).name() + " is incapacitated.");
			}
			continue;
		}
		if (pick < 0) break;
		_lootTaker = -1;
		GroundItem &g = items[here[size_t(pick)]];
		Member &m = _w.party(member);
		bool remove = false;
		if (g.item == 1) {
			_w.disk.cash += g.qty;
			remove = true;
		} else {
			applyItemEffect(_w, m, _w.item(g.item), false);
			if (_w.isUnique(g.item)) {
				_w.disk.uniqueItems |= uint8_t(1u << _w.item(g.item).uniqueBit);
				remove = true;
			} else if (m.itemCount() < 32) {
				_w.initItemSlot(m, m.itemCount(), g.item);
				++m.itemCount();
				if (--g.qty == 0) remove = true;
			} else {
				message(m.name() + "\rhas too much to carry\ralready.");
			}
		}
		if (remove) items.erase(items.begin() + long(here[size_t(pick)]));
	}
	_lootTaker = -1;
	_dialogOpen = false;   // Esc, or nothing left: the list goes
	bool any = false;
	for (const GroundItem &g : _w.map->groundItems()) if (g.x == x && g.y == y) any = true;
	if (!any) {
		_w.map->cell(x, y).flags &= 0x7F;
		if (emptied) runScriptChain(_w.map->cell(x, y).script, 5);
	}
}

// KEH writeIndexedString: numbered from 1, 0 says nothing
void Game::offMapMessage(int n) {
	static const char *kText[4] = {"\rYou see miles of impassable ocean and you decide to turn back.\r", "\rThere are roads around here somewhere!\r",
	                               "\rTry using the road, friend.\r", "\r            hic!\r"};
	if (n >= 1 && n <= 4) info(kText[n - 1]);
}

bool Game::movePartyStep(int dir, bool forced) {
	World &w = _w;
	_dialogOpen = false;
	_info.clear();
	_printToStrip = true;
	bool mutagenic = false;
	for (int i = 0; i < w.partyCount(); ++i)
		if (w.party(i).hp() > 0 && w.party(i).b[0x57] != 0) mutagenic = true;
	if (!forced && mutagenic && w.rng.range(1, 100) <= 10) {
		dir = w.rng.range(1, 4);
		offMapMessage(4);   // the party staggers
	}
	if (dir >= 1 && dir <= 4) w.partyDir = dir;         // KEH setPartyFacing
	const int nx = w.disk.mapX + kDx[dir], ny = w.disk.mapY + kDy[dir];
	if (!w.map->inBounds(nx, ny)) {
		offMapMessage(w.map->offMapMsg());
		endOfTurn();
		redraw();
		return !_quit;
	}
	const int px = w.disk.mapX, py = w.disk.mapY;
	const int curMap = w.mapNo;
	runScriptChain(w.map->cell(px, py).script, 1);        // event 1: leaving the cell
	if (_quit) return false;
	if (w.mapNo != curMap || w.disk.mapX != px || w.disk.mapY != py) {   // a script moved us
		endOfTurn(forced);
		lootCell(w.disk.mapX, w.disk.mapY);
		redraw();
		return !_quit;
	}

	// monster on the target cell?
	for (size_t i = 0; i < w.map->monsters().size(); ++i) {
		Monster &m = w.map->monsters()[i];
		if (m.x() == nx && m.y() == ny) {
			m.raw[0x50] &= 0x7F;
			runScriptChain(m.script(), kEvMonster, int(i));
			endOfTurn(forced);
			redraw();
			return !_quit;
		}
	}
	const bool passable = w.isCellPassable(nx, ny);
	if (passable) w.setPartyPosition(nx, ny);
	passTime();
	runScriptChain(w.map->cell(nx, ny).script, kEvEnter);      // event 0: stepping onto / bumping into the cell
	if (!_quit && !forced) moveMonstersAndCheckEncounter();   // time has already passed, before the script
	lootCell(w.disk.mapX, w.disk.mapY);
	redraw();
	return !_quit;
}

void Game::run() {
	// KEH _main: draws the welcome message and stamps the monsters onto the map before the first key.
	_w.placeEntitiesOnMap();
	redraw();
	while (!_quit) {
		const int k = nextKey();
		if (k < 0) break;
		_dialogOpen = false;
		switch (k) {
		case 0xFD: movePartyStep(1); break;
		case 0xFC: movePartyStep(2); break;
		case 0xFA: movePartyStep(3); break;
		case 0xFB: movePartyStep(4); break;
		case 0xFF: endOfTurn(); redraw(); break;       // ESC / idle: let time pass
		case 'E': {   // engage nearby enemies
			Combat cb(_w, *this);
			if (cb.buildCombatants(true) > 0) {
					if (runFight(cb, true).wiped) gameOver();
			}
			redraw();
			break;
		}
		case 0x3B: case 0x3C: case 0x3D: case 0x3E: case 0x3F:
			if (k - 0x3B < _w.partyCount()) afterRosterScreen(characterInfo(k - 0x3B, false));
			break;
		case 'A': afterRosterScreen(rosterScreen()); break;
		case 'Q': quitMenu(); break;
		default: redraw(); break;
		}
	}
}

} // namespace fod

namespace fod {

void Game::hidePortrait() {
	_portraits.clear();
	_combatView = false;
}

void Game::stepPortrait() {
	for (Portrait &p : _portraits) {
		const Bytes &d = p.set->data();
		if (p.pos >= d.size()) continue;
		if (d[p.pos] == 0xFF) p.pos = p.set->scriptStart();
		const size_t n = d[p.pos];
		for (size_t i = 0; i < n && p.pos + 1 + i < d.size(); ++i) p.set->blit(_portraitCanvas, d[p.pos + 1 + i], p.ox, p.oy);
		p.pos += n + 1;
	}
}

void Game::showWindowPicture(int pictureId) {
	hidePortrait();
	_portraitCanvas.clear();
	if (!loadPortrait(pictureId, 144, 96)) return;
	_portraits.back().inWindow = true;
	stepPortrait();
}

void Game::fightNearby() {
	Combat cb(_w, *this);
	if (cb.buildCombatants(false) > 0) runFight(cb, false);
}

void Game::useCommandInCombat(int slot) {
	_targetX[slot] = _w.disk.mapX; _targetY[slot] = _w.disk.mapY;
	_w.lootFlag = false;
	useCommandOnCell(slot, true);
}

} // namespace fod

namespace fod {

// Script op 74 (KEH showEndingScreen): full-screen picture from FPICT/DPICT/KPICT/EPICT; picture 3 ends the game.
void Game::ending(int n) {
	static const char *files[4] = {"FPICT", "DPICT", "KPICT", "EPICT"};
	if (n < 0 || n > 3) return;
	const Bytes pic = lzssDecode(readFile(_data.dir + "/" + files[n]));
	for (int y = 0; y < 200; ++y)
		for (int x = 0; x < 160 && size_t(y) * 160 + size_t(x) < pic.size(); ++x) {
			_screen.put(x * 2, y, pic[size_t(y) * 160 + size_t(x)] >> 4);
			_screen.put(x * 2 + 1, y, pic[size_t(y) * 160 + size_t(x)] & 15);
		}
	_platform.present(_screen);
	if (_platform.waitKey() < 0) { _quit = true; return; }
	if (n == 3) {
		_dialogOpen = false;
		message("\r\r\r    See you later...!");
		_quit = true;
		return;
	}
	redraw();
}

} // namespace fod

namespace fod {

int Game::nextKey() {
	for (;;) {
		if (_portraits.empty()) return _platform.waitKey();
		const int k = _platform.waitKeyTimeout(165);   // KEH animationTick: every 3 BIOS ticks
		if (k != -2) return k;
		stepPortrait();
		redraw();
	}
}

// KEH loadCombatPortraits / animationTick for one picture: the set's script (at the offset in header bytes 1-2) is a list of
// {count, frame...} entries; each tick draws the next entry's frames over the picture window, 0xFF restarts the list.
bool Game::loadPortrait(int pictureId, int ox, int oy) {
	static const char *names[3] = {"KANI", "FANI", "DANI"};
	const int disk = mapDisk(_w.mapNo);
	const std::string file = _data.dir + "/" + names[disk == 2 ? 1 : disk == 3 ? 2 : 0];
	Portrait p;
	try {
		Archive ar(file, 53);
		if (!ar.has(size_t(pictureId))) return false;
		p.set = std::make_unique<PictureSet>(ar.chunkLzss(size_t(pictureId)));
	} catch (const std::exception &) { return false; }
	p.id = pictureId; p.ox = ox; p.oy = oy;
	p.pos = p.set->scriptStart();
	_portraits.push_back(std::move(p));
	return true;
}

void Game::showPortrait(int pictureId) {
	hidePortrait();
	_portraitCanvas.clear();
	if (loadPortrait(pictureId, 8, 8)) stepPortrait();
}

} // namespace fod

namespace fod {

} // namespace fod
