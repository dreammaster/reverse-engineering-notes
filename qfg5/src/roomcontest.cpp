/*
 * The Chief Thief contest of the Thieves' Guild (QGGame +0x258, sub_4110F0): a betting game against five thieves, one turn a day.
 *
 * The rivals' bets are worked out when the page is opened, for each day since it last was (sub_40FEB0, sub_4103D0). The pot grows with every
 * bet; rivals drop out as it grows, and once it passes 10000 drachmas the hero's victory is flagged (170), which the rooms act on. The page's
 * words are lines (20, 8, n) of tree 285, and where things lie on it is as in the exe's table of widgets (0x551010).
 *
 * The game keeps its figures in QGGame: +0x304 the day last worked out, +0x308 the bet, +0x310 the entry fee, +0x314 the pot, +0x318 the least
 * bet, +0x31C what the hero last bet, +0x322 the hero's state (a line of the tree). Entering is skill 143, which flags it.
 */
#include "roomengine.h"
#include <algorithm>
#include <stdio.h>

namespace {
enum { kContestTree = 285, kNameTree = 199 };
enum { kDayDone = 0x304, kBet = 0x308, kFee = 0x310, kPot = 0x314, kLeast = 0x318, kLastBet = 0x31C, kHeroState = 0x320 };
/** Story flags: in the contest, the pot won, out of it again, and those that keep a rival away. */
enum { kEnteredSkill = 143, kPotWon = 170, kFolded = 173, kNoRival0 = 546, kNoRival0Also = 550, kNoRival1 = 94 };
/** The states of a player, as conditions of their lines. */
enum { kCall = 25, kRaise = 28, kUnknown = 35, kOut = 82 };
enum { kRivals = 5, kLeastRaise = 10, kMostBet = 9999999, kPotToWin = 10000 };
enum { kDone = 1, kTurn, kFold, kUp, kDown, kHelp, kYes, kNo, kBack };
enum { kTable, kAsking };
/** The rivals' nouns in the tree of names. */
const int kRivalNouns[kRivals] = {21, 9, 20, 38, 39};
} // End of anonymous namespace

std::string RoomEngine::contestLine(int cond) const {
	std::string text = _world->lineText(kContestTree, 20, 8, cond);
	for (std::string::size_type cr; (cr = text.find('\r')) != std::string::npos;)
		text.erase(cr, 1);
	while (!text.empty() && text.back() == '\n')
		text.pop_back();
	return text;
}

int RoomEngine::contestState() const {
	return (int)(read32(_game + kHeroState) >> 16);
}

void RoomEngine::setContestState(int state) {
	write32(_game + kHeroState, (read32(_game + kHeroState) & 0xFFFF) | (uint32_t)state << 16);
}

/* sub_4103D0: a rival takes their turn, answering the hero's raise if there was one. */
void RoomEngine::contestRival(int rival, int state, int amount, bool raised) {
	if (_contestRivals[rival] == kOut)
		return;
	const int hero = (int)read32(_game + kLastBet);
	int bet = (int)read32(_game + kBet);
	if (raised && hero > 50) {
		if (hero <= 100) {
			if (rival == 2) {
				state = kRaise;
				amount = 80;
			}
		} else if (rival == 2) {
			state = kRaise;
			amount = hero <= 300 ? 400 : 800 - bet;
		} else if (rival == 4 && hero <= 600) {
			state = kRaise;
			amount = hero <= 300 ? 40 : 200;
		} else {
			state = kCall;
			amount = 0;
		}
	}
	_contestRivals[rival] = state;
	bet += amount;
	write32(_game + kBet, (uint32_t)bet);
	write32(_game + kPot, read32(_game + kPot) + (uint32_t)bet);
}

