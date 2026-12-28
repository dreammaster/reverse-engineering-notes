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
 *
 * The Science Academy (room 400, tree 405): the pizza posters (+0x26C, sub_40CBB0), the access panel of the secret laboratory (+0x270,
 * sub_40F330) and the aptitude test that gives out its code (+0x274, sub_40D760).
 */
#include "roomengine.h"
#include <algorithm>
#include <stdio.h>
#include <stdlib.h>
#include <utility>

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

enum { kScienceTree = 405, kQuizQuestions = 5, kTests = 3, kPassedSkill = 349 };
/** The nouns of the questions of the first test for each kind of hero (fighter, mage, paladin, thief), of the second and of the third. */
const int kQuizNouns[6][kQuizQuestions] = {
	{29, 30, 31, 32, 33}, {34, 36, 38, 39, 40}, {50, 51, 52, 53, 54}, {42, 46, 47, 48, 49}, {55, 56, 57, 58, 59}, {35, 60, 37, 61, 62}
};
const int kQuizConds[kQuizQuestions] = {2, 7, 8, 9, 10};
/** The five passwords and the lines that tell them. */
const int kCodeWords[5] = {40, 41, 42, 43, 44}, kCodeLines[5] = {24, 26, 25, 22, 23};
/** The keys of the access panel: lines holding the letters of each. */
const int kKeys[9] = {27, 29, 31, 32, 33, 34, 35, 36, 37};
enum { kQuizStart, kQuizAsking, kQuizPassed, kQuizCode, kQuizFailed, kQuizRetry };
enum { kTake = 1, kEscape, kNextStep, kAnswer, kKey = 1, kClear = 20, kEnter };
enum { kWhirlTree = 420, kWhirlBox = 2 };
enum { kScienceIslandTree = 390, kOpensAt = 23400, kShutsAt = 64800 };   // half past six to six in the evening
/** The notices of sub_40B980: the conditions of the title and of the words under it (26, 8, n), and whether the words stand centred. */
struct Notice {
	int title, body;
	bool centred;
};
const Notice kNotices[9] = {
	{60, 11, true}, {61, 7, true}, {62, 3, false}, {63, 4, false}, {64, 5, true}, {65, 13, true}, {66, 6, false}, {67, 2, true},
	{68, 12, true}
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

void RoomEngine::openBox(const std::string &text, const std::string &first, const std::string &second, const std::string &third,
                         BoxAnswer answer) {
	const Box box = {text, {first, second, third}, answer, 0, 0, 0};
	_boxes.push_back(box);
}

const RoomPanel *RoomEngine::boxedPanel() const {
	static const int kButtonX[3] = {376, 276, 176};
	_boxed = _panelKind ? _panel : RoomPanel();
	if (!_panelKind)
		_boxed.background = 0;
	const Box &box = _boxes.front();
	_boxed.box = box.text.empty() ? std::string(" ") : box.text;
	_boxed.boxButtons.clear();
	for (int i = 0; i < 3; i++)
		if (!box.buttons[i].empty())
			_boxed.boxButtons.push_back({i + 1, box.buttons[i], kButtonX[i], 274, RoomPanel::kSmall});
	return &_boxed;
}

/* The first button of a box is 1, and so on; 0 is Escape. */
void RoomEngine::boxButton(int id) {
	const Box box = _boxes.front();
	_boxes.pop_front();
	if (box.answer == kBoxChallenge && id == 2)
		arenaChallenge();
	if (box.fn && isCode(box.fn)) {
		write32(box.page + 0x4C0, (uint32_t)id);
		Later l = later(0);
		l.fn = box.fn;
		l.a = box.page + 0x40;
		l.b = box.arg;
		_later.push_back(l);
	}
}

void RoomEngine::panelButton(int id) {
	if (!_boxes.empty())
		boxButton(id);
	else if (_panelKind == kArenaPanel)
		arenaButton(id);
	else if (_panelKind == kBetPanel)
		betButton(id);
	else if (_panelKind == kBankPanel)
		bankButton(id);
	else if (_panelKind == kNewsPanel || _panelKind == kBulletinPanel)
		boardButton(id);
	else if (_panelKind == kPosterPanel)
		closePanel();
	else if (_panelKind == kQuizPanel)
		quizButton(id);
	else if (_panelKind == kKeypadPanel)
		keypadButton(id);
	else if (_panelKind == kContestPanel)
		contestButton(id);
	else if (_panelKind == kDeedsPanel)
		deedsButton(id);
	else if (_panelKind == kHelpPanel)
		helpButton(id);
	else if (_panelKind == kWhirlPanel)
		whirlButton(id);
	else if (_panelKind == kSignPanel)
		closePanel();
	else if (_panelKind == kAcademyPanel)
		academyButton(id);
}

void RoomEngine::panelKey(int key) {
	if (!_boxes.empty()) {
		if (key == 27 || (key == 13 && !_boxes.front().buttons[0].empty()))
			boxButton(key == 13 ? 1 : 0);
		return;
	}
	if (_panelKind == kBetPanel) {
		betKey(key);
		return;
	}
	if (_panelKind == kArenaPanel) {
		if (key == 27 || key == 13)
			arenaButton(9);   // Exit
		return;
	}
	if (_panelKind == kHelpPanel) {
		helpKey(key);
		return;
	}
	if (_panelKind == kContestPanel) {
		contestKey(key);
		return;
	}
	if ((_panelKind == kNewsPanel || _panelKind == kBulletinPanel) && (key == 27 || key == 13))
		boardButton(-1);
	if (_panelKind == kPosterPanel && (key == 27 || key == 13))
		closePanel();
	else if (_panelKind == kQuizPanel && key == 27)
		quizButton(_quizStage == kQuizStart || _quizStage == kQuizRetry ? kEscape : kNextStep);
	else if (_panelKind == kKeypadPanel && (key == 27 || key == 13))
		keypadButton(kEnter);
	else if (_panelKind == kDeedsPanel && (key == 27 || key == 13))
		deedsButton(-1);
	else if (_panelKind == kWhirlPanel && key == 27)
		whirlButton(kDone);
	else if (_panelKind == kSignPanel && (key == 27 || key == 13))
		closePanel();
	else if (_panelKind == kAcademyPanel && _academyView != kAcademyAsking && (key == 27 || key == 13))
		academyButton(key == 27 ? kDone : kNext);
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

std::string RoomEngine::scienceLine(int cond) const {
	std::string text = _world->lineText(kScienceTree, 41, 8, cond);
	for (std::string::size_type cr; (cr = text.find('\r')) != std::string::npos;)
		text.erase(cr, 1);
	while (!text.empty() && text.back() == '\n')
		text.pop_back();
	return text;
}

/* Two posters show what goes on a pizza; their words are hints at a password. */
void RoomEngine::openPoster(int which) {
	const bool first = which == 1;
	newMessageTree(kScienceTree);
	newMessageTree(160);   // the words on the button
	_panelKind = kPosterPanel;
	_panelDone = 0;
	_panel = RoomPanel();
	_panel.background = 120030;
	_panel.pictures.push_back({first ? 157001u : 157002u, 80, 80});
	_panel.textX = 448;
	_panel.textWidth = 210;
	_panel.texts.push_back({110, true, scienceLine(first ? 75 : 76)});
	const int labels[5] = {first ? 81 : 80, first ? 79 : 78, 83, 82, 77};
	for (int i = 0; i < 5; i++)
		_panel.texts.push_back({146 + i * 24, false, scienceLine(labels[i])});
	_panel.texts.push_back({286, true, scienceLine(first ? 85 : 86)});
	_panel.buttons.push_back({kDone, _world->lineText(160, 1, 0, 0), 276, 362, RoomPanel::kSmall});
}

void RoomEngine::openQuiz() {
	newMessageTree(kScienceTree);
	_panelKind = kQuizPanel;
	_panelDone = 0;
	_quizStage = kQuizStart;
	_quizTest = _quizQuestion = _quizRight = 0;
	_quizStuck = false;
	showQuiz();
}

void RoomEngine::showQuiz() {
	_panel = RoomPanel();
	_panel.title = scienceLine(46);
	const auto button = [this](int id, int cond, int x) {
		_panel.buttons.push_back({id, scienceLine(cond), x, 362, RoomPanel::kWide});
	};
	switch (_quizStage) {
	case kQuizStart:
	case kQuizRetry:
		_panel.texts.push_back({160, false, scienceLine(_quizStage == kQuizStart ? 1 : _quizTest == 1 ? 16 : 18)});
		if (_quizStuck)
			_panel.texts.push_back({260, true, scienceLine(49)});
		button(kTake, 47, 130);
		if (!_quizStuck)
			button(kEscape, 48, 360);
		break;
	case kQuizAsking: {
		const int noun = kQuizNouns[_quizSet][_quizQuestion], cond = kQuizConds[_quizQuestion];
		_panel.texts.push_back({150, true, _world->lineText(kScienceTree, noun, 29, cond)});
		std::vector<std::pair<std::string, int> > choices;   // in the order of their letters or numbers
		for (int c = 3; c <= 6; c++)
			choices.push_back(std::make_pair(_world->lineText(kScienceTree, noun, 8, c), c));
		std::sort(choices.begin(), choices.end());
		_panel.textX = 350;
		_panel.textWidth = 330;
		for (size_t i = 0; i < choices.size(); i++) {
			const int y = 196 + (int)i * 42;
			_panel.texts.push_back({y, false, choices[i].first.substr(0, choices[i].first.find('\r'))});
			_panel.buttons.push_back({kAnswer + choices[i].second, choices[i].first.substr(0, 1), 96, y - 18, RoomPanel::kSmall});
		}
		break;
	}
	case kQuizPassed:
		_panel.texts.push_back({170, false, scienceLine(19 + _quizTest)});
		button(kNextStep, 57, 244);
		break;
	case kQuizCode: {
		const int code = (int)read32(_game + 0x572) & 0xFFFF;
		_panel.texts.push_back({170, false, scienceLine(code)});
		button(kNextStep, 55, 244);
		break;
	}
	case kQuizFailed:
		_panel.texts.push_back({170, false, scienceLine(50)});
		button(kNextStep, 56, 244);
		break;
	default:
		break;
	}
}

void RoomEngine::quizButton(int id) {
	if (id == kTake && (_quizStage == kQuizStart || _quizStage == kQuizRetry)) {
		// the first test goes by the hero's trade: thieves (who have their two skills), paladins, mages, fighters
		if (_quizTest == 0)
			_quizSet = _stats.value[12] > 0 && _stats.value[13] > 0 ? 3 : (_stats.classFlags & Hero::kPaladin) ? 2 :
			           (_stats.classFlags & Hero::kMage) ? 1 : 0;
		else
			_quizSet = 3 + _quizTest;
		_quizQuestion = _quizRight = 0;
		_quizStage = kQuizAsking;
	} else if (id == kEscape) {
		_quizStuck = true;
	} else if (id > kAnswer && _quizStage == kQuizAsking) {
		const bool right = id - kAnswer == 3;   // the right answer is always the one of condition 3
		_quizRight += right;
		const uint32_t sound = newSound(right ? 0xEE3D : 0xEE3C);
		if (sound)
			startSound(sound, 0);
		if (++_quizQuestion == kQuizQuestions) {
			if (_quizRight == kQuizQuestions) {
				useSkill(kPassedSkill);
				_quizStage = kQuizPassed;
			} else {
				_quizStage = ++_quizTest >= kTests ? kQuizFailed : kQuizRetry;
			}
		}
	} else if (id == kNextStep) {
		if (_quizStage != kQuizPassed) {
			closePanel();
			return;
		}
		const int code = (int)random(5);
		write32(_game + 0x570, (uint32_t)kCodeWords[code] | (uint32_t)kCodeLines[code] << 16);
		sayLine(kScienceTree, 41, 8, kCodeLines[code], later(0));
		_quizStage = kQuizCode;
	}
	showQuiz();
}

/* A telephone pad: each key stands for its letters, and any code whose letters fit is taken. */
void RoomEngine::openKeypad(uint32_t done) {
	newMessageTree(kScienceTree);
	_panelKind = kKeypadPanel;
	_panelDone = done;
	_codePlace = 0;
	_codeRight = true;
	showKeypad();
}

void RoomEngine::showKeypad() {
	_panel = RoomPanel();
	_panel.title = scienceLine(38);
	_panel.motto = scienceLine(39);
	_panel.texts.push_back({176, false, std::string(_codePlace, '*')});
	for (int i = 0; i < 9; i++)
		_panel.buttons.push_back({kKey + i, scienceLine(kKeys[i]), 170 + i % 3 * 106, 196 + i / 3 * 40, RoomPanel::kSmall});
	_panel.buttons.push_back({kClear, scienceLine(28), 186, 362, RoomPanel::kSmall});
	_panel.buttons.push_back({kEnter, scienceLine(30), 362, 362, RoomPanel::kSmall});
}

void RoomEngine::keypadButton(int id) {
	const int word = (int)read32(_game + 0x570) & 0xFFFF;
	const std::string code = word ? scienceLine(word) : std::string("@");   // "@" cannot be typed
	if (id >= kKey && id < kKey + 9) {
		const std::string letters = scienceLine(kKeys[id - kKey]);
		_codeRight &= _codePlace < (int)code.size() && letters.find(code[_codePlace]) != std::string::npos;
		_codePlace++;
	} else if (id == kClear) {
		_codeRight = true;
		_codePlace = 0;
		sayLine(kScienceTree, 41, 8, 45, later(0));
	} else if (id == kEnter) {
		const bool right = _codeRight && _codePlace == (int)code.size();
		sayLine(kScienceTree, 41, 8, right ? 17 : 13, later(0));
		_panelKind = kNoPanel;
		const uint32_t done = _panelDone;
		_panelDone = 0;
		if (done && isCode(done))
			call(done, 0, 1, right);
		return;
	}
	showKeypad();
}

/* The box of the Wizard's Whirl (sub_41A9A0, tree 420) with its five turning pieces. Clicking in it gets a word from the players. */
void RoomEngine::openWhirl(uint32_t done) {
	newMessageTree(kWhirlTree);
	newMessageTree(160);   // the word on the button
	_panelKind = kWhirlPanel;
	_panelDone = done;
	showWhirl();
}

void RoomEngine::showWhirl() {
	_panel = RoomPanel();
	_panel.background = 143000;
	const int x[5] = {155, 263, 276, 440, 255}, y[5] = {193, 130, 204, 197, 303};
	for (int i = 0; i < 5; i++)
		_panel.pictures.push_back({143001u + i, x[i], y[i], (int)(_clock / kWhirlStepMs % 4)});
	_panel.areas.push_back({kWhirlBox, 80, 80, 480, 320});
	_panel.buttons.push_back({kDone, _world->lineText(160, 154, 0, 0), 409, 370, RoomPanel::kSmall});
}

void RoomEngine::whirlButton(int id) {
	if (id == kWhirlBox)
		sayLine(kWhirlTree, 1, 8, 68, later(0));
	else if (id == kDone)
		closePanel();
}

/*
 * The notice at the foot of Science Island (sub_40BE80, tree 390). Which of nine it is goes by the Rites (while one is under way it is open by
 * day only), then by the day of the story.
 */
bool RoomEngine::openSign() {
	const uint32_t ac = read32(_game + 0xBC), c0 = read32(_game + 0xC0), c8 = read32(_game + 0xC8), cc = read32(_game + 0xCC);
	const bool underWay = ((c8 & 0x400) && !(c0 & 0x400)) || ((c8 & 0x800) && !(c0 & 0x800)) || ((c8 & 0x1000) && !(c0 & 0x400000)) ||
	                      ((c0 & 0x800000) && !(c0 & 4)) || ((c0 & 8) && !(ac & 0x40000000)) || ((c8 & 0x8000) && !(c0 & 0x80000));
	int which;
	bool usual = false;
	if (underWay) {
		which = timeOfDay() > kOpensAt && timeOfDay() < kShutsAt ? 0 : 8;
	} else if ((c8 & 0x10000) || (cc & 1) || (c0 & 0x100000)) {
		which = 5;
	} else {
		usual = true;
		if (day() > 33)
			which = day() <= 67 ? 6 : 1;
		else if (read32(_game + 0xD4) & 0x4000000)
			which = read32(_game + 0xE4) & 0x400000 ? 4 : 3;
		else
			which = 2;
	}

	newMessageTree(kScienceIslandTree);
	_panelKind = kSignPanel;
	_panelDone = 0;
	_panel = RoomPanel();
	_panel.background = 120071;
	_panel.ink = true;
	const Notice &notice = kNotices[which];
	const auto line = [this](int cond) {
		std::string text = _world->lineText(kScienceIslandTree, 26, 8, cond);
		text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
		while (!text.empty() && text.back() == '\n')
			text.pop_back();
		return text;
	};
	_panel.texts.push_back({140, true, line(notice.title)});
	if (notice.centred)
		_panel.texts.push_back({200, false, line(notice.body)});
	else
		_panel.texts.push_back({200, false, line(notice.body), 120, true});
	_panel.buttons.push_back({kDone, _world->lineText(kScienceIslandTree, 45, 8, 16), 445, 350, RoomPanel::kSmall});
	return usual;
}

/*
 * The entrance quiz of the Academy of Science (sub_40C7F0, tree 390). Each question is a node: (noun, 0, 25) leads to what is asked, which lists
 * its choices, and (noun, 0, 54) lists the reply to each of them in the same order. The right choice is always the one of condition 21. Five
 * right answers, a wrong one taking one back, pass; the third wrong one fails.
 */
namespace {

const int kAcademyNouns[] = {49, 50, 51, 52, 53, 54, 55, 70, 71};
const int kAcademyRightCond = 21, kAcademyNeeded = 5, kAcademyMisses = 3;
const uint32_t kAcademyFlag = 0x10000000;   // of the game's flags at +0xB4: passed

/** The lines a node leads on to, as (noun, verb, cond). */
struct LineKey {
	int noun, verb, cond;
};

std::vector<LineKey> childLines(const QgmTree *tree, int noun, int verb, int cond) {
	std::vector<LineKey> keys;
	const QgmNode *node = tree ? qgmFind(*tree, noun, verb, cond, 1) : 0;
	if (!node)
		return keys;
	for (const std::string &name : node->names) {
		LineKey key;
		if (parseVoiceName(name, &key.noun, &key.verb, &key.cond))
			keys.push_back(key);
	}
	return keys;
}

std::string paged(std::string text) {
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	while (!text.empty() && text.back() == '\n')
		text.pop_back();
	return text;
}

} // namespace

void RoomEngine::openAcademy(uint32_t done) {
	newMessageTree(kScienceIslandTree);
	_academyView = kAcademyWelcome;
	_academyResult = kAcademyRight;
	_academyRights = _academyWrongs = _academyQuestion = 0;
	_academyDone = done;
	_panelKind = kAcademyPanel;
	_panelDone = 0;
	showAcademy();
}

void RoomEngine::showAcademy() {
	const int tree = kScienceIslandTree;
	const auto line = [this, tree](int noun, int verb, int cond) {
		return paged(_world->lineText(tree, noun, verb, cond));
	};
	const auto button = [this, &line](int id, int cond, int x, int y) {
		_panel.buttons.push_back({id, line(45, 8, cond), x, y, RoomPanel::kSmall});
	};
	_panel = RoomPanel();
	_panel.title = line(45, 8, 27);
	const int noun = kAcademyNouns[_academyQuestion % 9];
	const std::vector<LineKey> asked = childLines(_client->tree(tree), noun, 0, 25);
	std::vector<LineKey> choices;
	if (!asked.empty()) {
		const std::vector<LineKey> list = childLines(_client->tree(tree), asked[0].noun, asked[0].verb, asked[0].cond);
		if (!list.empty())
			choices = childLines(_client->tree(tree), list[0].noun, list[0].verb, list[0].cond);
	}
	switch (_academyView) {
	case kAcademyWelcome:
		_panel.texts.push_back({190, false, line(45, 8, 24)});
		button(kNext, 26, 143, 362);
		button(kDone, 28, 408, 362);
		break;
	case kAcademyAsking: {
		if (!asked.empty())
			_panel.texts.push_back({160, true, line(asked[0].noun, asked[0].verb, asked[0].cond)});
		const int left = 130, width = 380;
		_panel.textWidth = width;
		int y = 200;
		for (size_t i = 0; i < choices.size(); i++) {
			const std::string text = line(choices[i].noun, choices[i].verb, choices[i].cond);
			const int rows = 1 + _client->textWidth(text) / width;
			_panel.texts.push_back({y, false, text, left, true});
			_panel.areas.push_back({kFirstSection + (int)i, left, y - 14, width, rows * 14 + 6});
			y += rows * 14 + 14;
		}
		break;
	}
	case kAcademyReply: {
		const std::vector<LineKey> replies = childLines(_client->tree(tree), noun, 0, 54);
		for (size_t i = 0; i < choices.size() && i < replies.size(); i++)
			if (choices[i].cond == _academyPick)
				_panel.texts.push_back({190, false, line(replies[i].noun, replies[i].verb, replies[i].cond)});
		button(kNext, 32, 390, 288);
		break;
	}
	case kAcademyVerdict: {
		const int kVerdicts[kAcademyMisses + 1] = {0, 20, 29, 30};
		const int cond = _academyResult == kAcademyPassed ? 31 : kVerdicts[std::min(_academyWrongs, kAcademyMisses)];
		_panel.texts.push_back({190, false, line(45, 8, cond)});
		if (_academyResult == kAcademyWrong)
			button(kNext, 32, 143, 362);
		button(kDone, 28, 408, 362);
		break;
	}
	}
}

void RoomEngine::academyButton(int id) {
	if (_academyView == kAcademyAsking) {
		if (id < kFirstSection)
			return;
		const int noun = kAcademyNouns[_academyQuestion % 9];
		std::vector<LineKey> keys = childLines(_client->tree(kScienceIslandTree), noun, 0, 25);
		for (int i = 0; i < 2 && !keys.empty(); i++)
			keys = childLines(_client->tree(kScienceIslandTree), keys[0].noun, keys[0].verb, keys[0].cond);
		if (id - kFirstSection >= (int)keys.size())
			return;
		_academyPick = keys[id - kFirstSection].cond;
		const bool right = _academyPick == kAcademyRightCond;
		if (right) {
			_academyResult = ++_academyRights >= kAcademyNeeded ? kAcademyPassed : kAcademyRight;
		} else {
			_academyRights = std::max(_academyRights - 1, 0);
			_academyResult = ++_academyWrongs >= kAcademyMisses ? kAcademyFailed : kAcademyWrong;
		}
		const uint32_t sound = newSound(right ? 0xEE3D : 0xEE3C);
		if (sound)
			startSound(sound, 0);
		_academyView = kAcademyReply;
		showAcademy();
	} else if (id == kNext && _academyView == kAcademyReply) {
		// the page goes away while the room reacts
		_panelKind = kNoPanel;
		if (isCode(_academyDone))
			call(_academyDone, 0, 1, _academyResult);
	} else if (id == kNext) {
		_academyView = kAcademyAsking;
		showAcademy();
	} else if (id == kDone) {
		// left for good: the room's reaction must not bring the page back
		_panelKind = kNoPanel;
		const uint32_t done = _academyDone;
		_academyDone = 0;
		if (isCode(done))
			call(done, 0, 1, _academyResult == kAcademyPassed ? kAcademyPassed : kAcademyFailed);
	}
}

void RoomEngine::resumeAcademy() {
	if (!_academyDone)
		return;
	const bool right = _academyPick == kAcademyRightCond;
	_academyPick = 0;
	if (_academyResult == kAcademyPassed)
		write32(_game + 0xB4, read32(_game + 0xB4) | kAcademyFlag);
	_panelKind = kAcademyPanel;
	if (right) {
		_academyQuestion++;
		_academyView = _academyResult == kAcademyPassed ? kAcademyVerdict : kAcademyAsking;
	} else {
		_academyQuestion++;
		_academyView = kAcademyVerdict;
	}
	showAcademy();
}
