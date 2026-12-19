#ifndef ULTIMA6_ULTIMA6_DOS_FRONT_END_H
#define ULTIMA6_ULTIMA6_DOS_FRONT_END_H

#include "engine/backend.h"
#include "engine/dos_machine.h"
#include "engine/framebuffer.h"
#include "engine/opl2.h"
#include "ultima6/gypsy.h"

#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

namespace Ultima6 {
namespace Ultima6 {

/** The AdLib chip as a sound source: the registers the program writes (from the thread that runs the machine) are applied by the audio thread when it renders. */
class OplSource : public SampleSource {
public:
	void write(int reg, int value);
	void render(int16_t *out, int count) override;

private:
	std::mutex _lock;
	std::vector<std::pair<int, int>> _pending;
	Opl2 _chip;
};

/**
 * Ultima VI's front end, run as it is: U.EXE on the PC of engine/dos_machine (the title sequence with its television and the Lord British signature, the main menu, the introduction, the
 * character creation with the gypsy, the transfer of a character, the acknowledgements and the music of U6ADLIB.DRV), the same code and data the original runs. The machine's screen is the
 * game's; what the host does is the keyboard and the mouse, the time, the sound chip, and the files U.EXE writes (savegame\objlist, which never reaches the disk): when U.EXE starts GAME.EXE
 * (Journey Onward, or after a character was made) the front end is over, and the Avatar in the objlist it wrote, if it made one, is the new game's.
 *
 * APPROX(117): see docs/approximations.md: the mouse is the position of the last click, the music is sent to the chip in the step of the host's frames, a transfer reads the files of
 * Ultima V and IV only where they are given (transferDir).
 */
class DosFrontEnd {
public:
	/** `savedObjlist`: the objlist of the game in progress (empty: none, and U.EXE finds the template of a new game). */
	DosFrontEnd(const std::string &dir, const Bytes &savedObjlist = Bytes());

	bool ok() const {
		return _ok;
	}
	/** The time of the machine goes on by `ms`. */
	void tick(unsigned ms);
	void render(Framebuffer &screen) const;
	/** A key of the host (Backend::Key) at the mouse position given for a click. */
	void handleKey(int key, int mouseX = 0, int mouseY = 0);
	/** True when U.EXE has ended: it started the game (wantsGame()), or it was left. */
	bool finished() const {
		return _machine.finished();
	}
	bool wantsGame() const {
		return _machine.finished() && _machine.execName() == "GAME.EXE";
	}
	/** True when the program of the objlist it wrote holds a character that it made now. */
	bool hasNewCharacter() const {
		return _hasCharacter;
	}
	const NewCharacter &character() const {
		return _character;
	}
	SampleSource *music() {
		return &_opl;
	}
	const std::string &error() const {
		return _machine.error();
	}
	DosMachine &machine() {
		return _machine;
	}
	/** A folder where the saved games of Ultima V (SAVED.GAM) and IV (PARTY.SAV) are: the program finds them as it looks for them on drive A: or in \ULTIMA. */
	void setTransferDir(const std::string &dir);

	/** The scan code and the ASCII code that a key of the host is for the keyboard of a PC; false for keys that have none. */
	static bool keyCodes(int key, uint8_t &ascii, uint8_t &scan);
	/** The character a patched objlist holds (what write_new_game_objlist wrote); false if it has none. */
	static bool characterOf(const Bytes &objlist, NewCharacter &out);

private:
	void finish();

	std::string _dir;
	DosMachine _machine;
	OplSource _opl;
	bool _ok = false, _hasCharacter = false, _done = false;
	NewCharacter _character;
	double _releaseAt = -1;
};

} // namespace Ultima6
} // namespace Ultima6

#endif
