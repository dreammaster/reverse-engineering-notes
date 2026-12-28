/*
 * The front end. See frontend.h.
 */
#include "frontend.h"
#include "combat.h"
#include "hero.h"
#include <algorithm>
#include <dirent.h>
#include <stdio.h>
#include <string.h>

namespace {

// the figures the creation screen offers to change, in its two columns (0x556788)
const int kLeftStats[] = {0, 1, 2, 3, 4, 8};
const int kRightStats[] = {15, 6, 7, 9, 10, 11, 12, 13};
const int kRowTop = 150, kRowStep = 18;
const int kLeftX = 232, kLeftWidth = 116, kRightX = 410, kRightWidth = 132;

enum {
	kMenuBackground = 120075, kMenuTitle = 120074, kMenuButton = 120001, kCreditsButton = 120066, kFrame = 101000, kBanner = 120016, kPortrait = 120048,
	kNamePlate = 120025, kArrowBack = 120006, kArrowOn = 120007, kPointsBox = 120046, kPlus = 120004, kMinus = 120005, kBetUp = 120002, kBetDown = 120003, kButton = 120000, kMessageBox = 120042, kFighterButton = 120047, kRoundButton = 140035,
	kDeathButton = 130001,
	kHoverSound = 60870, kClickSound = 60871, kFirstTrack = 60986, kVolumeSound = 60940,
	kSliderArt = 120060,
	kBarArt = 121000, kBarPortrait = 121006, kBarAction = 100004, kBorderArt = 121003,
	kMusicChannel = 101, kSoundChannel = 102, kFilmChannel = 103, kPreviewChannel = 104,
	kBlankFont = 3, kTitleFont = 1,
	kSaveMagic = 0x56354751
};

const uint32_t kMenuTracks[4] = {70000, 70173, 70158, 70008};   // 0x510A00

enum {
	kButtonPlay = 1, kButtonLoad, kButtonIntro, kButtonQuit, kButtonBack, kButtonNext, kButtonPlus, kButtonMinus, kButtonImport, kButtonCancel,
	kButtonStart, kButtonYes, kButtonNo, kButtonRestore, kButtonSave, kButtonResume, kButtonLeave, kButtonControls, kButtonManual, kButtonDefaults,
	kButtonAccept, kButtonWrite, kButtonTake, kButtonCredits, kButtonRoom = 100
};

// the Controls page: what each slider is called and what its ends are, lines of tree 160; where it lies
struct SliderLine {
	int label, low, high, y;
};
const SliderLine kSliderLines[FrontEnd::kSliders] = {
	{121, 126, 125, 137}, {119, 168, 123, 169}, {206, 168, 123, 201}, {120, 168, 123, 233}, {169, 171, 170, 265}
};
// the choices below them: what each is called, its two answers, where it lies
const struct ChoiceLine {
	int label, first, second, y, initial;
} kChoiceLines[FrontEnd::kChoices] = {{198, 199, 200, 297, 0}, {186, 197, 187, 324, 0}, {205, 133, 134, 351, 1}};
const int kRadioArt = 120011, kRadioX = 352, kRadioStep = 100, kDefaultDetail = 50;
const int kSliderLabelX = 270, kSliderX = 343, kSliderWidth = 120, kSliderHeight = 16, kSliderEnd = 24, kKnobWidth = 8;
const int kSliderTravel = kSliderWidth - 2 * kSliderEnd;

const uint8_t kWhite[3] = {255, 255, 255}, kGold[3] = {255, 214, 120}, kDim[3] = {200, 190, 170}, kRed[3] = {255, 150, 110};
const uint8_t kInk[3] = {40, 24, 8}, kInkHeading[3] = {110, 30, 10};

enum { kAlignLeft, kAlignCentre, kAlignRight };

bool readAll(const std::string &path, std::vector<uint8_t> &out) {
	FILE *f = fopen(path.c_str(), "rb");
	if (!f)
		return false;
	uint8_t block[4096];
	size_t n;
	out.clear();
	while ((n = fread(block, 1, sizeof block, f)) > 0)
		out.insert(out.end(), block, block + n);
	fclose(f);
	return true;
}

} // End of anonymous namespace

void CharacterSheet::reset(int index) {
	_class = (index % kClasses + kClasses) % kClasses;
	_points = _options.creationPoints;
	_imported = ImportedHero();
	_imported.heroClass = 0;
	for (int i = 0; i < 16; i++)
		_stats[i] = _start[i] = _options.baseStats[_class][i];
}

void CharacterSheet::import(const ImportedHero &imported) {
	_imported = imported;
	_class = imported.heroClass & Hero::kMage ? 1 : imported.heroClass & Hero::kThief ? 2 : 0;
	const bool keep = _options.keepImported;
	_points = keep || (imported.heroClass & Hero::kPaladin) ? 0 : _options.creationPoints;
	for (int i = 0; i < 16; i++)
		_stats[i] = _start[i] = keep ? imported.stats[i] : (imported.stats[i] + 9) / 10 * 10;
}

uint32_t CharacterSheet::classFlag() const {
	if (imported())
		return _imported.heroClass;
	return _class == 1 ? Hero::kMage : _class == 2 ? Hero::kThief : Hero::kFighter;
}

CharacterSheet::Refusal CharacterSheet::raise(int i) {
	if (i < 0 || i >= 16)
		return kDone;
	if (_stats[i] && _points < _options.raiseCost)
		return kNoPoints;
	if (_stats[i] + kStep > _options.creationMax)
		return kAtTop;
	if (!_stats[i]) {
		// a skill the class lacks is learnt whole
		if (_points < _options.learnCost)
			return _points < _options.raiseCost ? kNoPoints : kLearnCosts;
		_stats[i] = kLearn;
		_points -= _options.learnCost;
		return i == 8 && _class != 1 ? kNewSkill : kDone;
	}
	_stats[i] += kStep;
	_points -= _options.raiseCost;
	return kDone;
}

CharacterSheet::Refusal CharacterSheet::lower(int i) {
	if (i < 0 || i >= 16)
		return kDone;
	const int least = _start[i];
	if (_stats[i] <= least)
		return kAtStart;
	if (_stats[i] == kLearn && !least) {
		_stats[i] = 0;
		_points += _options.learnCost;
	} else {
		_stats[i] -= kStep;
		_points += _options.raiseCost;
	}
	return kDone;
}

int CharacterSheet::health() const {
	return (_stats[0] + 2 * _stats[3]) / 3;
}

int CharacterSheet::stamina() const {
	return (_stats[2] + _stats[3]) / 2;
}

int CharacterSheet::mana() const {
	return _stats[8] ? (_stats[1] + 2 * _stats[8]) / 3 : 0;
}

NewHero CharacterSheet::hero(const std::string &name) const {
	NewHero h;
	h.heroClass = classFlag();
	for (int i = 0; i < 16; i++)
		h.stats[i] = _stats[i];
	h.name = name;
	h.spells = _imported.spells;
	if (imported() && h.heroClass == Hero::kThief)
		h.items.push_back(0x18B66);   // what the original hands a thief brought over
	return h;
}

