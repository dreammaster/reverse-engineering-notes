/* What the game needs from the computer it runs on. The front ends (frontend/) implement it; in ScummVM it is OSystem. */
#ifndef DGATE_HOST_H
#define DGATE_HOST_H

#include <vector>

#include "common/types.h"

namespace DGate {

class Screen;

/** The codes of keys that aren't characters: 0x100 + scan code, as in the original. */
enum Key {
	kKeyEscape = 27, kKeyEnter = 13, kKeyF1 = 0x13B, kKeyF5 = 0x13F, kKeyF10 = 0x144, kKeyHome = 0x147, kKeyUp = 0x148, kKeyPageUp = 0x149, kKeyLeft = 0x14B,
	kKeyRight = 0x14D, kKeyEnd = 0x14F, kKeyDown = 0x150, kKeyPageDown = 0x151, kKeyInsert = 0x152, kKeyDelete = 0x153, kKeyAltX = 0x12D
};

struct Event {
	enum Type { kNone, kKey, kMove, kPress, kRelease, kQuit };
	enum Button { kLeft = 1, kRight = 2 };
	Type type;
	int key;
	int x, y;                        // of all but kKey
	int button;
	Event(Type t = kNone, int k = 0) : type(t), key(k), x(0), y(0), button(0) {}
	Event(Type t, int px, int py, int b = 0) : type(t), key(0), x(px), y(py), button(b) {}
};

/** A pointer of 16 x 16 pixels: where a bit of `mask` is 0 the pixel is black or, with a bit of `image`, white. */
struct Pointer {
	uint16 mask[16], image[16];
	int x, y;                        // the pixel that points
};

class Host {
public:
	virtual ~Host() {}
	/** Milliseconds since some moment. */
	virtual uint32 time() = 0;
	/** Lets time pass. Never longer than ms, so that it looks alive. */
	virtual void sleep(uint32 ms) = 0;
	/** The next thing the player has done; kNone if there isn't any. */
	virtual Event nextEvent() = 0;
	/** Shows the screen; pointer: null for none. */
	virtual void show(const Screen &screen, const Pointer *pointer) = 0;

	/** Moves the pointer, as if the player had done it. */
	virtual void movePointer(int x, int y) { (void)x; (void)y; }

	// Savegames: the numbers are those in the names of the files, 0 .. kMaxSaves - 1
	enum { kMaxSaves = 256 };
	/** Those there are, the newest first. */
	virtual std::vector<int> saves() { return std::vector<int>(); }
	virtual bool readSave(int number, Common::Bytes &data) { (void)number; (void)data; return false; }
	virtual bool writeSave(int number, const Common::Bytes &data) { (void)number; (void)data; return false; }
	virtual void deleteSave(int number) { (void)number; }

	// Sound; ids as in DGATE001.VOC. Without sound nothing plays
	virtual void playSound(int id, bool loop) { (void)id; (void)loop; }
	/** -1: all */
	virtual void stopSound(int id) { (void)id; }
	virtual bool isSoundPlaying(int id) { (void)id; return false; }
	/** 0 .. 127; a sound starts with 100. */
	virtual void setSoundVolume(int id, int volume) { (void)id; (void)volume; }
	/** A line of speech; false if there won't be any. A new one ends the one before. */
	virtual bool playVoice(int id) { (void)id; return false; }
	virtual void stopVoice() {}
	virtual bool isVoicePlaying() { return false; }
	/** The voice pauses. */
	virtual bool isVoiceSilent() { return false; }
	virtual bool hasVoice(int id) { (void)id; return false; }
	/** The one that plays goes on, another one fades out. -1: silence */
	virtual void playMusic(int tune) { (void)tune; }
	virtual void setMusicVolume(int volume) { (void)volume; }
	enum Output { kMusic, kSounds, kVoices };
	/** Whether there is a device for it. */
	virtual bool canPlay(Output what) { (void)what; return false; }
	virtual bool isMusicPlaying() { return true; }
};

} // namespace DGate

#endif
