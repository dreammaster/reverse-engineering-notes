/* An XMIDI sequencer (the Miles Sound System's music files): turns one tune into timed short MIDI messages for a General MIDI synthesizer.
 *
 * An XMIDI file is an IFF: FORM XDIR (the directory), then CAT XMID holding one FORM XMID per tune; the EVNT chunk of a tune holds the events. Differences from a standard MIDI file:
 * delays are runs of bytes below 0x80 added up (in intervals of 1/120 s at the default tempo), a note on carries its length as a variable-length number after the velocity (there are
 * no note offs), and controllers 110..120 are XMIDI's own (116 = FOR loop with a count (0: forever), 117 = NEXT (from 64 on: the next round; below: break out), the rest are channel locks and the like, which a GM synthesizer does not get).
 */
#ifndef LEGEND_XMIDI_H
#define LEGEND_XMIDI_H

#include <functional>
#include <vector>

#include "common/types.h"

namespace Legend {

class XmidiPlayer {
public:
	XmidiPlayer();
	/** Takes the events of tune `number` (0-based) of an XMIDI file; false if there is none. */
	bool load(const Common::Bytes &xmidi, int number = 0);
	/** Where the short messages go: status | data1 << 8 | data2 << 16. */
	void setSink(const std::function<void(uint32)> &sink) { _sink = sink; }
	void start();
	/** Stops at once (notes off). */
	void stop();
	bool playing() const { return _playing; }
	/** The volume of the whole tune, 0..127 (it scales the channel volume controllers). */
	void setVolume(int v);
	/** Runs the tune for `seconds`. */
	void advance(double seconds);

private:
	struct Loop {
		size_t pos;
		int count;
	};
	struct Off {
		double at;
		byte chan, note;
	};
	void send(uint32 msg) {
		if (_sink)
			_sink(msg);
	}
	void step();
	void silence();
	void readDelay();

	std::function<void(uint32)> _sink;
	Common::Bytes _evnt;
	size_t _pos;
	bool _playing;
	double _now, _nextTime, _tempoUs;
	int _volume;
	std::vector<Loop> _loops;
	std::vector<Off> _offs;
	byte _chanVol[16];
	bool _chanUsed[16];
};

} // namespace Legend

#endif
