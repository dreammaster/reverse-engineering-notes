/* An OPL2 (YM3812, the AdLib chip) emulation: nine two-operator FM channels with the envelope, tremolo, vibrato, key scaling, wave selection and the
 * rhythm section, producing mono 16-bit samples at 44100 Hz. Written for the music of the Legend games (the sequencer is in adlibmusic.h).
 *
 * The operators are computed in floating point from the register values (the phase steps and the envelope rates are derived when a register is written),
 * which is accurate enough to hear the original instruments; it is not a bit-exact copy of the chip. */
#ifndef LEGEND_OPL2_H
#define LEGEND_OPL2_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

namespace Legend {

static const double Opl2Pi = 3.14159265358979323846;

class Opl2 {
public:
	static const int Rate = 44100;                       // output sample rate (the chip's own 49716 Hz is converted by computing the phase steps for this rate)

	Opl2() : gain_(9000.0) { reset(); }

	/** the level of the output (the sum of the channels times this is clipped to 16 bits) */
	void setGain(double gain) { gain_ = gain; }

	void reset() {
		double gain = gain_;
		memset(this, 0, sizeof *this);
		gain_ = gain;
		for (int i = 0; i < 18; i++) {
			op_[i].att = 96;
			op_[i].state = kOff;
		}
	}

	/** a write of the data port for the register `reg` */
	void write(unsigned reg, uint8_t v) {
		reg &= 0xFF;
		regs_[reg] = v;
		if (reg == 0x01) {
			waveEnable_ = (v & 0x20) != 0;
		} else if (reg == 0x02) {
			t1_ = v;
		} else if (reg == 0x03) {
			t2_ = v;
		} else if (reg == 0x04) {
			if (v & 0x80) {
				status_ = 0;
				return;
			}
			t1Mask_ = (v & 0x40) != 0;
			t2Mask_ = (v & 0x20) != 0;
			bool s1 = (v & 1) != 0, s2 = (v & 2) != 0;
			if (s1 && !t1Run_)
				t1Due_ = clock_ + (256 - t1_) * 80.0;
			if (s2 && !t2Run_)
				t2Due_ = clock_ + (256 - t2_) * 320.0;
			t1Run_ = s1;
			t2Run_ = s2;
		} else if (reg == 0x08) {
			noteSel_ = (v & 0x40) != 0;
			updateAll();
		} else if (reg >= 0x20 && reg <= 0x35) {
			int o = slot(reg - 0x20);
			if (o >= 0) {
				Op &p = op_[o];
				p.am = (v & 0x80) != 0;
				p.vib = (v & 0x40) != 0;
				p.egt = (v & 0x20) != 0;
				p.ksr = (v & 0x10) != 0;
				p.mult = v & 15;
				update(o / 2);
			}
		} else if (reg >= 0x40 && reg <= 0x55) {
			int o = slot(reg - 0x40);
			if (o >= 0) {
				op_[o].ksl = v >> 6;
				op_[o].tl = v & 63;
				update(o / 2);
			}
		} else if (reg >= 0x60 && reg <= 0x75) {
			int o = slot(reg - 0x60);
			if (o >= 0) {
				op_[o].ar = v >> 4;
				op_[o].dr = v & 15;
				update(o / 2);
			}
		} else if (reg >= 0x80 && reg <= 0x95) {
			int o = slot(reg - 0x80);
			if (o >= 0) {
				op_[o].sl = v >> 4;
				op_[o].rr = v & 15;
				update(o / 2);
			}
		} else if (reg >= 0xA0 && reg <= 0xA8) {
			ch_[reg - 0xA0].fnum = (uint16_t)((ch_[reg - 0xA0].fnum & 0x300) | v);
			update(reg - 0xA0);
		} else if (reg >= 0xB0 && reg <= 0xB8) {
			int c = reg - 0xB0;
			ch_[c].fnum = (uint16_t)((ch_[c].fnum & 0xFF) | ((v & 3) << 8));
			ch_[c].block = (v >> 2) & 7;
			bool on = (v & 0x20) != 0;
			if (on != ch_[c].keyOn) {
				ch_[c].keyOn = on;
				if (!(rhythm_ && c >= 6)) {
					keyOp(2 * c, on);
					keyOp(2 * c + 1, on);
				}
			}
			update(c);
		} else if (reg == 0xBD) {
			amDepth_ = (v & 0x80) != 0;
			vibDepth_ = (v & 0x40) != 0;
			bool r = (v & 0x20) != 0;
			if (r != rhythm_) {
				rhythm_ = r;
				for (int c = 6; c < 9; c++) {              // the channels change their meaning: everything sounding on them stops
					keyOp(2 * c, false);
					keyOp(2 * c + 1, false);
				}
			}
			if (rhythm_) {
				keyOp(2 * 6, (v & 0x10) != 0);          // bass drum: both operators of channel 6
				keyOp(2 * 6 + 1, (v & 0x10) != 0);
				keyOp(2 * 7, (v & 0x01) != 0);          // hi-hat: operator 1 of channel 7
				keyOp(2 * 7 + 1, (v & 0x08) != 0);      // snare drum: operator 2 of channel 7
				keyOp(2 * 8, (v & 0x04) != 0);          // tom-tom: operator 1 of channel 8
				keyOp(2 * 8 + 1, (v & 0x02) != 0);      // top cymbal: operator 2 of channel 8
			}
		} else if (reg >= 0xC0 && reg <= 0xC8) {
			ch_[reg - 0xC0].fb = (v >> 1) & 7;
			ch_[reg - 0xC0].cnt = v & 1;
		} else if (reg >= 0xE0 && reg <= 0xF5) {
			int o = slot(reg - 0xE0);
			if (o >= 0)
				op_[o].ws = v & 3;
		}
	}

