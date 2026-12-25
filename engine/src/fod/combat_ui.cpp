// The combat screen (KEH runCombat's command phase and drawing): three portraits, a lower window for menus and scrolling
// messages, and the party status with each member's chosen command.
#include "fod/game.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace fod {

namespace {

constexpr int kFiller = 0x33;     // KEH loadCombatPortraits pads the three windows with this picture
constexpr int kLineMs = 250;      // about the scroll delay of the default text speed (not measured)

int rd16(const uint8_t *p) { return int16_t(p[0] | (p[1] << 8)); }

std::string hdsString(const Bytes &b, size_t at, size_t n) {
	if (at + n > b.size()) return "";
	return std::string(reinterpret_cast<const char *>(&b[at]), strnlen(reinterpret_cast<const char *>(&b[at]), n));
}

} // namespace

// ---------------------------------------------------------------- portraits
// KEH addCombatant: the first three enemies take a window each; later ones replace a repeated picture.
void Game::combatPortraits(const Combat &cb) {
	std::vector<int> ids;
	std::vector<std::string> names;
	for (const Combatant &c : cb.list) {
		if (c.type == 0) continue;
		if (ids.size() < 3) { ids.push_back(c.b11); names.push_back(cb.attackerName(c)); continue; }
		for (size_t i = 0; i < 3; ++i) {
			const size_t j = (i + 1) % 3;
			if (ids[i] != ids[j]) continue;
			const size_t at = j ? j : 2;
			ids[at] = c.b11; names[at] = cb.attackerName(c);
			break;
		}
	}
	const size_t enemies = ids.size();
	ids.resize(3, kFiller);
	names.resize(3);
	// window origins in the order the pictures fill them: middle, left, right (two enemies: left, right, middle)
	static const int kThree[3] = {112, 8, 216}, kTwo[3] = {8, 216, 112};
	const int *xs = enemies == 2 ? kTwo : kThree;
	for (int i = 0; i < 3; ++i) _cv.names[i].clear();
	for (size_t i = 0; i < 3; ++i) _cv.names[xs[i] == 8 ? 0 : xs[i] == 112 ? 1 : 2] = names[i];
	std::vector<int> wanted = ids;
	wanted.push_back(int(enemies == 2));
	if (wanted == _cv.pictures && !_portraits.empty()) return;
	_cv.pictures = wanted;
	hidePortrait();
	_portraitCanvas.clear();
	for (size_t i = 0; i < 3; ++i) loadPortrait(ids[i], xs[i], 8);
	_combatView = true;
	stepPortrait();
}

// ---------------------------------------------------------------- drawing
void Game::drawCombat() {
	renderEncounterScreen(_screen, _assets, _w, _cv.highlight, 4, _cv.rows);
	for (const Portrait &p : _portraits)
		for (int y = 0; y < 96; ++y)
			for (int x = 0; x < 96; ++x) _screen.put(p.ox + x, p.oy + y, _portraitCanvas.get(p.ox + x, p.oy + y));
	for (int i = 0; i < 3; ++i) {
		const std::string n = _cv.names[i].substr(0, 12);
		if (!n.empty()) drawText(_screen, _assets, 1 + 13 * i + (12 - int(n.size())) / 2, 12, n);
	}
	if (_cv.prompt.empty()) {
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < 40; ++c)
				if (_cv.log[r][c] != ' ') drawGlyph(_screen, _assets, c * 8, (14 + r) * 8, uint8_t(_cv.log[r][c]));
	} else {
		for (const CombatText &t : _cv.prompt) drawText(_screen, _assets, t.col, 14 + t.row, t.text);
	}
	const ShopList *l = _cv.list;
	if (!l) return;
	// KEH window9 over the portraits, between two vertical border pieces (dseg:2B33 / 2B42 in the running program)
	for (int y = 8; y < 13 * 8; ++y)
		for (int x = 8 * 8; x < 32 * 8; ++x) _screen.put(x, y, 0);
	static const uint8_t kLeft[13] = {0xAD, 0x82, 0x82, 0xB3, 0xB6, 0xB7, 0xB8, 0x82, 0x8A, 0x8A, 0x8A, 0x82, 0};
	static const uint8_t kRight[13] = {0xAE, 0xAE, 0xAE, 0xAE, 0xAE, 0xAE, 0xAE, 0xAB, 0xAF, 0x82, 0x82, 0xB9, 0};
	for (int i = 0; i < 12; ++i) {
		drawGlyph(_screen, _assets, 7 * 8, (1 + i) * 8, kLeft[i]);
		drawGlyph(_screen, _assets, 32 * 8, (1 + i) * 8, kRight[i]);
	}
	const int count = int(l->rows.size()), shown = std::min(8, count - _cv.top);
	if (count > 8) drawGlyph(_screen, _assets, 8 * 8, 8, _cv.top == 0 ? 0x19 : _cv.top + shown >= count ? 0x18 : 0x1A);
	drawText(_screen, _assets, 10, 1, l->title);
	for (int i = 0; i < shown; ++i)
		drawText(_screen, _assets, 8, 1 + l->firstRow + i, std::to_string(i + 1) + ">" + l->rows[size_t(_cv.top + i)],
		         size_t(_cv.top + i) < l->inverse.size() && l->inverse[size_t(_cv.top + i)]);
}

