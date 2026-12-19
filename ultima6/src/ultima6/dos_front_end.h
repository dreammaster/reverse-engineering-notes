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
 * A program of Ultima VI run as it is on the PC of engine/dos_machine: the machine's screen is the game's, the host does the keyboard and the mouse, the time, the sound chip (the writes to
 * the AdLib's registers go to an OplSource) and the files the program writes (they stay in memory).
 */
class DosProgram {
public:
	DosProgram(const std::string &dir) : _dir(dir), _machine(dir) {
		_machine.onOplWrite = [this](uint8_t reg, uint8_t value) { _opl.write(reg, value); };
	}
	virtual ~DosProgram() {}

	bool ok() const {
		return _ok;
	}
	/** The time of the machine goes on by `ms`. */
	void tick(unsigned ms);
	void render(Framebuffer &screen) const;
	/** A key of the host (Backend::Key) at the mouse position given for a click. */
	void handleKey(int key, int mouseX = 0, int mouseY = 0);
	/** True when the program has ended (or started another one: see machine().execName()). */
	bool finished() const {
		return _machine.finished();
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

protected:
	virtual void onFinished() {}

	std::string _dir;
	DosMachine _machine;
	OplSource _opl;
	bool _ok = false, _done = false;
	double _releaseAt = -1;
};

/**
 * Ultima VI's front end, run as it is: U.EXE (the title sequence with its television and the Lord British signature, the main menu, the introduction, the character creation with the gypsy,
 * the transfer of a character, the acknowledgements and the music of U6ADLIB.DRV), the same code and data the original runs. When U.EXE starts GAME.EXE (Journey Onward, or after a character
 * was made) the front end is over, and the Avatar in the objlist it wrote (savegame\objlist, which never reaches the disk), if it made one, is the new game's.
 *
 * APPROX(117): see docs/approximations.md: the mouse is the position of the last click, the music is sent to the chip in the step of the host's frames, a transfer reads the files of
 * Ultima V and IV only where they are given (setTransferDir).
 */
class DosFrontEnd : public DosProgram {
public:
	/** `savedObjlist`: the objlist of the game in progress (empty: none, and U.EXE finds the template of a new game). */
	DosFrontEnd(const std::string &dir, const Bytes &savedObjlist = Bytes());

	bool wantsGame() const {
		return _machine.finished() && _machine.execName() == "GAME.EXE";
	}
	/** True when the objlist the program wrote holds a character that it made now. */
	bool hasNewCharacter() const {
		return _hasCharacter;
	}
	const NewCharacter &character() const {
		return _character;
	}
	/** The character a patched objlist holds (what write_new_game_objlist wrote); false if it has none. */
	static bool characterOf(const Bytes &objlist, NewCharacter &out);

protected:
	void onFinished() override;

private:
	bool _hasCharacter = false;
	NewCharacter _character;
};

/**
 * The ending of Ultima VI: END.EXE, which GAME.EXE starts with the hardware string, the years, months and days played (start_ending 116CE): the portal rising from the floor, the Avatar
 * giving Lord British the lens, the credits with the time played spelled out, and BRIT.M.
 *
 * APPROX(117): see docs/approximations.md.
 */
class DosEnding : public DosProgram {
public:
	DosEnding(const std::string &dir, int years, int months, int days);
};

} // namespace Ultima6
} // namespace Ultima6

#endif
