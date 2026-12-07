/* The AdLib arrangements of the music of the Legend games: a standard MIDI file whose channels 0..8 are the nine FM voices of an OPL2.
 *
 * What the original's sound driver (XANTH.EXE, the routines that call the OPL write routine sub_1002A) does with the file, as far as the tunes use it:
 *   - meta event 0x7F `00 00 3F 00 01 <voice> <28 bytes>` defines the instrument of a voice: the 13 fields of the modulator (key scale level, multiplier, feedback,
 *     attack, sustain level, sustained envelope, decay, release, total level, tremolo, vibrato, key scale rate, connection), the same 13 for the carrier (its feedback
 *     and connection are not used) and the wave select of both. Events `7F 00 00 3F 00 02 00` (melodic mode) and `.. 03 01` (pitch bend range) open every file.
 *   - a note on (velocity > 0) sets the volume of the voice to the velocity (0..127), writes the pitch and keys it on; a note off (or velocity 0) keys it off if it is the
 *     note that sounds. Channel pressure (0xD0) sets the volume of the voice: the files fade with it. The volume scales the total level of the carrier (and of the
 *     modulator when the two operators are added): level = (volume * (63 - total level) + 64) / 128.
 *   - note numbers are an octave above the usual MIDI ones (note 69 sounds 880 Hz); the files only use the middle of the pitch bend range, which is not implemented.
 */
#ifndef LEGEND_ADLIBMUSIC_H
#define LEGEND_ADLIBMUSIC_H

#include <vector>

#include "common/types.h"
#include "legend/opl2.h"

namespace Legend {

class AdlibMusic {
public:
	AdlibMusic();

	/** Parses the standard MIDI file of an AdLib arrangement; false if it is not one. */
	bool load(const Common::Bytes &smf);
	bool loaded() const { return !_events.empty(); }
	/** Starts the loaded tune from its beginning (`loop`: again and again); `volume` is the master volume of the original (0..127). */
	void start(bool loop, int volume = 127);
	/** The volume the player sets (0..1), on top of the one the tune is started with. */
	void setMasterVolume(double v) { _master = v < 0 ? 0 : v > 1 ? 1 : v; }
	/** Stops at once. */
	void stop();
	/** True while the tune plays (and while its last notes fade out). */
	bool playing() const { return _playing; }
	/** Renders `n` mono samples at 44100 Hz (silence when nothing plays); the music's own time is the number of samples rendered. */
	void render(int16_t *out, unsigned n);
	/** The time since the start in milliseconds (counted over the samples rendered). */
	unsigned positionMs() const { return (unsigned)(_samples * 1000u / Opl2::Rate); }
	/** The length of the tune in seconds (at the tempo changes it contains). */
	double lengthSeconds() const;

private:
	struct Instrument {
		byte op[2][13];
		byte ws[2];
	};
	enum Kind { kNoteOn, kNoteOff, kPressure, kInstrument, kTempo, kEnd };
	struct Event {
		uint32 tick;
		byte kind, chan, a, b;
		uint32 arg;                    // the instrument number (kInstrument) or the microseconds per beat (kTempo)
	};

	void reg(int r, int v) { _opl.write((unsigned)r, (uint8_t)v); }
	void setTimbre(int v);
	void setLevel(int v);
	void keyOff(int v);
	void handle(const Event &e);
	void restart();

	std::vector<Event> _events;
	std::vector<Instrument> _instruments;
	uint32 _division;
	Opl2 _opl;
	// playing
	bool _playing, _loop, _ended;
	size_t _next;
	double _tickPos, _ticksPerSample;
	uint32 _samples, _tail;
	double _gain, _master;
	// the nine voices
	int _inst[9], _vol[9], _note[9];
	bool _keyOn[9];
	int _block[9], _fnum[9];
};

} // namespace Legend

#endif
