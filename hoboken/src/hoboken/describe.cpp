#include "hoboken/describe.h"

namespace Hoboken {

// attributes
static const int kSeen = 1, kPluralA = 3, kPluralB = 4, kAn = 2, kProper = 5, kTaken = 6, kUnlisted = 7;
static const int kFemale = 10, kPerson = 11, kOn = 0x2F, kSeeThrough = 0x30, kOpen = 0x10;

// offsets of the formatter's words in the executable's data segment
static const TextRef kThe = 0xB2, kSome = 0xB6, kAnArticle = 0xBB, kAArticle = 0xBE;
static const TextRef kPronouns[4][5] = {
	// you   they  she   he    it
	{0xC0, 0xC4, 0xC9, 0xCD, 0xD0},          // kHeShe
	{0xD3, 0xD8, 0xDE, 0xE2, 0xE6},          // kHisHer
	{0xEA, 0xEE, 0xF3, 0xF7, 0xFB},          // kHimHer
	{0xFE, 0x107, 0x112, 0x11A, 0x122}       // kSelf
};
static const TextRef kIes = 0x129;           // "ies"
static const TextRef kEndings[6] = {0xA0, 0xA3, 0xA6, 0xA9, 0xAC, 0xAF};
// and of the listing's words
static const TextRef kYouSee = 0x13A, kYouSeeIn = 0x142, kYouSeeNested = 0x174, kSentence = 0x134, kAnd = 0x182, kHere = 0x187;
static const TextRef kHas = 0x16A;
static const TextRef kHolding[3] = {0x150, 0x15D, 0x16A};
static const TextRef kAfterHolding[3] = {0x154, 0x161, 0};

static const size_t kBuffer = 0x9E;          // the original's limit on one name
static const int kAlwaysYou = 356;            // Crimson Tape

// replaces "%c" and "%s" in turn
static std::string format(const std::string &form, char c, const std::string &s) {
	std::string out;
	for (size_t i = 0; i < form.size(); i++) {
		if (form[i] == '%' && i + 1 < form.size()) {
			if (form[++i] == 'c')
				out += c;
			else
				out += s;
		} else {
			out += form[i];
		}
	}
	return out;
}

static char capital(char c) {
	return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

Describer::Describer(GameState &state, const GameText &text, SceneHost &scenes)
	: _state(state), _objects(state), _text(text), _scenes(scenes), _actor(0), _count(0), _extraCount(0), _depth(0), _ownView(false),
	  _ownExtras(false) {
}

TextRef Describer::nameOverride(int object, int mode) {
	// {object, block, message}: a sentence of its own until the object is taken
	static const int kFirstSentences[][3] = {
		{154, 10, 0x16}, {155, 10, 0x17}, {158, 10, 1}, {160, 10, 0x1B}, {164, 14, 0x62}, {177, 10, 0x13}, {198, 10, 0x20}, {201, 10, 0x10},
		{224, 10, 0x1A}, {269, 10, 0x18}, {311, 17, 0x26}, {418, 10, 0x12}, {419, 10, 2}, {655, 14, 0x64}, {667, 10, 0x11}, {670, 10, 0x1F},
		{672, 10, 0x1E}
	};
	for (size_t i = 0; i < sizeof(kFirstSentences) / sizeof(kFirstSentences[0]); i++)
		if (kFirstSentences[i][0] == object)
			return mode == kModeFirstSentence ? messageRef(kFirstSentences[i][1], kFirstSentences[i][2]) : 0;

	switch (object) {
	case 148:
		return mode == kModeFirstSentence ? messageRef(10, _objects.hasAttribute(0x95, 0x10) ? 0x1C : 0x1D) : 0;
	case 202:
		return mode == kModeName ? (_state.getByte(0xA1E3A) ? 0x204u : 0x213u) : 0;
	case 220:
		return mode == kModeName ? (_state.getByte(0xA1E3D) ? 0x21Du : 0x22Au) : 0;
	case 276:
		return mode == kModeName ? messageRef(10, _objects.hasAttribute(0x113, 6) ? 0x14 : 0x15) : 0;
	case 294: {
		int value = _state.getWord(0xA1E0C);
		int step = value == 30000 ? 0 : value == 3000 ? 1 : value == 300 ? 2 : value == 30 ? 3 : 4;
		if (mode == kModeName)
			return messageRef(10, 3 + step);
		if (mode != kModeFirstSentence)
			return 0;
		_objects.setAttribute(0x126, kSeen);
		return step < 4 ? messageRef(10, 8 + step) : 0;
	}
	case 411:
		return mode == kModeSentence ? _scenes.sceneDescription(object, mode) : 0;
	case 426:
		return mode == kModeFirstSentence && _objects.location(0x1AB) == _state.getWord(0xA0610) ? messageRef(10, 0x19) : 0;
	case 433:
		if (mode != kModeFirstSentence)
			return 0;
		_objects.setAttribute(0x119, kSeen);
		_objects.setAttribute(0x118, kSeen);
		return messageRef(10, 0x0C);
	case 696:
		if (mode != kModeFirstSentence)
			return 0;
		return messageRef(10, _state.getByte(0xA1276) ? 0x0F : _state.getByte(0xA1277) ? 0x0E : 0x0D);
	default:
		return 0;
	}
}

std::string Describer::describe(int flags, int object, const std::string &verb) {
	std::string out;
	if (!_objects.valid(object))
		return out;
	TextRef override = nameOverride(object, kModeName);
	std::string name = override ? _text.get(override) : _text.objectName(_objects.nameOffset(object));

	int form = flags & 7;
	bool capitalise = (flags & kCapital) != 0;
	// more than one: attribute 3 without attribute 4
	bool plural = _objects.hasAttribute(object, kPluralA) && !_objects.hasAttribute(object, kPluralB);
	bool you = object == _actor || object == kAlwaysYou;

	if (form) {
		if (!capitalise)
			out += ' ';
		TextRef word = 0;
		if (form == kTheName) {
			if (!_objects.hasAttribute(object, kProper))
				word = kThe;
		} else if (form == kAName) {
			if (!_objects.hasAttribute(object, kProper)) {
				if (_objects.hasAttribute(object, kPluralA) || _objects.hasAttribute(object, kPluralB))
					word = kSome;
				else
					word = _objects.hasAttribute(object, kAn) ? kAnArticle : kAArticle;
			}
		} else if (form >= kHeShe) {
			int who;
			if (form == kSelf ? object == _actor : you)
				who = 0;
			else if (plural)
				who = 1;
			else if (_objects.hasAttribute(object, kPerson))
				who = _objects.hasAttribute(object, kFemale) ? 2 : 3;
			else
				who = 4;
			word = kPronouns[form - kHeShe][who];
		}
		if (word) {
			std::string article = _text.get(word);
			if (capitalise && !article.empty()) {
				article[0] = capital(article[0]);
				capitalise = false;
			}
			out += article;
			if (form == kTheName || form == kAName)
				out += ' ';
		}
		if (form <= kAName && !name.empty()) {
			if (capitalise)
				name[0] = capital(name[0]);
			out += name.substr(0, kBuffer > out.size() ? kBuffer - out.size() : 0);
		}
	}

	if ((flags & kWithVerb) && !verb.empty()) {
		if (out.size() < kBuffer)
			out += ' ';
		if (you || plural) {
			if (out.size() + verb.size() < kBuffer)
				out += verb;
		} else {
			int irregular = 0;
			size_t at = 0;
			for (; irregular < GameText::kVerbForms; irregular++) {
				std::string plain = _text.verbForm(irregular, false);
				if (plain.size() > verb.size())
					continue;
				at = verb.size() - plain.size();
				if (verb.compare(at, std::string::npos, plain) == 0 && (!at || verb[at - 1] == ' '))
					break;
			}
			if (irregular < GameText::kVerbForms) {
				std::string third = _text.verbForm(irregular, true);
				if (third.size() + out.size() + at < kBuffer)
					out += verb.substr(0, at) + third;
			} else {
				int ending = 6;
				if (verb.size() > 2)
					for (ending = 0; ending < 6; ending++)
						if (verb.compare(verb.size() - 2, std::string::npos, _text.get(kEndings[ending])) == 0)
							break;
				if (verb.size() + out.size() < kBuffer) {
					if (ending < 2) {
						// the original writes "ies" over the last two letters, which is right for neither "ry" nor "ly"
						out += verb.substr(0, verb.size() - 2) + _text.get(kIes);
					} else {
						out += verb;
						if (ending < 6)
							out += 'e';
						out += 's';
					}
				}
			}
		}
	}

	if ((flags & kFullStop) && out.size() + 2 < kBuffer)
		out += '.';
	_objects.setAttribute(object, kSeen);
	return out;
}

// what of an object's child lists can be seen
bool Describer::visible(int object, int slot) const {
	switch (_objects.type(object)) {
	case kRoom:
	case kCharacter:
	case kHero:
	case kEnemy:
		return true;
	case kItem:
		if (slot == 0)
			return true;
		break;
	default:
		break;
	}
	// inside something: open, or see-through
	return slot == 1 && (_objects.hasAttribute(object, kOn) ||
	                     (_objects.hasAttribute(object, kSeeThrough) && _objects.hasAttribute(object, kOpen)));
}

// things a listing passes over
bool Describer::skipped(int object, bool all) {
	if (_ownView && (_objects.location(_actor) == object || _objects.hasAttribute(object, kUnlisted)))
		return true;
	if (object == _actor)
		return true;
	if (!all)
		return false;
	if (!_objects.hasAttribute(object, kTaken) && nameOverride(object, kModeFirstSentence))
		return true;
	return nameOverride(object, kModeSentence) != 0;
}

void Describer::extrasIn(int object, std::string &out) {
	int lists = _objects.listCount(object);
	for (int slot = 0; slot < lists; slot++) {
		for (int child = _objects.listHead(object, slot); child; child = _objects.nextSibling(child)) {
			if (_ownExtras && (_objects.location(_actor) == child || _objects.hasAttribute(child, kUnlisted)))
				continue;
			if (child == _actor)
				continue;
			TextRef sentence = 0;
			if (!_objects.hasAttribute(child, kTaken))
				sentence = nameOverride(child, kModeFirstSentence);
			if (!sentence)
				sentence = nameOverride(child, kModeSentence);
			if (sentence) {
				_extraCount++;
				out += format(_text.get(kSentence), 0, _text.get(sentence));
				_objects.setAttribute(child, kSeen);
			}
		}
	}
	for (int slot = 0; slot < lists; slot++) {
		for (int child = _objects.listHead(object, slot); child; child = _objects.nextSibling(child)) {
			if (child != _actor) {
				_depth++;
				extrasIn(child, out);
				_depth--;
			}
		}
	}
}

int Describer::extras(int object, std::string &out) {
	_depth = 0;
	_extraCount = 0;
	_ownExtras = _objects.type(object) == kRoom || object == _actor;
	extrasIn(object, out);
	return _extraCount;
}

int Describer::list(int object, bool within, bool all, std::string &out) {
	_count = 0;
	if (all)
		extras(object, out);
	_ownView = _objects.type(object) == kRoom || object == _actor;
	_depth = 0;
	listIn(object, within, all, out);
	return _count;
}

void Describer::listIn(int object, bool within, bool all, std::string &out) {
	ObjectType type = _objects.type(object);
	int lists = _objects.listCount(object);
	for (int slot = 0; slot < lists; slot++) {
		if (!visible(object, slot))
			continue;
		int item = _objects.listHead(object, slot);
		while (item && skipped(item, all))
			item = _objects.nextSibling(item);
		bool first = true;
		while (item) {
			int next = _objects.nextSibling(item);
			while (next && skipped(next, all))
				next = _objects.nextSibling(next);
			if (first) {
				if (object != _actor || _count)
					out += ' ';
				if (type == kRoom) {
					if (_state.getWord(0xA0610) == object) {
						out += _text.get(kYouSee);
					} else {
						std::string place = describe(kTheName, object);
						out += format(_text.get(kYouSeeIn), _objects.hasAttribute(object, kOn) ? 'O' : 'I', place);
					}
				} else if (type == kCharacter || type == kHero || type == kEnemy) {
					out += describe(kWithVerb | kCapital | kTheName, object, _text.get(kHolding[slot]));
					out += _text.get(kAfterHolding[slot]);
				} else if (slot == 0) {
					out += describe(kWithVerb | kCapital | kTheName, object, _text.get(kHas));
				} else {
					std::string holder = describe(kTheName, object);
					out += format(_text.get(kYouSeeNested), _objects.hasAttribute(object, kOn) ? 'O' : 'I', holder);
				}
				first = false;
			} else if (next) {
				out += ',';
			} else {
				out += _text.get(kAnd);
			}
			_count++;
			out += describe(kAName, item);
			item = next;
		}
		if (!first) {
			if (type == kRoom && _state.getWord(0xA0610) == object)
				out += _text.get(kHere);
			out += '.';
		}
	}
	if (!within)
		return;
	for (int slot = 0; slot < lists; slot++) {
		if (!visible(object, slot))
			continue;
		for (int child = _objects.listHead(object, slot); child; child = _objects.nextSibling(child)) {
			if (child != _actor && _objects.type(child) != kHero) {
				_depth++;
				listIn(child, within, all, out);
				_depth--;
			}
		}
	}
}

} // namespace Hoboken
