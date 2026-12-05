/* AdLib / OPL2 emulation, the sequencer timer and the audio output (see sound.h). */
#include "sound.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#endif

#include "host.h"
#include "cpu86.h"

namespace GW {

intptr_t callIndirectImpl(intptr_t fp, const intptr_t *args, int nargs);   // (rt.h; not included here: its FAR / memset clash with windows.h)

static const double kPi = 3.14159265358979323846;
static const int kRate = 44100;                    // output sample rate (the chip's own 49716 Hz is converted by computing the phase steps for this rate)

/* ------------------------------------------------------------------ OPL2 */
class Opl2 {
public:
	Opl2() { reset(); }

	void reset() {
		memset(this, 0, sizeof *this);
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
	void dump() const {
		for (int c = 0; c < 9; c++)
			if (ch_[c].keyOn)
				fprintf(stderr, "[opl] ch%d fnum %u block %d on; mod st%d att %.1f lvl %.1f inc %.5f | car st%d att %.1f lvl %.1f inc %.5f cnt %d%c", c, ch_[c].fnum, ch_[c].block, op_[2 * c].state, op_[2 * c].att, op_[2 * c].levelDb, op_[2 * c].phaseInc,
				        op_[2 * c + 1].state, op_[2 * c + 1].att, op_[2 * c + 1].levelDb, op_[2 * c + 1].phaseInc, ch_[c].cnt, 10);
		for (int c = 0; c < 3; c++) {
			int off = (c / 3) * 8 + c % 3;
			fprintf(stderr, "[opl] ch%d regs mod 20:%02x 40:%02x 60:%02x 80:%02x e0:%02x car 20:%02x 40:%02x 60:%02x 80:%02x e0:%02x c0:%02x%c", c, regs_[0x20 + off], regs_[0x40 + off], regs_[0x60 + off], regs_[0x80 + off], regs_[0xE0 + off],
			        regs_[0x23 + off], regs_[0x43 + off], regs_[0x63 + off], regs_[0x83 + off], regs_[0xE3 + off], regs_[0xC0 + c], 10);
		}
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

	static double stepFor(double seconds) { return seconds <= 0 ? 0 : 96.0 / (seconds * kRate); }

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
			p.phaseInc = freq * kMultTab[p.mult] / kRate;
			double rof = p.ksr ? ksrVal : (ksrVal >> 2);
			p.levelDb = p.tl * 0.75 + kslDb * kKslMul[p.ksl];
			p.slDb = p.sl == 15 ? 93.0 : p.sl * 3.0;
			if (p.ar == 0) {
				p.attK = 0;
			} else if (p.ar >= 15) {
				p.attK = 1;
			} else {
				double t = 2.82624 / pow(2.0, p.ar + rof / 4.0 - 1);          // seconds for the whole attack
				p.attK = 1 - exp(-5.26 / (t * kRate));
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
		double s = sin(2 * kPi * x), w;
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
		lfoT_ += 1.0 / kRate;
		double tri = fabs(2.0 * (lfoT_ * 3.7 - floor(lfoT_ * 3.7 + 0.5)));
		double lfoAm = tri * (amDepth_ ? 4.8 : 1.0);
		double lfoVib = pow(2.0, sin(2 * kPi * lfoT_ * 6.4) * (vibDepth_ ? 14.0 : 7.0) / 1200.0);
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
		double v = sum * 9000.0;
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
	uint32_t noiseState_;
};

/* ------------------------------------------------------------------ state */
struct SoundState {
	bool enabled;
	bool decided;
	bool running;
	Opl2 opl;
	int regSelect;
	// the original's timer interrupt, as the host sees it
	bool timerActive;
	uint32_t reload;                  // PIT reload value (0 = 65536)
	uint16_t delay;                   // word_1CC12: sequencer ticks until the next step
	int busy;
	double lastTickUs;
	unsigned polls;
	// output
	std::vector<int16_t> wav;
	std::string wavPath;
	double renderedUs;
#ifdef _WIN32
	bool hasLock;
	CRITICAL_SECTION lock;
	HWAVEOUT device;
	WAVEHDR hdr[4];
	int16_t buf[4][2048];
	HANDLE thread;
	volatile bool stopThread;
#endif
};
static SoundState g_s;

/* the digitized effects (.RS files: the original plays them chunk by chunk through the PC speaker / Sound Blaster; the host converts the samples and mixes them in) */
static std::vector<int16_t> g_fx;
static size_t g_fxPos = 0;

/** n mono samples of the music and the effects (the caller holds the lock) */
static void mixOut(int16_t *out, int n) {
	g_s.opl.generate(out, n);
	for (int i = 0; i < n && g_fxPos < g_fx.size(); i++) {
		int v = out[i] + g_fx[g_fxPos++];
		out[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
	}
	if (g_fxPos >= g_fx.size()) {
		g_fx.clear();
		g_fxPos = 0;
	}
}

bool soundEnabled() {
	if (!g_s.decided) {
		g_s.decided = true;
		g_s.enabled = getenv("GW_SOUND") != 0 || getenv("GW_SOUNDWAV") != 0;
	}
	return g_s.enabled;
}
void setSoundEnabled(bool on) {
	g_s.decided = true;
	g_s.enabled = on;
}

static void lockSound() {
#ifdef _WIN32
	if (g_s.hasLock)
		EnterCriticalSection(&g_s.lock);
#endif
}
static void unlockSound() {
#ifdef _WIN32
	if (g_s.hasLock)
		LeaveCriticalSection(&g_s.lock);
#endif
}

bool soundIn(uint16_t port, uint8_t &value) {
	if (!soundEnabled() || (port != 0x388 && port != 0x389))
		return false;
	if (port == 0x388) {
		lockSound();
		value = g_s.opl.status();
		unlockSound();
	} else {
		value = 0xFF;
	}
	return true;
}

bool soundOut(uint16_t port, uint8_t value) {
	if (!soundEnabled() || (port != 0x388 && port != 0x389))
		return false;
	static const bool dbg = getenv("GW_SOUNDDBG") != 0;
	if (dbg)
		fprintf(stderr, "[opl] %s %02x (polls %u)%c", port == 0x388 ? "reg" : "val", (unsigned)value, (unsigned)g_s.polls, 10);
	lockSound();
	if (port == 0x388) {
		g_s.regSelect = value;
		g_s.opl.advance(3.3);
	} else {
		g_s.opl.write((unsigned)g_s.regSelect, value);
		g_s.opl.advance(23.0);
	}
	unlockSound();
	return true;
}

/* ------------------------------------------------------------------ time and output */
static double nowUs() {
	static const bool virt = getenv("GW_SOUNDWAV") != 0;
	if (virt)
		{
		static const double us = getenv("GW_SOUNDUS") ? atof(getenv("GW_SOUNDUS")) : 10.0;
		return (double)g_s.polls * us;               // virtual time for the WAV tests: 10 microseconds per host call (GW_SOUNDUS)
	}
#ifdef _WIN32
	static LARGE_INTEGER freq;
	if (!freq.QuadPart)
		QueryPerformanceFrequency(&freq);
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	return (double)t.QuadPart * 1e6 / (double)freq.QuadPart;
#else
	return (double)g_s.polls * 10.0;
#endif
}

#ifdef _WIN32
static DWORD WINAPI audioThread(LPVOID) {
	while (!g_s.stopThread) {
		for (int i = 0; i < 4 && !g_s.stopThread; i++) {
			while (!(g_s.hdr[i].dwFlags & WHDR_DONE) && !g_s.stopThread)
				Sleep(2);
			EnterCriticalSection(&g_s.lock);
			mixOut(g_s.buf[i], 2048);
			LeaveCriticalSection(&g_s.lock);
			g_s.hdr[i].dwFlags &= ~WHDR_DONE;
			waveOutWrite(g_s.device, &g_s.hdr[i], sizeof(WAVEHDR));
		}
	}
	return 0;
}
#endif

static void fxTest();
void soundStart() {
	if (!soundEnabled() || g_s.running)
		return;
	if (getenv("GW_SOUNDWAV")) {
		g_s.wavPath = getenv("GW_SOUNDWAV");
		g_s.running = true;
		g_s.renderedUs = 0;
		fxTest();
		return;
	}
#ifdef _WIN32
	InitializeCriticalSection(&g_s.lock);
	g_s.hasLock = true;
	WAVEFORMATEX fmt;
	memset(&fmt, 0, sizeof fmt);
	fmt.wFormatTag = WAVE_FORMAT_PCM;
	fmt.nChannels = 1;
	fmt.nSamplesPerSec = kRate;
	fmt.wBitsPerSample = 16;
	fmt.nBlockAlign = 2;
	fmt.nAvgBytesPerSec = kRate * 2;
	if (waveOutOpen(&g_s.device, WAVE_MAPPER, &fmt, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR) {
		fprintf(stderr, "[sound] no audio device\n");
		return;
	}
	memset(g_s.buf, 0, sizeof g_s.buf);
	for (int i = 0; i < 4; i++) {
		memset(&g_s.hdr[i], 0, sizeof(WAVEHDR));
		g_s.hdr[i].lpData = (LPSTR)g_s.buf[i];
		g_s.hdr[i].dwBufferLength = sizeof g_s.buf[i];
		waveOutPrepareHeader(g_s.device, &g_s.hdr[i], sizeof(WAVEHDR));
		g_s.hdr[i].dwFlags |= WHDR_DONE;
	}
	g_s.running = true;
	g_s.stopThread = false;
	g_s.thread = CreateThread(0, 0, audioThread, 0, 0, 0);
#endif
}

static void writeWav() {
	if (g_s.wavPath.empty())
		return;
	FILE *f = fopen(g_s.wavPath.c_str(), "wb");
	if (!f)
		return;
	uint32_t dataBytes = (uint32_t)g_s.wav.size() * 2, v32;
	uint16_t v16;
	fwrite("RIFF", 1, 4, f);
	v32 = 36 + dataBytes; fwrite(&v32, 4, 1, f);
	fwrite("WAVEfmt ", 1, 8, f);
	v32 = 16; fwrite(&v32, 4, 1, f);
	v16 = 1; fwrite(&v16, 2, 1, f);
	v16 = 1; fwrite(&v16, 2, 1, f);
	v32 = kRate; fwrite(&v32, 4, 1, f);
	v32 = kRate * 2; fwrite(&v32, 4, 1, f);
	v16 = 2; fwrite(&v16, 2, 1, f);
	v16 = 16; fwrite(&v16, 2, 1, f);
	fwrite("data", 1, 4, f);
	fwrite(&dataBytes, 4, 1, f);
	if (!g_s.wav.empty())
		fwrite(&g_s.wav[0], 2, g_s.wav.size(), f);
	fclose(f);
}

void soundStop() {
	if (!g_s.running)
		return;
	g_s.running = false;
	writeWav();
#ifdef _WIN32
	if (g_s.thread) {
		g_s.stopThread = true;
		WaitForSingleObject(g_s.thread, 500);
		g_s.thread = 0;
		waveOutReset(g_s.device);
		waveOutClose(g_s.device);
	}
#endif
}

/* ------------------------------------------------------------------ the timer interrupt */
/** one timer interrupt: seg020:00C4 as host code (the counter word_1CC12 counts interrupts; at 0 the sequencer's step runs and returns the number of ticks until the next) */
static void timerTick() {
	static int shown = 0;
	if (getenv("GW_SOUNDDBG") && shown++ < 20)
		fprintf(stderr, "[snd] tick delay %u%c", (unsigned)g_s.delay, 10);
	if (getenv("GW_SOUNDDBG") && shown == 3) {
		extern uint8_t g_mem[];
		const uint8_t *m = g_mem;
		fprintf(stderr, "[snd] hdr D2106:");
		for (int i = 0; i < 12; i++)
			fprintf(stderr, " %02x", m[0xD2106 + i]);
		for (int t = 0; t < 4; t++) {
			uint32_t fp = *(const uint32_t *)(m + 0xC7F20 + 0x628 + t * 4);
			uint32_t lin = ((fp >> 16) << 4) + (fp & 0xFFFF);
			if (fp) {          // a handle: the cell holds the pointer to the data
				uint32_t dp = *(const uint32_t *)(m + lin);
				lin = ((dp >> 16) << 4) + (dp & 0xFFFF);
			}
			fprintf(stderr, "%c[snd] track %d at %08x:", 10, t, fp);
			for (int i = 0; i < 16; i++)
				fprintf(stderr, " %02x", m[lin + i]);
		}
		fprintf(stderr, "%c", 10);
	}
	g_s.delay = (uint16_t)(g_s.delay - 1);
	if (g_s.delay != 0 || g_s.busy)
		return;
	g_s.busy = 1;
	for (int guard = 0; guard < 64; guard++) {
		intptr_t r = callIndirectImpl((intptr_t)((0x1E7Du << 16) | 4u), 0, 0);
		uint16_t ax = (uint16_t)r;
		static int seq = 0;
		if (getenv("GW_SOUNDDBG") && seq++ < 40)
			fprintf(stderr, "[snd] sequencer step -> %u%c", (unsigned)ax, 10);
		uint16_t bx = (uint16_t)(0 - g_s.delay);
		if (bx < ax) {
			g_s.delay = (uint16_t)(g_s.delay + ax);
			break;
		}
		g_s.delay = 0;
	}
	g_s.busy = 0;
}

void soundPoll(bool force) {
	if (!g_s.running)
		return;
	g_s.polls++;
	if (!force && getenv("GW_SOUNDWAV") == 0 && (g_s.polls & 31))
		return;
	double now = nowUs();
	if (getenv("GW_SOUNDDBG") && g_s.polls % 5000 == 0) {
		fprintf(stderr, "[opl] polls %u active ops %d%c", (unsigned)g_s.polls, g_s.opl.activeOps(), 10);
		g_s.opl.dump();
	}
	if (g_s.wavPath.size()) {
		// virtual time: render the samples of the interval into the WAV buffer
		int n = (int)((now - g_s.renderedUs) * kRate / 1e6);
		if (n > 0) {
			size_t at = g_s.wav.size();
			g_s.wav.resize(at + (size_t)n);
			mixOut(&g_s.wav[at], n);
			g_s.renderedUs += (double)n * 1e6 / kRate;
		}
	}
	if (!g_s.timerActive) {
		g_s.lastTickUs = now;
		return;
	}
	double period = 1e6 * (g_s.reload ? g_s.reload : 65536) / 1193182.0;
	int n = 0;
	while (g_s.lastTickUs + period <= now && n < 40) {
		g_s.lastTickUs += period;
		timerTick();
		n++;
	}
	if (g_s.lastTickUs + period <= now)
		g_s.lastTickUs = now;          // too far behind: drop the ticks
}

static bool dbgOn() {
	static const bool d = getenv("GW_SOUNDDBG") != 0;
	return d;
}
static intptr_t host_Sound_setTimerRate(const intptr_t *a, int) {
	if (dbgOn())
		fprintf(stderr, "[snd] setTimerRate %x%c", (unsigned)(a[0] & 0xFFFF), 10);
	g_s.reload = (uint32_t)(a[0] & 0xFFFF);
	return 0;
}
static intptr_t host_installTimer(const intptr_t *, int) {          // sub_1CC58: install the interrupt (the PIT is reloaded with 0: 18.2 Hz)
	if (dbgOn())
		fprintf(stderr, "[snd] install timer%c", 10);
	g_s.timerActive = true;
	g_s.reload = 0;                // (the delay counter keeps its value: the game set it before the interrupt is installed)
	g_s.busy = 0;
	g_s.lastTickUs = nowUs();
	return 0;
}
static intptr_t host_uninstallTimer(const intptr_t *, int) {        // sub_1CCA0
	g_s.timerActive = false;
	g_s.reload = 0;
	return 0;
}
static intptr_t host_setDelay(const intptr_t *a, int) {             // sub_1CCB5(ticks)
	if (dbgOn())
		fprintf(stderr, "[snd] setDelay %d%c", (int)(a[0] & 0xFFFF), 10);
	g_s.delay = (uint16_t)a[0];
	return 0;
}

/** Stream_processChunk(chunk far pointer, flag): one chunk of a .RS file: a 32 byte header (+5 version, +6 the timer divisor of the sample rate (0x48: 16.6 kHz), +7 the number of
 *  samples) and samples: the counts of the speaker's timer channel (1 .. divisor - 1 = the width of the pulse, so the level is (count - divisor / 2) / (divisor / 2)); 0 ends the data */
static intptr_t host_Stream_processChunk(const intptr_t *a, int n) {
	extern uint8_t g_mem[];
	if (n < 2 || !g_s.running)
		return 0;
	uint32_t seg, off;
	if (a[0] > 0xFFFF) {
		seg = (uint32_t)(a[0] >> 16) & 0xFFFF;
		off = (uint32_t)a[0] & 0xFFFF;
	} else {
		off = (uint32_t)a[0] & 0xFFFF;
		seg = (uint32_t)a[1] & 0xFFFF;
	}
	const uint8_t *hdr = g_mem + seg * 16u + off;
	unsigned divisor = hdr[6] ? hdr[6] : 0x48;
	unsigned count = hdr[7] | (hdr[8] << 8);
	const uint8_t *data = hdr + 0x20;
	double step = (1193182.0 / divisor) / kRate;          // source samples per output sample
	size_t len = 0;
	while (len < count && data[len])
		len++;
	lockSound();
	double pos = 0;
	while ((size_t)pos + 1 < len) {
		size_t i = (size_t)pos;
		double f = pos - (double)i, v = data[i] * (1 - f) + data[i + 1] * f;
		g_fx.push_back((int16_t)((v - (divisor - 3) / 2.0) / ((divisor - 5) / 2.0) * 9000.0));      // (counts are 1 .. divisor - 4)
		pos += step;
	}
	unlockSound();
	if (dbgOn())
		fprintf(stderr, "[snd] effect chunk: %u samples at divisor %u%c", (unsigned)len, divisor, 10);
	return 0;
}

/** testing: GW_FXTEST=<file.RS> queues the file as one chunk when the run starts */
static void fxTest() {
	extern uint8_t g_mem[];
	if (const char *f = getenv("GW_FXTEST")) {
		if (FILE *fp = fopen(f, "rb")) {
			size_t n = fread(g_mem + 0xE9000, 1, 0x8000, fp);
			fclose(fp);
			g_mem[0xE9000 + n] = 0;
			intptr_t a[2] = {(intptr_t)0xE9000, 0};
			a[0] = 0;
			a[1] = 0xE900;
			host_Stream_processChunk(a, 2);
		}
	}
}

void startWatchdog() {
	const char *w = getenv("GW_WATCHDOG");
	if (!w)
		return;
	static unsigned secs = (unsigned)atoi(w);
	CreateThread(0, 0, [](LPVOID) -> DWORD {
		unsigned long last = hostCallCount();
		unsigned still = 0;
		for (;;) {
			Sleep(1000);
			unsigned long now = hostCallCount();
			still = now == last ? still + 1 : 0;
			last = now;
			if (still >= secs) {
				fprintf(stderr, "[watchdog] no host call for %u s after '%s' (call %lu); interpreter at %04X:%04X ax=%04X bx=%04X cx=%04X dx=%04X%c", secs, hostLastCall(), now,
				        g_cpu.cs, g_cpu.ip, g_cpu.ax, g_cpu.bx, g_cpu.cx, g_cpu.dx, 10);
				if (getenv("GW_WATCHDOG_TRAP"))
					__builtin_trap();          // (under gdb: the stack of the main thread shows the loop)
				exit(9);
			}
		}
	}, 0, 0, 0);
}

void soundInstallHost() {
	registerHost("Stream_processChunk", host_Stream_processChunk);
	registerHost("Sound_setTimerRate", host_Sound_setTimerRate);
	registerHost("sub_1CC58", host_installTimer);
	registerHost("sub_1CCA0", host_uninstallTimer);
	registerHost("sub_1CCB5", host_setDelay);
}

} // namespace GW
