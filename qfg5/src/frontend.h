/*
 * What comes before the game: the startup films, the main menu (the page of sub_4CD610), making a character (sub_42EC50 with the rules of
 * sub_4312C0) and choosing a saved game; and what lies over it: the bar below the view, the control panel, saving and the hero's figures. It
 * draws the game's own art into a 640x480 picture and knows nothing of the window system. The panels' layout is the port's own, except for
 * the Controls page, which is laid out as in the table the original builds it from (0x54A0C8).
 */
#ifndef QFG5_FRONTEND_H
#define QFG5_FRONTEND_H

#include "font.h"
#include "roompanel.h"
#include "gfx.h"
#include "mixer.h"
#include "movie.h"
#include "options.h"
#include "qgm.h"
#include "spk.h"
#include "import.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

/// A character as the creation screen leaves it.
struct NewHero {
	uint32_t heroClass;      ///< Hero::kFighter ...
	int stats[16];
	std::string name;
	std::vector<int> spells;     ///< of a character brought over: indices from Force Bolt's item
	std::vector<int> items;      ///< carried besides the starting kit
};

/// What the bar below the view and the hero's sheet show.
struct HeroStatus {
	std::string name, spell, message;
	uint32_t heroClass;
	int stats[16];
	int health, maxHealth, stamina, maxStamina, mana, maxMana;
	int money, day, minutes, difficulty;
};

/// The rules of spending the points of a new character.
class CharacterSheet {
public:
	enum { kStep = 10, kLearn = 100, kClasses = Options::kClasses };
	/// What a change was refused for, as the line of tree 0 (noun 1, verb 8) that says so; 0 if it was made.
	enum Refusal { kDone = 0, kNewSkill = 31, kLearnCosts = 32, kAtTop = 33, kAtStart = 34, kNoPoints = 35 };

	CharacterSheet() {
		reset(0);
	}
	void setOptions(const Options &options) {
		_options = options;
		reset(_class);
	}
	/// Start over as class `index`: 0 fighter, 1 wizard, 2 thief.
	void reset(int index);
	/// Take on a character brought over from Quest for Glory IV: its figures, rounded up to tens, are the start; a paladin has no points.
	void import(const ImportedHero &imported);
	bool imported() const {
		return _imported.heroClass != 0;
	}
	int classIndex() const {
		return _class;
	}
	uint32_t classFlag() const;
	int points() const {
		return _points;
	}
	int stat(int i) const {
		return i >= 0 && i < 16 ? _stats[i] : 0;
	}
	Refusal raise(int stat);
	Refusal lower(int stat);
	/// Health, stamina and mana, which follow from the other figures.
	int health() const;
	int stamina() const;
	int mana() const;
	NewHero hero(const std::string &name) const;

private:
	Options _options;
	int _class, _points;
	int _stats[16];
	int _start[16];              ///< what cannot be taken back
	ImportedHero _imported;      ///< heroClass 0 if the character is new
};

class FrontEnd {
public:
	enum { kWidth = 640, kHeight = 480, kViewHeight = 416 };
	/// The sliders of the Controls page. The volumes are in the order of Mixer::Group.
	enum Slider { kSliderDifficulty, kSliderSpeech, kSliderEffects, kSliderMusic, kSliderDetail, kSliders };
	/// Its choices between two: the screen (full or a window), how the hero goes by default (walk or run), the compass (shown or not).
	enum Choice { kChoiceScreen, kChoiceMovement, kChoiceCompass, kChoices };
	enum Result { kRunning, kNewGame, kLoadGame, kSaveGame, kResume, kFilmOver, kQuit, kRoomButton, kRoomKey, kManual };
	/// What a click on the bar asks for.
	enum BarSpot { kBarNothing, kBarHero, kBarAction, kBarPack };
	enum Key { kEscape = 27, kEnter = 13, kErase = 8, kUp = 0x100, kDown, kLeft, kRight };

	explicit FrontEnd(Mixer *mixer);
	~FrontEnd();

