/*
 * The original help screens (QGGame +0x27C, sub_412960): the on-line manual of the control panel, and the rules of the games of chance and of
 * the Thieves' Guild's contest. Each is an outline of topics. A line of a message tree names the lines under it (their voice file names), so the
 * outline is what a few such lines lead to. Clicking on a topic shows or hides what is under it.
 *
 * The manual starts with its headings only and can be searched; the rules are shown whole. It also holds a table of the keys, whose second and
 * third columns are two further outlines of the same shape (tree 163).
 */
#include "roomengine.h"
#include <algorithm>
#include <stdlib.h>

namespace {
enum { kHelpTree = 162, kKeyTree = 163, kGamesTree = 257, kContestTree = 285, kGlobalTree = 160 };
enum { kSearchNoun = 67, kDoneNoun = 154, kTitleNoun = 172 };
enum { kUp = 1, kDown, kSearch, kClose, kFirstLine = 100 };
/** The page: where the first line stands, the lines it has room for and how they are set. */
enum { kRows = 13, kTop = 154, kRowHeight = 16, kLeft = 107, kRight = 519, kIndent = 15, kSecondColumn = 280, kThirdColumn = 380 };
/** The original's graphics. */
const uint32_t kHelpBackground = 120030, kHelpFrame = 120026;

/** A topic of the manual that its contents show (the table at 0x5537A0): tree and condition. */
struct Heading {
	int tree, cond;
};
const Heading kContents[] = {
	{162, 128}, {162, 2}, {162, 62}, {162, 69}, {162, 85}, {162, 87}, {163, 98}, {162, 89}, {162, 90}, {162, 92}, {162, 122}, {162, 124},
	{162, 130}, {162, 131}, {162, 140}, {162, 141}, {162, 151}, {162, 152}, {162, 154}, {162, 156}, {162, 158}, {162, 225}, {162, 233}, {163, 1}
};

/** The key of the line a voice file name stands for: "Atttnnvv.ccs", all base 36. */
bool voiceKey(const std::string &name, int *noun, int *verb, int *cond, int *seq) {
	if (name.size() < 12)
		return false;
	const auto part = [&name](int at, int length) {
		return (int)strtol(name.substr(at, length).c_str(), 0, 36);
	};
	*noun = part(4, 2);
	*verb = part(6, 2);
	*cond = part(9, 2);
	*seq = part(11, 1);
	return true;
}

/** A line of a tree without the breaks it ends on. */
std::string trimmed(std::string text) {
	text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
	while (!text.empty() && (text.back() == '\n' || text.back() == ' '))
		text.pop_back();
	return text;
}
} // End of anonymous namespace

/* Add the outline under a line, and the line itself, in the order it is read. */
void RoomEngine::helpTopic(int tree, const QgmNode *node, int depth) {
	if (!node || depth > 8 || _help.size() > 600)
		return;
	HelpLine line;
	line.depth = depth;
	line.text = trimmed(node->text);
	line.shown = false;
	for (const Heading &h : kContents)
		if (h.tree == tree && h.cond == node->cond)
			line.shown = true;
	_help.push_back(line);
	for (const std::string &name : node->names) {
		int noun, verb, cond, seq;
		if (voiceKey(name, &noun, &verb, &cond, &seq))
			helpTopic(tree, _world->node(tree, noun, verb, cond, seq), depth + 1);
	}
}

/* A further column of the table of keys: the same walk, set beside the lines from `at` on. */
void RoomEngine::helpColumn(int tree, const QgmNode *node, size_t &at, int column, int depth) {
	if (!node || depth > 8 || at >= _help.size())
		return;
	_help[at].column[column] = trimmed(node->text);
	for (const std::string &name : node->names) {
		int noun, verb, cond, seq;
		if (voiceKey(name, &noun, &verb, &cond, &seq)) {
			at++;
			helpColumn(tree, _world->node(tree, noun, verb, cond, seq), at, column, depth + 1);
		}
	}
}

