/*
 * The tote board of the arena at the Dead Parrot (QGGame +0x254, sub_4050D0, room 250): bets on the week's matches in the Challenge of Champions, the hero's own
 * challenge to the champion of the week, and after twenty five days the contest of champions. Tree 257 has the words and tree 199 the names.
 *
 * Thirty matches in six weeks of five: the champion of the week against a challenger on each of the first four days and against whoever takes up
 * the challenge on the fifth; the last five are the contest. The bets, results and odds are words of the game object, so they are saved with it.
 */
#include "roomengine.h"
#include <algorithm>
#include <stdio.h>

namespace {

enum { kArenaTree = 257, kNameTree = 199, kUiTree = 160 };
enum { kMatches = 30, kWeek = 5, kRegularDays = 25, kContest = 25 };
/* of the game object: an entry for each match */
enum { kTallyA = 0x110, kTallyB = 0x188, kBets = 0x200, kResults = 0x278, kContestDay = 0x2F0 };
/* story flags */
enum { kContestEntered = 106, kSelfBet = 514, kKokeenoGone = 394, kMagnumGone = 412 };
const int kWeekFlags[6] = {102, 103, 104, 100, 101, kContestEntered};   // the hero has taken up the challenge of the week
enum { kKokeeno = 8, kMagnum = 7, kGort = 10, kBettingSkill = 0x254, kCrime = -100 };
enum { kEntryFee = 100, kPurseKept = 50, kMostBet = 1000, kStep = 10, kOddsBase = 2200, kOddsDrift = 90 };
const double kBooksClose = 72000.0, kNewOddsAfter = 7200.0;    // eight in the evening; two hours
enum { kPaySound = 0xEB8C, kContestSound = 0xEC0F };
/* buttons of the board and of the betting page */
enum { kRowButton = 1, kHelpButton = 8, kExitButton, kSideA, kSideB, kResetButton, kUpButton, kDownButton, kBetButton };

/** A match (the table at 0x53FC38): the names and strengths of both, how the odds begin, and what they move to once it has been seen. */
struct Match {
	int16_t a, strengthA, b, strengthB;
	int oddsA, oddsB, laterA, laterB;
};
const Match kMatchTable[kMatches] = {
	{8, 55, 3, 65, 5, 2, 0, 0},   {8, 55, 5, 80, 5, 1, 0, 0},   {8, 55, 6, 95, 2, 1, 0, 0},   {8, 55, 7, 85, 3, 2, 0, 0},   {8, 55, 0, 0, 3, 1, 0, 0},
	{7, 85, 3, 65, 3, 1, 0, 0},   {7, 85, 5, 80, 4, 1, 0, 0},   {7, 85, 6, 95, 3, 2, 0, 0},   {7, 85, 8, 55, 1, 1, 0, 0},   {7, 85, 0, 0, 5, 1, 2, 1},
	{6, 95, 3, 65, 12, 1, 0, 0},  {6, 45, 5, 80, 5, 1, 0, 0},   {6, 95, 8, 55, 3, 1, 0, 0},   {6, 95, 7, 85, 3, 2, 0, 0},   {6, 95, 0, 0, 4, 1, 3, 2},
	{5, 80, 3, 65, 3, 1, 0, 0},   {5, 80, 8, 55, 3, 2, 0, 0},   {5, 80, 7, 85, 1, 6, 0, 0},   {5, 80, 6, 45, 2, 1, 0, 0},   {5, 80, 0, 0, 1, 4, 1, 6},
	{10, 100, 3, 65, 5, 1, 0, 0}, {10, 100, 6, 95, 5, 1, 0, 0}, {10, 100, 7, 85, 3, 2, 0, 0}, {10, 100, 5, 80, 5, 1, 0, 0}, {10, 100, 0, 0, 5, 1, 0, 0},
	{0, 0, 3, 65, 4, 1, 0, 0},    {0, 0, 10, 100, 3, 2, 0, 0},  {0, 0, 5, 80, 3, 2, 8, 1},    {0, 0, 6, 95, 1, 3, 3, 1},    {0, 0, 7, 85, 1, 2, 0, 0}
};

/** Both of a pair brought to a sum of about 2200 (sub_402D90). */
void scaleOdds(int &a, int &b) {
	const int k = a + b > 0 ? kOddsBase / (a + b) : 0;
	a *= k;
	b *= k;
}

/** The odds of a to b in small numbers (sub_403AD0). */
void reduceOdds(int &a, int &b) {
	double x = a, y = b;
	while (x > 12.0 || y > 12.0) {
		x *= 0.5;
		y *= 0.5;
	}
	if (x < 1.0) {
		x = y != 0.0 ? std::max(x * 12.0 / y, 1.0) : 1.0;
		y = 12.0;
	} else if (y < 1.0) {
		y = std::max(y * 12.0 / x, 1.0);
		x = 12.0;
	}
	a = (int)(x + 0.5);
	b = (int)(y + 0.5);
	int p = a, q = b;
	while (p > 0 && q > 0) {
		if (p < q)
			std::swap(p, q);
		p -= q;
	}
	if (q > 0) {
		a /= q;
		b /= q;
	}
}

/** What the bookie's pool leaves for the winners of a side that `side` was bet on: nine tenths of everything less their own stakes. */
int poolProfit(int total, int side) {
	return -side - (int)(total * -0.9);
}

} // namespace

