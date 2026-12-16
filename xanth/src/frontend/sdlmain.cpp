// The SDL2 frontend: one window that shows the 320x200 screen scaled (nearest neighbour, the aspect kept when the window is resized), the mouse and keyboard as the original uses them,
// the AdLib music and the sound effects through an SDL audio queue. Nothing here knows the game: it is the thin layer between SDL and Xanth::Display / Xanth::Interface, the same one
// frontend/win32main.cpp is for Windows (and the part that a ScatterMan / ScummVM backend would replace).
//
// Usage: xanth_sdl <game folder>
// Keys of its own: F11 full screen, F12 writes the screen to xanth_NNN.ppm in the current folder. XANTH_SCALE=n sets the size of the window (3 by default), XANTH_NOMUSIC=1 turns the sound off, XANTH_NOINTRO=1 starts straight in the bedroom (the logo, the intro and the credits come first otherwise).
// For a smoke test without a person (with SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy): XANTH_SDL_SHOT_AT=ms presses F12 once after that time, XANTH_SDL_QUIT_AT=ms closes the window.
#include <SDL.h>

#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include "common/files.h"
#include "xanth/display.h"
#include "xanth/interface.h"

namespace {

const int kWidth = 320, kHeight = 200;

class App : public Xanth::InputSource {
public:
	App() : _window(NULL), _renderer(NULL), _texture(NULL), _audio(0), _display(NULL), _ui(NULL), _lastTick(0), _release(false), _quit(false), _text(false), _shots(0), _shotAt(envMs("XANTH_SDL_SHOT_AT")), _quitAt(envMs("XANTH_SDL_QUIT_AT")), _rgb(kWidth * kHeight * 3) {}
	~App() { shutdown(); }

	bool open(int scale, Xanth::Display *display, Xanth::Interface *ui) {
		_display = display;
		_ui = ui;
		if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) {
			printf("cannot start SDL: %s\n", SDL_GetError());
			return false;
		}
		SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
		_window = SDL_CreateWindow("Companions of Xanth", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, kWidth * scale, kHeight * scale, SDL_WINDOW_RESIZABLE);
		if (!_window) {
			printf("cannot open a window: %s\n", SDL_GetError());
			return false;
		}
		_renderer = SDL_CreateRenderer(_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
		if (!_renderer)
			_renderer = SDL_CreateRenderer(_window, -1, SDL_RENDERER_SOFTWARE);
		if (!_renderer) {
			printf("cannot draw in the window: %s\n", SDL_GetError());
			return false;
		}
		SDL_RenderSetLogicalSize(_renderer, kWidth, kHeight);        // (mouse positions in events come in the 320x200 of the game)
		_texture = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, kWidth, kHeight);
		if (!_texture) {
			printf("cannot make the screen texture: %s\n", SDL_GetError());
			return false;
		}
		SDL_ShowCursor(SDL_DISABLE);                                 // (the game draws its own pointer)
		return true;
	}

	/** The music and effects: mono 16 bit at 44.1 kHz, pushed from the one game thread in pieces of 50 ms whenever the queue runs low. */
	bool openAudio() {
		SDL_AudioSpec want, have;
		SDL_zero(want);
		want.freq = 44100;
		want.format = AUDIO_S16SYS;
		want.channels = 1;
		want.samples = 1024;
		_audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
		if (_audio == 0) {
			printf("no sound: %s\n", SDL_GetError());
			return false;
		}
		if (have.freq != 44100 || have.format != AUDIO_S16SYS || have.channels != 1) {
			SDL_CloseAudioDevice(_audio);
			_audio = 0;
			printf("no sound: the device does not take 44.1 kHz mono 16 bit\n");
			return false;
		}
		_pcm.assign(kPiece, 0);
		SDL_PauseAudioDevice(_audio, 0);
		return true;
	}

	void shutdown() {
		if (_audio) {
			SDL_CloseAudioDevice(_audio);
			_audio = 0;
		}
		if (_texture)
			SDL_DestroyTexture(_texture);
		if (_renderer)
			SDL_DestroyRenderer(_renderer);
		if (_window)
			SDL_DestroyWindow(_window);
		_texture = NULL;
		_renderer = NULL;
		_window = NULL;
		SDL_Quit();
	}