// ---------------------------------------------------------------- the lower window
void Game::clearCombatLog() {
	std::memset(_cv.log, ' ', sizeof _cv.log);
	_cv.col = 0;
	_cv.row = 3;
	_cv.newLine = false;
	_cv.prompt.clear();
}

// KEH writeString in window8: words wrap at 40 columns, the window scrolls, and each line break takes a moment.
void Game::logPrint(const std::string &text) {
	_cv.prompt.clear();
	auto feed = [&]() {
		_cv.col = 0;
		if (_cv.row < 3) { ++_cv.row; return; }
		std::memmove(_cv.log[0], _cv.log[1], 40 * 3);
		std::memset(_cv.log[3], ' ', 40);
	};
	auto pending = [&]() { if (_cv.newLine) { feed(); _cv.newLine = false; } };
	std::string word;
	auto flush = [&]() {
		if (word.empty()) return;
		pending();
		if (_cv.col + int(word.size()) > 40) feed();
		for (char ch : word)
			if (_cv.col < 40) _cv.log[_cv.row][_cv.col++] = ch;
		word.clear();
	};
	for (char ch : text) {
		if (ch == '\r') {
			flush();
			pending();
			_cv.newLine = true;
			redraw();
			if (!_platform.delay(kLineMs)) _quit = true;
		} else if (ch == ' ') {
			flush();
			pending();
			if (_cv.col < 40) ++_cv.col;
		} else {
			word += ch;
		}
	}
	flush();
	redraw();
}

void Game::combatPrompt(std::vector<CombatText> lines) {
	_cv.prompt = std::move(lines);
}

static int centred(const std::string &s, int width = 40) { return std::max(0, (width - int(s.size())) / 2); }

void Game::combatNotice(const std::string &text) {
	combatPrompt({{centred(text), 1, text}});
	readKey();
}

int Game::combatList(const std::string &title, const std::vector<std::string> &rows) {
	ShopList list;
	list.title = title;
	list.rows = rows;
	list.firstRow = 2;
	const int count = int(rows.size());
	int top = 0, pick = -1;
	while (!_quit) {
		_cv.list = &list;
		_cv.top = top;
		const int k = readKey();
		if (k >= '1' && k <= '8' && top + (k - '1') < count) { pick = top + (k - '1'); break; }
		if (k == 0xFD && top >= 8) top -= 8;
		else if (k == 0xFC && top + 8 < count) top += 8;
		else if (k == 0xFF) break;
	}
	_cv.list = nullptr;
	return pick;
}