std::string RoomEngine::arenaLine(int noun, int cond) const {
	if (!_world)
		return std::string();
	std::string text = _world->lineText(kArenaTree, noun, 8, cond);
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	while (!text.empty() && text.back() == '\n')
		text.pop_back();
	return text;
}

std::string RoomEngine::arenaName(int noun) const {
	return noun && _world ? _world->lineText(kNameTree, noun, 4, 1) : std::string();
}

/* Who takes the champion on (0: whoever takes up the challenge). */
int RoomEngine::arenaChallenger(int match) const {
	return _arenaStandIns >> match & 1 ? kGort : kMatchTable[match].b;
}

/* The hero goes by the first word of the name (sub_404490). */
std::string RoomEngine::arenaHero() const {
	return heroName().substr(0, heroName().find(' '));
}

/* A number with its thousands marked off (sub_406720). */
std::string RoomEngine::arenaNumber(int n) const {
	char digits[16];
	snprintf(digits, sizeof digits, "%d", n);
	std::string text = digits;
	const std::string comma = _world ? _world->lineText(kUiTree, 96, 0, 0) : std::string(",");
	for (int i = (int)text.size() - 3; i > 0 && text[i - 1] != '-'; i -= 3)
		text.insert((size_t)i, comma);
	return text;
}

int RoomEngine::arenaWord(int table, int match) const {
	return (int)read32(_game + table + 4 * match);
}

void RoomEngine::setArenaWord(int table, int match, int value) {
	write32(_game + table + 4 * match, (uint32_t)value);
}

/* The odds move to what the match is known to be worth, and never back (sub_403C00). */
void RoomEngine::arenaKnown(int match) {
	int a = kMatchTable[match].laterA, b = kMatchTable[match].laterB;
	scaleOdds(a, b);
	const int hadA = arenaWord(kTallyA, match), hadB = arenaWord(kTallyB, match);
	while (a > 0 && b > 0 && (a < hadA || b < hadB)) {
		if (a < hadA) {
			b = b * hadA / a;
			a = hadA;
		} else {
			a = a * hadB / b;
			b = hadB;
		}
	}
	setArenaWord(kTallyA, match, a);
	setArenaWord(kTallyB, match, b);
}

