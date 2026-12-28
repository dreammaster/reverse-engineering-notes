/*
 * The end credits (sub_4CECE0): lines rising over black, fading at the top and the bottom, to their own piece of music. The rows are a table of
 * the exe's that names lines of message tree 997. The main menu shows them too, and either way a click or a key goes back to the menu.
 */
#include "frontend.h"
#include "audio.h"

#include <algorithm>

namespace {

struct CreditRow {
	int noun, seq;     ///< a name, or a heading if seq is not above 0 (its line is -seq)
	int noun2, seq2;   ///< what stands beside it
};
const CreditRow kRows[] = {
#include "credits_data.inc"
};
const int kRowCount = (int)(sizeof(kRows) / sizeof(kRows[0]));

enum { kCreditsTree = 997, kCreditsMusic = 70205, kCreditsChannel = 101 };
enum { kStepMs = 550, kRowHeight = 20, kTopRow = 44, kBottomRow = 444, kShown = 22, kEntering = 22 };
// the fonts, as files of HDNW.SPK: the slots 0, 2 and 5 of the original's font manager
enum { kHeadingFont = 0, kNameFont = 1, kSmallFont = 2 };
enum { kMiddle = 320, kLeftEnd = 308, kRightStart = 332 };
const uint8_t kBlue[3] = {102, 204, 255}, kGrey[3] = {204, 204, 204}, kPlain[3] = {255, 255, 255};

/// Cut `text` at its first line break, giving back what followed it.
bool cutLine(std::string &text, std::string *rest) {
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	const size_t at = text.find('\n');
	if (at == std::string::npos)
		return false;
	*rest = text.substr(at + 1);
	text.erase(at);
	return true;
}

} // End of anonymous namespace

void FrontEnd::showCredits() {
	const SpkEntry *e = spkFindId(&_hdn, 5, kCreditsTree);
	uint8_t *data = e ? spkRead(&_hdn, e) : NULL;
	std::string err;
	const bool ok = data && qgmParse(data, e->size, &_creditTree, &err);
	free(data);
	if (!ok) {
		showMenu();
		return;
	}
	silence();
	_screen = kCredits;
	_result = kRunning;
	_inGame = false;
	_credits.assign(kEntering + 3, CreditLine());
	_creditRow = -1;
	_creditBlanks = 0;
	_creditMs = 0;
	const SoundPtr s = _sounds->get(kCreditsMusic);
	_creditsSung = s != nullptr;
	if (s)
		_mixer->play(kCreditsChannel, s, 1.0, 0, 0, Mixer::kMusic);
	layout();
}

/* A row's height has gone by: everything moves up one and the next row of the table comes in at the foot. */
void FrontEnd::creditStep() {
	for (size_t i = 0; i + 1 < _credits.size(); i++)
		_credits[i] = _credits[i + 1];
	_credits.back() = CreditLine();
	if (_creditBlanks > 0) {   // the last one took two rows
		_creditBlanks--;
		return;
	}
	const auto line = [this](int noun, int seq) {
		const QgmNode *n = qgmFind(_creditTree, noun, 0, 0, seq);
		return n ? n->text : std::string();
	};
	while (++_creditRow < kRowCount) {
		const CreditRow &row = kRows[_creditRow];
		int at = kEntering;
		if (row.noun && row.noun2 && row.seq2 > 0) {
			at++;
			_creditBlanks = 1;
		}
		std::string rest;
		if (row.noun && row.seq <= 0) {
			CreditLine &l = _credits[at];
			l.left = line(row.noun, -row.seq);
			if (l.left.empty())
				continue;
			l.font = kHeadingFont;
			l.leftColor = row.seq == -1 ? kBlue : kGrey;
			cutLine(l.left, &rest);
		} else if (row.noun) {
			CreditLine &l = _credits[at];
			l.left = line(row.noun, row.seq);
			if (l.left.empty())
				continue;
			l.font = kNameFont;
			l.leftColor = kBlue;
			if (cutLine(l.left, &rest)) {
				CreditLine &next = _credits[at + 1];
				next.left = rest;
				next.font = kNameFont;
				next.leftColor = kBlue;
			}
		}
		if (row.noun2) {
			CreditLine &l = _credits[at];
			l.right = line(row.noun2, std::abs(row.seq2));
			if (l.right.empty())
				continue;
			l.font = kNameFont;
			l.rightColor = kPlain;
			if (cutLine(l.right, &rest)) {
				_creditBlanks++;
				CreditLine &next = _credits[at + 1];
				next.right = rest;
				next.font = kSmallFont;
				next.lift = 4;
				next.rightColor = kGrey;
			}
		}
		return;
	}
}

void FrontEnd::updateCredits(uint32_t ms) {
	if (_creditsSung && !_mixer->playing(kCreditsChannel)) {
		showMenu();
		return;
	}
	for (_creditMs += ms; _creditMs >= kStepMs; _creditMs -= kStepMs)
		creditStep();
}

void FrontEnd::drawCredits() {
	for (size_t i = 0; i < _picture.size(); i += 4) {
		_picture[i] = _picture[i + 1] = _picture[i + 2] = 0;
		_picture[i + 3] = 255;
	}
	const int rise = (int)(_creditMs * kRowHeight / kStepMs);
	for (int i = 0; i < kShown; i++) {
		const CreditLine &l = _credits[i];
		const int at = kTopRow + i * kRowHeight - rise;
		// fainter the nearer an edge of the screen
		const int fade = at < kTopRow ? std::max(at - 24, 0) : at > kBottomRow ? std::max(464 - at, 0) : kRowHeight;
		const auto put = [this, &l, at, fade](int x, const std::string & s, const uint8_t *color, int align) {
			const uint8_t faded[3] = {(uint8_t)(color[0] * fade / kRowHeight), (uint8_t)(color[1] * fade / kRowHeight),
			                          (uint8_t)(color[2] * fade / kRowHeight)
			                         };
			text(l.font, x, at - l.lift, s, faded, align);
		};
		if (!l.left.empty() && !l.right.empty()) {
			put(kLeftEnd, l.left, l.leftColor, 2);
			put(kRightStart, l.right, l.rightColor, 0);
		} else if (!l.left.empty()) {
			put(kMiddle, l.left, l.leftColor, 1);
		} else if (!l.right.empty()) {
			put(kRightStart, l.right, l.rightColor, 0);
		}
	}
}
