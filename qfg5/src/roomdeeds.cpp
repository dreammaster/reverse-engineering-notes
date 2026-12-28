/*
 * The page of deeds and scores (QGGame +0x280, sub_40E970), which rooms open with the function to run when it is put away. Its words are tree
 * 161: the labels are lines (1, 8, 1..14), and every other line names one of the deeds of the table of points (g_skillTable).
 *
 * It opens on the scores: the Experience and Puzzle Points, their total and the highest total there has been. The Deeds button lists what has
 * been done; after the end of the game To Do lists what has not. Each list is in the order of the alphabet.
 */
#include "roomengine.h"
#include <algorithm>
#include <stdio.h>

namespace {
enum { kDeedsTree = 161, kEndgame = 142, kLines = 8 };
/** Lines (1, 8, n) of the tree. */
enum {
	kDeeds = 1, kDoneTitle = 2, kToDoTitle = 3, kClose = 4, kExperiencePoints = 5, kHighScore = 6, kPuzzlePoints = 9, kScore = 10,
	kToDo = 11, kTotalScore = 12, kAllDone = 13, kNoneDone = 14
};
enum { kShowDeeds = 1, kShowToDo, kUp, kDown, kPutAway };
/** The original's graphics. */
const uint32_t kFrame = 120026, kNumberBox = 120012, kListBox = 120032;
} // End of anonymous namespace

std::string RoomEngine::deedsLine(int cond) const {
	std::string text = _world->lineText(kDeedsTree, 1, 8, cond);
	while (!text.empty() && (text.back() == '\n' || text.back() == '\r'))
		text.pop_back();
	return text;
}

void RoomEngine::openDeeds(uint32_t done) {
	newMessageTree(kDeedsTree);
	_panelKind = kDeedsPanel;
	_panelDone = done;
	_deedsListed = _deedsToDo = false;
	_deedsAt = 0;

	std::vector<int> names[2];
	syncHeroFlags(true);
	_stats.deeds(names[0], names[1]);
	if (_options.deedsListed) {   // every one of them on one list
		std::vector<int> &to = names[_options.deedsListed > 0 ? 0 : 1], &from = names[_options.deedsListed > 0 ? 1 : 0];
		for (const int name : from)
			if (std::find(to.begin(), to.end(), name) == to.end())
				to.push_back(name);
		from.clear();
	}
	for (int list = 0; list < 2; list++) {
		_deeds[list].clear();
		for (const int name : names[list])
			_deeds[list].push_back(deedsLine(name));
		std::sort(_deeds[list].begin(), _deeds[list].end());
	}
	if (_deeds[0].empty())
		_deeds[0].push_back(deedsLine(kNoneDone));
	if (_deeds[1].empty())
		_deeds[1].push_back(deedsLine(kAllDone));

	// the highest score is kept when the page ends a game
	const int total = _stats.statTotal + _stats.skillTotal;
	_highScore = 0;
	if (FILE *f = _scoreFile.empty() ? 0 : fopen(_scoreFile.c_str(), "r")) {
		if (fscanf(f, "%d", &_highScore) != 1)
			_highScore = 0;
		fclose(f);
	}
	if (done && total > _highScore && !_scoreFile.empty()) {
		if (FILE *f = fopen(_scoreFile.c_str(), "w")) {
			fprintf(f, "%d\n", total);
			fclose(f);
			_highScore = total;
		}
	}
	showDeeds();
}

void RoomEngine::showDeeds() {
	_panel = RoomPanel();
	_panel.pictures.push_back({kFrame, 106, 107});
	_panel.texts.push_back({136, true, deedsLine(!_deedsListed ? kScore : _deedsToDo ? kToDoTitle : kDoneTitle)});
	if (!_deedsListed) {
		const struct {
			int label, value;
		} scores[] = {
			{kExperiencePoints, _stats.statTotal}, {kPuzzlePoints, _stats.skillTotal},
			{kTotalScore, _stats.statTotal + _stats.skillTotal}, {kHighScore, _highScore}
		};
		for (int i = 0; i < 4; i++) {
			const int y = 196 + i * 46;
			char number[16];
			snprintf(number, sizeof number, "%d", scores[i].value);
			_panel.pictures.push_back({kNumberBox, 375, y - 20});
			_panel.texts.push_back({y, false, deedsLine(scores[i].label), 370, false, true});
			_panel.texts.push_back({y, false, number, 421});
		}
	} else {
		const std::vector<std::string> &list = _deeds[_deedsToDo];
		_panel.pictures.push_back({kListBox, 149, 169});
		for (int i = 0; i < kLines && _deedsAt + i < (int)list.size(); i++)
			_panel.texts.push_back({193 + i * 20, false, list[_deedsAt + i], 164, true});
		if ((int)list.size() > kLines) {   // the original has a scroll bar here
			_panel.buttons.push_back({kUp, "", 453, 181, RoomPanel::kRaise});
			_panel.buttons.push_back({kDown, "", 453, 321, RoomPanel::kLower});
		}
	}
	_panel.buttons.push_back({kShowDeeds, deedsLine(_deedsListed ? kScore : kDeeds), 106, 362, RoomPanel::kSmall});
	if (_deedsListed && (_options.deedsToDo ? _options.deedsToDo > 0 : flag(kEndgame)))
		_panel.buttons.push_back({kShowToDo, deedsLine(_deedsToDo ? kDeeds : kToDo), 201, 362, RoomPanel::kSmall});
	_panel.buttons.push_back({kPutAway, deedsLine(kClose), 446, 362, RoomPanel::kSmall});
}

void RoomEngine::deedsButton(int id) {
	const int size = (int)_deeds[_deedsToDo].size();
	switch (id) {
	case kShowDeeds:
		_deedsListed = !_deedsListed;
		_deedsAt = 0;
		break;
	case kShowToDo:
		_deedsToDo = !_deedsToDo;
		_deedsAt = 0;
		break;
	case kUp:
		_deedsAt = std::max(0, _deedsAt - (kLines - 1));
		break;
	case kDown:
		_deedsAt = std::max(0, std::min(size - kLines, _deedsAt + (kLines - 1)));
		break;
	default: {
		// The function a room gives is told the total. (The original asks first whether to save the character for another game.)
		_panelKind = kNoPanel;
		const uint32_t done = _panelDone;
		_panelDone = 0;
		if (done && isCode(done))
			call(done, 0, 2, 0, _stats.statTotal + _stats.skillTotal);
		return;
	}
	}
	showDeeds();
}
