/* Everything that changes during the game and is part of a savegame. It can be copied, which is how undo works.
 *
 * A savegame (DGATE000.SAV and up, RESTART.DAT) is what serialize_state? 0x1C2F0 writes:
 *   32 bytes title, the object records, the saved variables, i32 number of timed events, 16 x {u8 event; i16 turns left}
 */
#ifndef DGATE_GAMESTATE_H
#define DGATE_GAMESTATE_H

#include "common/types.h"
#include "dgate/tables/tables.h"

namespace DGate {

enum ObjectType { kRoom = 1, kItem = 2, kContainer = 3, kScenery = 4, kCharacter = 5 };

/** The original's record of an object, unchanged: World knows its fields. */
struct ObjectRecord {
	enum { kMaxSize = 49 };
	byte type;
	byte raw[kMaxSize];

	static int size(int type);
};

struct TimedEvent {
	uint8 id;
	int16 turns;
};

class GameState {
public:
	enum { kTitleSize = 32, kMaxEvents = 16, kSaveSize = kTitleSize + Tables::kObjectBytes + Tables::kSavedBytes + 4 + 3 * kMaxEvents };

	GameState() { reset(); }
	/** The state before the first turn. */
	void reset();

	/** Takes over a savegame; false if it doesn't have the right size, then nothing changes. */
	bool load(const Common::Bytes &file);
	Common::Bytes save() const;

	std::string title() const;
	/** At most 31 characters are kept. */
	void setTitle(const std::string &text);

	bool eventPending(int id) const;

	ObjectRecord objects[Tables::kObjectCount];      // object 1 is objects[0]
	SavedVars vars;
	int32 eventCount;
	TimedEvent events[kMaxEvents];

private:
	byte _title[kTitleSize];                         // kept as it is, there can be remains of an older title after the end
};

/** Sets a variable by its name in tables/savedvars.h; for tools. False if there is none. */
bool setSavedVar(SavedVars &v, const std::string &name, int index, int value);

} // namespace DGate

#endif