	bool quit() const { return _quit; }

	/** The game's own loop when nothing waits for the player: every event is a click, a move or a key of the interface. */
	void run() {
		while (!_quit && !_ui->quitRequested()) {
			SDL_Event ev;
			if (SDL_WaitEventTimeout(&ev, kTick))
				topLevel(ev);
			keepGoing();
		}
	}

	// ---- what the game waits for (a conversation, "click to go on", a puzzle)
	virtual bool setReleaseEvents(bool on) {
		_release = on;
		return true;
	}
	virtual bool setTextEvents(bool on) {
		_text = on;
		if (on)
			SDL_StartTextInput();
		return true;
	}
	virtual Xanth::InputEvent wait() { return wait(0xFFFFFFFFu); }
	virtual Xanth::InputEvent wait(unsigned ms) {
		const Uint32 deadline = ms == 0xFFFFFFFFu ? 0 : SDL_GetTicks() + ms;
		present();
		while (!_quit) {
			SDL_Event ev;
			if (SDL_WaitEventTimeout(&ev, kTick)) {
				Xanth::InputEvent e;
				if (translate(ev, e)) {
					keepGoing();
					return e;
				}
			}
			tick();
			if (deadline && (Sint32)(SDL_GetTicks() - deadline) >= 0) {
				Xanth::InputEvent e;
				e.type = Xanth::InputEvent::Timeout;
				return e;
			}
		}
		Xanth::InputEvent e;
		e.type = Xanth::InputEvent::Quit;
		return e;
	}

private:
	static const int kTick = 20;                       // ms between the updates of the animations, the sound and the window
	static const unsigned kPiece = 2205;               // 50 ms of sound
	static const int kPieces = 4;                      // how much sound is kept queued

	static Uint32 envMs(const char *name) {
		const char *v = getenv(name);
		return v ? (Uint32)atoi(v) : 0;
	}

	/** The window position in the 320x200 of the game. */
	static void gamePoint(int x, int y, int &gx, int &gy) {
		gx = x < 0 ? 0 : x >= kWidth ? kWidth - 1 : x;
		gy = y < 0 ? 0 : y >= kHeight ? kHeight - 1 : y;
	}

	/** Keys as the game numbers them: ASCII (capital letters), Escape 0x1B, Enter 0x0D, the arrows and F-keys as the PC BIOS gave them (0x100 + scan code). 0 for a key the game does not use. */
	int keyCode(const SDL_KeyboardEvent &k) const {
		switch (k.keysym.sym) {
		case SDLK_UP: return 0x148;
		case SDLK_DOWN: return 0x150;
		case SDLK_LEFT: return 0x14B;
		case SDLK_RIGHT: return 0x14D;
		case SDLK_RETURN:
		case SDLK_KP_ENTER: return 0x0D;
		case SDLK_ESCAPE: return 0x1B;
		case SDLK_TAB: return (k.keysym.mod & KMOD_SHIFT) ? 0x10F : 0x09;
		case SDLK_BACKSPACE: return 0x08;
		case SDLK_SPACE: return 0x20;
		case SDLK_HOME: return 0x147;
		case SDLK_PAGEUP: return 0x149;
		case SDLK_END: return 0x14F;
		case SDLK_PAGEDOWN: return 0x151;
		default: break;
		}
		if (k.keysym.sym == SDLK_c && (k.keysym.mod & KMOD_CTRL))
			return 0x03;
		if (k.keysym.sym == SDLK_d && (k.keysym.mod & KMOD_ALT))
			return 0x120;                                // (Alt+D: the Delete button of the file dialog)
		if (k.keysym.sym >= SDLK_F1 && k.keysym.sym <= SDLK_F10)
			return 0x13B + (int)(k.keysym.sym - SDLK_F1);
		if (k.keysym.sym >= 0x20 && k.keysym.sym < 0x7F)
			return toupper((int)k.keysym.sym);
		return 0;
	}