// ---------------------------------------------------------------- choosing commands
// KEH chooseTarget: the list appears only when there is more than one enemy to pick from.
int Game::combatTarget(Combat &cb, int slot, int range) {
	std::vector<int> enemies;
	std::vector<std::string> rows;
	int lastCount = 1;
	for (size_t i = 0; i < cb.list.size(); ++i) {
		const Combatant &c = cb.list[i];
		if (c.type == 0) continue;
		int count = 1;
		std::string name;
		if (c.type == 1) name = _w.map->monsters().at(c.index).name();
		else {
			const uint8_t *g = &_w.map->groups().at(c.index).raw[0xE + 0x16 * c.sub];
			count = g[0xF];
			name = _data.archetypes.enemies().at(g[0]).name;
		}
		if (count > 1) name += 's';
		lastCount = count;
		char buf[48];
		std::snprintf(buf, sizeof buf, " %d %-14.14s %3d'", count, name.c_str(), c.distance * 10);
		enemies.push_back(int(i));
		rows.push_back(buf);
	}
	if (enemies.empty()) return -1;
	int pick = 0;
	if (enemies.size() > 1 || (cb.list[size_t(enemies[0])].type == 2 && lastCount > 1)) pick = combatList("Choose a target..", rows);
	if (pick < 0) return -1;
	int x, y, hp;
	if (!cb.combatantPos(cb.list[size_t(enemies[size_t(pick)])], x, y, hp) || !cb.withinRadiusOfParty(range, x, y)) {
		combatNotice("That target is out of your range.");
		return -1;
	}
	(void)slot;
	return enemies[size_t(pick)];
}

bool Game::combatAttack(Combat &cb, int slot, Combatant &rec) {
	Member &m = _w.party(slot);
	const int ready = m.b[0x4A];
	m.b[0x144] = 0;
	m.b[0x145] = uint8_t(ready);
	m.b[0x146] = 1;
	int range = 1;
	const WeaponDef *wd = nullptr;
	if (ready != 0xFF) {
		wd = &_w.weaponOf(m.itemId(ready));
		const bool jammed = m.b[0x65 + 6 * ready] & 1;
		if ((wd->flags() & 1) && (jammed || m.b[0x64 + 6 * ready] == 0)) {
			combatNotice(std::string("Your weapon is ") + (jammed ? "jammed." : "empty."));
			return false;
		}
		range = cb.rangeBand(m.itemId(ready));
	}
	const int target = combatTarget(cb, slot, range);
	if (target < 0) return false;
	// KEH chooseFiringMode: asked only when the weapon can fire a burst and holds enough for one
	if (wd && wd->flags()) {
		const size_t mode = std::min<size_t>(m.b[0x63 + 6 * ready], wd->modes.size() - 1);
		const int burst = wd->modes.at(mode).burst, ammo = m.b[0x64 + 6 * ready];
		if (burst > 1 && ammo >= burst) {
			combatPrompt({{centred("Choose a firing mode:"), 0, "Choose a firing mode:"},
			              {14, 1, "S)ingle fire."}, {14, 2, "B)urst."}, {14, 3, "F)ull auto."}});
			for (;;) {
				const int k = readKey();
				if (k == 0xFF) return false;
				if (k == 'S') break;
				if (k == 'B') { m.b[0x144] = 1; m.b[0x146] = uint8_t(burst); break; }
				if (k == 'F') { m.b[0x144] = 2; m.b[0x146] = uint8_t(ammo); break; }
			}
		}
	}
	const Combatant &t = cb.list[size_t(target)];
	rec.tType = t.type; rec.tIndex = t.index; rec.tSub = t.sub;
	rec.command = 4;
	return true;
}

// L)oad/unjam: unjam a jammed weapon, otherwise choose ammunition for it.
bool Game::combatLoad(int slot, Combatant &rec) {
	Member &m = _w.party(slot);
	const int ready = m.b[0x4A];
	if (ready == 0xFF) { combatNotice("Your weapon is not reloadable."); return false; }
	if (m.b[0x65 + 6 * ready] & 1) { m.b[0x145] = uint8_t(ready); rec.command = 6; return true; }
	const WeaponDef &wd = _w.weaponOf(m.itemId(ready));
	if (!(wd.flags() & 1)) {
		const std::string first = _w.item(m.itemId(ready)).name + "'s", second = "are not reloadable.";
		combatPrompt({{centred(first), 1, first}, {centred(second), 2, second}});
		readKey();
		return false;
	}
	std::vector<int> slots;
	std::vector<std::string> rows;
	for (size_t mode = 0; mode < wd.modes.size(); ++mode)
		for (int i = 0; i < m.itemCount(); ++i) {
			if (m.itemId(i) != wd.modes[mode].ammoType) continue;
			m.b[0x63 + 6 * i] = uint8_t(mode);
			m.b[0x64 + 6 * i] = wd.modes[mode].clip;
			slots.push_back(i);
			rows.push_back(" " + _w.item(m.itemId(i)).name);
			break;
		}
	if (slots.empty()) { combatNotice("You have no ammo for this weapon."); return false; }
	const int pick = slots.size() > 1 ? combatList("Load Which Ammo?", rows) : 0;
	if (pick < 0) return false;
	m.b[0x145] = uint8_t(slots[size_t(pick)]);
	rec.command = 5;
	return true;
}