void RoomEngine::openHelp(int which) {
	// what was on the page comes back when this is put away
	_helpFrom = _panelKind;
	_helpWhich = which;
	_panelKind = kHelpPanel;
	_help.clear();
	_helpAt = 0;
	_helpSearching = false;
	_helpSought.clear();
	newMessageTree(kGlobalTree);
	newMessageTree(kHelpTree);

	const auto add = [this](int tree, int noun, int cond) {
		newMessageTree(tree);
		helpTopic(tree, _world->node(tree, noun, 8, cond, 1), 0);
	};
	switch (which) {
	case 0: {
		const int roots[] = {128, -98, 89, 130, 151, 225, 233};
		for (const int cond : roots)
			add(cond < 0 ? kKeyTree : kHelpTree, 1, abs(cond));
		const size_t keys = _help.size();
		add(kKeyTree, 1, 1);
		for (int column = 0; column < 2; column++) {
			size_t at = keys;
			helpColumn(kKeyTree, _world->node(kKeyTree, 1, 8, column ? 26 : 24, 1), at, column, 0);
		}
		break;
	}
	case 1:
		add(kGamesTree, 1, 88);
		break;
	case 2:
		add(kGamesTree, 1, 65);
		break;
	case 3:
		add(kGamesTree, 1, 53);
		break;
	default:
		add(kContestTree, 20, 52);
		break;
	}
	if (which != 0)
		for (HelpLine &line : _help)
			line.shown = true;
	showHelp();
}

/* The lines of the page from the topic scrolled to, wrapped to the width there is for each. */
void RoomEngine::showHelp() {
	_panel = RoomPanel();
	_panel.background = kHelpBackground;
	_panel.textWidth = kRight - kLeft;
	_panel.pictures.push_back({kHelpFrame, 106, 95});
	_panel.texts.push_back({116, true, _world->lineText(kGlobalTree, kTitleNoun, 0, 0)});
	std::string subtitle;
	switch (_helpWhich) {
	case 0:
		subtitle = _world->lineText(kHelpTree, 1, 8, 247);
		break;
	case 1:
		subtitle = _world->lineText(kGamesTree, 1, 8, 83);
		break;
	case 2:
		subtitle = _world->lineText(kGamesTree, 1, 8, 114);
		break;
	case 3:
		subtitle = _world->lineText(kGamesTree, 1, 8, 108);
		break;
	default:
		subtitle = _world->lineText(kContestTree, 20, 8, 79);
		break;
	}
	_panel.texts.push_back({134, true, trimmed(subtitle)});

	std::vector<size_t> shown;
	for (size_t i = 0; i < _help.size(); i++)
		if (_help[i].shown)
			shown.push_back(i);
	_helpAt = std::max(0, std::min(_helpAt, (int)shown.size() - 1));

	int row = 0;
	size_t k = _helpAt;
	for (; k < shown.size() && row < kRows; k++) {
		const HelpLine &line = _help[shown[k]];
		const int x = kLeft + kIndent * line.depth;
		const bool table = !line.column[0].empty() || !line.column[1].empty();
		const std::vector<std::string> rows = wrapText(line.text, (table ? kSecondColumn : kRight) - x);
		const bool topic = shown[k] + 1 < _help.size() && _help[shown[k] + 1].depth > line.depth;
		const int top = row;
		std::string text;
		for (size_t i = 0; i < rows.size() && row < kRows; i++, row++)
			text += (i ? "\n" : "") + rows[i];
		_panel.texts.push_back({kTop + top * kRowHeight, topic, text, x, true});
		for (int column = 0; column < 2; column++)
			if (!line.column[column].empty())
				_panel.texts.push_back({kTop + top * kRowHeight, topic, line.column[column], column ? kThirdColumn : kSecondColumn, true});
		if (topic)
			_panel.areas.push_back({kFirstLine + (int)shown[k], kLeft, kTop - 12 + top * kRowHeight, kRight - kLeft, (row - top) * kRowHeight});
	}
	if (_helpAt > 0)
		_panel.buttons.push_back({kUp, "", 523, 176, RoomPanel::kRaise});
	if (k < shown.size())
		_panel.buttons.push_back({kDown, "", 523, 300, RoomPanel::kLower});
	if (_helpWhich == 0) {
		_panel.buttons.push_back({kSearch, _world->lineText(kGlobalTree, kSearchNoun, 0, 0), 106, 356, RoomPanel::kSmall});
		if (_helpSearching)
			_panel.texts.push_back({374, false, _helpSought + "_", 270, true});
	}
	_panel.buttons.push_back({kClose, _world->lineText(kGlobalTree, kDoneNoun, 0, 0), 446, 356, RoomPanel::kSmall});
}

