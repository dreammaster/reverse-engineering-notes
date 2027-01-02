/* Naming things: object names with their articles, pronouns and verb endings (print_obj), the 26 objects whose name or description is chosen at run time
 * (call_name_override), and listing what a room, container or character holds (sub_133F4 and sub_13258).
 *
 * Naming an object marks it as seen, so all of this changes the state.
 */
#ifndef HOBOKEN_DESCRIBE_H
#define HOBOKEN_DESCRIBE_H

#include "hoboken/objects.h"
#include "hoboken/text.h"

namespace Hoboken {

// the flags of describe(): a form, plus any of the others
enum {
	kNameOnly = 1, kTheName = 2, kAName = 3, kHeShe = 4, kHisHer = 5, kHimHer = 6, kSelf = 7,
	kCapital = 0x10,      // capitalised, with no space in front
	kFullStop = 0x20,
	kWithVerb = 0x40      // followed by a verb that agrees with it
};

enum {
	kModeName = 0x10,             // what to call it
	kModeSentence = 0x12,         // a sentence of its own in a listing
	kModeFirstSentence = 0x13     // the same, until it has been moved
};

/** Descriptions that play a scripted scene, which is not translated. */
class SceneHost {
public:
	virtual ~SceneHost() {}
	virtual TextRef sceneDescription(int object, int mode) { (void)object; (void)mode; return 0; }
};

class Describer {
public:
	Describer(GameState &state, const GameText &text, SceneHost &scenes);

	/** The hero whose view it is: "you", as Crimson Tape always is too. */
	void setActor(int actor) { _actor = actor; }

	std::string describe(int flags, int object, const std::string &verb = std::string());
	TextRef nameOverride(int object, int mode);
	/** Appends the sentences listing what an object holds. `within` goes on into the things listed, `all` leaves out what has a sentence of
	 *  its own (which is appended first). Returns the number of things listed. */
	int list(int object, bool within, bool all, std::string &out);

private:
	int extras(int object, std::string &out);
	void extrasIn(int object, std::string &out);
	void listIn(int object, bool within, bool all, std::string &out);
	bool visible(int object, int slot) const;
	bool skipped(int object, bool all);

	GameState &_state;
	ObjectModel _objects;
	const GameText &_text;
	SceneHost &_scenes;
	int _actor;
	int _count, _extraCount, _depth;
	bool _ownView, _ownExtras;
};

} // namespace Hoboken

#endif