void RoomEngine::openArena() {
	newMessageTree(kNameTree);
	newMessageTree(kArenaTree);
	newMessageTree(kUiTree);

	// which match is today's, and the week it belongs to
	const int day = this->day(), today = day - 1;
	_arenaStart = today / kWeek * kWeek;
	_arenaWeek = today / kWeek;
	_arenaToday = today;
	if (today >= kRegularDays) {
		_arenaToday = flag(kContestEntered) ? day - (int)read32(_game + kContestDay) + kContest : kRegularDays;
		_arenaWeek = kWeek;
		_arenaStart = kContest;
	}
	_arenaStart = std::max(0, std::min(_arenaStart, (int)kContest));

	// the odds and, for the matches between others, the results; later the odds drift as people bet
	if (!arenaWord(kTallyA, 0)) {
		for (int i = 0; i < kMatches; i++) {
			int a = kMatchTable[i].oddsA, b = kMatchTable[i].oddsB;
			scaleOdds(a, b);
			setArenaWord(kTallyA, i, a);
			setArenaWord(kTallyB, i, b);
		}
		for (int i = 0; i < kMatches; i++) {
			const Match &m = kMatchTable[i];
			if (m.a && m.b)
				setArenaWord(kResults, i, (int)random(m.strengthA + m.strengthB) > m.strengthA ? -2 : 2);
		}
	} else if (day > _arenaDay || timeOfDay() - _arenaTime >= kNewOddsAfter) {
		for (int i = _arenaStart; i < _arenaStart + kWeek && i < kMatches; i++) {
			const Match &m = kMatchTable[i];
			for (int n = (int)random(i == _arenaStart ? 1 : 2); n > 0; n--) {
				const int table = (int)random(m.strengthA + m.strengthB) <= m.strengthA ? kTallyA : kTallyB;
				setArenaWord(table, i, arenaWord(table, i) + kOddsDrift);
			}
		}
	}
	_arenaDay = day;
	_arenaTime = timeOfDay();

	// Gort stands in for Kokeeno in the challenges not yet seen (the original alters its table, so it lasts while the program does)
	if (!flag(kKokeenoGone))
		_arenaStandIns = 0;
	else
		for (int i : {
		            8, 12, 16
		        })
			if (std::abs(arenaWord(kResults, i)) == 2)
				_arenaStandIns |= 1u << i;

	_panelKind = kArenaPanel;
	_panelDone = 0;
	const std::string news = arenaSettle();
	showArena();

	const bool contestOn = day <= kRegularDays || (flag(kContestEntered) && day <= (int)read32(_game + kContestDay) + 4);
	if (!contestOn && arenaVictory()) {
		const uint32_t sound = newSound(kContestSound);
		if (sound)
			startSound(sound, 0);
	}
	if (!news.empty())
		openBox(news, arenaLine(1, 24));
	if (_arenaForfeit[0] || _arenaNoShow)
		openBox(arenaLine(1, 153), arenaLine(1, 24));
}

/*
 * The matches that have been fought are made known and the bets on them paid (sub_403650); returns what the bookie has to say. A match of the
 * hero's that was not fought when its day went by is forfeit.
 */
