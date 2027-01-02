#include "dgate/screens/video.h"

#include <algorithm>

#include "dgate/datafiles.h"
#include "legend/flic.h"

namespace DGate {

enum { kFirstLarge = 100, kFirstOther = 200, kCueSize = 16, kTop = 103, kFastestSlow = 7, kFramesPerSecond = 10, kLastLevel = 63 };
/** In the VGA version the videos are FLI files that fill the screen, and have two speeds. */
enum { kFastFlic = 71, kSlowFlic = 100 };
/** The lists of cues. */
enum : uint32 { kIntro1 = 0x99188, kIntro2 = 0x99228, kIntro3 = 0x99278, kIntro4 = 0x992F8, kIntro5 = 0x99348, kIntro6 = 0x993C8, kIntro7 = 0x99428,
	kFlight1 = 0x994A8, kFlight2 = 0x994F8, kEnd1 = 0x995E8, kEnd2 = 0x99658, kEnd3 = 0x99698, kEnd4 = 0x997E8, kEnd5 = 0x99978 };
enum : uint32 { kProgramData = 0x80000, kEpilogue = 0x999B8, kCredits = 0x999C4 };
enum { kAmbience = 2500, kCreditLines = 136, kIntroMusic = 46, kEndMusic = 2, kCreditFont = 13, kFirstStory = 0x2801, kFirstStoryVoice = 1194, kFirstEpilogueVoice = 1197 };

VideoScreen::~VideoScreen() {
	if (_begun) {
		showPointer(true);
		_main._shownPicture = -2;
		_main.unloadPictures();
	}
}

void VideoScreen::begin() {
	if (!_begun)
		showPointer(false);
	_begun = true;
	_main.stopAnimations();
	clear();
}

void VideoScreen::clear() {
	memset(_colors, 0, sizeof(_colors));
	showPalette(0, 1);
	_screen.fill(Screen::kWhole, 0);
}

void VideoScreen::showPalette(int level, int of) {
	byte *p = _screen.palette();
	for (int i = 0; i < 768; i++)
		p[i] = (byte)(_colors[i] * level / of);
	_screen.showPalette();
}

/** The original sets colors when the screen starts anew, 60 times a second, and that is what makes its fades slow. */
void VideoScreen::waitForRetrace() {
	// three of them take 50 ms
	const uint32 now = time(), start = now - now % 50;
	for (uint32 i = 1;; i++) {
		const uint32 next = start + (i * 50 + 2) / 3;
		if (next > now)
			return waitUntil(next);
	}
}

void VideoScreen::fade(bool in, int step) {
	enum { kLevels = 64 };
	for (int i = 0; i <= kLevels && !leaving(); i += step) {
		showPalette(in ? i : kLevels - i, kLevels);
		waitForRetrace();
	}
}

void VideoScreen::fadeWithFrames() {
	enum { kStep = 4 };
	if (!_fade.step)
		return;
	showPalette(_fade.level, kLastLevel);
	_fade.level += _fade.step * kStep;
	if (_fade.level < 0 || _fade.level > kLastLevel) {
		_fade.level = _fade.level < 0 ? 0 : (int)kLastLevel;
		_fade.step = 0;
	}
}

void VideoScreen::stopSounds() {
	_main.playMusic(-1, 0);
	_main.stopSound(-1);
}

bool VideoScreen::wait(int ms) {
	const uint32 end = time() + (uint32)ms;
	while (!leaving() && (int32)(time() - end) < 0) {
		if (isInterrupted())
			return false;
		pass();
	}
	return !leaving();
}

/** One cue at most is taken for each frame, so those for the same one come one after the other. */
void VideoScreen::play(uint32 address, int count) {
	enum { kOpen = 2, kOpenOther = 3, kColors = 4, kFadeIn = 5, kFadeOut = 6, kFadeOutSlowly = 7, kFadeInWithFrames = 8, kFadeOutWithFrames = 9, kMusic = 11, kNoMusic = 12, kSound = 13, kVolume = 14,
		kSilence = 15, kPause = 16 };
	if (isInterrupted() || leaving())
		return;
	const std::string bytes = programBytes(address, count * kCueSize);
	const auto number = [&](int cue, int at) { return (int)(int16)((byte)bytes[(size_t)(cue * kCueSize + at)] | (byte)bytes[(size_t)(cue * kCueSize + at + 1)] << 8); };
	if (bytes.size() < (size_t)(count * kCueSize))
		return;
	Q3File video;
	Legend::FlicPlayer flic;
	byte flicColors[768];
	Common::Bytes picture;
	bool open = false, setColors = false;
	int slower = 1, period = 0, frame = 0;
	uint32 due = 0;
	_fade.step = 0;
	for (int i = 0; i < count && !isInterrupted() && !leaving();) {
		if (open) {
			if (isVga() ? !flic.nextFrame() : !video.decode((size_t)frame, picture))
				break;
			// a new palette in the file is seen from the next time the colors are set
			if (isVga() && memcmp(flicColors, flic.palette(), sizeof(flicColors))) {
				memcpy(flicColors, flic.palette(), sizeof(flicColors));
				memcpy(_colors, flicColors, sizeof(_colors));
			}
			fadeWithFrames();
			if ((int32)(due - time()) > 0)
				waitUntil(due);
			if (setColors)
				showPalette(1, 1);
			setColors = false;
			if (isVga())
				memcpy(_screen.surface().pixels(), flic.pixels(), kWidth * kHeight);
			else
				memcpy(_screen.surface().pixels() + kTop * Screen::kWidth, &picture[0], picture.size());
			_screen.touch();
			due = time() + (uint32)period;
			fadeWithFrames();
			if (++frame >= (isVga() ? flic.frameCount() : (int)video.frameCount()))
				break;
			// always seen, also if the next cues follow at once
			pass();
		}
		const Cue cue = {number(i, 0), number(i, 2), number(i, 4), number(i, 6), number(i, 8)};
		if (frame < cue.frame / slower)
			continue;
		i++;
		switch (cue.what) {
		case kOpen:
		case kOpenOther: {
			if (isVga()) {
				Common::Bytes data;
				if (!_main._files.load(dataFileName(cue.id, "Q"), data) || !flic.load(data) || flic.width() != kWidth || flic.height() != kHeight) {
					clear();
					return;
				}
				// its first frame has the colors; it is decoded again with the others
				flic.nextFrame();
				memcpy(flicColors, flic.palette(), sizeof(flicColors));
				memcpy(_colors, flicColors, sizeof(_colors));
				flic.load(data);
				slower = 1;
				period = flic.frameDelay() == kFastFlic ? kFastFlic : kSlowFlic;
			} else {
				// there are two of some, the second is shorter
				const int first = cue.what == kOpen ? kFirstLarge : kFirstOther, second = kFirstLarge + kFirstOther - first;
				Common::Bytes data;
				if (!(_main._files.load(dataFileName(first + cue.id, "Q"), data) || _main._files.load(dataFileName(second + cue.id, "Q"), data)) || !video.load(data) || video.width() != Screen::kWidth
						|| video.height() > Screen::kHeight - kTop) {
					clear();
					return;
				}
				const int fps = video.framesPerSecond();
				slower = fps == 5 || fps == kFastestSlow ? 2 : 1;
				period = 1000 / (slower == 2 ? fps : (int)kFramesPerSecond);
				memcpy(_colors, video.palette(), sizeof(_colors));
				picture.assign((size_t)(video.width() * video.height()), 0);
			}
			frame = 0;
			open = true;
			break;
		}
		case kColors:
			setColors = true;
			break;
		case kFadeIn:
			_fade.step = 0;
			fade(true, 4);
			break;
		case kFadeOut:
			_fade.step = 0;
			fade(false, 4);
			memset(_colors, 0, sizeof(_colors));
			break;
		case kFadeOutSlowly:
			_fade.step = 0;
			fade(false, 1);
			memset(_colors, 0, sizeof(_colors));
			break;
		case kFadeInWithFrames:
			_fade.level = 0;
			_fade.step = 1;
			break;
		case kFadeOutWithFrames:
			_fade.level = kLastLevel;
			_fade.step = -1;
			break;
		case kMusic:
			_main.playMusic(cue.id, 0);
			break;
		case kNoMusic:
			_main.playMusic(-1, 0);
			break;
		case kSound:
			_main.playSound(cue.id, cue.times, 0);
			_main.setSoundVolume(cue.id, cue.volume);
			break;
		case kVolume:
			_main.setSoundVolume(cue.id, cue.volume);
			break;
		case kSilence:
			_main.stopSound(cue.id);
			break;
		case kPause:
			waitUntil(time() + (uint32)cue.id);
			break;
		default:
			break;
		}
	}
	if (_fade.step) {
		_fade.step = -1;
		while (_fade.step && !leaving()) {
			fadeWithFrames();
			waitUntil(time() + 50);
		}
	} else
		fade(false, 4);
	clear();
}

void VideoScreen::playIntro() {
	begin();
	_main.playSound(kAmbience, 0, 0);
	_main.setSoundVolume(kAmbience, 0);
	play(kIntro1, 10);
	play(kIntro2, 5);
	play(kIntro3, 8);
	play(kIntro4, 5);
	play(kIntro5, 8);
	play(kIntro6, 6);
	play(kIntro7, 8);
	stopSounds();
	if (!isInterrupted())
		showCredits(false);
	if (!isInterrupted()) {
		static const int kTimes[] = {21000, 20000, 21000}, kHow[] = {1, 0, -1};
		for (int i = 0; i < 3; i++)
			showStory(kFirstStory + i, kFirstStoryVoice + i, kTimes[i], kHow[i]);
	}
	forgetInput();
}

void VideoScreen::playFlight() {
	begin();
	play(kFlight1, 5);
	play(kFlight2, 15);
	_main.stopSound(-1);
	forgetInput();
}

void VideoScreen::playEnding() {
	begin();
	play(kEnd1, 7);
	play(kEnd2, 4);
	play(kEnd3, 21);
	play(kEnd4, 25);
	stopSounds();
	forgetInput();
	showEpilogue();
	showCredits(true);
	forgetInput();
	begin();
	play(kEnd5, 4);
	stopSounds();
}

void VideoScreen::speakUntilRead(int voice) {
	_main.speakUntilRead(voice);
}

void VideoScreen::showStory(int number, int voice, int ms, int how) {
	Picture picture;
	if (isInterrupted() || leaving() || !load(number, picture))
		return;
	_screen.draw(picture, 0, 0);
	if (how > 0) {
		memcpy(_colors, picture.palette, sizeof(_colors));
		fade(true, 4);
	}
	if (_main.hasVoice(voice)) {
		if (how > 0)
			wait(1000);
		speakUntilRead(voice);
		ms = 1000;
	}
	wait(ms);
	// Escape skips everything, other keys this picture
	const bool next = isInterrupted() && !_main._events.empty() && _main._events.front().type == Event::kKey && _main._events.front().key != kKeyEscape;
	if (next)
		_main._events.pop_front();
	if (how < 0 || isInterrupted())
		clear();
}

void VideoScreen::setWhite(int level) {
	for (int i = 0; i < 3; i++)
		_screen.palette()[Screen::kWhite * 3 + i] = (byte)level;
	_screen.showPalette();
	waitForRetrace();
}

void VideoScreen::showEpilogue() {
	enum { kTexts = 3 };
	const int left = isVga() ? 32 : 64, right = _screen.width() - 1 - left;
	_main.playMusic(kIntroMusic, 0);
	const std::vector<int> texts = programNumbers(kEpilogue, kTexts);
	for (size_t i = 0; i < texts.size() && !leaving(); i++) {
		clear();
		const std::string text = programText(kProgramData + (uint32)texts[i]);
		const Legend::Font &f = font(kCreditFont);
		const int height = _main.textHeight(f, text, right - left), top = (_screen.height() - 1 - height) / 2;
		Legend::TextWindow window;
		window.setup(left, top, right, top + height, &f, Screen::kWhite, -1);
		window.setMargins(f.xCenter(), f.yCenter());
		window.print(_screen.surface(), text);
		_screen.touch();
		for (int level = 0; level <= kLastLevel && !leaving(); level++)
			setWhite(level);
		const int voice = kFirstEpilogueVoice + (int)i;
		int ms = 30000;
		if (_main.hasVoice(voice)) {
			speakUntilRead(voice);
			waitForRelease();
			forgetInput();
			ms = 1000;
		}
		for (int pause = 0; pause < 2; pause++) {
			if (!wait(ms))
				forgetInput();
			if (pause)
				break;
			for (int level = kLastLevel; level >= 0 && !leaving(); level--)
				setWhite(level);
			clear();
			ms = 1000;
		}
	}
}

/** A picture with the lines that follow it, next to it; each line fades in. */
void VideoScreen::showCredits(bool atEnd) {
	enum { kPicture = 0, kLine = 2, kPair = 3, kNumber = 2, kEntry = 6, kIndent = 16, kGap = 20 };
	clear();
	_main.playMusic(atEnd ? kEndMusic : kIntroMusic, 0);
	const std::string table = programBytes(kCredits, kCreditLines * kEntry);
	const Legend::Font &f = font(kCreditFont);
	const int middle = _screen.width() / 2, unit = 2 * f.xCenter();
	const auto kind = [&](int i) { return (int)(byte)table[(size_t)(i * kEntry)] | (byte)table[(size_t)(i * kEntry + 1)] << 8; };
	const auto value = [&](int i) {
		const byte *p = (const byte *)&table[(size_t)(i * kEntry + kNumber)];
		return (uint32)p[0] | (uint32)p[1] << 8 | (uint32)p[2] << 16 | (uint32)p[3] << 24;
	};
	const auto text = [&](int i) { return programText(kProgramData + value(i)); };
	const auto width = [&](const std::string &s) { return Screen::textWidth(f, s, false); };
	int x = 0, y = 0;
	for (int i = 0; i < kCreditLines && !isInterrupted() && !leaving(); i++) {
		if (kind(i) < kLine) {
			int widest = 0, lines = 0, w = 0;
			for (int j = i + 1; j < kCreditLines && kind(j) >= kLine; j++) {
				if (kind(j) == kLine) {
					w = width(text(j));
					lines += 2;
				} else if (kind(j) == kPair) {
					w = width(text(j)) + kIndent;
					lines++;
					if (text(j).find(':') != std::string::npos && w + kGap <= middle)
						w += kGap;
				}
				widest = std::max(widest, w);
			}
			if (i > 0) {
				waitUntil(time() + 2000);
				clear();
			}
			if (isInterrupted())
				break;
			Picture picture;
			if (!load((int)value(i), picture))
				return;
			x = middle;
			y = (_screen.height() - f.lineHeight() * lines) / 2;
			const int top = (_screen.height() - picture.height) / 2;
			if (kind(i) == kPicture) {
				x = std::max(x, (int)picture.width);
				_screen.draw(picture, x - picture.width, top);
				x += unit;
			} else {
				if (x - unit < picture.width)
					x = _screen.width() - picture.width - unit;
				_screen.draw(picture, x + unit, top);
				x -= widest;
			}
			memcpy(_colors, picture.palette, sizeof(_colors));
			fade(true, 4);
			setWhite(0);
			continue;
		}
		if (kind(i) != kLine && kind(i) != kPair)
			continue;
		std::string left = text(i), right;
		int leftX = x, rightX = 0;
		if (kind(i) == kLine)
			y += f.lineHeight();
		else {
			leftX += kIndent;
			const size_t colon = left.find(':');
			if (colon != std::string::npos) {
				right = left.substr(colon + 1);
				left.erase(colon);
				rightX = (x < middle ? middle : _screen.width()) - width(right);
			}
		}
		const auto draw = [&](int color) {
			_screen.drawText(f, leftX, y, left, color);
			if (!right.empty())
				_screen.drawText(f, rightX, y, right, color);
		};
		draw(Screen::kWhite);
		for (int level = 0; level <= kLastLevel && !leaving(); level += atEnd ? 1 : 2)
			setWhite(level);
		draw(Screen::kLight);
		setWhite(0);
		y += f.lineHeight();
	}
	if (!isInterrupted())
		waitUntil(time() + 2000);
	clear();
	if (!isInterrupted())
		waitUntil(time() + 3000);
}

} // namespace DGate
