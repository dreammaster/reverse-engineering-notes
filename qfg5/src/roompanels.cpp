/*
 * The engine's own pages that rooms open. The port describes each as a RoomPanel (title, lines, a number to type, buttons) and lets the host
 * draw it; what the buttons do is the original's.
 *
 * The bank (QGGame +0x25C, sub_401BF0): money goes from the purse (item 0x18B47) to the account at game+0x560 and back, and here the hero pays
 * the entry fee of the Rites of Rulership. Its words are lines (22, 8, n) of the labels' tree.
 *
 * The news board (QGGame +0x24C, sub_40B620): four sections of stories in tree 227, which of them have happened being a matter of story flags
 * (sub_4095D0), and under the Rites' current events the contestants' standings (sub_40AB10).
 *
 * The bulletin board of the Adventurers' Guild (QGGame +0x260, sub_4143D0) is the same thing with the notices of tree 387 (sub_413040).
 */
#include "roomengine.h"
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>

namespace {
enum { kEntered = 390, kEntryFee = 1000, kMostMoney = 9999999 };
enum { kDeposit = 1, kWithdraw, kLess, kMore, kConfirm, kLeave, kFee };
enum { kNewsTree = 227, kBulletinTree = 387, kDone = 1, kNext, kPrevious, kFirstSection };

/** A line (noun, 8, cond, seq) of a board's tree without its sequence number. */
struct BoardLine {
	int noun, cond;
};
/** A board of four sections of stories: where its words are. */
struct Board {
	BoardLine title, done, next, previous;
	struct Section {
		BoardLine name, headline, story;
	} sections[4];
	bool headed;                        ///< a story begins with its own heading
};
const Board kNewsBoard = {
	{1, 4}, {1, 1}, {1, 2}, {1, 3},
	{{{1, 5}, {1, 40}, {1, 9}}, {{1, 6}, {1, 41}, {1, 10}}, {{1, 7}, {1, 42}, {1, 11}}, {{1, 8}, {1, 43}, {1, 12}}},
	true
};
const Board kBulletinBoard = {
	{6, 8}, {6, 7}, {6, 6}, {6, 5},
	{{{6, 9}, {2, 20}, {2, 1}}, {{6, 10}, {2, 21}, {2, 2}}, {{6, 11}, {2, 22}, {2, 3}}, {{6, 12}, {2, 23}, {2, 4}}},
	false
};
} // End of anonymous namespace

void RoomEngine::openBank(uint32_t done, int roomTree, int labels) {
	_panelKind = kBankPanel;
	_panelDone = done;
	_panelTree = roomTree;
	_panelLabels = labels;
	_panelNumber = 0;
	_motto = 1 + (int)random(6);
	_bankDeposit = _inventory.money() > bankMoney();
	_bankDeposited = false;
	newMessageTree(160);   // the words on the buttons
	showBank();
}

void RoomEngine::showBank() {
	const auto label = [this](int cond, int seq = 1) {
		return _world->lineText(_panelLabels, 22, 8, cond, seq);
	};
	char number[32];
	_panel = RoomPanel();
	_panel.title = label(7);
	_panel.motto = label(9, _motto);
	snprintf(number, sizeof number, ": %d", _inventory.money());
	const bool entered = flag(kEntered);
	snprintf(number, sizeof number, ": %d", _inventory.money());
	_panel.texts.push_back({172, false, label(19) + number});
	snprintf(number, sizeof number, ": %d", bankMoney());
	_panel.texts.push_back({190, false, label(5) + number});
	_panel.texts.push_back({208, false, entered ? label(8) : label(2) + " - " + label(3)});
	_panel.entryLabel = label(_bankDeposit ? 24 : 25);
	snprintf(number, sizeof number, "%d", _panelNumber);
	_panel.entry = number;
	const RoomPanel::Button buttons[] = {
		{kDeposit, label(22), 170, 270, RoomPanel::kSmall}, {kWithdraw, label(23), 382, 270, RoomPanel::kSmall},
		{kLess, "", 228, 238, RoomPanel::kMinusSign}, {kMore, "", 388, 238, RoomPanel::kPlusSign},
		{kConfirm, _world->lineText(160, 1, 0, 0), 170, 340, RoomPanel::kSmall},
		{kLeave, _world->lineText(160, 2, 0, 0), 382, 340, RoomPanel::kSmall}
	};
	_panel.buttons.assign(buttons, buttons + 6);
	if (!entered) {
		const RoomPanel::Button fee = {kFee, label(2), 244, 306, RoomPanel::kWide};
		_panel.buttons.push_back(fee);
	}
}