std::string RoomEngine::arenaSettle() {
	std::fill(_arenaForfeit, _arenaForfeit + kWeek, false);
	_arenaNoShow = false;
	for (int i = 0; i <= _arenaToday && i < kMatches; i++) {
		const Match &m = kMatchTable[i];
		const int result = arenaWord(kResults, i);
		const bool gone = (m.a == kKokeeno || m.a == kMagnum || m.b == kMagnum) && flag(m.a == kKokeeno ? kKokeenoGone : kMagnumGone);
		if (i != _arenaToday && !gone && (result == 2 || result == -2))
			setArenaWord(kResults, i, result / 2);
		if (i < _arenaStart || i >= _arenaStart + kWeek)
			continue;
		bool missed = false;
		if (flag(kContestEntered)) {
			missed = i < _arenaToday && arenaWord(kResults, i) == 0;
			if (i == _arenaStart)
				_arenaForfeit[0] = missed;   // the original files the other days' marks where nothing reads them
		} else if (i && i % kWeek == 0) {
			// the first day of a week: did the hero turn up for the challenge of the last?
			const int week = i / kWeek - 1;
			missed = flag(kWeekFlags[week]) && arenaWord(kResults, i - 1) == 0 && !(week == 0 && flag(kKokeenoGone)) &&
			         !(week == 1 && flag(kMagnumGone));
			_arenaNoShow = missed;
		}
		if (missed && i) {
			setArenaWord(kResults, i - 1, 0);
			setArenaWord(kBets, i - 1, 0);
		}
	}

	bool anyBet = false;
	for (int i = 0; i < kMatches; i++)
		anyBet |= arenaWord(kBets, i) != 0;
	int lost = 0, lostSum = 0, won = 0, wonSum = 0;
	for (int i = 0; anyBet && i < _arenaToday && i < kMatches; i++) {
		const Match &m = kMatchTable[i];
		const int result = arenaWord(kResults, i), bet = arenaWord(kBets, i);
		// a challenge that nobody took up counts for the champion
		const bool wonByA = m.a && !m.b ? result >= 0 : result > 0;
		if (bet) {
			const int poolA = arenaWord(kTallyA, i) + std::max(bet, 0), poolB = arenaWord(kTallyB, i) + std::max(-bet, 0);
			if (wonByA == (bet > 0)) {
				const int own = bet > 0 ? poolB : poolA;   // as the original has it, the other side's pool for one on the champion
				int x = poolProfit(poolA + poolB, own), y = own;
				reduceOdds(x, y);
				won++;
				wonSum += x ? (x + y) * std::abs(bet) / x : 0;
			} else {
				lost++;
				lostSum += bet;
			}
			setArenaWord(kBets, i, 0);
		}
		// seeing a challenge through tells what later ones are worth
		if (_arenaToday == 4 && !wonByA) {
			arenaKnown(9);
		} else if (_arenaToday == 9 && !wonByA) {
			arenaKnown(14);
			arenaKnown(19);
		} else if (_arenaToday == 14 && !wonByA) {
			arenaKnown(28);
		} else if (_arenaToday == 19 && !wonByA) {
			arenaKnown(27);
		}
	}
	_inventory.pay(-wonSum);

	std::string news;
	if (won)
		news = arenaLine(1, 37) + arenaNumber(won) + arenaLine(1, won == 1 ? 43 : 40) + arenaNumber(wonSum) + arenaLine(1, 39);
	if (lost) {
		if (won)
			news += "\n";
		news += arenaLine(1, 38) + arenaNumber(lost) + arenaLine(1, lost == 1 ? 43 : 40) + arenaNumber(lostSum) + arenaLine(1, 39);
	}
	return news;
}

/* The board of a hero who entered the contest and saw it through (the end of sub_4048A0). */
bool RoomEngine::arenaVictory() const {
	return flag(kContestEntered) && day() > (int)read32(_game + kContestDay) + 4 && !_arenaForfeit[0] && !_arenaNoShow;
}

/*
 * The board: the champion, the challenger and the date or the winner for each day of the week (sub_403EC0), of the contest (sub_404560), or
 * what is left once it is over (sub_4048A0).
 */
