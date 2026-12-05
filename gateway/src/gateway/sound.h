/* The sound of the original on a PC: AdLib (OPL2 FM) music that the game's own sequencer plays (Sound_serviceTick ... Opl2_noteOn write the chip's registers through
 * port 388h/389h) and the timer interrupt that drives the sequencer.  The port keeps the original's code and emulates the hardware under it:
 *   - the OPL2 chip (sound.cpp: registers, the two operator FM synthesis, the status/timer bits the detection routine tests),
 *   - the timer: the original's INT 8 handler (seg020:00C4) is replaced by a host version at the same level (a counter in sequencer ticks, the PIT reload value sets the
 *     tick rate; every tick the counter is decremented and the generated sequencer step sub_1E7D4 runs when it reaches 0),
 *   - the output: a Win32 waveOut device (play mode) or a WAV file (GW_SOUNDWAV=<file>, virtual time; for tests).
 * Sound is off unless play mode or GW_SOUND=1 / GW_SOUNDWAV turn it on (the oracle comparisons of the screens and transcripts run without it).
 */
#ifndef GATEWAY_SOUND_H
#define GATEWAY_SOUND_H

#include <stdint.h>

namespace GW {

/** true when the sound hardware is emulated (decided once: setSoundEnabled before installHost, or the environment GW_SOUND / GW_SOUNDWAV) */
bool soundEnabled();
void setSoundEnabled(bool on);
/** starts the output device (called when the game runs) */
void soundStart();
/** called at every host function call (and by the loops that wait for the player: force = true): runs the timer ticks that are due */
void soundPoll(bool force = false);
/** the end of a run: flushes the WAV file */
/** debugging: GW_WATCHDOG=<seconds> starts a thread that reports the position of the interpreter and the last host call when the run stops calling the host */
void startWatchdog();
void soundStop();
/** debugging: GW_WATCHDOG=<seconds> starts a thread that reports the position of the interpreter and the last host call when the run stops calling the host */
void startWatchdog();
/** port I/O of the sound hardware; false when the port is not one of its */
bool soundIn(uint16_t port, uint8_t &value);
bool soundOut(uint16_t port, uint8_t value);
/** the host functions that replace the original's timer interrupt code (registered by installHost when sound is enabled) */
void soundInstallHost();

} // namespace GW

#endif