void RoomEngine::bankButton(int id) {
	const int purse = _inventory.money(), account = bankMoney(), most = _bankDeposit ? purse : account;
	const int step = (most + 5) / 10;
	switch (id) {
	case kDeposit:
	case kWithdraw:
		_bankDeposit = id == kDeposit;
		_panelNumber = 0;
		break;
	case kLess:
		_panelNumber = std::max(0, _panelNumber - step);
		break;
	case kMore:
		_panelNumber = std::min(most, _panelNumber + step);
		break;
	case kConfirm: {
		const int amount = std::min(_panelNumber, most);
		if (amount <= 0)
			break;
		_inventory.pay(_bankDeposit ? amount : -amount);
		setBankMoney(account + (_bankDeposit ? amount : -amount));
		_bankDeposited |= _bankDeposit;
		sayLine(_panelTree, 1, 8, _bankDeposit ? 46 : 47, later(0));
		_panelNumber = 0;
		break;
	}
	case kFee:   // out of the purse, or else out of the account first
		if (purse + account < kEntryFee) {
			sayLine(_panelLabels, 22, 8, 1, later(0));
			break;
		}
		if (purse >= kEntryFee) {
			_inventory.pay(kEntryFee);
		} else if (account > kEntryFee) {
			setBankMoney(account - kEntryFee);
		} else {
			setBankMoney(0);
			_inventory.pay(kEntryFee - account);
		}
		setFlag(kEntered, true);
		sayLine(_panelTree, 1, 8, 32, later(0));
		break;
	case kLeave:
		// someone saving up towards the fee is encouraged
		if (_bankDeposited && _bankDeposit && purse + account < kEntryFee && !flag(kEntered))
			sayLine(_panelTree, 1, 8, 48, later(0));
		closePanel();
		return;
	default:
		return;
	}
	showBank();
}