/* Text cut into lines no wider than `width` in the pages' font. */
std::vector<std::string> RoomEngine::wrapText(const std::string &text, int width) const {
	std::vector<std::string> lines;
	size_t from = 0;
	while (from <= text.size()) {
		const size_t stop = std::min(text.find('\n', from), text.size());
		std::string rest = text.substr(from, stop - from);
		from = stop + 1;
		do {
			size_t end = rest.size();
			while (end > 1 && _client->textWidth(rest.substr(0, end)) > width) {
				const size_t space = rest.rfind(' ', end - 1);
				end = space == std::string::npos || !space ? end - 1 : space;
			}
			lines.push_back(rest.substr(0, end));
			rest.erase(0, end < rest.size() && rest[end] == ' ' ? end + 1 : end);
		} while (!rest.empty());
	}
	return lines;
}

/* Show what is under a topic, or if that shows already hide all of it (sub_411690). */
void RoomEngine::helpClick(size_t at) {
	if (at + 1 >= _help.size())
		return;
	const int depth = _help[at].depth;
	const bool open = !_help[at + 1].shown;
	for (size_t i = at + 1; i < _help.size() && _help[i].depth > depth; i++) {
		if (!open)
			_help[i].shown = false;
		else if (_help[i].depth == depth + 1)
			_help[i].shown = true;
	}
}

/* Find the next line after the top one that holds what was typed, and open the outline as far as it (sub_412870). */
void RoomEngine::helpSearch() {
	std::vector<size_t> shown;
	for (size_t i = 0; i < _help.size(); i++)
		if (_help[i].shown)
			shown.push_back(i);
	if (_helpSought.empty() || shown.empty())
		return;
	for (size_t i = shown[_helpAt] + 1; i < _help.size(); i++) {
		if (_help[i].text.find(_helpSought) == std::string::npos)
			continue;
		_help[i].shown = true;
		int depth = _help[i].depth;
		for (size_t above = i; above-- > 0 && depth > 0;) {
			if (_help[above].depth < depth) {
				depth = _help[above].depth;
				_help[above].shown = true;
			}
		}
		_helpAt = 0;
		for (size_t j = 0; j < i; j++)
			_helpAt += _help[j].shown;
		return;
	}
}

void RoomEngine::helpButton(int id) {
	switch (id) {
	case kUp:
		_helpAt -= kRows / 2;
		break;
	case kDown:
		_helpAt += kRows / 2;
		break;
	case kSearch:
		_helpSearching = !_helpSearching;
		break;
	case kClose:
		closeHelp();
		return;
	default:
		if (id >= kFirstLine)
			helpClick((size_t)(id - kFirstLine));
		break;
	}
	showHelp();
}

void RoomEngine::helpKey(int key) {
	if (key == 27) {
		if (!_helpSearching) {
			closeHelp();
			return;
		}
		_helpSearching = false;
	} else if (_helpSearching) {
		if (key == 13)
			helpSearch();
		else if (key == 8 && !_helpSought.empty())
			_helpSought.pop_back();
		else if (key >= 32 && key < 256 && _helpSought.size() < 30)
			_helpSought += (char)key;
	} else if (key == 13) {
		closeHelp();
		return;
	}
	showHelp();
}

void RoomEngine::closeHelp() {
	_help.clear();
	_panelKind = _helpFrom;
	if (_panelKind == kContestPanel)
		showContest();
	else
		_panelKind = kNoPanel;
}