void RoomEngine::showArena() {
	const int day = this->day(), today = _arenaToday, entry = (int)read32(_game + kContestDay);
	const bool regular = day <= kRegularDays;
	const bool contest = !regular && flag(kContestEntered) && day <= entry + 4;
	const bool over = day > entry + 4;
	const bool closed = timeOfDay() > kBooksClose;
	const auto dayText = [this](int n) {
		std::string text = arenaLine(1, 5);
		const size_t at = text.find("%d");
		if (at != std::string::npos)
			text.replace(at, 2, arenaNumber(n));
		return text;
	};

	_panel = RoomPanel();
	_panel.pictures.push_back({120026, 105, 86});
	_panel.texts.push_back({105, true, arenaLine(1, 17), 320});
	_panel.texts.push_back({124, true, arenaLine(1, 15), 320});

	std::string championLabel = arenaLine(1, 3), champion, question, call;
	std::string a[kWeek], b[kWeek], c[kWeek];
	bool past[kWeek] = {}, button[kWeek] = {};
	std::string fifth = arenaLine(1, 25);

	if (regular || contest) {
		question = arenaLine(1, contest ? 14 : 1);
		call = contest ? std::string() : arenaLine(1, 14);
		champion = contest ? arenaHero() : arenaName(kMatchTable[std::min(today, (int)kMatches - 1)].a);
		for (int i = 0; i < kWeek; i++) {
			const int m = std::min(_arenaStart + i, (int)kMatches - 1);
			const Match &match = kMatchTable[m];
			const int result = arenaWord(kResults, m);
			const bool known = result == 1 || result == -1;
			past[i] = today > m;
			a[i] = contest ? arenaHero() : arenaName(match.a);
			b[i] = arenaName(arenaChallenger(m));
			const bool forfeit = contest ? _arenaForfeit[i] :
			                     !known && ((match.a == kKokeeno && flag(kKokeenoGone)) || ((match.a == kMagnum || match.b == kMagnum) && flag(kMagnumGone)));
			if (contest && match.b == kMagnum && flag(kMagnumGone) && !known) {
				c[i].clear();
			} else if (forfeit) {
				c[i] = arenaLine(1, 145);
			} else if (today == m && closed) {
				c[i] = _world->lineText(kUiTree, 141, 0, 0);
			} else if (today <= m) {
				const int n = flag(kContestEntered) ? entry + i : day >= kRegularDays ? day / kWeek * kWeek + i : _arenaStart + i + 1;
				c[i] = dayText(n);
				button[i] = true;
			} else if (result > 0) {
				c[i] = contest ? arenaHero() : arenaName(match.a);
			} else if (result < 0) {
				c[i] = arenaName(arenaChallenger(m));
			}
		}
		if (!contest) {
			// the fifth day: the challenge to the champion
			const int end = std::min(_arenaStart + kWeek - 1, (int)kMatches - 1), result = arenaWord(kResults, end);
			const bool known = result == 1 || result == -1;
			const bool blocked = !known && ((kMatchTable[end].a == kKokeeno && flag(kKokeenoGone)) ||
			                                (kMatchTable[end].a == kMagnum && flag(kMagnumGone)));
			const bool entered = flag(kWeekFlags[std::min(_arenaWeek, (int)kWeek)]);
			if (blocked) {
				_arenaNoShow = false;
				c[4] = entered ? arenaLine(1, 145) : std::string();
				button[4] = false;
			}
			if (!entered) {
				fifth = arenaLine(1, 21);
			} else {
				b[4] = arenaHero();
				if (!blocked && !(today == 4 && closed))
					c[4] = dayText(end + 1);
				else if (!blocked) {
					c[4] = _world->lineText(kUiTree, 141, 0, 0);
					question.clear();   // the original takes this line away, meaning to take the button
				}
			}
		}
	} else {
		question = arenaLine(1, over ? 8 : 1);
		call = arenaLine(1, over ? 7 : 14);
		if (arenaVictory()) {
			championLabel = question = call = arenaLine(1, 166);
			champion = arenaHero();
			for (int i = 0; i < kWeek; i++)
				a[i] = b[i] = c[i] = champion;
		}
	}

	_panel.texts.push_back({153, false, championLabel, 198, true});
	_panel.pictures.push_back({120012, 355, 135});
	_panel.pictures.back().hint = arenaLine(1, 54);
	_panel.texts.push_back({154, false, champion, 368, true});
	const int headers[3] = {28, 27, 29};
	for (int column = 0; column < 3; column++)
		_panel.texts.push_back({178, true, arenaLine(1, headers[column]), 163 + 104 * column});
	for (int i = 0; i < kWeek; i++) {
		const int y = i < kWeek - 1 ? 181 + 32 * i : 328;
		const std::string *cells[3] = {&a[i], &b[i], &c[i]};
		for (int column = 0; column < 3; column++) {
			_panel.pictures.push_back({120012, 119 + 104 * column, y});
			if (column == 0)
				_panel.pictures.back().hint = arenaLine(1, 54);
			else if (column == 1)   // the challengers of the days, then the last one
				_panel.pictures.back().hint = arenaLine(1, i < kWeek - 1 ? 55 + i : flag(kWeekFlags[std::min(_arenaWeek, (int)kWeek)]) ? 60 : 59);
			else if (c[i] == arenaLine(1, 145))
				_panel.pictures.back().hint = arenaLine(1, 159);
			_panel.texts.push_back({y + 19, false, *cells[column], 132 + 104 * column, true, false, past[i]});
		}
		if (button[i]) {
			_panel.buttons.push_back({kRowButton + i, i == kWeek - 1 ? fifth : arenaLine(1, 25), 431, y, RoomPanel::kSmall});
			_panel.buttons.back().hint = arenaLine(1, 62);
		}
	}
	_panel.texts.push_back({322, true, question, 320});
	_panel.texts.push_back({372, true, call, 320});
	_panel.buttons.push_back({kExitButton, arenaLine(1, 22), 431, 365, RoomPanel::kSmall});
	_panel.buttons.back().hint = arenaLine(1, 51);
	_panel.buttons.push_back({kHelpButton, arenaLine(1, 44), 119, 365, RoomPanel::kSmall});
	_panel.buttons.back().hint = arenaLine(1, 53);
}