void RoomEngine::openNews() {
	const auto word = [this](int offset) {
		return read32(_game + offset);
	};
	const uint32_t a0 = word(0xA0), ac = word(0xAC), b4 = word(0xB4), b8 = word(0xB8), bc = word(0xBC), c0 = word(0xC0), d0 = word(0xD0);
	const uint32_t d4 = word(0xD4);
	const bool begun = c0 & 0x400, conquest = c0 & 0x8000800, valour = c0 & 0x10400000;
	const bool courageDone = (bc & 0x80000000) || (c0 & 0x80000), destinyDone = (c0 & 8) || (bc & 0x40000000);
	_stories[0] = _stories[1] = _stories[2] = _stories[3] = 0;
	// the Rites of Rulership
	story(0, 1, !begun);
	story(0, 2, begun);
	story(0, 3, conquest);
	story(0, 4, valour);
	story(0, 5, (c0 & 0x800000) || (c0 & 4));
	story(0, 6, destinyDone);
	story(0, 7, courageDone);
	story(0, 8, c0 & 0x120000);
	// the islands
	story(1, 1, !begun);
	story(1, 2, begun);
	story(1, 3, ac & 0x200000);
	story(1, 4, ac & 0x400);
	story(1, 5, d0 & 8);
	story(1, 6, ac & 0x400000);
	story(1, 7, ac & 0x800);
	story(1, 8, d0 & 0x10);
	story(1, 9, b4 & 0x1000000);
	story(1, 10, b8 & 0x2000);
	story(1, 11, conquest);
	story(1, 12, a0 & 0x20000000);
	story(1, 13, valour && !(ac & 2));
	story(1, 14, ((c0 & 0x800000) || (c0 & 4)) && !(bc & 0x40000000));
	story(1, 15, destinyDone && !(c0 & 0x80000));
	story(1, 16, courageDone && !(c0 & 0x20000));
	story(1, 17, c0 & 0x120000);
	// Silmaria
	story(2, 1, true);
	if (b4 & 0x4000000)
		story(2, ((word(0x90) & 0x8000000) | 0x10000000) >> 27, true);
	story(2, 4, word(0x94) & 0x4000000);
	if ((c0 & 0x800) && (b8 & 0x4000000)) {
		story(2, 5, d4 & 4);
		story(2, 6, d4 & 0x40);
	}
	if ((bc & 0x8000000) && !(word(0xC8) & 8)) {
		story(2, 7, bc & 0x10000000);
		story(2, 8, bc & 0x20000000);
	}
	story(2, 9, flag(451) && !flag(438));
	story(2, 10, flag(438));
	story(2, 11, flag(59));
	// the current events of the Rites
	story(3, 1, !begun);
	story(3, 2, begun);
	story(3, 3, conquest);
	story(3, 4, valour);
	story(3, 5, c0 & 0x800000);
	story(3, 6, destinyDone);
	story(3, 7, courageDone);
	story(3, 8, c0 & 0x120000);

	openBoard(kNewsPanel, kNewsTree);
}

/* The sections are Help Wanted, Potion Ingredients Needed, the Wanted posters and Announcements. */
void RoomEngine::openBulletin() {
	const uint32_t a4 = read32(_game + 0xA4), bc = read32(_game + 0xBC), c0 = read32(_game + 0xC0), d4 = read32(_game + 0xD4);
	const bool conquest = c0 & 0x800;
	_stories[0] = _stories[1] = _stories[2] = _stories[3] = 0;
	story(0, 1, true);
	story(0, 2, a4 & 0x20000);
	story(0, 3, a4 & 0x200000);
	story(1, 1, true);
	story(2, 1, true);
	story(2, 3, d4 & 0x40);
	story(2, 4, d4 & 4);
	story(2, 5, c0 & 0x10000000);
	story(2, 6, bc & 0x20000000);
	story(2, 7, bc & 0x10000000);
	story(2, 8, c0 & 0x800000);
	story(2, 9, c0 & 8);
	story(2, 10, bc & 0x80000000);
	story(2, 11, c0 & 0x100000);
	story(3, 1, true);
	story(3, 2, conquest && (c0 & 0x1000));
	story(3, 3, conquest && !(c0 & 0x1000));
	story(3, 4, c0 & 0x10000000);
	if (c0 & 0x800000) {
		story(3, 5, c0 & 0x4000000);
		story(3, 6, !(c0 & 0x4000000) && (c0 & 0x1000000));
		story(3, 7, !(c0 & 0x4000000) && !(c0 & 0x1000000));
	}
	if (c0 & 8) {
		story(3, 8, c0 & 0x20);
		story(3, 9, !(c0 & 0x20));
	}
	if (bc & 0x80000000) {
		story(3, 10, !(c0 & 2));
		story(3, 11, c0 & 2);
	}
	story(3, 12, c0 & 0x100000);
	openBoard(kBulletinPanel, kBulletinTree);
}

void RoomEngine::openBoard(PanelKind kind, int tree) {
	for (int i = 0; i < 4; i++) {   // each section shows its latest
		_storyAt[i] = 0;
		for (int seq = 1; seq < 18; seq++) {
			if (_stories[i] >> seq & 1)
				_storyAt[i] = seq;
		}
	}
	_section = -1;
	_panelKind = kind;
	_panelDone = 0;
	newMessageTree(tree);
	showBoard();
}