	bool open(const std::string &dataDir, std::string *err);
	/// Set the volumes from the file `path` and keep them there; without it they are only set for this run.
	void loadSettings(const std::string &path);
	/// What the player has chosen to change (options.h).
	void setOptions(const Options &options) {
		_sheet.setOptions(options);
	}
	/// The company's and the maker's films, then the menu.
	void start(bool withFilms);
	void showMenu();
	/// Make a character (also "Play Game" in the menu).
	void showCreation();
	/// List the saved games of the folder `dir`.
	/// `fromPage`: asked for by a button of a room's page, which Cancel goes back to.
	void showLoad(const std::string &dir, bool fromPage = false);
	void quit() {
		_result = kQuit;
	}
	bool playFilm(int number, int then);
	/// A film in the middle of the game; the result is kFilmOver when it has run or been skipped. False if it cannot be read.
	bool showFilm(int number);
	/// The panel of a game under way, over the view `view` (640x416, R, G, B, A).
	void showPanel(const std::vector<uint8_t> &view, const HeroStatus &status);
	/// The width of a line as the pages that rooms open set it.
	int pageTextWidth(const std::string &text) const;
	/// The hero's figures, over the view.
	void showSheet(const std::vector<uint8_t> &view, const HeroStatus &status);
	/// The picture of a game under way: the view and the bar below it.
	/// Put up, or bring up to date, a page a room has opened, over the view (which keeps the line being said).
	void showRoomPanel(const std::vector<uint8_t> &view, const HeroStatus &status, const RoomPanel &panel);
	bool showingRoomPanel() const {
		return _screen == kRoom;
	}
	/// What kRoomButton or kRoomKey was about.
	int roomPress() const {
		return _roomPress;
	}

	const std::vector<uint8_t> &composeGame(const std::vector<uint8_t> &view, const HeroStatus &status, bool bordered = false);
	/// What of the bar, or of a bordered view's frame, is at a point.
	static BarSpot barAt(int x, int y, bool bordered = false);
	/// The other settings of the Controls page.
	int detail() const {
		return _volumes[kSliderDetail];
	}
	bool fullScreen() const {
		return _choices[kChoiceScreen] == 0;
	}
	bool runs() const {
		return _choices[kChoiceMovement] == 1;
	}
	bool compass() const {
		return _choices[kChoiceCompass] == 0;
	}

	/// The difficulty as the panel was left (percent).
	int difficulty() const {
		return _status.difficulty;
	}
	const std::string &savePath() const {
		return _savePath;
	}
	/// The panel was opened from a game, which "Okay" goes back to.
	bool inGame() const {
		return _inGame;
	}

	/// Let time pass. True if the picture changed.
	bool update(uint32_t ms);
	void mouseMove(int x, int y);
	void mouseDown(int x, int y);
	void mouseUp(int x, int y);
	/// A character, or one of `Key`.
	void key(int key);
	/// The picture, kWidth x kHeight of R, G, B, A.
	const std::vector<uint8_t> &compose();

	/// Anything but kRunning asks the owner to act; resume() afterwards.
	Result result() const {
		return _result;
	}
	void resume() {
		_result = kRunning;
	}
	const NewHero &hero() const {
		return _hero;
	}
	const std::string &loadPath() const {
		return _loadPath;
	}
	/// The end credits, which give way to the main menu.
	void showCredits();
	/// Stop the music and whatever film is running (the game is taking over).
	void silence();

private:
	enum Screen { kFilm, kMenu, kCreation, kLoad, kImport, kPanel, kSave, kSheet, kControls, kRoom, kCredits };
	enum { kAfterNothing, kAfterMenu, kAfterSecondFilm, kAfterGame };
	struct Button {
		int id;
		uint32_t graphic;
		int x, y, w, h;
		std::string label;
	};