void RoomEngine::arenaButton(int id) {
	const int week = std::min(_arenaWeek, (int)kWeek);
	if (id == kRowButton + kWeek - 1 && !flag(kWeekFlags[week])) {
		openBox(arenaLine(1, 4), arenaLine(1, 23), arenaLine(1, 26), std::string(), kBoxChallenge);
	} else if (id >= kRowButton && id < kRowButton + kWeek) {
		openBet(id - kRowButton);
	} else if (id == kHelpButton) {
		openHelp(2);
	} else if (id == kExitButton) {
		bool anyBet = false;
		for (int i = 0; i < kMatches; i++)
			anyBet |= arenaWord(kBets, i) != 0;
		closePanel();
		if (anyBet)
			openBox(arenaLine(1, 36), arenaLine(1, 24));
	}
}

/* Paying at the arena (sub_404E10): out of the purse if that leaves something in it, else out of the bank, else both. */
bool RoomEngine::arenaPay(int cost) {
	const int purse = _inventory.money(), bank = bankMoney();
	bool fromBank = false;
	if (purse - cost >= kPurseKept && _inventory.pay(cost)) {
	} else if (bank >= cost) {
		setBankMoney(bank - cost);
		fromBank = true;
	} else if (purse + bank >= cost) {
		setBankMoney(0);
		_inventory.pay(cost - bank);
		fromBank = true;
	} else {
		return false;
	}
	const uint32_t sound = newSound(kPaySound);
	if (sound)
		startSound(sound, 0);
	if (fromBank)   // "not enough cash in your backpack..."
		sayLine(kArenaTree, 1, 8, 151, later(0));
	return true;
}

/* The answer to "would you like to challenge the champion?" (sub_404C50). */
void RoomEngine::arenaChallenge() {
	if (arenaPay(kEntryFee)) {
		setFlag(kWeekFlags[std::min(_arenaWeek, (int)kWeek)], true);
		showArena();
	} else {
		openBox(arenaLine(1, 11), arenaLine(1, 24));
	}
}

/*------------------------------------------------------------------- the bet on a match --------------------------------------------------------*/

void RoomEngine::openBet(int row) {
	_betRow = row;
	const int bet = arenaWord(kBets, std::min(_arenaStart + row, (int)kMatches - 1));
	_betPrevious = std::abs(bet);
	_betAdded = _betCaret = 0;
	_betSide = bet > 0 ? kSideA : bet < 0 ? kSideB : 0;
	_panelKind = kBetPanel;
	showBet();
}