FrontEnd::FrontEnd(Mixer *mixer) : _mixer(mixer), _open(false), _screen(kMenu), _result(kRunning), _hover(-1), _held(-1), _clock(0),
	_picture((size_t)kWidth * kHeight * 4, 0), _filmMs(0), _filmFrame(0), _filmThen(kAfterMenu), _track(-1), _selected(0), _asking(false),
	_inGame(false), _cdnOpen(false), _dragged(-1) {
	_hero.heroClass = Hero::kFighter;
	_status.difficulty = combat::kDefaultDifficulty;
	for (int i = 0; i < kSliders; i++)
		_volumes[i] = _keptSliders[i] = i == kSliderDetail ? kDefaultDetail : 100;
	for (int i = 0; i < kChoices; i++)
		_choices[i] = _keptChoices[i] = kChoiceLines[i].initial;
}

FrontEnd::~FrontEnd() {
	_sounds.reset();
	if (_open)
		spkClose(&_hdn);
	if (_cdnOpen)
		spkClose(&_cdn);
}

bool FrontEnd::open(const std::string &dataDir, std::string *err) {
	_dataDir = dataDir;
	char message[256];
	if (spkOpen(&_hdn, (dataDir + "/HDN.SPK").c_str(), message, sizeof message) < 0) {
		*err = message;
		return false;
	}
	_open = true;
	_sounds.reset(new SoundBank(&_hdn));
	_cdnOpen = spkOpen(&_cdn, (dataDir + "/CDN.SPK").c_str(), message, sizeof message) >= 0;
	SpkArchive fonts;
	if (spkOpen(&fonts, (dataDir + "/HDNW.SPK").c_str(), message, sizeof message) < 0) {
		*err = message;
		return false;
	}
	bool ok = true;
	for (uint32_t i = 0; i < 5; i++) {
		const SpkEntry *e = spkFindId(&fonts, 14, i);
		uint8_t *data = e ? spkRead(&fonts, e) : NULL;
		ok = ok && data && qgfParse(data, e->size, &_fonts[i], err);
		free(data);
	}
	spkClose(&fonts);
	if (!ok) {
		if (err->empty())
			*err = "fonts missing";
		return false;
	}
	std::vector<uint8_t> bytes;
	if (!readAll(dataDir + "/Qgm/160.QGM", bytes) || !qgmParse(bytes.data(), bytes.size(), &_labels, err)) {
		*err = "cannot read Qgm/160.QGM";
		return false;
	}
	const SpkEntry *e = spkFindId(&_hdn, 5, 0);
	uint8_t *data = e ? spkRead(&_hdn, e) : NULL;
	ok = data && qgmParse(data, e->size, &_lines, err);
	free(data);
	if (!ok)
		*err = "message tree 0 missing";
	return ok;
}

std::string FrontEnd::label(int noun, int verb, int cond) const {
	const QgmNode *n = qgmFind(_labels, noun, verb, cond, 1);
	return n ? n->text : std::string();
}

const GraImage *FrontEnd::graphic(uint32_t id) {
	std::map<uint32_t, std::unique_ptr<GraImage> >::iterator i = _graphics.find(id);
	if (i != _graphics.end())
		return i->second.get();
	std::unique_ptr<GraImage> g;
	SpkArchive *archive = &_hdn;
	const SpkEntry *e = spkFindId(&_hdn, 2, id);
	if (!e && _cdnOpen) {
		archive = &_cdn;
		e = spkFindId(&_cdn, 2, id);
	}
	uint8_t *data = e ? spkRead(archive, e) : NULL;
	if (data) {
		g.reset(new GraImage());
		if (!graDecode(data, e->size, *g))
			g.reset();
	}
	free(data);
	return (_graphics[id] = std::move(g)).get();
}

void FrontEnd::draw(uint32_t id, int x, int y, size_t sub, size_t frame) {
	const GraImage *g = graphic(id);
	if (!g || g->frames.size() <= frame || g->frames[frame].subs.empty())
		return;
	const GraFrame &f = g->frames[frame];
	const std::vector<uint8_t> &pixels = f.subs[std::min(sub, f.subs.size() - 1)];
	for (int j = 0; j < f.h; j++) {
		if (y + j < 0 || y + j >= kHeight)
			continue;
		for (int i = 0; i < f.w; i++) {
			const uint8_t v = pixels[(size_t)j * f.w + i];
			if (x + i < 0 || x + i >= kWidth || (g->mode >= 3 && v == GRA_TRANSPARENT))
				continue;
			uint8_t *p = &_picture[((size_t)(y + j) * kWidth + x + i) * 4];
			rgb555(g->palette[v], p[0], p[1], p[2]);
			p[3] = 255;
		}
	}
}

void FrontEnd::text(int font, int x, int y, const std::string &s, const uint8_t color[3], int align) {
	const QgfFont &f = _fonts[font];
	if (align != kAlignLeft)
		x -= f.textWidth(s) / (align == kAlignCentre ? 2 : 1);
	f.draw(_picture, kWidth, kHeight, x, y, s, color);
}

void FrontEnd::shade(int x, int y, int w, int h, int by) {
	for (int j = std::max(y, 0); j < std::min(y + h, (int)kHeight); j++) {
		for (int i = std::max(x, 0); i < std::min(x + w, (int)kWidth); i++) {
			uint8_t *p = &_picture[((size_t)j * kWidth + i) * 4];
			for (int k = 0; k < 3; k++)
				p[k] = (uint8_t)(p[k] * by / 16);
		}
	}
}

void FrontEnd::addButton(int id, uint32_t art, int x, int y, const std::string &caption) {
	const GraImage *g = graphic(art);
	const Button b = {id, art, x, y, g ? g->frames[0].w : 88, g ? g->frames[0].h : 30, caption};
	_buttons.push_back(b);
}

