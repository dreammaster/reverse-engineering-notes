#include "wasteland1/sound.h"

namespace wl {
namespace {

constexpr uint32_t kSound = 0x39200;   // the driver's segment (linear)
constexpr uint16_t current = 0x18C, firstVoice = 0x18E, notes = 0x190, effects = 0x192, envelopeLengths = 0x1DB,
                   lock = 0x1EF, voicesLeft = 0x1F0, voiceSize = 0x1F1;
constexpr uint16_t stride = 0x2E;

// fields of a voice record (all words)
namespace voice {
constexpr uint16_t timer = 0x00, stream = 0x02, pitch = 0x04, slide = 0x06, tone = 0x08, gate = 0x0A, gateStep = 0x0C,
                   tempo = 0x0E, release = 0x10, transpose = 0x12, envelope = 0x14, envelopeAt = 0x16, envelopeWait = 0x18,
                   waveform = 0x1A, phase = 0x1C, rate = 0x1E, depth = 0x20, period = 0x22;
}

struct Segment {
	Machine &m;
	uint8_t &b(uint16_t at) { return m.mem[kSound + at]; }
	uint16_t w(uint16_t at) { return uint16_t(b(at) | (b(uint16_t(at + 1)) << 8)); }
	void set(uint16_t at, uint16_t v) { b(at) = uint8_t(v), b(uint16_t(at + 1)) = uint8_t(v >> 8); }
	void add(uint16_t at, uint16_t v) { set(at, uint16_t(w(at) + v)); }
};

// 1CD52: reads the voice's program up to the next note or the end
void runProgram(Segment s, uint16_t v) {
	uint16_t at = s.w(uint16_t(v + voice::stream));
	if (at == 0) return;
	s.set(current, v);
	for (;;) {
		uint8_t code = s.b(at++);
		if (code == 0xFD) {   // further commands are for another voice
			v = uint16_t(s.w(at) + s.w(firstVoice));
			at = uint16_t(at + 2);
		} else if (code == 0xFE) {   // jump, a limited number of times when the counter is not zero
			const uint16_t counter = uint16_t(s.b(at++) + v);
			const uint16_t to = s.w(at);
			at = uint16_t(at + 2);
			if (s.w(counter) != 0) {
				s.add(counter, 0xFFFF);
				if (s.w(counter) == 0) continue;
			}
			at = to;
		} else if (code == 0xFF) {   // set a field of the voice; field 0 (the timer) ends the step
			const uint8_t field = s.b(at++);
			s.set(uint16_t(v + field), s.w(at));
			at = uint16_t(at + 2);
			if (field == 0) break;
		} else {   // notes: length in the low five bits, voice in the high three, then the pitch (bit 7: more follow)
			for (;;) {
				const uint16_t target = uint16_t((code >> 5) * s.b(voiceSize) + s.w(firstVoice));
				uint8_t tempo = s.b(uint16_t(v + voice::tempo));
				if (tempo == 0) tempo = 1;
				const uint16_t length = uint16_t(tempo * s.b(uint16_t((code & 0x1F) + envelopeLengths)));
				s.set(target, length);
				s.set(v, length);
				s.set(uint16_t(target + voice::envelopeAt), 0);
				s.set(uint16_t(target + voice::envelopeWait), 1);
				const uint8_t note = s.b(at);
				uint16_t pitch = uint16_t((note & 0x7F) + s.w(uint16_t(target + voice::transpose)));
				uint8_t octave = 0;
				while (pitch >= 12) pitch = uint16_t(pitch - 12), ++octave;
				const uint16_t divisor = s.w(uint16_t(pitch * 2 + s.w(notes)));
				const uint16_t value = octave < 16 ? uint16_t(divisor >> octave) : 0;
				s.set(uint16_t(target + voice::pitch), value);
				s.set(uint16_t(target + voice::tone), value);
				++at;
				if (!(note & 0x80)) break;
				code = s.b(at++);
			}
			break;
		}
	}
	if (s.w(v) == 0) at = 0;   // the program is over
	v = s.w(current);
	s.set(uint16_t(v + voice::stream), at);
}

// 1CCC9: one voice, one interrupt
void stepVoice(Segment s, uint16_t v) {
	if (s.w(v) == 0) return;
	auto f = [v](uint16_t field) { return uint16_t(v + field); };
	s.add(f(voice::gate), s.w(f(voice::gateStep)));
	s.add(f(voice::pitch), s.w(f(voice::slide)));
	// vibrato: a waveform table sampled at `phase`
	uint16_t vibrato = 0;
	uint16_t phase = uint16_t(s.w(f(voice::phase)) + s.w(f(voice::rate)));
	if (phase != 0) {
		if (phase >= s.w(f(voice::period))) phase = uint16_t(phase - s.w(f(voice::period)));
		s.set(f(voice::phase), phase);
		const uint16_t at = uint16_t(uint16_t(int16_t(phase) >> 4) + s.w(f(voice::waveform)));
		const int32_t product = int32_t(int16_t(uint16_t(s.b(at) << 8))) * int16_t(s.w(f(voice::depth)));
		vibrato = uint16_t(uint32_t(product) >> 16);
	}
	s.set(f(voice::tone), uint16_t(vibrato + s.w(f(voice::pitch))));
	if (s.w(v) == s.w(f(voice::release))) {
		s.set(f(voice::envelopeAt), 0x10);
		s.set(f(voice::envelopeWait), 1);
	}
	s.add(v, 0xFFFF);
	if (s.w(v) == 0) runProgram(s, v);
	// envelope: pairs of (gate step, duration); duration FFFFh sets the gate itself
	if (s.w(f(voice::envelopeWait)) == 0) return;
	s.add(f(voice::envelopeWait), 0xFFFF);
	if (s.w(f(voice::envelopeWait)) != 0) return;
	for (;;) {
		const uint16_t at = uint16_t(s.w(f(voice::envelope)) + s.w(f(voice::envelopeAt)));
		const uint16_t value = s.w(at), duration = s.w(uint16_t(at + 2));
		s.add(f(voice::envelopeAt), 4);
		if (duration == 0xFFFF) {
			s.set(f(voice::gate), value);
			continue;
		}
		s.set(f(voice::gateStep), value);
		s.set(f(voice::envelopeWait), duration);
		return;
	}
}

} // namespace

void queueSound(Machine &m, uint16_t effect) {
	Segment s{m};
	uint16_t entry = uint16_t(effect * 8), v = 0;
	s.b(lock) = 1;   // keeps the interrupt out
	for (s.b(voicesLeft) = 4; s.b(voicesLeft) != 0; --s.b(voicesLeft), v = uint16_t(v + stride), entry = uint16_t(entry + 2)) {
		const uint16_t program = s.w(uint16_t(entry + effects));
		if (program == 0) continue;
		for (int i = 0x2C; i >= 0; i -= 2) s.set(uint16_t(v + i), 0);
		s.set(uint16_t(v + voice::stream), program);
		s.set(v, 1);
	}
	s.b(lock) = 0;
}

SpeakerState soundTick(Machine &m) {
	Segment s{m};
	s.set(notes, 0x174);
	s.set(firstVoice, 0);
	uint16_t v = 0;
	for (s.b(voicesLeft) = 4; s.b(voicesLeft) != 0; --s.b(voicesLeft), v = uint16_t(v + stride)) stepVoice(s, v);
	v = 0;
	for (s.b(voicesLeft) = 4;; v = uint16_t(v + stride)) {
		if (s.w(v) != 0 && s.w(uint16_t(v + voice::gate)) != 0) break;
		if (--s.b(voicesLeft) == 0) break;
	}
	return {s.w(uint16_t(v + voice::tone)), s.b(uint16_t(v + voice::gate))};
}

} // namespace wl