/* The odds as the betting page puts them (sub_405C50). It goes by the row where the match is meant, so it is only right in the first week. */
std::string RoomEngine::arenaOdds(int row, bool onA) const {
	const int bet = arenaWord(kBets, row);
	const int poolA = arenaWord(kTallyA, row) + std::max(bet, 0), poolB = arenaWord(kTallyB, row) + std::max(-bet, 0);
	const int own = onA ? poolB : poolA;
	int x = poolProfit(poolA + poolB, own), y = own;
	reduceOdds(x, y);
	return arenaNumber(x) + ":" + arenaNumber(y);
}

void RoomEngine::showBet() {
	const int match = std::min(_arenaStart + _betRow, (int)kMatches - 1);
	const Match &m = kMatchTable[match];
	std::string nameA = arenaName(m.a), nameB = arenaName(arenaChallenger(match));
	if (_arenaWeek == kWeek)
		nameA = arenaHero();
	else if (_betRow == kWeek - 1)
		nameB = arenaHero();

	_panel = RoomPanel();
	for (int side = 0; side < 2; side++) {
		const int id = side ? kSideB : kSideA, x = 113 + 242 * side;
		const std::string &name = side ? nameB : nameA;
		if (_betSide && _betSide != id) {   // the side not taken cannot be pressed
			_panel.pictures.push_back({120047, x, 113});
			_panel.texts.push_back({146, false, name, x + 84, false, false, true});
		} else {
			_panel.buttons.push_back({id, name, x, 113, RoomPanel::kFighter});
			_panel.buttons.back().hint = arenaLine(1, side ? 46 : 45);
		}
	}
	_panel.buttons.push_back({kResetButton, arenaLine(1, 141), 307, 128, RoomPanel::kRound});
	_panel.buttons.back().hint = arenaLine(1, 149);
	for (int side = 0; side < 2; side++) {
		_panel.pictures.push_back({120012, 155 + 242 * side, 181});
		_panel.pictures.back().hint = arenaLine(1, side ? 148 : 146);
		_panel.texts.push_back({200, false, arenaOdds(_betRow, side == 0), 199 + 242 * side});
	}
	_panel.texts.push_back({231, false, arenaLine(1, arenaWord(kBets, match) ? 138 : 16), 320});

	_panel.texts.push_back({271, true, arenaLine(1, 6), 194});
	_panel.pictures.push_back({120059, 111, 281});
	_panel.pictures.back().hint = arenaLine(1, 47);
	_panel.texts.push_back({301, false, arenaNumber(_inventory.money() + bankMoney()), 192});

	_panel.buttons.push_back({kUpButton, std::string(), 289, 240, RoomPanel::kRaise});
	_panel.buttons.back().hint = arenaLine(1, 48);
	_panel.pictures.push_back({120012, 277, 281});
	_panel.pictures.back().hint = arenaLine(1, 135);
	std::string added = arenaNumber(_betAdded);
	if (_betCaret) {   // where typing goes, when that is not the end
		size_t at = added.size();
		for (int left = _betCaret; left && at; at--)
			left -= added[at - 1] >= '0' && added[at - 1] <= '9';
		added.insert(at, "_");
	}
	_panel.texts.push_back({300, false, added, 320});
	_panel.buttons.push_back({kDownButton, std::string(), 289, 320, RoomPanel::kLower});
	_panel.buttons.back().hint = arenaLine(1, 50);

	_panel.texts.push_back({271, true, arenaLine(1, _betAdded ? 140 : 139), 442});
	_panel.pictures.push_back({120012, 398, 281});
	_panel.pictures.back().hint = arenaLine(1, 49);
	_panel.texts.push_back({300, false, arenaNumber(_betPrevious + _betAdded), 441});

	_panel.buttons.push_back({kExitButton, arenaLine(1, 22), 156, 362, RoomPanel::kSmall});
	_panel.buttons.back().hint = arenaLine(1, 51);
	_panel.buttons.push_back({kHelpButton, arenaLine(1, 44), 277, 362, RoomPanel::kSmall});
	_panel.buttons.back().hint = arenaLine(1, 53);
	_panel.buttons.push_back({kBetButton, arenaLine(1, 25), 398, 362, RoomPanel::kSmall});
	_panel.buttons.back().hint = arenaLine(1, 52);
}