/* The buttons of the screen: the main menu has Play, Load, Introduction and Quit (the multiplayer one lies under Load in the original too). */
void FrontEnd::layout() {
	_buttons.clear();
	_hover = _held = -1;
	if (_screen == kMenu) {
		addButton(kButtonPlay, kMenuButton, 244, 236, label(26));
		addButton(kButtonLoad, kMenuButton, 244, 270, label(27));
		addButton(kButtonIntro, kMenuButton, 244, 304, label(28));
		addButton(kButtonQuit, kMenuButton, 244, 338, label(9));
		addButton(kButtonCredits, kCreditsButton, 290, 410, "");
	} else if (_screen == kCreation && _asking) {
		addButton(kButtonYes, kButton, 200, 260, label(133));
		addButton(kButtonNo, kButton, 352, 260, label(134));
	} else if (_screen == kCreation) {
		if (!_sheet.imported()) {
			addButton(kButtonBack, kArrowBack, 108, 295, "");
			addButton(kButtonNext, kArrowOn, 199, 295, "");
		}
		addButton(kButtonPlus, kPlus, 366, 161, "");
		addButton(kButtonMinus, kMinus, 366, 236, "");
		addButton(kButtonImport, kButton, 125, 368, label(75));
		addButton(kButtonCancel, kButton, 281, 368, label(2));
		addButton(kButtonStart, kButton, 437, 368, label(92));
	} else if (_screen == kLoad) {
		addButton(kButtonCancel, kButton, 188, 368, label(2));
		if (!_saves.empty())
			addButton(kButtonRestore, kButton, 364, 368, label(94));
	} else if (_screen == kImport) {
		addButton(kButtonCancel, kButton, 188, 368, label(2));
		if (!_saves.empty())
			addButton(kButtonTake, kButton, 364, 368, label(75));
	} else if (_screen == kPanel) {
		addButton(kButtonSave, kMenuButton, 244, 150, label(135));
		addButton(kButtonLoad, kMenuButton, 244, 186, label(94));
		addButton(kButtonLeave, kMenuButton, 244, 222, label(9));
		addButton(kButtonControls, kMenuButton, 244, 258, label(5));
		addButton(kButtonManual, kMenuButton, 244, 294, label(7));
		addButton(kButtonResume, kButton, 276, 340, label(1));
	} else if (_screen == kControls) {
		addButton(kButtonCancel, kButton, 135, 362, label(2));
		addButton(kButtonDefaults, kButton, 275, 362, label(3));
		addButton(kButtonAccept, kButton, 415, 362, label(1));
	} else if (_screen == kSave) {
		addButton(kButtonCancel, kButton, 188, 368, label(2));
		addButton(kButtonWrite, kButton, 364, 368, label(135));
	} else if (_screen == kSheet) {
		addButton(kButtonResume, kButton, 276, 368, label(1));
	} else if (_screen == kRoom) {
		const bool boxed = !_room.box.empty();
		for (const RoomPanel::Area &a : _room.areas) {
			const Button b = {kButtonRoom + a.id, 0, a.x, a.y, a.w, a.h, std::string()};
			if (!boxed)
				_buttons.push_back(b);
		}
		for (const RoomPanel::Button &b : boxed ? _room.boxButtons : _room.buttons)
			addButton(kButtonRoom + b.id, buttonArt(b.look), b.x, b.y, b.look != RoomPanel::kDeath ? b.caption :
			          // the death screen's are named as the menu's are
			          label(b.id == RoomPanel::kDeathRestore ? 94 : b.id == RoomPanel::kDeathLoad ? 27 : 9));
	}
}

uint32_t FrontEnd::buttonArt(RoomPanel::Look look) {
	return look == RoomPanel::kWide ? kMenuButton : look == RoomPanel::kPlusSign ? kPlus : look == RoomPanel::kMinusSign ? kMinus :
	       look == RoomPanel::kRaise ? kBetUp : look == RoomPanel::kLower ? kBetDown : look == RoomPanel::kFighter ? kFighterButton :
	       look == RoomPanel::kRound ? kRoundButton : look == RoomPanel::kDeath ? kDeathButton : kButton;
}

int FrontEnd::pageTextWidth(const std::string &s) const {
	return _fonts[kBlankFont].textWidth(s);
}

void FrontEnd::showRoomPanel(const std::vector<uint8_t> &view, const HeroStatus &status, const RoomPanel &panel) {
	const bool fresh = _screen != kRoom;
	const int hover = _hover, held = _held;
	_backdrop = view;
	_status = status;
	_inGame = true;
	_screen = kRoom;
	_room = panel;
	_result = kRunning;
	layout();
	if (!fresh) {
		_hover = hover;
		_held = held;
	}
}

void FrontEnd::start(bool withFilms) {
	_result = kRunning;
	_inGame = false;
	if (!withFilms || !playFilm(2, kAfterSecondFilm))
		showMenu();
}

void FrontEnd::showMenu() {
	_screen = kMenu;
	_inGame = false;
	_asking = false;
	_asking = false;
	_notice.clear();
	layout();
}

void FrontEnd::showCreation() {
	_screen = kCreation;
	_sheet.reset(0);
	_name = label(102);
	_selected = 0;
	_asking = false;
	_notice.clear();
	layout();
}

bool FrontEnd::showFilm(int number) {
	if (!playFilm(number, kAfterGame))
		return false;
	_inGame = true;
	_result = kRunning;
	return true;
}

void FrontEnd::showPanel(const std::vector<uint8_t> &view, const HeroStatus &status) {
	silence();
	_backdrop = view;
	_status = status;
	_inGame = true;
	_asking = false;
	_notice.clear();
	_screen = kPanel;
	_result = kRunning;
	layout();
}

void FrontEnd::showSheet(const std::vector<uint8_t> &view, const HeroStatus &status) {
	showPanel(view, status);
	_screen = kSheet;
	layout();
}

void FrontEnd::showImport() {
	_screen = kImport;
	_saves.clear();
	_imports.clear();
	const std::string dirs[2] = {_dataDir + "/../IMPORTS", "."};
	for (const std::string &dir : dirs) {
		std::vector<std::string> files;
		if (DIR *d = opendir(dir.c_str())) {
			while (dirent *e = readdir(d)) {
				const std::string file = e->d_name;
				if (file.size() > 4 && (file.compare(file.size() - 4, 4, ".sav") == 0 || file.compare(file.size() - 4, 4, ".SAV") == 0))
					files.push_back(file);
			}
			closedir(d);
		}
		std::sort(files.begin(), files.end());
		for (const std::string &file : files) {
			ImportedHero hero;
			if (importHero(dir + "/" + file, &hero)) {
				_saves.push_back(hero.name + "  (" + file + ")");
				_imports.push_back(dir + "/" + file);
			}
		}
	}
	_selected = 0;
	layout();
}

void FrontEnd::showSave() {
	listSaves(".");
	_screen = kSave;
	_selected = -1;
	_name = _status.name.empty() ? "save" : _status.name;
	layout();
}

void FrontEnd::showLoad(const std::string &dir, bool fromPage) {
	_loadFromPage = fromPage;
	listSaves(dir);
	_screen = kLoad;
	_selected = 0;
	layout();
}

void FrontEnd::listSaves(const std::string &dir) {
	_saveDir = dir;
	_saves.clear();
	if (DIR *d = opendir(dir.c_str())) {
		while (const dirent *entry = readdir(d)) {
			const std::string name = entry->d_name;
			if (name.size() < 5 || name.compare(name.size() - 4, 4, ".sav"))
				continue;
			// only the port's own: other files of the same ending lie around the game
			FILE *f = fopen((dir + "/" + name).c_str(), "rb");
			uint32_t magic = 0;
			if (f) {
				if (fread(&magic, sizeof magic, 1, f) == 1 && magic == kSaveMagic)
					_saves.push_back(name);
				fclose(f);
			}
		}
		closedir(d);
	}
	std::sort(_saves.begin(), _saves.end());
}

bool FrontEnd::playFilm(int number, int then) {
	char name[32];
	snprintf(name, sizeof name, "/MOV/%02d.MOV", number);
	std::unique_ptr<Movie> film(new Movie());
	std::string err;
	if (!film->open(_dataDir + name, &err)) {
		fprintf(stderr, "%s\n", err.c_str());
		return false;
	}
	silence();
	_film = std::move(film);
	_screen = kFilm;
	_filmThen = then;
	_filmMs = 0;
	_filmFrame = (size_t) -1;
	_buttons.clear();
	std::fill(_picture.begin(), _picture.end(), 0);
	if (_film->sound() && !_film->sound()->samples.empty())
		_mixer->play(kFilmChannel, _film->sound(), 1.0);
	return true;
}