	/** the status port: the timer overflow flags (the timers run on a clock that advances with the port accesses, like the real chip's 3.3 microsecond access time) */
	uint8_t status() {
		advance(3.3);
		if (t1Run_ && clock_ >= t1Due_) {
			t1Due_ += (256 - t1_) * 80.0;
			if (!t1Mask_)
				status_ |= 0xC0;
		}
		if (t2Run_ && clock_ >= t2Due_) {
			t2Due_ += (256 - t2_) * 320.0;
			if (!t2Mask_)
				status_ |= 0xA0;
		}
		return status_;
	}
	void advance(double us) { clock_ += us; }

	int activeOps() const {
		int n = 0;
		for (int i = 0; i < 18; i++)
			n += op_[i].state != kOff;
		return n;
	}
	/** `n` mono samples */
	void generate(int16_t *out, int n) {
		for (int i = 0; i < n; i++)
			out[i] = sample();
	}

private:
	enum { kOff, kAtt, kDec, kSus, kRel };
	struct Op {
		bool am, vib, egt, ksr;
		uint8_t mult, ksl, tl, ar, dr, sl, rr, ws;
		int state;
		double phase, att, out1, out2;
		// derived
		double phaseInc, attK, decStep, relStep, slDb, levelDb;
	};
	struct Chan {
		uint16_t fnum;
		uint8_t block, fb, cnt;
		bool keyOn;
	};

	static int slot(unsigned off) {
		if (off > 0x15 || (off & 7) > 5)
			return -1;
		int group = (int)off / 8, idx = (int)off % 8;
		return 2 * (group * 3 + idx % 3) + idx / 3;          // operator index = 2 * channel + (0 modulator, 1 carrier)
	}

	void keyOp(int o, bool on) {
		Op &p = op_[o];
		if (on) {
			p.phase = 0;
			if (p.ar == 15) {
				p.att = 0;
				p.state = kDec;
			} else {
				p.state = kAtt;
			}
		} else if (p.state != kOff) {
			p.state = kRel;
		}
	}

	static double stepFor(double seconds) { return seconds <= 0 ? 0 : 96.0 / (seconds * Rate); }

	/** the values derived from the registers of a channel's two operators */
	void update(int c) {
		if (c < 0 || c > 8)
			return;
		static const double kMultTab[16] = {0.5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 12, 12, 15, 15};
		static const double kKslRom[16] = {0, 12, 15, 16.875, 18, 19.125, 19.875, 20.625, 21, 21.75, 22.125, 22.5, 22.875, 23.25, 23.625, 24};
		static const double kKslMul[4] = {0, 1, 0.5, 2};
		const Chan &ch = ch_[c];
		double freq = ch.fnum * 49716.0 / (double)(1 << (20 - ch.block));
		int ksrVal = ch.block * 2 + ((ch.fnum >> (noteSel_ ? 8 : 9)) & 1);
		double kslDb = kKslRom[ch.fnum >> 6] - 3.0 * (7 - ch.block);
		if (kslDb < 0)
			kslDb = 0;
		for (int k = 0; k < 2; k++) {
			Op &p = op_[2 * c + k];
			p.phaseInc = freq * kMultTab[p.mult] / Rate;
			double rof = p.ksr ? ksrVal : (ksrVal >> 2);
			p.levelDb = p.tl * 0.75 + kslDb * kKslMul[p.ksl];
			p.slDb = p.sl == 15 ? 93.0 : p.sl * 3.0;
			if (p.ar == 0) {
				p.attK = 0;
			} else if (p.ar >= 15) {
				p.attK = 1;
			} else {
				double t = 2.82624 / pow(2.0, p.ar + rof / 4.0 - 1);          // seconds for the whole attack
				p.attK = 1 - exp(-5.26 / (t * Rate));
			}
			p.decStep = p.dr == 0 ? 0 : stepFor(39.28 / pow(2.0, p.dr + rof / 4.0 - 1));
			p.relStep = p.rr == 0 ? 0 : stepFor(39.28 / pow(2.0, p.rr + rof / 4.0 - 1));
		}
	}
	void updateAll() {
		for (int c = 0; c < 9; c++)
			update(c);
	}