/* The amount to put on top of the bet (sub_405630): it cannot go below nothing. */
void RoomEngine::betAdd(int delta) {
	const int added = _betAdded + delta;
	if (added < 0)
		openBox(arenaLine(1, 131), arenaLine(1, 24));
	_betAdded = std::max(added, 0);
	showBet();
}

/* sub_405410: left and right move where typing goes, up and down step by ten. */
void RoomEngine::betKey(int key) {
	int digits = 1;
	for (int n = _betAdded; n >= 10; n /= 10)
		digits++;
	_betCaret = std::min(_betCaret, digits);
	long long unit = 1;   // of the digit after the caret
	for (int i = 0; i < _betCaret; i++)
		unit *= 10;
	if (key >= '0' && key <= '9') {
		const long long typed = (_betAdded / unit * 10 + key - '0') * unit + _betAdded % unit;
		if (typed <= 9999999)
			betAdd((int)typed - _betAdded);
	} else if (key == 8) {
		if (_betCaret < digits)
			betAdd((int)(_betAdded / (unit * 10) * unit + _betAdded % unit) - _betAdded);
	} else if (key == 0x1C || key == 0x1D) {
		_betCaret = std::max(0, std::min(digits, _betCaret + (key == 0x1C ? 1 : -1)));
		showBet();
	} else if (key == 0x1E || key == 0x1F) {
		betAdd(key == 0x1E ? kStep : -kStep);
	} else if (key == 27) {
		betButton(kExitButton);
	} else if (key == 13) {
		betButton(kBetButton);
	}
}

void RoomEngine::betButton(int id) {
	const int match = std::min(_arenaStart + _betRow, (int)kMatches - 1);
	if (id == kSideA || id == kSideB) {
		_betSide = id;
		showBet();
	} else if (id == kResetButton) {
		_betAdded = _betCaret = 0;
		if (!_betPrevious)
			_betSide = 0;
		showBet();
	} else if (id == kUpButton) {
		betAdd(kStep);
	} else if (id == kDownButton) {
		betAdd(-kStep);
	} else if (id == kHelpButton) {
		openHelp(3);
	} else if (id == kExitButton) {
		_panelKind = kArenaPanel;
		showArena();
	} else if (id == kBetButton) {
		const int stake = _betPrevious + _betAdded;
		if (!stake) {
			openBox(arenaLine(1, 130), arenaLine(1, 24));
		} else if (stake > kMostBet) {
			openBox(arenaLine(1, 152), arenaLine(1, 24));
		} else if (!_betSide) {
			openBox(arenaLine(1, 41), arenaLine(1, 24));
		} else if (!arenaPay(_betAdded)) {
			openBox(arenaLine(1, 10), arenaLine(1, 24));
		} else {
			_betPrevious = stake;
			_betAdded = 0;
			setArenaWord(kBets, match, _betSide == kSideB ? -stake : stake);
			const Match &m = kMatchTable[match];
			// the side with no name is the hero's own
			const int own = _betSide == kSideA ? m.a : m.b, other = _betSide == kSideA ? m.b : m.a;
			if (!own) {
				useSkill(kBettingSkill);
			} else if (!other) {   // betting against oneself
				setFlag(kSelfBet, true);
				syncHeroFlags(true);
				_stats.awardPoints(kCrime);
				syncHeroFlags(false);
			}
			showBet();
		}
	}
}