void FrontEnd::endFilm() {
	_mixer->stop(kFilmChannel);
	_film.reset();
	const int then = _filmThen;
	std::fill(_picture.begin(), _picture.end(), 0);
	if (then == kAfterGame) {
		_result = kFilmOver;
		return;
	}
	if (then == kAfterSecondFilm && playFilm(3, kAfterMenu))
		return;
	showMenu();
}

void FrontEnd::silence() {
	_mixer->stop(kFilmChannel);
	_mixer->stop(kMusicChannel);
	_mixer->stop(kSoundChannel);
	_film.reset();
	_track = -1;
}

/// The menu's music: an opening piece, then four in turn.
void FrontEnd::music() {
	if (_mixer->playing(kMusicChannel))
		return;
	const uint32_t id = _track < 0 ? (uint32_t)kFirstTrack : kMenuTracks[_track % 4];
	_track++;
	const SoundPtr s = _sounds->get(id);
	if (s)
		_mixer->play(kMusicChannel, s, 1.0, 0, 0, Mixer::kMusic);
}

void FrontEnd::sound(uint32_t id) {
	const SoundPtr s = _sounds->get(id);
	if (s)
		_mixer->play(kSoundChannel, s, 1.0);
}

bool FrontEnd::update(uint32_t ms) {
	_clock += ms;
	if (_screen == kRoom) {
		int cx = 0, bottom = 0;
		const std::string under = hintAt(_mouseX, _mouseY, &cx, &bottom);
		_hintMs = under == _hint ? _hintMs + ms : 0;
		_hint = under;
	}
	if (_screen == kFilm) {
		_filmMs += ms;
		if (!_film || _filmMs >= _film->durationMs()) {
			endFilm();
			return true;
		}
		return _film->frameAt(_filmMs) != _filmFrame;
	}
	if (_screen == kCredits) {
		updateCredits(ms);
		return true;
	}
	if (!_inGame)
		music();
	return _screen == kMenu;    // the burning title
}

int FrontEnd::buttonAt(int x, int y) const {
	for (size_t i = _buttons.size(); i-- > 0;) {
		const Button &b = _buttons[i];
		if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h)
			return b.id;
	}
	return -1;
}

/// The stat, or the saved game, under the pointer; -1 none.
int FrontEnd::rowAt(int x, int y) const {
	if (_screen == kLoad || _screen == kSave || _screen == kImport) {
		const int row = (y - 150) / kRowStep;
		return x >= 140 && x < 500 && y >= 150 && row < (int)std::min<size_t>(_saves.size(), 11) ? row : -1;
	}
	if (_screen != kCreation || y < kRowTop - 13)
		return -1;
	const int row = (y - (kRowTop - 13)) / kRowStep;
	if (x >= kLeftX && x < kLeftX + kLeftWidth && row < 6)
		return kLeftStats[row];
	if (x >= kRightX && x < kRightX + kRightWidth && row < 8)
		return kRightStats[row];
	return -1;
}

std::string FrontEnd::hintAt(int x, int y, int *cx, int *bottom) const {
	if (_screen != kRoom || !_room.box.empty())
		return std::string();
	std::string found;
	const auto over = [&](uint32_t art, int left, int top, const std::string & hint) {
		if (hint.empty())
			return;
		const GraImage *g = const_cast<FrontEnd *>(this)->graphic(art);
		if (!g || g->frames.empty() || x < left || y < top || x >= left + g->frames[0].w || y >= top + g->frames[0].h)
			return;
		found = hint;
		*cx = left + g->frames[0].w / 2;
		*bottom = top + g->frames[0].h;
	};
	for (const RoomPanel::Picture &p : _room.pictures)
		over(p.art, p.x, p.y, p.hint);
	for (const RoomPanel::Button &b : _room.buttons)
		over(buttonArt(b.look), b.x, b.y, b.hint);
	return found;
}

/* A hint goes below what it belongs to (the widgets' own placing 3), after the shops' quarter of a second. */
void FrontEnd::drawHint() {
	int cx = 0, bottom = 0;
	if (_hintMs < 250 || hintAt(_mouseX, _mouseY, &cx, &bottom).empty())
		return;
	std::vector<std::string> lines;
	std::string left = _hint;
	int width = 0;
	while (!left.empty()) {
		size_t end = left.size();
		while (end && _fonts[kBlankFont].textWidth(left.substr(0, end)) > 160) {
			const size_t space = left.rfind(' ', end - 1);
			end = space == std::string::npos ? end - 1 : space;
		}
		lines.push_back(left.substr(0, end));
		width = std::max(width, _fonts[kBlankFont].textWidth(lines.back()));
		left.erase(0, end < left.size() ? end + 1 : end);
	}
	const int height = (int)lines.size() * 14 + 6;
	const int boxX = std::max(2, std::min(cx - width / 2 - 4, 638 - width - 8)), boxY = std::min(bottom + 2, 478 - height);
	shade(boxX, boxY, width + 8, height, 8);
	for (size_t i = 0; i < lines.size(); i++)
		text(kBlankFont, boxX + 4 + width / 2, boxY + 13 + 14 * (int)i, lines[i], kWhite, kAlignCentre);
}

void FrontEnd::mouseMove(int x, int y) {
	_mouseX = x;
	_mouseY = y;
	const int b = buttonAt(x, y);
	if (b != _hover && b >= 0)
		sound(kHoverSound);
	_hover = b;
	if (_dragged >= 0)
		setSlider(_dragged, (x - kSliderX - kSliderEnd) * 100 / kSliderTravel);
}

void FrontEnd::mouseDown(int x, int y) {
	if (_screen == kFilm) {
		endFilm();
		return;
	}
	if (_screen == kCredits) {
		showMenu();
		return;
	}
	_held = buttonAt(x, y);
	const int slider = sliderAt(x, y);
	if (slider >= 0) {
		_selected = slider;
		const int step = slider == kSliderDifficulty ? 5 : 10;
		if (x < kSliderX + kSliderEnd) {
			setSlider(slider, sliderValue(slider) - step);
			preview(slider);
		} else if (x >= kSliderX + kSliderWidth - kSliderEnd) {
			setSlider(slider, sliderValue(slider) + step);
			preview(slider);
		} else {
			_dragged = slider;
			mouseMove(x, y);
		}
		return;
	}
	const int choice = choiceAt(x, y);
	if (choice >= 0) {
		sound(kClickSound);
		_choices[choice / 2] = choice % 2;
		return;
	}
	const int row = rowAt(x, y);
	if (row >= 0 && !_asking) {
		_selected = row;
		_notice.clear();
		if (_screen == kSave)
			_name = _saves[row].substr(0, _saves[row].size() - 4);
	}
}

void FrontEnd::mouseUp(int x, int y) {
	if (_dragged >= 0) {
		preview(_dragged);
		_dragged = -1;
	}
	const int b = buttonAt(x, y);
	if (b >= 0 && b == _held) {
		sound(kClickSound);
		press(b);
	}
	_held = -1;
}

