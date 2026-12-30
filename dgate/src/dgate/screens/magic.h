/* Runes are put together to a spell (original: 0x54052 - 0x5597F). */
#ifndef DGATE_SCREENS_MAGIC_H
#define DGATE_SCREENS_MAGIC_H

#include "dgate/screens/special.h"

namespace DGate {

class MagicScreen : public SpecialScreen {
public:
	explicit MagicScreen(MainScreen &main) : SpecialScreen(main) {}
	/** The verb of the spell; 0 if these runes make none, -1 if the player doesn't want to. */
	int run();

private:
	enum Action { kNoAction, kCast, kSpells, kIdentify, kUndo, kReset, kCancel, kHelp };
	enum { kPlaces = 5, kNoSpell = -1 };
	struct Rune {
		int number;                      // from 1
		Picture picture;                 // where its button is
	};

	int keyAction(int key) const;
	void press(int action);
	void act(int action);
	void drawCommandLine();
	int runeAt(int x, int y) const;
	void addRune(int button);
	/** Takes the last rune away. draw: what was under it comes back. */
	void removeRune(bool draw);
	void removeRunes();
	/** It flies between its button and the place of the next rune. False if the player didn't want to wait. */
	bool fly(int button, bool toPlace, bool canInterrupt);
	void placeRune(int button);
	/** Which spell the runes make now. */
	int findSpell() const;
	void spellChanged();

	/** The runes become something: an animation for each spell, and backwards. */
	void showSpell(int spell);
	void hideSpell();
	void placeSpell(int spell, bool fliesIn);

	int chooseFromList();
	void showText(const std::vector<std::string> &pages);

	std::vector<Rune> _runes;
	std::vector<int> _placed;            // buttons
	Picture _under;                      // what is where the runes are put
	int _spell = 0;                      // verb
	int _shownSpell = kNoSpell;          // whose animation has been seen
	int _verb = 0;                       // on the command line
	int _marginFont = 0;                 // a text starts at the margins of the font that was used last
	Picture _underCommand;
	Picture _list;
	byte _listColors[16 * 3], _colors[16 * 3];
};

} // namespace DGate

#endif