/* sub_40FEB0: the days since the page was last open. */
void RoomEngine::contestDays() {
	for (int &rival : _contestRivals)
		if (rival != kOut)
			rival = kUnknown;
	const int today = day();
	const int done = (int)read32(_game + kDayDone);
	if (done != today) {
		for (int d = done + 1; d <= today; d++) {
			const int pot = (int)read32(_game + kPot), hero = (int)read32(_game + kLastBet);
			if (flag(kNoRival0) || flag(kNoRival0Also) || pot > kPotToWin)
				_contestRivals[0] = kOut;
			if (flag(kNoRival1) || pot > kPotToWin) {
				_contestRivals[1] = kOut;
				if (pot > kPotToWin) {
					setFlag(kPotWon, true);
					_contestRivals[2] = kOut;
				}
			}
			if (pot > 3000 || hero > 300)
				_contestRivals[3] = kOut;
			if (pot > 6000 || hero > 600)
				_contestRivals[4] = kOut;
			const bool raised = flag(kEnteredSkill) && contestState() == kRaise;
			const int weekday = (d - 1) % 7;
			if (weekday == 0) {
				write32(_game + kBet, 50);
				contestRival(2, kRaise, 30, raised);
				continue;
			}
			if (weekday != 4) {
				if (weekday != 1)
					contestRival(0, kCall, 0, raised);
				contestRival(1, kCall, 0, raised);
			}
			if (weekday <= 3)
				contestRival(2, kRaise, 30, raised);
			if (weekday == 6)
				contestRival(3, kCall, 0, raised);
			if (weekday >= 4)
				contestRival(4, kRaise, 20, raised);
		}
		write32(_game + kDayDone, (uint32_t)today);
		setContestState(flag(kFolded) ? kOut : kUnknown);
		write32(_game + kLeast, read32(_game + kBet));
	}
	write32(_game + kFee, read32(_game + kPot) / 5 + 200);
}

void RoomEngine::openContest() {
	_panelKind = kContestPanel;
	_panelDone = 0;
	_contestView = kTable;
	_contestActed = false;
	contestDays();
	_contestShown = contestState();
	// a call or a raise left from earlier today is the day's turn taken
	_contestSpent = flag(kEnteredSkill) && !flag(kFolded) && (_contestShown == kCall || _contestShown == kRaise);
	if (flag(kEnteredSkill) && !flag(kFolded) && !_contestSpent)
		contestBet(0);
	showContest();
}

/* sub_40FAD0: the bet goes up or down, never below the least; above it, the turn is a raise. */
void RoomEngine::contestBet(int delta) {
	const int least = (int)read32(_game + kLeast);
	const int bet = std::max((int)read32(_game + kBet) + delta, least);
	write32(_game + kBet, (uint32_t)bet);
	setContestState(bet > least ? kRaise : kCall);
}

void RoomEngine::showContest() {
	_panel = RoomPanel();
	if (_contestView == kAsking) {
		_panel.title = contestLine(29);
		_panel.texts.push_back({200, false, contestLine(88)});
		_panel.buttons.push_back({kYes, contestLine(68), 170, 300, RoomPanel::kSmall});
		_panel.buttons.push_back({kNo, contestLine(67), 382, 300, RoomPanel::kSmall});
		return;
	}
	const bool in = flag(kEnteredSkill) && !flag(kFolded);
	const int state = contestState();
	const auto figure = [this](int offset) {
		char text[16];
		snprintf(text, sizeof text, "%d", (int)read32(_game + offset));
		return std::string(text);
	};
	_panel.title = contestLine(29);
	_panel.pictures.push_back({120019, 87, 79});
	// the players: an initial and a state each, the hero's row when in
	for (int i = 0; i < (in ? kRivals + 1 : kRivals); i++) {
		const int y = 170 + 32 * i;
		std::string initial = contestLine(kUnknown), shown = initial;
		if (i == kRivals) {
			initial = heroName().empty() ? initial : heroName().substr(0, 1);
			shown = contestLine(_contestShown);
		} else if (in) {
			initial = _world->lineText(kNameTree, kRivalNouns[i], 4, 1).substr(0, 1);
			shown = contestLine(_contestRivals[i]);
		}
		_panel.pictures.push_back({120022, 109, y});
		_panel.pictures.back().hint = contestLine(54);
		_panel.pictures.push_back({120021, 151, y});
		_panel.pictures.back().hint = contestLine(55);
		_panel.texts.push_back({y + 19, false, initial, 124, true});
		_panel.texts.push_back({y + 19, false, shown, 166, true});
	}
	const int potX = in ? 382 : 285;   // the Fold button takes the pot's place
	_panel.pictures.push_back({120020, potX, 201});
	_panel.pictures.back().hint = contestLine(60);
	_panel.texts.push_back({193, true, contestLine(30), potX + 70, false});
	_panel.texts.push_back({220, false, figure(kPot), potX + 70, false});
	_panel.pictures.push_back({120012, 408, 278});
	_panel.pictures.back().hint = contestLine(in ? 63 : 61);
	if (in) {
		if (!_contestSpent) {
			_panel.texts.push_back({297, false, figure(kBet), 451, false});
			_panel.buttons.push_back({kUp, "", 420, 237, RoomPanel::kRaise});
			_panel.buttons.back().hint = contestLine(62);
			if ((int)read32(_game + kBet) > (int)read32(_game + kLeast)) {
				_panel.buttons.push_back({kDown, "", 420, 317, RoomPanel::kLower});
				_panel.buttons.back().hint = contestLine(64);
			}
			_panel.buttons.push_back({kTurn, contestLine(state == kRaise ? kRaise : kCall), 269, 278, RoomPanel::kSmall});
			_panel.buttons.back().hint = contestLine(state == kRaise ? 58 : 57);
		}
		_panel.buttons.push_back({kFold, contestLine(45), 269, 201, RoomPanel::kSmall});
	} else {
		_panel.texts.push_back({265, true, contestLine(32), 451, false});
		_panel.texts.push_back({297, false, figure(kFee), 451, false});
		_panel.texts.push_back({330, true, contestLine(31), 451, false});
		_panel.buttons.push_back({kTurn, contestLine(27), 269, 278, RoomPanel::kSmall});
		_panel.buttons.back().hint = contestLine(56);
	}
	char purse[16];
	snprintf(purse, sizeof purse, "%d", _inventory.money());
	_panel.pictures.push_back({120059, 229, 362});
	_panel.pictures.back().hint = contestLine(59);
	_panel.texts.push_back({349, true, contestLine(50), 312, false});
	_panel.texts.push_back({382, false, purse, 310, false});
	_panel.buttons.push_back({kHelp, contestLine(51), 123, 362, RoomPanel::kSmall});
	_panel.buttons.back().hint = contestLine(65);
	_panel.buttons.push_back({kDone, contestLine(26), 408, 362, RoomPanel::kSmall});
	_panel.buttons.back().hint = contestLine(66);
}