void FrontEnd::showControls() {
	_screen = kControls;
	_selected = 0;
	for (int i = 0; i < kSliders; i++)
		_keptSliders[i] = sliderValue(i);
	for (int i = 0; i < kChoices; i++)
		_keptChoices[i] = _choices[i];
	layout();
}

void FrontEnd::closeControls(bool keep) {
	if (keep) {
		saveSettings();
	} else {
		for (int i = 0; i < kSliders; i++)
			setSlider(i, _keptSliders[i]);
		for (int i = 0; i < kChoices; i++)
			_choices[i] = _keptChoices[i];
	}
	_dragged = -1;
	_screen = kPanel;
	layout();
}

int FrontEnd::sliderValue(int slider) const {
	return slider == kSliderDifficulty ? _status.difficulty : _volumes[slider];
}

void FrontEnd::setSlider(int slider, int value) {
	value = std::max(0, std::min(100, value));
	if (slider == kSliderDifficulty) {
		_status.difficulty = value;
		return;
	}
	_volumes[slider] = value;
	if (slider == kSliderDetail)
		return;
	// the sliders are speech, effects, music
	const Mixer::Group group = slider == kSliderSpeech ? Mixer::kSpeech : slider == kSliderMusic ? Mixer::kMusic : Mixer::kEffects;
	_mixer->setGroupVolume(group, value / 100.0);
}

int FrontEnd::sliderAt(int x, int y) const {
	if (_screen != kControls || x < kSliderX || x >= kSliderX + kSliderWidth)
		return -1;
	for (int i = 0; i < kSliders; i++) {
		const int top = kSliderLines[i].y - 14;
		if (y >= top && y < top + kSliderHeight)
			return i;
	}
	return -1;
}

int FrontEnd::choiceAt(int x, int y) const {
	if (_screen != kControls)
		return -1;
	for (int i = 0; i < kChoices; i++)
		for (int k = 0; k < 2; k++) {
			const int left = kRadioX + k * kRadioStep, top = kChoiceLines[i].y - 13;
			if (x >= left && x < left + kRadioStep - 4 && y >= top && y < top + 18)
				return 2 * i + k;
		}
	return -1;
}

void FrontEnd::preview(int slider) {
	if (slider == kSliderDifficulty || slider == kSliderDetail)
		return;
	const SoundPtr s = _sounds->get(kVolumeSound);
	const Mixer::Group group = slider == kSliderSpeech ? Mixer::kSpeech : slider == kSliderMusic ? Mixer::kMusic : Mixer::kEffects;
	if (s)
		_mixer->play(kPreviewChannel, s, 1.0, 0, 0, group);
}

/* The background of the engine's pages is the original's (graphic 120044); where things lie on it is the port's. */
void FrontEnd::drawRoomPanel() {
	if (_room.background)
		draw(_room.background, 80, 80);
	for (const RoomPanel::Picture &picture : _room.pictures)
		draw(picture.art, picture.x, picture.y, picture.sub);
	text(kTitleFont, 320, 116, _room.title, kGold, kAlignCentre);
	text(kBlankFont, 320, 138, _room.motto, kDim, kAlignCentre);
	for (const RoomPanel::Text &t : _room.texts) {
		int y = t.y;
		size_t from = 0;
		while (from <= t.text.size()) {
			const size_t stop = std::min(t.text.find('\n', from), t.text.size());
			std::string left = t.text.substr(from, stop - from);
			from = stop + 1;
			do {   // as many words as fit on a line
				size_t end = left.size();
				while (end && _fonts[kBlankFont].textWidth(left.substr(0, end)) > _room.textWidth) {
					const size_t space = left.rfind(' ', end - 1);
					end = space == std::string::npos ? end - 1 : space;
				}
				text(kBlankFont, t.x ? t.x : _room.textX, y, left.substr(0, end), _room.ink ? (t.heading ? kInkHeading : kInk) : t.dim ? kDim : t.heading ? kGold : kWhite, t.left ? kAlignLeft : t.right ? kAlignRight : kAlignCentre);
				left.erase(0, end < left.size() ? end + 1 : end);
				y += 14;
			} while (!left.empty());
		}
	}
	if (!_room.entryLabel.empty()) {
		text(kBlankFont, 320, 236, _room.entryLabel, kGold, kAlignCentre);
		shade(260, 242, 120, 16, 12);
		text(kBlankFont, 320, 254, _room.entry, kWhite, kAlignCentre);
	}
	if (_room.box.empty())
		return;
	// the page's own buttons stay in sight under the box, but are dead
	for (const RoomPanel::Button &b : _room.buttons) {
		const GraImage *g = graphic(buttonArt(b.look));
		draw(buttonArt(b.look), b.x, b.y);
		if (g && !g->frames.empty())
			text(kBlankFont, b.x + g->frames[0].w / 2, b.y + g->frames[0].h / 2 + 4, b.caption, kDim, kAlignCentre);
	}
	draw(kMessageBox, 150, 150);
	int y = 195;
	std::string left = _room.box;
	while (!left.empty()) {
		size_t end = std::min(left.find('\n'), left.size());
		while (end && _fonts[kBlankFont].textWidth(left.substr(0, end)) > 290) {
			const size_t space = left.rfind(' ', end - 1);
			end = space == std::string::npos ? end - 1 : space;
		}
		text(kBlankFont, 320, y, left.substr(0, end), kWhite, kAlignCentre);
		left.erase(0, end < left.size() ? end + 1 : end);
		y += 14;
	}
}

void FrontEnd::drawSliders() {
	text(kTitleFont, 320, 111, label(115), kGold, kAlignCentre);
	for (int i = 0; i < kSliders; i++) {
		const SliderLine &line = kSliderLines[i];
		const uint8_t *color = i == _selected ? kGold : kWhite;
		text(kBlankFont, kSliderLabelX, line.y, label(line.label), color, kAlignCentre);
		draw(kSliderArt, kSliderX, line.y - 14);
		draw(kSliderArt, kSliderX + kSliderEnd + sliderValue(i) * (kSliderTravel - kKnobWidth) / 100, line.y - 14, 0, 3);
		text(kBlankFont, kSliderX - 4, line.y + 13, label(line.low), kDim, kAlignLeft);
		text(kBlankFont, kSliderX + 128, line.y + 13, label(line.high), kDim, kAlignRight);
	}
	for (int i = 0; i < kChoices; i++) {
		const ChoiceLine &line = kChoiceLines[i];
		text(kBlankFont, kSliderLabelX, line.y, label(line.label), kWhite, kAlignCentre);
		for (int k = 0; k < 2; k++) {
			const bool chosen = _choices[i] == k;
			draw(kRadioArt, kRadioX + k * kRadioStep, line.y - 11, chosen ? 1 : 0);
			text(kBlankFont, kRadioX + k * kRadioStep + 18, line.y, label(k ? line.second : line.first), chosen ? kGold : kDim, kAlignLeft);
		}
	}
}

