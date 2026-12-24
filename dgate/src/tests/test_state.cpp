/* Game state, savegames and objects as far as they can be checked without the original: compare_state.py does the rest. */
#include "dgate/random.h"
#include "dgate/world.h"
#include "tests/check.h"

using namespace DGate;

int main() {
	GameState state;
	CHECK(sizeof(SavedVars) >= Tables::kSavedBytes, "%d", (int)sizeof(SavedVars));
	int bytes = 0;
	for (int i = 0; i < Tables::kSavedFieldCount; i++)
		bytes += Tables::kSavedFields[i].count * Tables::kSavedFields[i].size;
	CHECK(bytes == Tables::kSavedBytes, "%d bytes of variables", bytes);
	bytes = 0;
	for (int i = 0; i < Tables::kObjectCount; i++)
		bytes += ObjectRecord::size(Tables::kObjectTypes[i]);
	CHECK(bytes == Tables::kObjectBytes, "%d bytes of objects", bytes);

	// every byte of a savegame comes back
	Random random(12345);
	Common::Bytes file(GameState::kSaveSize);
	for (size_t i = 0; i < file.size(); i++)
		file[i] = (byte)random.next();
	const Common::Bytes before = state.save();
	CHECK(before.size() == 23260, "a savegame has %d bytes", (int)before.size());
	CHECK(state.load(file) && state.save() == file, "savegame changed");
	Common::Bytes wrong(file.begin(), file.end() - 1);
	CHECK(!state.load(wrong) && state.save() == file, "accepts a file that is too short");
	state.reset();
	CHECK(state.save() == before, "reset doesn't bring back the start");
	state.setTitle("a title that is longer than the thirty-one characters");
	CHECK(state.title().size() == 31, "title \"%s\"", state.title().c_str());

	// each object is in exactly the list that it says, at the start and after many moves
	World world(state);
	const GameState undo = state;
	for (int n = 0; n < 3000; n++) {
		const int obj = random.next(Tables::kObjectCount) + 1, parent = random.next(Tables::kObjectCount + 1);
		if (world.type(obj) == kRoom || world.type(obj) == kScenery || obj == parent || world.isInside(parent, obj))
			continue;
		world.move(obj, parent, parent ? random.next(Tables::kSlotCounts[world.type(parent) - 1]) : 0);
	}
	for (int obj = 1; obj <= Tables::kObjectCount; obj++) {
		int found = 0;
		const int parent = world.location(obj);
		for (int o = world.first(parent, world.slot(obj)); o && found < 1000; o = world.next(o))
			found += o == obj;
		CHECK(found == (parent != 0), "object %d is %d times in the list of %d", obj, found, parent);
	}
	state = undo;
	CHECK(state.save() == undo.save(), "undo");
	return checkResult("test_state");
}