/* The contestants in the order they stand after each rite; the numbers are lines (1, 8, n): their names and the words between them. */
std::string RoomEngine::newsStandings(int stage) const {
	enum { kUnranked = 20, kTied = 21, kHero = 22, kElsa = 23, kMagnum = 24, kGort = 25, kHeroWon = 29, kGortWon = 30, kElsaWon = 31,
	       kGortOut = 32, kKokeeno = 36
	     };
	const uint32_t c0 = read32(_game + 0xC0), ac = read32(_game + 0xAC), d0 = read32(_game + 0xD0);
	std::vector<int> list;
	if (stage == 2) {
		list = {kKokeeno, kMagnum, kElsa, kGort, kHero};
	} else if (stage >= 3) {
		if (c0 & 0x8000) {
			list = {kHero, kUnranked, kElsa, kGort, kMagnum};
		} else if (c0 & 0x4000) {
			list = {kTied, kGort, kHero};
			const bool freed = ac & 0x400, saved = d0 & 8;
			const std::vector<int> rest = freed && saved ? std::vector<int> {kElsa, kMagnum} :
			                              freed ? std::vector<int> {kElsa, kUnranked, kMagnum} :
			                              saved ? std::vector<int> {kMagnum, kUnranked, kElsa} :
			                              std::vector<int> {kUnranked, kElsa, kMagnum};
			list.insert(list.end(), rest.begin(), rest.end());
		} else if (c0 & 0x100) {
			list = {kGort, kElsa, kHero, kMagnum};
		} else if (c0 & 0x200) {
			list = {kGort, kElsa, kMagnum, kHero};
		} else {
			list = {kGort, kHero, kElsa, kMagnum};
		}
	}
	// after each later rite its winner moves up a place among the three still in it
	const auto moveUp = [](std::vector<int> &names, int who) {
		for (size_t i = 1; i < names.size(); i++) {
			if (names[i] == who) {
				std::swap(names[i - 1], names[i]);
				return;
			}
		}
	};
	const auto names = [&list]() {
		std::vector<int> three;
		for (const int n : list) {
			if (n == kHero || n == kElsa || n == kGort)
				three.push_back(n);
		}
		return three;
	};
	int winner = 0;
	for (int rite = 4; rite <= stage; rite++) {
		std::vector<int> three = names();
		if (rite == 5) {
			const int who = (c0 & 0x4000000) ? kHero : (c0 & 0x2000000) ? kGort : kElsa;
			moveUp(three, who);
			winner = who == kHero ? kHeroWon : who == kGort ? kGortWon : kElsaWon;
		} else if (rite == 6 || rite == 7) {
			const bool heroWon = c0 & (rite == 6 ? 0x20 : 2);
			moveUp(three, heroWon ? kHero : kElsa);
			winner = heroWon ? kHeroWon : kElsaWon;
		} else if (rite == 8) {
			winner = 0;
			if (c0 & 0x200000) {
				moveUp(three, kHero);
				winner = kHeroWon;
			}
		} else {
			winner = kHeroWon;   // named, the places unchanged
		}
		list = three;
		list.insert(list.begin(), winner);
		if (rite == 8 && (read32(_game + 0xC4) & 0x400000)) {
			three = names();
			moveUp(three, kHero);
			for (size_t i = 0; i < three.size(); i++) {
				if (three[i] == kGort)
					three.erase(three.begin() + i);
			}
			list = three;
			list.insert(list.begin(), winner);
			list.resize(4);
			list.push_back(kGortOut);
		}
	}
	std::string text;
	for (const int n : list) {
		if (!n)
			continue;
		const bool name = n == kKokeeno || (n >= kHero && n <= kGort);
		std::string line = _world->lineText(kNewsTree, 1, 8, n);
		const size_t mark = line.find("%s");
		if (mark != std::string::npos)
			line.replace(mark, 2, heroName());
		text += (name ? "\n   " : "\n\n") + line;
	}
	return text;
}

