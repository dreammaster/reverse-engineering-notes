/* Names of objects, sentences with them, and messages with places to fill in (original: print_obj, wprintf, add_score). */
#ifndef DGATE_TEXT_H
#define DGATE_TEXT_H

#include "dgate/datafiles.h"
#include "dgate/programtext.h"
#include "dgate/world.h"
#include "legend/messages.h"

namespace DGate {

/** What is filled in for a %s, %d or %c of a message. A %s also takes the id of a message (0xF0BBIIII). */
struct TextArg {
	TextArg(int n) : number(n), isText(false) {}
	TextArg(uint32 n) : number((int32)n), isText(false) {}
	TextArg(const std::string &t) : number(0), text(t), isText(true) {}
	TextArg(const char *t) : number(0), text(t), isText(true) {}

	int32 number;
	std::string text;
	bool isText;
};

class Text {
public:
	/** For object(): one form, and any of the flags. */
	enum Form {
		kNoName = 0,          // only the verb
		kName = 1,
		kThe = 2,             // "the" + name
		kA = 3,               // "a", "an", "some" + name
		kSubject = 4,         // he, she, it, they, you
		kPossessive = 5,      // his, her ...
		kObject = 6,          // him, her ...
		kReflexive = 7,       // himself, herself ...
		kFormMask = 7,
		kCapital = 0x10,      // first letter in upper case; without it the text starts with a space
		kPeriod = 0x20,
		kVerb = 0x40
	};

	Text(const Legend::MessageFile &messages, const ObjectDat &names, const ProgramText &program, World &world)
		: _messages(messages), _names(names), _program(program), _w(world) {}

	/** Some objects are called differently as the game goes on. */
	std::string name(int obj) const;
	/** The second, shorter name; empty for most. */
	std::string shortName(int obj) const;
	/** The name for lists and the command line. */
	std::string displayName(int obj) const;

	/** The object as part of a sentence, with `verb` in the right form: "take" becomes "takes" for everybody but the player and plurals. The object
	 *  counts as mentioned then. Empty if there is no such object. */
	std::string object(int form, int obj, const char *verb = "");

	std::string message(uint32 id) const { return _messages.string(id); }
	std::string message(uint32 id, const std::vector<TextArg> &args) const { return fill(message(id), args); }
	/** printf for the formats that the original's wprintf knows. */
	std::string fill(const std::string &format, const std::vector<TextArg> &args) const;

	/** Adds to the score and returns the message about it; empty for 0 points. */
	std::string addScore(int points, bool spaceBefore, bool newParagraph);

private:
	std::string computedName(int obj) const;
	bool isPlural(int obj) const { return _w.hasAttr(obj, kAttrPlural) && !_w.hasAttr(obj, kAttrMassNoun); }
	const char *pronoun(int form, int obj) const;

	const Legend::MessageFile &_messages;
	const ObjectDat &_names;
	const ProgramText &_program;
	World &_w;
};

} // namespace DGate

#endif
