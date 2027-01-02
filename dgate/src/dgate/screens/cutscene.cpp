#include "dgate/screens/cutscene.h"

#include "legend/flic.h"

namespace DGate {

enum { kFramePicture = 0x2800, kLeft = 28, kTop = 7, kFilmWidth = 264, kFilmHeight = 122, kTextFont = 10, kPartSize = 3, kFrameTime = 70 };
enum : uint32 { kProgramData = 0x80000, kTimes = 0x9762A };

void CutsceneScreen::run(uint32 address, int count, uint32 sounds) {
	static const Box kTextArea = {kLeft, 134, 291, 192}, kTextWindow = {27, 133, 292, 193};
	const std::vector<int> parts = programNumbers(address, count * kPartSize), times = programNumbers(kTimes, 4);
	if (parts.size() < (size_t)(count * kPartSize) || times.size() < 4)
		return;
	const auto string = [&](int value) { return (uint32)value >= 0xF0000000 ? texts().message((uint32)value) : programText(kProgramData + (uint32)value); };
	open();
	setBusy(true);
	if (!isVga())                        // there the pointer stays where it is
		moveMouse(kWidth / 2, kHeight / 2);
	Picture picture;
	if (load(kFramePicture, picture))
		_screen.draw(picture, 0, 0);
	else
		return close();
	Common::Bytes data;
	Legend::FlicPlayer film;
	std::string name;
	int frame = 0;
	bool over = false;
	for (int i = 0; i < count && !over && !leaving(); i++) {
		const std::string wanted = string(parts[(size_t)(i * kPartSize)]), text = string(parts[(size_t)(i * kPartSize + 2)]);
		const int last = parts[(size_t)(i * kPartSize + 1)];
		if (wanted != name) {
			name = wanted;
			fadeOut();
			if (!_main._files.load(name, data) || !film.load(data) || film.width() != kWidth || film.height() != kHeight || !film.nextFrame())
				break;
			frame = 1;
			showFrame(film.pixels());
			_screen.fill(kTextArea, Screen::kBoxColor);
			// 16-31 are the colors of the frame and the text
			memcpy(_screen.palette(), film.palette(), 768);
			memcpy(_screen.palette() + 16 * 3, picture.palette + 16 * 3, 16 * 3);
			fadeIn();
		}
		if (!text.empty()) {
			_screen.fill(kTextArea, Screen::kBoxColor);
			Legend::TextWindow &window = textWindow(kTextWindow, kTextFont, Screen::kLight);
			window.setMargins(font(kTextFont).xCenter(), font(kTextFont).yCenter());
			window.print(_screen.surface(), text);
			_screen.touch();
		}
		int time = kFrameTime;
		for (size_t k = 0; k < times.size(); k += 2) {
			if (programText(kProgramData + (uint32)times[k]) == name)
				time = times[k + 1];
		}
		if (frame == 1)
			soundsOf(sounds, name, frame);
		// a key or a click: on to the next part
		bool skipped = false;
		while (frame < last && !leaving()) {
			const uint32 end = this->time() + (uint32)time;
			if (!film.nextFrame()) {
				over = true;
				break;
			}
			if (!skipped) {
				while (!leaving() && (int32)(this->time() - end) < 0) {
					if (isInterrupted()) {
						for (const Event &e : _main._events)
							over = over || (e.type == Event::kKey && e.key == kKeyEscape);
						if (over)
							break;
						forgetInput();
						_main.stopSound(-1);
						skipped = true;
					}
					pass();
				}
				if (over)
					break;
				showFrame(film.pixels());
				soundsOf(sounds, name, frame + 1);
			}
			frame++;
		}
		if (!skipped && !over)
			waitForInput();
	}
	_main.stopSound(-1);
	forgetInput();
	close(scene().redrawAfterCutscene != 0);
	scene().redrawAfterCutscene = 1;
}

void CutsceneScreen::showFrame(const byte *pixels) {
	byte *to = _screen.surface().pixels() + kTop * kWidth + kLeft;
	for (int y = 0; y < kFilmHeight; y++)
		memcpy(to + y * kWidth, pixels + y * kWidth, kFilmWidth);
	_screen.touch();
}

void CutsceneScreen::sound(int id, int volume, int times) {
	_main.playSound(id, times, 0);
	if (volume)
		_main.setSoundVolume(id, volume);
}

void CutsceneScreen::play(const Cue *cues, size_t count, int frame) {
	for (size_t i = 0; i < count; i++) {
		const Cue &cue = cues[i];
		if (cue.frame != frame)
			continue;
		if (cue.what == kSound) {
			sound(cue.id, cue.volume);
			continue;
		}
		if (!_main._sound.voices)
			continue;
		if (cue.what == kLine)
			sound(cue.id);
		else {
			while (cue.what == kAwaitLine && _main.isSoundPlaying(cue.id) && !isInterrupted() && !leaving())
				pass();
			_main.stopSound(cue.id);
		}
	}
}

void CutsceneScreen::fight(int frame) {
	enum { kFire = 2555, kBlow = 2556, kFirstCry = 2550, kCries = 5, kQuieter = 140 };
	static const uint8 kCryFrames[] = {14, 22, 33, 39, 43, 48, 58, 72, 81, 87, 91}, kBlowFrames[] = {97, 114, 128, 148, 158, 166, 175};
	const int volume = 127 - (frame - kQuieter) * 13 / 4;
	if (frame == 1)
		sound(kFire, 0, 0);
	for (uint8 f : kCryFrames) {
		if (f == frame)
			sound(kFirstCry + _main._random.next(kCries));
	}
	for (uint8 f : kBlowFrames) {
		if (f == frame)
			sound(kBlow, frame >= kQuieter ? volume : 0);
	}
	if (frame >= kQuieter)
		_main.setSoundVolume(kFire, volume);
}

void CutsceneScreen::soundsOf(uint32 function, const std::string &film, int frame) {
	static const Cue kTrian[] = {{54, kSound, 2562, 0}, {66, kSound, 2505, 30}, {137, kSound, 2564, 40}, {171, kSound, 2564, 40}, {197, kSound, 2505, 30}};
	static const Cue kZifnab[] = {{15, kSound, 2505, 0}, {240, kSound, 2561, 50}, {245, kLine, 1540, 0}, {441, kLine, 1541, 0}, {658, kAwaitLine, 1541, 0}, {677, kLine, 1542, 0}, {908, kLine, 1543, 0},
		{989, kLine, 1542, 0}, {1060, kLine, 1544, 0}, {1080, kStopLine, 1542, 0}, {1100, kLine, 1545, 0}, {1122, kAwaitLine, 1545, 0}, {1123, kLine, 1546, 0}, {1200, kLine, 1547, 0},
		{1560, kAwaitLine, 1547, 0}, {1985, kLine, 1548, 0}, {2206, kAwaitLine, 1548, 0}, {2302, kLine, 1549, 0}, {2541, kAwaitLine, 1549, 0}, {2730, kSound, 2560, 50}, {2857, kLine, 1550, 0},
		{3000, kAwaitLine, 1550, 0}, {3108, kSound, 2562, 0}, {3138, kSound, 2563, 0}};
	static const Cue kKleitus[] = {{13, kSound, 2556, 0}, {40, kSound, 2562, 0}, {45, kSound, 2563, 64}, {54, kSound, 2577, 0}, {97, kSound, 2556, 0}, {109, kSound, 2556, 0}, {121, kSound, 2556, 0},
		{163, kSound, 2562, 0}, {168, kSound, 2563, 64}, {174, kSound, 2577, 0}, {302, kSound, 2556, 0}, {332, kSound, 2556, 0}, {351, kSound, 2556, 0}, {366, kSound, 2563, 32}, {389, kSound, 2562, 0},
		{394, kSound, 2563, 64}, {401, kSound, 2577, 0}, {415, kSound, 2579, 0}, {450, kSound, 2579, 0}, {578, kSound, 2563, 0}, {588, kSound, 2578, 0}, {662, kSound, 2562, 0}, {707, kSound, 2556, 0},
		{715, kSound, 2556, 0}, {800, kSound, 2556, 0}, {805, kSound, 2562, 0}, {812, kSound, 2563, 64}, {877, kSound, 2563, 0}, {888, kSound, 2578, 0}, {901, kSound, 2563, 0}, {910, kSound, 2578, 0},
		{919, kSound, 2578, 0}, {922, kSound, 2563, 0}, {931, kSound, 2578, 0}, {937, kSound, 2563, 0}, {947, kSound, 2578, 0}, {952, kSound, 2563, 0}, {962, kSound, 2578, 0}, {975, kSound, 2563, 0},
		{988, kSound, 2575, 0}, {990, kSound, 2578, 0}};
	static const Cue kKleitusDead[] = {{72, kSound, 2562, 0}, {94, kSound, 2580, 0}};
	enum { kDragon = 2528 };
	switch (function) {
	case 0x2C29F:
		fight(frame);
		break;
	case 0x2E211:
		play(kTrian, ARRAYSIZE(kTrian), frame);
		break;
	case 0x39D64:
		if (!_main.isSoundPlaying(kDragon))
			sound(kDragon, 30, 0);
		play(kZifnab, ARRAYSIZE(kZifnab), frame);
		break;
	case 0x441F3:
		if (film == "KLEI_FIN.FLI")
			play(kKleitus, ARRAYSIZE(kKleitus), frame);
		else if (film == "KLEIDEAD.FLI")
			play(kKleitusDead, ARRAYSIZE(kKleitusDead), frame);
		break;
	default:
		break;
	}
}

} // namespace DGate