// W)eapon: ready another weapon, or bare hands.
bool Game::combatWeapon(int slot, Combatant &rec) {
	Member &m = _w.party(slot);
	std::vector<int> slots;
	std::vector<std::string> rows;
	if (m.b[0x4A] != 0xFF) { slots.push_back(0xFF); rows.push_back(" Hands"); }
	for (int i = 0; i < m.itemCount(); ++i)
		if (m.itemId(i) != 0xFF && i != m.b[0x4A] && (_w.item(m.itemId(i)).flags & 1)) {
			slots.push_back(i);
			rows.push_back(" " + _w.item(m.itemId(i)).name);
		}
	if (slots.empty()) { combatNotice("You have no other weapons."); return false; }
	const int pick = combatList("Weapons", rows);
	if (pick < 0) return false;
	m.b[0x145] = uint8_t(slots[size_t(pick)]);
	rec.command = 7;
	return true;
}

// U)se: the character sheet, where a skill or item is chosen.
bool Game::combatUse(Combat &cb, int slot, Combatant &rec) {
	Member &m = _w.party(slot);
	if (characterInfo(slot, true) == -1) return false;
	int command = m.b[0x144];
	if (command == 0x0A && m.b[0x145] == 0x1A) {
		const int target = combatTarget(cb, slot, 1);
		if (target < 0) return false;
		const Combatant &t = cb.list[size_t(target)];
		rec.tType = t.type; rec.tIndex = t.index; rec.tSub = t.sub;
		command = 3;
	} else if (command == 0x0A && m.b[0x145] == 0x19) {
		command = 2;
	}
	if (command == 0x0E) return false;
	m.b[0x144] = uint8_t(command);
	rec.command = uint8_t(command);
	return true;
}

// KEH drawCombatCommandRow
std::string Game::commandRow(const Combat &cb, int slot, const Combatant &rec) const {
	static const char *kVerbs[16] = {"Get closer", "Evade", "Use shriek", "Stun ", "Attack ", "Reload with ", "Unjam ", "Equip ",
	                                 "Heal ", "Cure ", "Use ", "Use ", "Trade ", "Drop ", "(Incapacitated)", "Run away"};
	const Member &m = _w.party(slot);
	const int arg = m.b[0x145];
	auto itemName = [&](int s) { return s == 0xFF ? std::string("Hands") : _w.item(m.b[0x62 + 6 * size_t(s)]).name; };
	std::string what;
	switch (rec.command) {
	case 3: case 4: {
		Combatant t;
		t.type = rec.tType; t.index = rec.tIndex; t.sub = rec.tSub;
		what = cb.attackerName(t);
		break;
	}
	case 5: case 11: case 12: case 13: what = itemName(arg); break;
	case 6: what = itemName(m.b[0x4A]); break;
	case 7: what = itemName(arg); break;
	case 8: case 9: what = _w.party(std::min<int>(m.b[0x146], _w.partyCount() - 1)).name(); break;
	case 10:
		what = arg < 0x0C ? hdsString(_data.hdspct, 6 + 24 * size_t(arg), 16) : hdsString(_data.hdspct, 0x1E + 22 * size_t(arg), 16);
		break;
	default: break;
	}
	char name[16];
	std::snprintf(name, sizeof name, "%-12.12s ", m.name().c_str());
	return name + std::string(kVerbs[rec.command & 15]) + what;
}

