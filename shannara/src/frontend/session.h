// Everything a front end needs to run the engine: the data files, the game and the interface.
#ifndef SHANNARA_FRONTEND_SESSION_H
#define SHANNARA_FRONTEND_SESSION_H

#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>

#include "common/files.h"
#include "shannara/game.h"
#include "shannara/interface.h"
#include "shannara/music.h"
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
		_ui.reset(new Interface(*_game, *_pics));
		_game->animFrames = &animFrames;
		if (_music.open(_files))                 // the music is optional
			_game->music = &_music;
		return _ui->begin();
	}
	Shannara::Interface &ui() { return *_ui; }
	Shannara::PictureSource &pictures() { return *_pics; }
	Shannara::Game &game() { return *_game; }
	/** Writes / reads the whole game state (the original's savegame format, 32,668 bytes). */
	bool saveGame(const std::string &path) {
		Common::Bytes b = _state.save();
		FILE *f = fopen(path.c_str(), "wb");
		if (!f)
			return false;
		bool ok = fwrite(&b[0], 1, b.size(), f) == b.size();
		fclose(f);
		return ok;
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
		_ui->stateReplaced();
		return true;
	}
	Shannara::Music &music() { return _music; }
	/** Time passes for the music. */
	void advanceMusic(double seconds) { _music.advance(*_game, seconds); }
	const Legend::MessageFile &messages() const { return _messages; }

private:
	/** The frame count of a combat animation: the word of its header (NNNN.FLC at 6, a .Q video at 10), looked for in SHANNARA_ANIMDIRS. */
	static uint32_t animFrames(const std::string &file) {
		std::string dirs = getenv("SHANNARA_ANIMDIRS") ? getenv("SHANNARA_ANIMDIRS") : "game_out/flics/FLICS;game_out/pics;game_out/q;game_out/vid";
		const size_t offset = file.size() > 4 && file.compare(file.size() - 4, 4, ".FLC") == 0 ? 6 : 10;
		size_t at = 0;
		while (at <= dirs.size()) {
			size_t semi = dirs.find(';', at);
			std::string d = dirs.substr(at, semi == std::string::npos ? std::string::npos : semi - at);
			if (FILE *f = fopen((d + "/" + file).c_str(), "rb")) {
				unsigned char h[12] = {0};
				size_t got = fread(h, 1, sizeof h, f);
				fclose(f);
				if (got == sizeof h)
					return (uint32_t)(h[offset] | (h[offset + 1] << 8));
			}
			if (semi == std::string::npos)
				break;
			at = semi + 1;
		}
		return 0;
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
	Common::GameFiles _files, _picFiles, _vidFiles;
	Common::Bytes _objDat;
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