void FrontEnd::loadSettings(const std::string &path) {
	_settingsPath = path;
	FILE *f = fopen(path.c_str(), "r");
	if (!f)
		return;
	char line[64];
	while (fgets(line, sizeof line, f)) {
		int value;
		if (sscanf(line, "speech=%d", &value) == 1)
			setSlider(kSliderSpeech, value);
		else if (sscanf(line, "effects=%d", &value) == 1)
			setSlider(kSliderEffects, value);
		else if (sscanf(line, "music=%d", &value) == 1)
			setSlider(kSliderMusic, value);
		else if (sscanf(line, "detail=%d", &value) == 1)
			setSlider(kSliderDetail, value);
		else if (sscanf(line, "screen=%d", &value) == 1)
			_choices[kChoiceScreen] = value != 0;
		else if (sscanf(line, "movement=%d", &value) == 1)
			_choices[kChoiceMovement] = value != 0;
		else if (sscanf(line, "compass=%d", &value) == 1)
			_choices[kChoiceCompass] = value != 0;
	}
	fclose(f);
}

void FrontEnd::saveSettings() const {
	// the difficulty belongs to the game being played, so it is not kept here
	FILE *f = _settingsPath.empty() ? NULL : fopen(_settingsPath.c_str(), "w");
	if (!f)
		return;
	fprintf(f, "speech=%d\neffects=%d\nmusic=%d\n", _volumes[kSliderSpeech], _volumes[kSliderEffects], _volumes[kSliderMusic]);
	fprintf(f, "detail=%d\nscreen=%d\nmovement=%d\ncompass=%d\n", _volumes[kSliderDetail], _choices[kChoiceScreen], _choices[kChoiceMovement],
	        _choices[kChoiceCompass]);
	fclose(f);
}

/// Show why a change to the character was refused: the game's line of that number.
void FrontEnd::say(int cond) {
	const QgmNode *n = cond ? qgmFind(_lines, 1, 8, cond, 1) : 0;
	_notice = n ? n->text : std::string();
}

void FrontEnd::press(int id) {
	if (id >= kButtonRoom) {
		_roomPress = id - kButtonRoom;
		_result = kRoomButton;
		return;
	}
	switch (id) {
	case kButtonPlay:
		showCreation();
		break;
	case kButtonCredits:
		showCredits();
		break;
	case kButtonLoad:
		showLoad(".");
		break;
	case kButtonSave:
		showSave();
		break;
	case kButtonWrite:
		if (!_name.empty()) {
			_savePath = "./" + _name + ".sav";
			_result = kSaveGame;
		}
		break;
	case kButtonResume:
		_result = kResume;
		break;
	case kButtonManual:
		_result = kManual;
		break;
	case kButtonLeave:
		showMenu();
		break;
	case kButtonControls:
		showControls();
		break;
	case kButtonDefaults:
		setSlider(kSliderDifficulty, combat::kDefaultDifficulty);
		for (int i = kSliderSpeech; i <= kSliderMusic; i++)
			setSlider(i, 100);
		setSlider(kSliderDetail, kDefaultDetail);
		for (int i = 0; i < kChoices; i++)
			_choices[i] = kChoiceLines[i].initial;
		break;
	case kButtonAccept:
		closeControls(true);
		break;
	case kButtonIntro:
		playFilm(1, kAfterMenu);
		break;
	case kButtonQuit:
		_result = kQuit;
		break;
	case kButtonBack:
	case kButtonNext:
		_sheet.reset(_sheet.classIndex() + (id == kButtonNext ? 1 : -1));
		_notice.clear();
		break;
	case kButtonPlus:
		say(_sheet.raise(_selected));
		break;
	case kButtonMinus:
		say(_sheet.lower(_selected));
		break;
	case kButtonImport:
		showImport();
		break;
	case kButtonTake: {
		ImportedHero hero;
		if (_selected >= 0 && _selected < (int)_imports.size() && importHero(_imports[_selected], &hero)) {
			_sheet.import(hero);
			_name = hero.name;
			_screen = kCreation;
			_selected = 0;
			_notice.clear();
			layout();
		}
		break;
	}
	case kButtonCancel:
		if (_screen == kControls) {
			closeControls(false);
		} else if (_screen == kImport) {
			_screen = kCreation;
			_selected = 0;
			layout();
		} else if (_screen == kLoad && _loadFromPage) {
			_result = kResume;          // the room's page comes back
		} else if (_inGame) {
			_screen = kPanel;
			layout();
		} else {
			showMenu();
		}
		break;
	case kButtonStart:
		if (_sheet.points()) {
			_asking = true;
			layout();
			break;
		}
	// fall through
	case kButtonYes:
		_hero = _sheet.hero(_name.empty() ? label(102) : _name);
		_result = kNewGame;
		break;
	case kButtonNo:
		_asking = false;
		layout();
		break;
	case kButtonRestore:
		if (_selected >= 0 && _selected < (int)_saves.size()) {
			_loadPath = _saveDir + "/" + _saves[_selected];
			_result = kLoadGame;
		}
		break;
	}
}

void FrontEnd::key(int k) {
	if (_screen == kRoom) {
		const int press = k == kEscape ? 27 : k == kEnter ? 13 : k == kErase ? 8 : k >= ' ' && k < 256 ? k :
		                  k == kLeft ? 0x1C : k == kRight ? 0x1D : k == kUp ? 0x1E : k == kDown ? 0x1F : 0;   // as the original numbers them
		if (press) {
			_roomPress = press;
			_result = kRoomKey;
		}
		return;
	}
	if (_screen == kFilm) {
		if (k == kEscape || k == kEnter || k == ' ')
			endFilm();
		return;
	}
	if (_screen == kCredits) {
		showMenu();
		return;
	}
	if (_screen == kMenu)
		return;
	if (k == kEscape) {
		if (_asking) {
			_asking = false;
			layout();
		} else if (_screen == kPanel || _screen == kSheet) {
			_result = kResume;
		} else {
			press(kButtonCancel);
		}
		return;
	}
	if (_screen == kPanel || _screen == kSheet) {
		if (k == kEnter)
			_result = kResume;
		return;
	}
	if (_screen == kControls) {
		if (k == kEnter) {
			press(kButtonAccept);
		} else if (k == kUp && _selected > 0) {
			_selected--;
		} else if (k == kDown && _selected + 1 < kSliders) {
			_selected++;
		} else if (k == kLeft || k == kRight) {
			const int step = _selected == kSliderDifficulty ? 5 : 10;
			setSlider(_selected, sliderValue(_selected) + (k == kRight ? step : -step));
			preview(_selected);
		}
		return;
	}
	if (_screen == kSave) {
		if (k == kEnter)
			press(kButtonWrite);
		else if (k == kErase && !_name.empty())
			_name.erase(_name.size() - 1);
		else if (k >= ' ' && k < 256 && _name.size() < 24 && !strchr("\\/:*?\"<>|", k))
			_name += (char)k;
		return;
	}
	if (_screen == kImport) {
		if (k == kUp && _selected > 0)
			_selected--;
		else if (k == kDown && _selected + 1 < (int)std::min<size_t>(_saves.size(), 11))
			_selected++;
		else if (k == kEnter)
			press(kButtonTake);
		return;
	}
	if (_screen == kLoad) {
		if (k == kUp && _selected > 0)
			_selected--;
		else if (k == kDown && _selected + 1 < (int)std::min<size_t>(_saves.size(), 11))
			_selected++;
		else if (k == kEnter)
			press(kButtonRestore);
		return;
	}
	if (_asking) {
		if (k == kEnter)
			press(kButtonYes);
		return;
	}
	if (k == kEnter) {
		press(kButtonStart);
	} else if (k == kErase) {
		if (!_name.empty())
			_name.erase(_name.size() - 1);
	} else if (k == kLeft || k == kRight) {
		say(k == kRight ? _sheet.raise(_selected) : _sheet.lower(_selected));
	} else if (k == kUp || k == kDown) {
		// through the left column, then the right
		std::vector<int> order(std::begin(kLeftStats), std::end(kLeftStats));
		order.insert(order.end(), std::begin(kRightStats), std::end(kRightStats));
		const size_t at = std::find(order.begin(), order.end(), _selected) - order.begin();
		_selected = order[(at + (k == kDown ? 1 : order.size() - 1)) % order.size()];
		_notice.clear();
	} else if (k >= ' ' && k < 256 && _name.size() < 15) {
		if (_name == label(102))
			_name.clear();      // the first letter typed takes the place of the name offered
		_name += (char)k;
	}
}