	/** one sample of an operator; `mod` is the phase modulation in cycles; `fixedPhase` >= 0: the phase of another operator (drums) */
	double opSample(int o, double mod, double lfoAm, double lfoVib, double noise, bool useNoise) {
		Op &p = op_[o];
		switch (p.state) {
		case kAtt:
			p.att -= p.att * p.attK + (p.attK > 0 ? 0.0005 : 0);
			if (p.att <= 0.05) {
				p.att = 0;
				p.state = kDec;
			}
			break;
		case kDec:
			p.att += p.decStep;
			if (p.att >= p.slDb) {
				p.att = p.slDb;
				p.state = kSus;
			}
			break;
		case kSus:
			if (!p.egt) {
				p.att += p.relStep;
				if (p.att >= 96) {
					p.att = 96;
					p.state = kOff;
				}
			}
			break;
		case kRel:
			p.att += p.relStep;
			if (p.att >= 96) {
				p.att = 96;
				p.state = kOff;
			}
			break;
		default:
			break;
		}
		p.phase += p.phaseInc * (p.vib ? lfoVib : 1.0);
		p.phase -= floor(p.phase);
		if (p.state == kOff)
			return 0;
		double db = p.att + p.levelDb + (p.am ? lfoAm : 0.0);
		if (db >= 96)
			return 0;
		double amp = exp(-db * 0.1151292546);
		if (useNoise)
			return noise * amp;
		double x = p.phase + mod;
		x -= floor(x);
		double s = sin(2 * Opl2Pi * x), w;
		switch (waveEnable_ ? p.ws : 0) {
		case 1: w = s > 0 ? s : 0; break;
		case 2: w = fabs(s); break;
		case 3: w = fmod(x, 0.5) < 0.25 ? fabs(s) : 0; break;
		default: w = s; break;
		}
		return w * amp;
	}

	int16_t sample() {
		// the low frequency oscillators: tremolo 3.7 Hz (1 / 4.8 dB), vibrato 6.4 Hz (7 / 14 cents)
		lfoT_ += 1.0 / Rate;
		double tri = fabs(2.0 * (lfoT_ * 3.7 - floor(lfoT_ * 3.7 + 0.5)));
		double lfoAm = tri * (amDepth_ ? 4.8 : 1.0);
		double lfoVib = pow(2.0, sin(2 * Opl2Pi * lfoT_ * 6.4) * (vibDepth_ ? 14.0 : 7.0) / 1200.0);
		noiseState_ = noiseState_ * 1103515245u + 12345u;
		double noise = (noiseState_ & 0x10000) ? 1.0 : -1.0;
		static const double kFb[8] = {0, 1.0 / 32, 1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1.0, 2.0};
		double sum = 0;
		for (int c = 0; c < 9; c++) {
			if (rhythm_ && c >= 7) {
				if (c == 7) {
					sum += opSample(14, 0, lfoAm, lfoVib, noise, true) * 0.7;          // hi-hat
					sum += opSample(15, 0, lfoAm, lfoVib, noise * 0.9, true) * 1.0;      // snare
				} else {
					sum += opSample(16, 0, lfoAm, lfoVib, 0, false) * 1.0;             // tom-tom: the operator's own tone
					sum += opSample(17, 0, lfoAm, lfoVib, -noise, true) * 0.6;          // top cymbal
				}
				continue;
			}
			Op &m = op_[2 * c];
			double fb = (m.out1 + m.out2) * 0.5 * kFb[ch_[c].fb];
			double o0 = opSample(2 * c, fb, lfoAm, lfoVib, 0, false);
			m.out2 = m.out1;
			m.out1 = o0;
			if (ch_[c].cnt == 0) {
				sum += opSample(2 * c + 1, o0 * 2.0, lfoAm, lfoVib, 0, false);
			} else {
				sum += o0 + opSample(2 * c + 1, 0, lfoAm, lfoVib, 0, false);
			}
		}
		double v = sum * gain_;
		if (v > 32767)
			v = 32767;
		if (v < -32768)
			v = -32768;
		return (int16_t)v;
	}

	uint8_t regs_[256];
	Op op_[18];
	Chan ch_[9];
	bool waveEnable_, noteSel_, amDepth_, vibDepth_, rhythm_;
	uint8_t t1_, t2_, status_;
	bool t1Mask_, t2Mask_, t1Run_, t2Run_;
	double clock_, t1Due_, t2Due_, lfoT_;
	double gain_;
	uint32_t noiseState_;
};

} // namespace Legend

#endif
