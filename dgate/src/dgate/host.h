/* What the game needs from the computer it runs on. The front ends (frontend/) implement it; in ScummVM it is OSystem. */
#ifndef DGATE_HOST_H
#define DGATE_HOST_H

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

	// Sound; ids as in DGATE001.VOC. Without sound nothing plays
	virtual void playSound(int id, bool loop) { (void)id; (void)loop; }
	/** -1: all */
	virtual void stopSound(int id) { (void)id; }
	virtual bool isSoundPlaying(int id) { (void)id; return false; }
	/** 0 .. 127, reached after `time` ms */
	virtual void setSoundVolume(int id, int volume, int time) { (void)id; (void)volume; (void)time; }
	/** -1: silence */
	virtual void playMusic(int tune) { (void)tune; }
	virtual void setMusicVolume(int volume, int time) { (void)volume; (void)time; }
	virtual bool isMusicPlaying() { return true; }
};

} // namespace DGate

#endif