void FrontEnd::bar(int x, int y, int w, int value, int most, const uint8_t color[3]) {
	const int filled = most > 0 ? std::max(0, std::min(w, value * w / most)) : 0;
	for (int j = y; j < y + 7; j++) {
		for (int i = x; i < x + w; i++) {
			uint8_t *p = &_picture[((size_t)j * kWidth + i) * 4];
			for (int k = 0; k < 3; k++)
				p[k] = (uint8_t)(i - x < filled ? color[k] : color[k] / 5);
		}
	}
}

/* The bar below the view: the original's art (graphic 121000) with the portrait and the action button; the figures in its box are the port's. */
void FrontEnd::drawBar(const HeroStatus &s) {
	draw(kBarArt, 0, kViewHeight);
	draw(kBarPortrait, 2, kViewHeight);
	draw(kBarAction, 508, kViewHeight + 2);
	drawFigures(s, 0);
}

/// The hero's figures in the message box; `dy` for the box of a bordered view's frame, which lies a little higher.
void FrontEnd::drawFigures(const HeroStatus &s, int dy) {
	static const uint8_t kHealth[3] = {200, 50, 40}, kStamina[3] = {60, 170, 70}, kMana[3] = {70, 110, 220};
	const int values[3][2] = {{s.health, s.maxHealth}, {s.stamina, s.maxStamina}, {s.mana, s.maxMana}};
	const uint8_t *colors[3] = {kHealth, kStamina, kMana};
	for (int i = 0; i < 3; i++) {
		if (!values[i][1])
			continue;
		const int y = kViewHeight + 12 + i * 15 + dy;
		text(kBlankFont, 143, y + 8, label(101, 0, 24 + i), kDim, kAlignLeft);
		bar(198, y, 90, values[i][0], values[i][1], colors[i]);
	}
	char line[48];
	const int hour = s.minutes / 60, shown = hour % 12 ? hour % 12 : 12;
	snprintf(line, sizeof line, "%s %d, %d:%02d %s", label(103).c_str(), s.day, shown, s.minutes % 60, hour < 12 ? "a.m." : "p.m.");
	text(kBlankFont, 492, kViewHeight + 20 + dy, line, kWhite, kAlignRight);
	text(kBlankFont, 492, kViewHeight + 36 + dy, s.spell, kGold, kAlignRight);
	std::string message = s.message;
	while (!message.empty() && _fonts[kBlankFont].textWidth(message) > 190)
		message.erase(message.size() - 1);
	text(kBlankFont, 492, kViewHeight + 52 + dy, message, kRed, kAlignRight);
}

FrontEnd::BarSpot FrontEnd::barAt(int x, int y, bool bordered) {
	// the frame of a bordered view has the portrait in its top left corner and the two buttons in the bottom ones
	if (bordered) {
		if (x < 84 && y < 84)
			return kBarHero;
		if (y < 396)
			return kBarNothing;
		return x < 84 ? kBarAction : x >= 556 ? kBarPack : kBarNothing;
	}
	if (y < kViewHeight)
		return kBarNothing;
	return x < 70 ? kBarHero : x >= 575 ? kBarPack : x >= 508 ? kBarAction : kBarNothing;
}

const std::vector<uint8_t> &FrontEnd::composeGame(const std::vector<uint8_t> &view, const HeroStatus &status, bool bordered) {
	if (bordered) {
		// the frame's picture covers the screen; the view goes into its middle, 480x320 from (80, 80)
		draw(kBorderArt, 0, 0);
		for (int y = 80; y < 400 && view.size() >= (size_t)kWidth * kViewHeight * 4; y++)
			memcpy(&_picture[((size_t)y * kWidth + 80) * 4], &view[((size_t)y * kWidth + 80) * 4], 480 * 4);
		draw(kBarAction, 13, 407);
		drawFigures(status, -6);
	} else {
		std::copy(view.begin(), view.begin() + std::min(view.size(), (size_t)kWidth * kViewHeight * 4), _picture.begin());
		drawBar(status);
	}
	return _picture;
}

