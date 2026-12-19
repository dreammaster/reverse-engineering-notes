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
	/** True when the program has ended (or started another one: see machine().execName()), unless the programs are chained (setChain). */
	bool finished() const {
		return _machine.finished() && !(_chain && _ok && !_machine.execName().empty() && _machine.error().empty());
	}
	/** The programs follow each other as DOS runs them (the front end starts GAME.EXE, which may start the ending): the files they write stay for the next. */
	void setChain(bool on) {
		_chain = on;
	}
	/** The saved game of the port's own folder (OBJLIST and the OBJBLK files) as the program's SAVEGAME\ files, and back: what the programs have written there goes to the folder. */
	void seedSaves(const std::string &saveDir);
	void writeSaves(const std::string &saveDir) const;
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

	bool startNext();

	std::string _dir;
	DosMachine _machine;
	OplSource _opl;
	bool _ok = false, _done = false, _chain = false;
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
	/** What the installer leaves for a new game: the tail of LZDNGBLK after the five dungeon blocks (empty if it cannot be read). */
	static Bytes newGameObjlist(const std::string &dir);
	/** The character a patched objlist holds (what write_new_game_objlist wrote); false if it has none. */
	static bool characterOf(const Bytes &objlist, NewCharacter &out);

protected:
	void onFinished() override;

private:
	bool _hasCharacter = false;
	NewCharacter _character;
};

/**
 * The front end of Martian Dreams (MARTIAN.EXE: the title sequence of the logos and the crowd at the fair, the menu, the introduction, Dr. Freud's questions) and of Savage Empire
 * (SAVAGE.EXE: the crowd and the planet, the Origin FX logo, the menu of CREATE.LZC, the introduction, Intanya's questions), run as they are. Both are the game's own program with the
 * drivers TM.DRV, SUPERTM.DRV and STRAX.DRV (AdLib music) loaded the way the original loads them; when the player chooses Journey Onward (or the creation of a character is over and the
 * menu's choice is made) the program starts GAME.EXE and the front end is over. The objlist that the creation wrote (savegame\objlist, which never reaches the disk) is the new game's.
 *
 * APPROX(117): see docs/approximations.md.
 */
class DosSpinoffFrontEnd : public DosProgram {
public:
	/** `exe`: MARTIAN.EXE or SAVAGE.EXE. `savedObjlist`: the objlist of the game in progress (empty: the game directory's own, the template of a new game). */
	DosSpinoffFrontEnd(const std::string &dir, const std::string &exe, const Bytes &savedObjlist = Bytes());

	bool wantsGame() const {
		return _machine.finished() && _machine.execName() == "GAME.EXE";
	}
	/** True when the program wrote the objlist (a character was made now). */
	bool hasNewCharacter() const {
		return _hasCharacter;
	}
	/** The objlist the creation wrote. */
	const Bytes &objlist() const {
		return _objlist;
	}

protected:
	void onFinished() override;

private:
	Bytes _seed, _objlist;
	bool _hasCharacter = false;
};

/**
 * The whole original game, as DOS runs it: the front end (U.EXE, MARTIAN.EXE or SAVAGE.EXE), GAME.EXE that it starts and what GAME.EXE starts (the ending), one after the other on the
 * emulated PC, with the saved game of the port's own folder as the program's SAVEGAME directory (and the saved game the programs write put back there when `writeSaves` is called). The port's
 * own engine plays no part.
 *
 * APPROX(117), APPROX(118): see docs/approximations.md.
 */
class DosOriginalGame : public DosProgram {
public:
	DosOriginalGame(const std::string &dir, const std::string &saveDir);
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

/**
 * The endings of Martian Dreams (MARTIAN.EXE started with the argument "!": the space bullet's return, the group photo, the credits) and Savage Empire (SAVAGE.EXE started with the days,
 * months and years that passed, as GAME.EXE's ending_launch writes them, and the letter of the companion that stays: the feast of the tribes, the farewell, the credits), run as they are.
 *
 * APPROX(117): see docs/approximations.md.
 */
class DosSpinoffEnding : public DosProgram {
public:
	/** `tail`: the command line after the program's name, as GAME.EXE gives it. */
	DosSpinoffEnding(const std::string &dir, const std::string &exe, const std::string &tail);

	/** Martian Dreams' ending. */
	static std::string martianTail() {
		return " !";
	}
	/** Savage Empire's ending after `days`, `months` and `years` (each below 100) of the game; `who`: 'A' (Aiela) or 'T' (Tristia) stays, anything else neither. */
	static std::string savageTail(int days, int months, int years, char who);
};

} // namespace Ultima6
} // namespace Ultima6

#endif