void RoomEngine::showBoard() {
	const bool news = _panelKind == kNewsPanel;
	const Board &board = news ? kNewsBoard : kBulletinBoard;
	const auto line = [this, news](const BoardLine & l, int seq) {
		std::string text = _world->lineText(news ? kNewsTree : kBulletinTree, l.noun, 8, l.cond, seq);
		for (std::string::size_type cr; (cr = text.find('\r')) != std::string::npos;)
			text.erase(cr, 1);
		while (!text.empty() && text.back() == '\n')
			text.pop_back();
		return text;
	};
	_panel = RoomPanel();
	if (_section < 0) {
		_panel.title = line(board.title, 1);
		for (int i = 0; i < 4; i++) {
			const int y = 150 + i * 50;
			_panel.texts.push_back({y, true, line(board.sections[i].name, 1)});
			if (_storyAt[i])
				_panel.buttons.push_back({kFirstSection + i, line(board.sections[i].headline, _storyAt[i]), 244, y + 6, RoomPanel::kWide});
		}
		_panel.buttons.push_back({kDone, line(board.done, 1), 276, 356, RoomPanel::kSmall});
		return;
	}
	const Board::Section &section = board.sections[_section];
	const int at = _storyAt[_section];
	std::string body = line(section.story, at);
	_panel.title = line(section.name, 1);
	if (board.headed) {
		const size_t head = body.find('\n');
		_panel.motto = body.substr(0, head);
		body.erase(0, head == std::string::npos ? body.size() : head + 1);
	}
	if (news && _section == 3)
		body += newsStandings(at);
	_panel.texts.push_back({164, false, body});
	if (_stories[_section] & ((1u << at) - 2))
		_panel.buttons.push_back({kPrevious, line(board.previous, 1), 170, 362, RoomPanel::kSmall});
	_panel.buttons.push_back({kDone, line(board.done, 1), 276, 362, RoomPanel::kSmall});
	if (_stories[_section] >> (at + 1))
		_panel.buttons.push_back({kNext, line(board.next, 1), 382, 362, RoomPanel::kSmall});
}

void RoomEngine::boardButton(int id) {
	if (_section < 0) {
		if (id == kDone || id < 0) {
			closePanel();
			return;
		}
		if (id >= kFirstSection && id < kFirstSection + 4)
			_section = id - kFirstSection;
	} else {
		int &at = _storyAt[_section];
		if (id == kDone || id < 0) {
			_section = -1;
		} else if (id == kNext || id == kPrevious) {
			for (int seq = at + (id == kNext ? 1 : -1); seq > 0 && seq < 18; seq += id == kNext ? 1 : -1) {
				if (_stories[_section] >> seq & 1) {
					at = seq;
					break;
				}
			}
		}
	}
	showBoard();
}

void RoomEngine::closePanel() {
	_panelKind = kNoPanel;
	const uint32_t done = _panelDone;
	_panelDone = 0;
	if (done && isCode(done))
		call(done, 0, 2, 0, 0);
}

void RoomEngine::panelButton(int id) {
	if (_panelKind == kBankPanel)
		bankButton(id);
	else if (_panelKind != kNoPanel)
		boardButton(id);
}

void RoomEngine::panelKey(int key) {
	if ((_panelKind == kNewsPanel || _panelKind == kBulletinPanel) && (key == 27 || key == 13))
		boardButton(-1);
	if (_panelKind != kBankPanel)
		return;
	if (key == 27) {
		bankButton(kLeave);
	} else if (key == 13) {
		bankButton(kConfirm);
	} else if (key == 8) {
		_panelNumber /= 10;
		showBank();
	} else if (key >= '0' && key <= '9') {
		const int most = _bankDeposit ? _inventory.money() : bankMoney();
		_panelNumber = std::min(std::min(_panelNumber * 10 + (key - '0'), most), (int)kMostMoney);
		showBank();
	}
}