const std::vector<uint8_t> &FrontEnd::compose() {
	if (_screen == kFilm) {
		if (_film) {
			const size_t frame = _film->frameAt(_filmMs);
			const std::vector<uint8_t> *rgb = _film->picture(frame);
			_filmFrame = frame;
			if (rgb) {
				const int w = _film->width(), h = _film->height(), left = (kWidth - w) / 2, top = (kHeight - h) / 2;
				for (int j = 0; j < h && j + top < kHeight; j++) {
					for (int i = 0; i < w && i + left < kWidth; i++) {
						uint8_t *p = &_picture[((size_t)(j + top) * kWidth + i + left) * 4];
						memcpy(p, &(*rgb)[((size_t)j * w + i) * 3], 3);
						p[3] = 255;
					}
				}
			}
		}
		return _picture;
	}
	if (_screen == kCredits) {
		drawCredits();
		return _picture;
	}
	if (_inGame) {
		std::copy(_backdrop.begin(), _backdrop.begin() + std::min(_backdrop.size(), (size_t)kWidth * kViewHeight * 4), _picture.begin());
		shade(0, 0, kWidth, kViewHeight, 8);
		drawBar(_status);
	} else {
		draw(kMenuBackground, 0, 0);
	}
	if (_screen == kRoom) {
		drawRoomPanel();
		drawHint();
	} else if (_screen == kMenu) {
		const GraImage *title = graphic(kMenuTitle);
		const size_t n = title && !title->frames.empty() ? title->frames[0].subs.size() : 0;
		if (n)
			draw(kMenuTitle, 103, 81, _clock / 90 % n);
	} else {
		draw(kFrame, 80, 80);
		draw(kBanner, 120, 88);
	}
	if (_screen == kPanel) {
		text(kTitleFont, 320, 111, label(93), kGold, kAlignCentre);
	} else if (_screen == kControls) {
		drawSliders();
	} else if (_screen == kSheet) {
		char line[64];
		text(kTitleFont, 320, 111, _status.name, kGold, kAlignCentre);
		const int cls = _status.heroClass & Hero::kPaladin ? 94 : _status.heroClass & Hero::kMage ? 3 : _status.heroClass & Hero::kThief ? 4 : 2;
		text(kBlankFont, 320, 135, label(100, 0, cls), kWhite, kAlignCentre);
		// the sixteen figures, then what is left of health, stamina and mana
		for (int i = 0; i < 16; i++) {
			const int x = i < 8 ? 130 : 345, y = 158 + (i % 8) * kRowStep;
			text(kBlankFont, x, y, label(101, 0, 8 + i), _status.stats[i] ? kWhite : kDim, kAlignLeft);
			snprintf(line, sizeof line, "%d", _status.stats[i]);
			text(kBlankFont, x + 165, y, line, _status.stats[i] ? kWhite : kDim, kAlignRight);
		}
		const int now[3] = {_status.health, _status.stamina, _status.mana}, most[3] = {_status.maxHealth, _status.maxStamina, _status.maxMana};
		for (int i = 0; i < 3; i++) {
			snprintf(line, sizeof line, "%s %d/%d", label(101, 0, 24 + i).c_str(), now[i], most[i]);
			text(kBlankFont, 130 + i * 140, 318, line, kGold, kAlignLeft);
		}
		snprintf(line, sizeof line, "%d%s", _status.money, label(113).c_str());
		text(kBlankFont, 320, 345, line, kGold, kAlignCentre);
	} else if (_screen == kSave) {
		text(kTitleFont, 320, 111, label(135), kGold, kAlignCentre);
		for (size_t i = 0; i < std::min<size_t>(_saves.size(), 9); i++) {
			const int y = 163 + (int)i * kRowStep;
			if ((int)i == _selected)
				shade(140, y - 13, 360, kRowStep - 1, 9);
			text(kBlankFont, 150, y, _saves[i].substr(0, _saves[i].size() - 4), (int)i == _selected ? kGold : kWhite, kAlignLeft);
		}
		shade(140, 328, 360, 20, 6);
		text(kBlankFont, 150, 343, _name + (_clock / 400 % 2 ? "_" : ""), kWhite, kAlignLeft);
	}
	if (_screen == kCreation) {
		char number[16];
		text(kTitleFont, 320, 111, label(90), kGold, kAlignCentre);
		draw(kPortrait, 118, 122);
		draw(kNamePlate, 134, 297);
		text(kBlankFont, 168, 309, label(100, 0, _sheet.classFlag() & Hero::kPaladin ? 94 : _sheet.classIndex() == 1 ? 3 : _sheet.classIndex() == 2 ? 4 : 2), kWhite, kAlignCentre);
		for (int column = 0; column < 2; column++) {
			const int *stats = column ? kRightStats : kLeftStats;
			const int rows = column ? 8 : 6, x = column ? kRightX : kLeftX, w = column ? kRightWidth : kLeftWidth;
			for (int r = 0; r < rows; r++) {
				const int i = stats[r], y = kRowTop + r * kRowStep;
				const uint8_t *color = i == _selected ? kGold : _sheet.stat(i) ? kWhite : kDim;
				if (i == _selected)
					shade(x - 3, y - 13, w + 6, kRowStep - 1, 9);
				text(kBlankFont, x, y, label(101, 0, 8 + i), color, kAlignLeft);
				snprintf(number, sizeof number, "%d", _sheet.stat(i));
				text(kBlankFont, x + w, y, number, color, kAlignRight);
			}
		}
		const int derived[3] = {_sheet.health(), _sheet.stamina(), _sheet.mana()};
		for (int r = 0; r < 3; r++) {
			const int y = 282 + r * kRowStep;
			text(kBlankFont, kLeftX, y, label(101, 0, 24 + r), kDim, kAlignLeft);
			snprintf(number, sizeof number, "%d", derived[r]);
			text(kBlankFont, kLeftX + kLeftWidth, y, number, kDim, kAlignRight);
		}
		draw(kPointsBox, 356, 205);
		snprintf(number, sizeof number, "%d", _sheet.points());
		text(kBlankFont, 380, 224, number, kWhite, kAlignCentre);
		text(kBlankFont, 410, 347, label(56), kGold, kAlignRight);
		shade(414, 332, 120, 20, 6);
		text(kBlankFont, 420, 347, _name + (_clock / 400 % 2 ? "_" : ""), kWhite, kAlignLeft);
		if (!_notice.empty()) {
			size_t pos = 0;
			for (int line = 0; line < 3 && pos < _notice.size(); line++) {
				const size_t n = _fonts[kBlankFont].lineBreak(_notice, pos, 420);
				if (!n)
					break;
				text(kBlankFont, 320, 416 + line * 15, _notice.substr(pos, n), kRed, kAlignCentre);
				pos += n;
			}
		}
		if (_asking) {
			shade(80, 80, 480, 320, 5);
			const std::string question = label(175, 8, 115);
			size_t pos = 0;
			for (int line = 0; line < 4 && pos < question.size(); line++) {
				const size_t n = _fonts[kBlankFont].lineBreak(question, pos, 380);
				if (!n)
					break;
				text(kBlankFont, 320, 200 + line * 16, question.substr(pos, n), kWhite, kAlignCentre);
				pos += n;
			}
		}
	} else if (_screen == kLoad) {
		text(kTitleFont, 320, 111, label(27), kGold, kAlignCentre);
		for (size_t i = 0; i < std::min<size_t>(_saves.size(), 11); i++) {
			const int y = 163 + (int)i * kRowStep;
			if ((int)i == _selected)
				shade(140, y - 13, 360, kRowStep - 1, 9);
			text(kBlankFont, 150, y, _saves[i].substr(0, _saves[i].size() - 4), (int)i == _selected ? kGold : kWhite, kAlignLeft);
		}
		if (_saves.empty())
			text(kBlankFont, 320, 220, "There are no saved games here yet.", kDim, kAlignCentre);
	} else if (_screen == kImport) {
		text(kTitleFont, 320, 111, label(75), kGold, kAlignCentre);
		for (size_t i = 0; i < std::min<size_t>(_saves.size(), 11); i++) {
			const int y = 163 + (int)i * kRowStep;
			if ((int)i == _selected)
				shade(140, y - 13, 360, kRowStep - 1, 9);
			text(kBlankFont, 150, y, _saves[i], (int)i == _selected ? kGold : kWhite, kAlignLeft);
		}
		if (_saves.empty())
			text(kBlankFont, 320, 220, "No Quest for Glory IV character was found in IMPORTS.", kDim, kAlignCentre);
	}
	for (const Button &b : _buttons) {
		if (!b.graphic)
			continue;
		const size_t state = b.id == _held && b.id == _hover ? 2 : b.id == _hover ? 1 : 0;
		const GraImage *g = graphic(b.graphic);
		// the small arrows have only a resting and a pressed picture
		const size_t subs = g && !g->frames.empty() ? g->frames[0].subs.size() : 1;
		draw(b.graphic, b.x, b.y, subs == 2 ? (state == 2 ? 1 : 0) : state);
		if (!b.label.empty())
			text(kBlankFont, b.x + b.w / 2, b.y + b.h / 2 + 4, b.label, state ? kWhite : kGold, kAlignCentre);
	}
	return _picture;
}