	const GraImage *graphic(uint32_t id);
	/// Draw sub-picture `sub` of a graphic at (x, y).
	void draw(uint32_t id, int x, int y, size_t sub = 0, size_t frame = 0);
	void text(int font, int x, int y, const std::string &s, const uint8_t color[3], int align);
	void shade(int x, int y, int w, int h, int by);
	void addButton(int id, uint32_t graphic, int x, int y, const std::string &label);
	static uint32_t buttonArt(RoomPanel::Look look);
	void layout();
	void listSaves(const std::string &dir);
	void showImport();
	void showSave();
	void drawFigures(const HeroStatus &status, int dy);
	void drawRoomPanel();
	/// The words of the button or picture of the room's page under the mouse, with its rectangle; "" for none.
	std::string hintAt(int x, int y, int *cx, int *bottom) const;
	void drawHint();
	/// A row of the credits on the screen: a line in the middle, or one each side of it.
	struct CreditLine {
		std::string left, right;
		int font = 0;
		int lift = 0;                   ///< how far above its row it stands
		const uint8_t *leftColor = nullptr, *rightColor = nullptr;
	};
	std::vector<CreditLine> _credits;
	QgmTree _creditTree;                ///< tree 997
	int _creditRow = -1, _creditBlanks = 0;
	uint32_t _creditMs = 0;             ///< into the step under way
	bool _creditsSung = false;          ///< their music is playing, and ends them
	void creditStep();
	void updateCredits(uint32_t ms);
	void drawCredits();
	RoomPanel _room;
	int _mouseX = 0, _mouseY = 0;
	std::string _hint;                  ///< what the mouse is over
	uint32_t _hintMs = 0;               ///< and for how long
	int _roomPress = 0;
	void drawBar(const HeroStatus &status);
	void bar(int x, int y, int w, int value, int most, const uint8_t color[3]);
	void press(int id);
	void say(int cond);
	void showControls();
	/// Leave the Controls page, keeping what was set or going back to what was there.
	void closeControls(bool keep);
	int sliderValue(int slider) const;
	/// 0 to 100; a volume takes effect at once.
	void setSlider(int slider, int value);
	/// The slider under the pointer, -1 none.
	int sliderAt(int x, int y) const;
	/// A sample at the new volume, as the original plays when one is changed.
	void preview(int slider);
	void drawSliders();
	void saveSettings() const;
	std::string label(int noun, int verb = 0, int cond = 0) const;
	void endFilm();
	void music();
	void sound(uint32_t id);
	int buttonAt(int x, int y) const;
	int rowAt(int x, int y) const;

	Mixer *_mixer;
	SpkArchive _hdn, _cdn;                    ///< the sliders of the Controls page are in CDN.SPK
	bool _open, _cdnOpen;
	std::string _dataDir;
	QgfFont _fonts[5];
	QgmTree _labels, _lines;                  ///< trees 160 (the interface) and 0 (the game's own lines)
	std::unique_ptr<SoundBank> _sounds;
	std::map<uint32_t, std::unique_ptr<GraImage> > _graphics;

	Screen _screen;
	Result _result;
	std::vector<Button> _buttons;
	int _hover, _held;                        ///< button ids, -1 none
	uint32_t _clock;
	std::vector<uint8_t> _picture;

	std::unique_ptr<Movie> _film;
	uint32_t _filmMs;
	size_t _filmFrame;
	int _filmThen;
	int _track;                               ///< the menu music's next piece, -1 before the first

	CharacterSheet _sheet;
	int _selected;                            ///< the stat (or saved game) the keys and +/- act on
	std::string _name;
	bool _asking;                             ///< "start with points unspent?"
	std::string _notice;                      ///< why the last change was refused
	NewHero _hero;

	std::vector<std::string> _saves;          ///< names of the files in `_saveDir`, or of the characters to import
	std::vector<std::string> _imports;        ///< the files those characters are in
	std::string _saveDir, _loadPath, _savePath;

	bool _inGame;
	bool _loadFromPage = false;              ///< the load list was opened by a button of a room's page
	std::vector<uint8_t> _backdrop;           ///< the view a panel lies over
	HeroStatus _status;
	int choiceAt(int x, int y) const;         ///< kChoices * 2 possibilities: 2 * choice + which, -1 none
	int _volumes[kSliders];                   ///< 0 to 100, the detail too; the one for the difficulty is kept in _status
	int _choices[kChoices], _keptChoices[kChoices];
	int _keptSliders[kSliders];               ///< as they were when the Controls page was opened
	int _dragged;                             ///< the slider the button is held on, -1 none
	std::string _settingsPath;
};

#endif