std::function<Combat::GroupAction(Combat &, int, Combatant &)> Game::combatCommands() {
	return [this](Combat &cb, int slot, Combatant &rec) {
		Member &m = _w.party(slot);
		// members out of action show as such
		for (int i = 0; i < _w.partyCount(); ++i) {
			if (i >= slot) _cv.rows[i].clear();
			Combatant idle;
			idle.command = 0x0E;
			if (i < slot && !_w.isActive(_w.party(i))) _cv.rows[i] = commandRow(cb, i, idle);
		}
		while (!_quit) {
			_cv.highlight = slot;
			const std::string title = m.name() + ", choose:";
			combatPrompt({{centred(title, 38), 0, title}, {2, 2, "Run"}, {2, 3, "Evade"}, {15, 2, "Attack"},
			              {15, 3, "Load/unjam"}, {30, 2, "Weapon"}, {30, 3, "Use"}});
			const int k = readKey();
			bool chosen = false;
			if (k == 0xFF && slot > 0) return Combat::GroupAction::Back;
			if (k == 'R') {
				combatPrompt({{centred("Choose a method:"), 0, "Choose a method:"},
				              {centred("G)et closer    F)lee"), 2, "G)et closer    F)lee"}});
				int k2 = 0;
				while (k2 != 'G' && k2 != 'F' && k2 != 0xFF && !_quit) k2 = readKey();
				if (k2 == 0xFF) continue;
				if (k2 == 'F') {
					int dx, dy;
					if (!askDirection(dx, dy)) continue;
					_fleeDir = dx > 0 ? 3 : dx < 0 ? 4 : dy < 0 ? 1 : dy > 0 ? 2 : 5;
				}
				for (int i = 0; i < _w.partyCount(); ++i) {
					Combatant all;
					all.command = k2 == 'G' ? 0 : 0x0F;
					_cv.rows[i] = commandRow(cb, i, all);
				}
				return k2 == 'G' ? Combat::GroupAction::GetCloser : Combat::GroupAction::Flee;
			}
			if (k == 'E') { rec.command = 1; rec.speed = uint8_t(rec.speed * 2); chosen = true; }
			else if (k == 'A') chosen = combatAttack(cb, slot, rec);
			else if (k == 'L') chosen = combatLoad(slot, rec);
			else if (k == 'W') chosen = combatWeapon(slot, rec);
			else if (k == 'U') chosen = combatUse(cb, slot, rec);
			if (chosen) {
				_cv.rows[slot] = commandRow(cb, slot, rec);
				return Combat::GroupAction::None;
			}
		}
		rec.command = 0x0E;
		return Combat::GroupAction::None;
	};
}

Combat::Outcome Game::runFight(Combat &cb, bool useMaxRange) {
	_dialogOpen = false;
	_cv = CombatView{};
	clearCombatLog();
	combatPortraits(cb);
	if (!cb.commands) {
		cb.commands = combatCommands();
		cb.confirm = [this, &cb]() {
			// inactive members after the last one asked
			for (int i = 0; i < _w.partyCount(); ++i)
				if (!_w.isActive(_w.party(i))) {
					Combatant idle;
					idle.command = 0x0E;
					_cv.rows[i] = commandRow(cb, i, idle);
				}
			_cv.highlight = -1;
			combatPrompt({{centred("Use these commands?"), 0, "Use these commands?"}, {16, 2, "Y)es  N)o"}});
			int k = 0;
			while (k != 'Y' && k != 'N' && !_quit) k = readKey();
			for (std::string &r : _cv.rows) r.clear();
			if (k == 'N') return false;
			clearCombatLog();
			return true;
		};
	}
	cb.roundBegins = [this, &cb]() { combatPortraits(cb); };
	cb.fightOver = [this]() {
		_combatView = false;
		hidePortrait();
		_dialogOpen = false;
	};
	const Combat::Outcome o = cb.run(useMaxRange);
	_combatView = false;
	hidePortrait();
	if (o.fled && !_quit) movePartyStep(_fleeDir, true);   // KEH: a party that got away steps off the way it chose
	return o;
}

} // namespace fod