/* sub_410BC0 to join, sub_410930 to call or raise. */
void RoomEngine::contestTurn() {
	if (!flag(kEnteredSkill) || flag(kFolded)) {
		const int fee = (int)read32(_game + kFee);
		if (!_inventory.pay(fee)) {
			sayLine(kContestTree, 20, 8, 46, later(0));
			return;
		}
		write32(_game + kPot, read32(_game + kPot) + (uint32_t)fee);
		_stats.useSkill(kEnteredSkill);
		setFlag(kEnteredSkill, true);
		setFlag(kFolded, false);
		write32(_game + kBet, read32(_game + kLeast));
		contestBet(0);
		_contestShown = contestState();
		_contestSpent = false;
		return;
	}
	if (_contestSpent)
		return;
	contestBet(0);
	const int bet = (int)read32(_game + kBet);
	if (!_inventory.pay(bet)) {
		sayLine(kContestTree, 20, 8, contestState() == kCall ? 48 : 47, later(0));
		setContestState(kUnknown);
		return;
	}
	write32(_game + kLastBet, (uint32_t)bet);
	write32(_game + kPot, read32(_game + kPot) + (uint32_t)bet);
	_contestActed = _contestSpent = true;
	_contestShown = contestState();
	for (int &rival : _contestRivals)
		if (rival != kOut)
			rival = kUnknown;
}

void RoomEngine::contestButton(int id) {
	switch (id) {
	case kTurn:
		contestTurn();
		break;
	case kUp:
	case kDown:
		if (!_contestSpent)
			contestBet(id == kUp ? kLeastRaise : -kLeastRaise);
		break;
	case kFold:
		_contestView = kAsking;
		break;
	case kHelp:
		openHelp(4);
		return;
	case kNo:
	case kBack:
		_contestView = kTable;
		break;
	case kYes:
		setFlag(kFolded, true);
	// fall through
	case kDone:
		if (!_contestActed)
			setContestState(kUnknown);
		closePanel();
		return;
	default:
		return;
	}
	showContest();
}

/* Digits are typed on the end of the bet (sub_40F8B0). */
void RoomEngine::contestKey(int key) {
	if (_contestView != kTable) {
		if (key == 27 || key == 13)
			contestButton(kBack);
		return;
	}
	const bool betting = flag(kEnteredSkill) && !flag(kFolded) && !_contestSpent;
	const int bet = (int)read32(_game + kBet);
	if (key == 27) {
		contestButton(kDone);
	} else if (key == 13) {
		contestButton(kTurn);
	} else if (betting && key == 8) {
		contestBet(bet / 10 - bet);
		showContest();
	} else if (betting && key >= '0' && key <= '9' && bet <= (kMostBet - 9) / 10) {
		contestBet(bet * 9 + (key - '0'));
		showContest();
	}
}
