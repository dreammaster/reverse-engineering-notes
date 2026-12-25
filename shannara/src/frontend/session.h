// Everything a front end needs to run the engine: the data files, the game and the interface.
#ifndef SHANNARA_FRONTEND_SESSION_H
#define SHANNARA_FRONTEND_SESSION_H

#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>

#include "common/files.h"
#include "shannara/combatview.h"
#include "shannara/game.h"
#include "shannara/interface.h"
#include "shannara/music.h"
#include "shannara/tutorial.h"
#include "shannara/verbs.h"

namespace Shannara {
void registerObjectHandlers(Game &g);
}

class GameSession {
public:
	/** gameDir: the game's files (SHANNARA.EXE, SHANSTR.DAT, OBJECT.DAT, fonts, RGN); picDir: the unpacked PIC files. */
	bool open(const std::string &gameDir, const std::string &picDir) {
		using namespace Shannara;
		Common::Bytes strDat, exeBytes;
		if (!_files.setFolder(gameDir.c_str()) || !_files.load("SHANSTR.DAT", strDat) || !_messages.load(strDat, true) || !_files.load("OBJECT.DAT", _objDat) || !_names.load(_objDat) ||
		    !_files.load("SHANNARA.EXE", exeBytes) || !_exe.load(exeBytes))
			return false;
		_world.reset(new World(_state));
		_text.reset(new Text(_names, *_world));
		_game.reset(new Game(_state, *_text, _messages, _exe));
		registerVerbs(*_game);
		registerObjectHandlers(*_game);
		unsigned n = _objDat[0] | (_objDat[1] << 8);
		std::vector<byte> pool(_objDat.begin() + 2, _objDat.begin() + 2 + std::min<size_t>(n, _objDat.size() - 2));
		_game->setNamePool(pool);
		_self = this;
		_game->rgnProvider = &GameSession::rgn;
		_game->resetScratch();
		_game->setFlag(0x16, 1);
		_picFiles.setFolder(picDir.c_str());
		_pics.reset(new PictureSource(_picFiles, &_files));
		if (const char *v = getenv("SHANNARA_VIDEOS"))        // the folder with the cutscene videos
			if (_vidFiles.setFolder(v))
				_pics->setVideos(&_vidFiles);
		// The animations of the fights and the cutscene videos lie in folders beside the pictures. The fights need them: a monster does its damage at a frame of its
		// animation, so without the files nothing can hurt the party.
		Shannara::CombatView::setAnimDirs(picDir + ";" + picDir + "/../flics/FLICS;" + picDir + "/../q;" + picDir + "/../vid");
		_pics->fallback = &Shannara::CombatView::readFile;
		std::vector<byte> probe;
		if (!getenv("SHANNARA_ANIMDIRS") && !Shannara::CombatView::readFile("1910.FLC", probe))
			fprintf(stderr, "warning: no animation files beside %s: fights and cutscenes will be wrong (set SHANNARA_ANIMDIRS)\n", picDir.c_str());
		_ui.reset(new Interface(*_game, *_pics));
		_game->animFrames = &Shannara::CombatView::frameCount;
		if (_music.open(_files))                 // the music is optional
			_game->music = &_music;
		_start = _state.save();
		_game->undoLoad = [this]() {
			const bool ok = !_undo.empty() && _state.load(_undo);
			if (ok)
				_game->loadJournal(_undoJournal);
			_undo.clear();
			return ok;
		};
		_ui->beforeCommand = [this]() {
			_game->wr8(0xC2741, 1);       // (the original's "there is a state to go back to")
			_undo = _state.save();
			_undoJournal = _game->saveJournal();
		};
		_game->wr8(0xC2740, 1);           // (the original had the memory for UNDO)
		const bool begun = _ui->begin();
		_startJournal = _game->saveJournal();
		return begun;
	}
	Shannara::Interface &ui() { return *_ui; }
	Shannara::PictureSource &pictures() { return *_pics; }
	Shannara::Game &game() { return *_game; }
	/** Writes / reads the whole game state (the original's savegame format, 32,668 bytes) and, beside it, the journal (PATH.jnl). */
	bool saveGame(const std::string &path) {
		Common::Bytes b = _state.save();
		FILE *f = fopen(path.c_str(), "wb");
		if (!f)
			return false;
		bool ok = fwrite(&b[0], 1, b.size(), f) == b.size();
		fclose(f);
		if (_game->rd32(0xC6048))
			ok = writeFile(path + ".walk", walkRoute()) && ok;
		else
			remove((path + ".walk").c_str());
		return ok && writeFile(path + ".jnl", _game->saveJournal());
	}
	bool loadGame(const std::string &path) {
		FILE *f = fopen(path.c_str(), "rb");
		if (!f)
			return false;
		Common::Bytes b(40000);
		b.resize(fread(&b[0], 1, b.size(), f));
		fclose(f);
		if (!_state.load(b))
			return false;
		if (!_game->loadJournal(readFile(path + ".jnl")))
			_game->loadJournal(_startJournal);      // (a save from before the journal was kept)
		_ui->stateReplaced();
		if (_game->rd32(0xC6048))
			setWalkRoute(readFile(path + ".walk"));
		return true;
	}
	/** Carries out what the menus asked for (Game::hostRequest); false when it was to quit. */
	bool serveRequest(const std::string &savePath) {
		const Shannara::Game::HostRequest r = _game->hostRequest;
		_game->hostRequest = Shannara::Game::kNoRequest;
		if (r == Shannara::Game::kSave || r == Shannara::Game::kRestore) {
			const bool save = r == Shannara::Game::kSave;
			const int slot = chooseSlot(savePath, save);
			if (slot < 0)
				return true;
			_slot = slot;
			const std::string path = slotPath(savePath, slot);
			if (!save)
				loadGame(path);
			else if (saveGame(path)) {
				std::string name = _game->po(1, _game->currentRoom());
				name.erase(0, name.find_first_not_of(' '));
				if (!name.empty())
					name[0] = (char)toupper((unsigned char)name[0]);
				writeFile(path + ".name", std::vector<byte>(name.begin(), name.end()));
			}
		}
		else if (r == Shannara::Game::kRestart && _state.load(_start)) {
			_game->loadJournal(_startJournal);
			_ui->stateReplaced();
		}
		else if (r == Shannara::Game::kUndo)
			_ui->undoLast();
		return r != Shannara::Game::kQuit;
	}
	/** The save slot used last (the quick load key takes it). */
	std::string lastSlot(const std::string &savePath) const { return slotPath(savePath, _slot); }
	/** The on-line tutorial: its recording (empty when SHAN000.HLP is missing). The game played so far is put aside, a new one set up where the tutorial starts. */
	std::vector<Shannara::TutorialEvent> beginTutorial() {
		Common::Bytes rec;
		if (!_files.load("SHAN000.HLP", rec))
			return std::vector<Shannara::TutorialEvent>();
		_beforeTutorial = _state.save();
		_beforeTutorialJournal = _game->saveJournal();
		_beforeTutorialWalk = walkRoute();
		if (_state.load(_start)) {
			_game->loadJournal(_startJournal);
			_ui->stateReplaced();
			_ui->tutorialSetup();
		}
		return Shannara::parseTutorial(rec);
	}
	/** Back to the game that was put aside. */
	void endTutorial() {
		if (_beforeTutorial.empty() || !_state.load(_beforeTutorial))
			return;
		_game->loadJournal(_beforeTutorialJournal);
		_ui->stateReplaced();
		if (_game->rd32(0xC6048))
			setWalkRoute(_beforeTutorialWalk);
		_beforeTutorial.clear();
		_undo.clear();
	}
	Shannara::Music &music() { return _music; }
	/** Time passes for the music. */
	void advanceMusic(double seconds) { _music.advance(*_game, seconds); }
	const Legend::MessageFile &messages() const { return _messages; }

private:
	// A walk the game makes by itself over the overland map: its waypoints (words at 0xCFC74 and 0xCFCEC, then the one being walked to) are not in the
	// original's save format, though the fact that it is walking is, so they go beside the save like the journal
	std::vector<byte> walkRoute() {
		std::vector<byte> r;
		for (uint32_t a = 0xCFC74; a < 0xCFD64; a++)
			r.push_back((byte)_game->rd8(a));
		for (uint32_t a : {0xD02A2u, 0xD02A3u, 0xD02A4u, 0xD02A5u})
			r.push_back((byte)_game->rd8(a));
		return r;
	}
	void setWalkRoute(const std::vector<byte> &r) {
		if (r.size() != 0xF4)
			return;
		for (uint32_t i = 0; i < 0xF0; i++)
			_game->wr8(0xCFC74 + i, r[i]);
		for (uint32_t i = 0; i < 4; i++)
			_game->wr8(0xD02A2 + i, r[0xF0 + i]);
	}
	// The save slots: the first is the file itself, the others have a number after it; beside each, PATH.name holds the place it was saved in
	static const int kSlots = 8;
	static std::string slotPath(const std::string &savePath, int slot) { return slot ? savePath + "." + std::to_string(slot + 1) : savePath; }
	int chooseSlot(const std::string &savePath, bool save) {
		if (!_game->chooser)
			return 0;
		std::vector<std::string> items;
		for (int i = 0; i < kSlots; i++) {
			const std::string path = slotPath(savePath, i);
			const std::vector<byte> name = readFile(path + ".name");
			std::string label = name.empty() ? (readFile(path).empty() ? "(empty)" : "Saved game") : std::string(name.begin(), name.end());
			items.push_back(std::to_string(i + 1) + ". " + label);
		}
		items.push_back("Cancel");
		const int k = _game->chooser(save ? "Save" : "Restore", items);
		return k >= 1 && k <= kSlots ? k - 1 : -1;
	}
	static bool writeFile(const std::string &path, const std::vector<byte> &data) {
		FILE *f = fopen(path.c_str(), "wb");
		if (!f)
			return false;
		const bool ok = data.empty() || fwrite(&data[0], 1, data.size(), f) == data.size();
		fclose(f);
		return ok;
	}
	static std::vector<byte> readFile(const std::string &path) {
		std::vector<byte> data;
		if (FILE *f = fopen(path.c_str(), "rb")) {
			data.resize(65536);
			data.resize(fread(&data[0], 1, data.size(), f));
			fclose(f);
		}
		return data;
	}
	static const Legend::RgnFile *rgn(int n) {
		GameSession &s = *_self;
		if (!s._rgn.count(n)) {
			char name[32];
			snprintf(name, sizeof name, "SHAN%03d.RGN", n);
			Common::Bytes b;
			std::unique_ptr<Legend::RgnFile> f(new Legend::RgnFile());
			if (!s._files.load(name, b) || !f->load(b))
				f.reset();
			s._rgn[n] = std::move(f);
		}
		return s._rgn[n].get();
	}
	static GameSession *_self;
	Common::Bytes _beforeTutorial;
	std::vector<byte> _beforeTutorialJournal, _beforeTutorialWalk;
	int _slot = 0;
	Common::GameFiles _files, _picFiles, _vidFiles;
	Common::Bytes _objDat, _start, _undo;
	std::vector<byte> _startJournal, _undoJournal;
	Legend::MessageFile _messages;
	Shannara::ObjectDat _names;
	Shannara::ExeImage _exe;
	Shannara::GameState _state;
	std::unique_ptr<Shannara::World> _world;
	std::unique_ptr<Shannara::Text> _text;
	std::unique_ptr<Shannara::Game> _game;
	std::unique_ptr<Shannara::PictureSource> _pics;
	std::unique_ptr<Shannara::Interface> _ui;
	Shannara::Music _music;
	std::map<int, std::unique_ptr<Legend::RgnFile> > _rgn;
};

#endif
