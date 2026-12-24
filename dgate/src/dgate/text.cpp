#include "dgate/text.h"

#include <cctype>
#include <cstdio>

namespace DGate {

static const size_t kLimit = 126;            // the original stops here
static const uint32 kScoreMessage = 0xF004001F;

// ---- names

// 14 objects have a function for their name (computed_names 0x85368). Each chooses between two texts of the program.
std::string Text::computedName(int obj) const {
	const SavedVars &v = _w.state().vars;
	switch (obj) {
	case 30:
		return _program.string(v.pipeFixed ? 0x81309 : 0x81314);
	case 36:                                 // timed event 1: the dwarf is awake
		return _program.string(_w.state().eventPending(1) ? 0x812EC : 0x812FA);
	case 117:
		return _program.string(v.handHallWallOpen ? 0x8143E : 0x81443);
	case 181:                                // the name of the child is known where these rooms are
		return _program.string(_w.isIn(179, 178) || _w.isIn(179, 152) ? 0x81466 : 0x8145B);
	case 259:
		return _w.hasAttr(259, kAttrOwn) ? message(0xF01300BC) : _program.string(0x814DB);
	case 306:
		return _program.string(_w.hasAttr(306, kAttrOwn) ? 0x815A8 : 0x815B8);
	case 387:                                // bottles: a dog sees no colours
		return _program.string(v.playingAsDog ? 0x81718 : 0x8171F);
	case 388:
		return _program.string(v.playingAsDog ? 0x81718 : 0x81736);
	case 389:
		return _program.string(v.playingAsDog ? 0x81718 : 0x81751);
	case 390:
		return _program.string(v.playingAsDog ? 0x81718 : 0x8172B);
	case 391:
		return _program.string(v.playingAsDog ? 0x81718 : 0x81743);
	case 392:
		return _program.string(v.playingAsDog ? 0x81718 : 0x8175F);
	case 427:
		return _program.string(v.doubleDead ? 0x8187F : 0x8188C);
	case 466:
		return _program.string(v.cityWardDispelled ? 0x81929 : 0x81936);
	default:
		return std::string();
	}
}

std::string Text::name(int obj) const {
	std::string s = computedName(obj);
	if (s.empty())
		_names.text(_w.nameOffset(obj), s);
	return s;
}

std::string Text::shortName(int obj) const {
	std::string s;
	_names.text(_w.shortNameOffset(obj), s);
	return s;
}

std::string Text::displayName(int obj) const {
	const std::string s = shortName(obj);
	return _w.shortNameOffset(obj) ? s : name(obj);
}

// ---- sentences

const char *Text::pronoun(int form, int obj) const {
	enum { kYou, kThey, kShe, kHe, kIt };
	static const char *const kWords[4][5] = {
		{"you", "they", "she", "he", "it"},
		{"your", "their", "her", "his", "its"},
		{"you", "them", "her", "him", "it"},
		{"yourself", "themselves", "herself", "himself", "itself"}
	};
	int who = kIt;
	if (obj == kPlayer)
		who = kYou;
	else if (isPlural(obj))
		who = kThey;
	else if (_w.type(obj) == kCharacter)
		who = _w.hasAttr(obj, kAttrFemale) ? kShe : kHe;
	return kWords[form - kSubject][who];
}

/** The verb for he, she and it. */
static std::string thirdPerson(const std::string &verb, size_t room) {
	static const char *const kIrregular[5][2] = {{"are", "is"}, {"were", "was"}, {"have", "has"}, {"do", "does"}, {"go", "goes"}};
	std::string out;
	bool endingChecked = true;
	for (int i = 0; i < 5; i++) {
		const std::string word = kIrregular[i][0];
		if (verb.size() < word.size())
			continue;
		const size_t before = verb.size() - word.size();
		if (verb.compare(before, word.size(), word) != 0 || (before && verb[before - 1] != ' '))
			continue;
		if (before + strlen(kIrregular[i][1]) >= room)
			return out;
		out = verb.substr(0, before) + kIrregular[i][1];
		if (before < 5)
			return out;
		// A mistake of the original: it counts the letters before the word with the variable that says whether a word was found, so after five
		// letters or more ("want to go") it goes on and appends the verb again, with an s
		endingChecked = false;
		break;
	}
	static const char *const kEndings[6] = {"ry", "ly", "ss", "zz", "sh", "ch"};
	int ending = 6;
	if (verb.size() > 2 && endingChecked) {
		ending = 0;
		while (ending < 6 && verb.compare(verb.size() - 2, 2, kEndings[ending]) != 0)
			ending++;
	}
	if (out.size() + verb.size() >= room)
		return out;
	if (ending < 2)                          // also as in the original: both letters go, "carry" becomes "caries"
		return out + verb.substr(0, verb.size() - 2) + "ies";
	return out + verb + (ending < 6 ? "es" : "s");
}

std::string Text::object(int flags, int obj, const char *verb) {
	if (!World::valid(obj))
		return std::string();
	std::string out;
	const int form = flags & kFormMask;
	if (form) {
		bool capital = (flags & kCapital) != 0;
		if (!capital)
			out = " ";
		const char *word = "";
		if (form >= kSubject)
			word = pronoun(form, obj);
		else if (form == kThe && !_w.hasAttr(obj, kAttrProperName))
			word = "the";
		else if (form == kA && !_w.hasAttr(obj, kAttrProperName))
			word = _w.hasAttr(obj, kAttrPlural) || _w.hasAttr(obj, kAttrMassNoun) ? "some" : _w.hasAttr(obj, kAttrTakesAn) ? "an" : "a";
		std::string s = word;
		if (*word && form <= kA)
			s += ' ';
		if (form <= kA)
			s += name(obj);
		if (capital && !s.empty())
			s[0] = (char)toupper((byte)s[0]);
		out += s;
		if (out.size() > kLimit)
			out.resize(kLimit);
	}
	if ((flags & kVerb) && verb && *verb) {
		if (out.size() < kLimit)
			out += ' ';
		const size_t room = kLimit - out.size();
		if (obj != kPlayer && !isPlural(obj))
			out += thirdPerson(verb, room);
		else if (strlen(verb) < room)
			out += verb;
	}
	if ((flags & kPeriod) && out.size() + 2 < kLimit)
		out += '.';
	_w.setAttr(obj, kAttrMentioned);
	return out;
}

// ---- messages

std::string Text::fill(const std::string &format, const std::vector<TextArg> &args) const {
	std::string out;
	size_t next = 0;
	for (size_t i = 0; i < format.size(); i++) {
		if (format[i] != '%') {
			out += format[i];
			continue;
		}
		std::string spec = "%";
		bool left = false, isShort = false;
		size_t width = 0;
		i++;
		if (i < format.size() && (format[i] == '+' || format[i] == '-')) {
			left = format[i] == '-';
			spec += format[i++];
		}
		for (; i < format.size() && isdigit((byte)format[i]); i++) {
			width = width * 10 + (format[i] - '0');
			spec += format[i];
		}
		if (i < format.size() && format[i] == '.')
			do
				spec += format[i++];
			while (i < format.size() && isdigit((byte)format[i]));
		if (i < format.size() && strchr("FNLhl", format[i]))
			isShort = format[i++] == 'h';
		if (i >= format.size())
			break;
		const char c = format[i];
		if (!strchr("cdiouxXps", c)) {
			out += c;                        // "%%", or a percent sign in a sentence
			continue;
		}
		const TextArg arg = next < args.size() ? args[next] : TextArg(0);
		next++;
		if (c == 's') {
			std::string s = arg.text;
			if (!arg.isText) {
				if (!_messages.has((uint32)arg.number))
					continue;
				s = message((uint32)arg.number);
			}
			const std::string pad(s.size() < width ? width - s.size() + 1 : 0, ' ');      // one too many, as in the original
			out += left ? s + pad : pad + s;
		} else {
			char buffer[128];
			const int n = isShort ? (c == 'd' || c == 'i' ? (int16)arg.number : (uint16)arg.number) : arg.number;
			if (c == 'p')
				snprintf(buffer, sizeof(buffer), "%08x", (unsigned)n);
			else
				snprintf(buffer, sizeof(buffer), (spec + c).c_str(), n);
			out += buffer;
		}
	}
	return out;
}

std::string Text::addScore(int points, bool spaceBefore, bool newParagraph) {
	if (!points)
		return std::string();
	int32 &score = _w.state().vars.score;
	score = (int32)((uint32)score + (uint32)points);
	std::vector<TextArg> args;
	args.push_back(spaceBefore ? " " : "");
	args.push_back(points);
	args.push_back(points > 1 ? "s" : "");
	args.push_back(newParagraph ? 0x0B : ' ');
	return message(kScoreMessage, args);
}

} // namespace DGate