	/** The keys that are the frontend's own; true if the event was one. */
	bool own(const SDL_Event &ev) {
		if (ev.type != SDL_KEYDOWN)
			return false;
		if (ev.key.keysym.sym == SDLK_F11 || (ev.key.keysym.sym == SDLK_RETURN && (ev.key.keysym.mod & KMOD_ALT))) {
			const bool full = (SDL_GetWindowFlags(_window) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0;
			SDL_SetWindowFullscreen(_window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
			return true;
		}
		if (ev.key.keysym.sym == SDLK_F12) {
			char name[32];
			snprintf(name, sizeof(name), "xanth_%03d.ppm", ++_shots);
			Legend::Surface shown;
			_display->render(shown);
			printf("%s %s\n", shown.savePpm(name) ? "wrote" : "cannot write", name);
			return true;
		}
		return false;
	}

	/** An SDL event as the thing the game waits for; false for the events the game does not care about. */
	bool translate(const SDL_Event &ev, Xanth::InputEvent &e) {
		if (own(ev))
			return false;
		switch (ev.type) {
		case SDL_QUIT:
			_quit = true;
			e.type = Xanth::InputEvent::Quit;
			return true;
		case SDL_WINDOWEVENT:
			if (ev.window.event == SDL_WINDOWEVENT_EXPOSED || ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
				present();
			return false;
		case SDL_MOUSEMOTION:
			e.type = Xanth::InputEvent::Move;
			gamePoint(ev.motion.x, ev.motion.y, e.x, e.y);
			_display->setMouse(e.x, e.y);
			return true;
		case SDL_MOUSEBUTTONDOWN:
			if (ev.button.button != SDL_BUTTON_LEFT && ev.button.button != SDL_BUTTON_RIGHT)
				return false;
			e.type = Xanth::InputEvent::Click;
			e.key = buttonsHeld();
			gamePoint(ev.button.x, ev.button.y, e.x, e.y);
			_display->setMouse(e.x, e.y);
			return true;
		case SDL_MOUSEBUTTONUP:
			if (ev.button.button != SDL_BUTTON_LEFT || !_release)
				return false;
			e.type = Xanth::InputEvent::Release;
			gamePoint(ev.button.x, ev.button.y, e.x, e.y);
			return true;
		case SDL_TEXTINPUT:
			if (!_text || (unsigned char)ev.text.text[0] < 0x20 || (unsigned char)ev.text.text[0] >= 0x7F)
				return false;
			e.type = Xanth::InputEvent::Key;
			e.key = (unsigned char)ev.text.text[0];
			return true;
		case SDL_KEYDOWN: {
			const int k = keyCode(ev.key);
			if (!k || (_text && k >= 0x20 && k < 0x7F && !(ev.key.keysym.mod & KMOD_ALT)))
				return false;                            // (typing a line: the characters come as text)
			e.type = Xanth::InputEvent::Key;
			e.key = k;
			return true;
		}
		default:
			return false;
		}
	}

	/** The mouse buttons held as the game counts them: 1 left, 2 right. */
	static int buttonsHeld() {
		const Uint32 b = SDL_GetMouseState(NULL, NULL);
		return ((b & SDL_BUTTON_LMASK) ? 1 : 0) | ((b & SDL_BUTTON_RMASK) ? 2 : 0);
	}

	void topLevel(const SDL_Event &ev) {
		if (own(ev))
			return;
		int x, y;
		switch (ev.type) {
		case SDL_QUIT:
			_quit = true;
			break;
		case SDL_WINDOWEVENT:
			if (ev.window.event == SDL_WINDOWEVENT_EXPOSED || ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)
				present();
			break;
		case SDL_MOUSEMOTION:
			gamePoint(ev.motion.x, ev.motion.y, x, y);
			_display->setMouse(x, y);
			_ui->move(x, y);
			break;
		case SDL_MOUSEBUTTONDOWN:
			if (ev.button.button != SDL_BUTTON_LEFT)
				break;
			gamePoint(ev.button.x, ev.button.y, x, y);
			if (ev.button.clicks >= 2)
				_ui->doubleClick(x, y);
			else
				_ui->click(x, y);
			present();
			break;
		case SDL_KEYDOWN: {
			const int k = keyCode(ev.key);
			if (k) {
				_ui->key(k);
				present();
			}
			break;
		}
		default:
			break;
		}
	}

	/** A moving mouse never leaves the event queue empty, so the wait for an event would not time out and the time would not go on (the speech and the music would stutter):
	    whoever handles an event lets the time go on from here, as often as the timeout would. */
	void keepGoing() {
		if (SDL_GetTicks() - _lastTick >= (Uint32)kTick)
			tick();
	}

	/** Time passes: the animations move on, the sound is topped up and the window shows the screen. */
	void tick() {
		const Uint32 now = SDL_GetTicks();
		if (_shotAt && now >= _shotAt) {
			_shotAt = 0;
			SDL_Event f12;
			SDL_zero(f12);
			f12.type = SDL_KEYDOWN;
			f12.key.keysym.sym = SDLK_F12;
			SDL_PushEvent(&f12);
		}
		if (_quitAt && now >= _quitAt) {
			_quitAt = 0;
			SDL_Event q;
			SDL_zero(q);
			q.type = SDL_QUIT;
			SDL_PushEvent(&q);
		}
		if (_lastTick)
			_display->advance((unsigned)(now - _lastTick));
		_lastTick = now;
		if (_audio)
			while (SDL_GetQueuedAudioSize(_audio) < kPieces * kPiece * 2) {
				_display->mixAudio(&_pcm[0], kPiece);
				SDL_QueueAudio(_audio, &_pcm[0], kPiece * 2);
			}
		present();
	}

	void present() {
		Legend::Surface shown;
		_display->render(shown);
		shown.toRgb(&_rgb[0]);
		SDL_UpdateTexture(_texture, NULL, &_rgb[0], kWidth * 3);
		SDL_RenderClear(_renderer);
		SDL_RenderCopy(_renderer, _texture, NULL, NULL);
		SDL_RenderPresent(_renderer);
	}

	SDL_Window *_window;
	SDL_Renderer *_renderer;
	SDL_Texture *_texture;
	SDL_AudioDeviceID _audio;
	Xanth::Display *_display;
	Xanth::Interface *_ui;
	Uint32 _lastTick;
	bool _release, _quit, _text;
	int _shots;
	Uint32 _shotAt, _quitAt;                           // (the times of the smoke test's F12 and window close, 0: not asked for)
	std::vector<unsigned char> _rgb;
	std::vector<int16_t> _pcm;
};

} // namespace

int main(int argc, char **argv) {
	if (argc < 2) {
		printf("usage: xanth_sdl <game folder>\n");
		return 2;
	}
	Common::GameFiles gf;
	Common::Bytes dat, str;
	if (!gf.setFolder(argv[1]) || !gf.load("OBJECT.DAT", dat) || !gf.load("XANTHSTR.DAT", str)) {
		printf("cannot read the game files in %s\n", argv[1]);
		return 1;
	}
	Xanth::ObjectNames names;
	Legend::MessageFile messages;
	if (!names.load(dat) || !messages.load(str)) {
		printf("cannot load OBJECT.DAT / XANTHSTR.DAT\n");
		return 1;
	}
	Xanth::Display display(gf);
	if (!display.init()) {
		printf("cannot load the interface pictures and fonts\n");
		return 1;
	}
	Xanth::Game game(display, messages, names);
	display.attach(&game);
	game.newGame();
	Xanth::Interface ui(game, display);
	ui.setSaveFiles(&gf);

	int scale = getenv("XANTH_SCALE") ? atoi(getenv("XANTH_SCALE")) : 3;
	if (scale < 1 || scale > 8)
		scale = 3;
	App app;
	if (!app.open(scale, &display, &ui))
		return 1;
	display.setInput(&app);
	if (!getenv("XANTH_NOMUSIC") && app.openAudio())
		display.enableMusic(true);                       // (the AdLib arrangements of the logo, the flames and the credits)
	if (display.voiceAvailable())
		game.state.v.voice_on = 1;                       // (the speech of the CD, when XANTH_01.VOC is there)

	if (!getenv("XANTH_NOINTRO"))
		game.showCutscene(0);                            // show_intro: the Legend logo, the copyright, the flames with the demons' story and the credits (a key or click skips what is on)
	ui.startUp();
	app.run();
	return 0;
}
