/* The register level of the game's AdLib (OPL2) driver: the readable form of the routines 0x1CAF6 .. 0x1D7DA of the original.
 *
 * The driver keeps a table of "operator patches" (14 bytes per operator: the instrument settings of one of the 18 operators of the chip) and programs the chip's registers
 * from it: levels, feedback, attack/decay, sustain/release, modulation flags, waveform, and the rhythm control register.  Its variables are shared with the rest of the
 * original's sound code, so they stay in the program's memory and are reached through an Opl2Host.  The code has no other connection to the emulated machine.
 */
#ifndef GATEWAY_OPL2_H
#define GATEWAY_OPL2_H

#include <stdint.h>

namespace GW {

/** where the driver's state lives and what it talks to */
class Opl2Host {
public:
	virtual ~Opl2Host() {}
	/** the driver's variables (the data segment of the original) */
	virtual uint8_t variable8(uint16_t offset) = 0;
	virtual uint16_t variable16(uint16_t offset) = 0;
	virtual void setVariable8(uint16_t offset, uint8_t value) = 0;
	virtual void setVariable16(uint16_t offset, uint16_t value) = 0;
	/** the patch tables (a segment of its own: the variable that holds the segment is read each time, the built in segment is a constant of the original) */
	virtual uint8_t patch8(uint16_t offset) = 0;
	virtual uint8_t builtinPatch8(uint16_t offset) = 0;
	virtual void setBuiltinPatch8(uint16_t offset, uint8_t value) = 0;
	/** the chip's ports */
	virtual void portOut(uint16_t port, uint8_t value) = 0;
	virtual uint8_t portIn(uint16_t port) = 0;
	/** a register write that the original makes by calling its writeRegister routine from the code of the parts (a call of its own that a host may account for) */
	virtual void callWriteRegister(uint8_t reg, uint8_t value) = 0;
	/** the frequency routine (key on/off state of a channel): not part of this code yet */
	virtual void updateChannelFrequency(uint16_t channel) = 0;
};

/** the instrument data of one operator, as the driver is given it: 13 values (the 14th byte of a patch is a separate argument) */
class Opl2PatchSource {
public:
	virtual ~Opl2PatchSource() {}
	virtual uint8_t value(unsigned index) = 0;
};

class Opl2Driver {
public:
	explicit Opl2Driver(Opl2Host &host) : _host(host) {}

	/** writes a chip register (the address, then the data, each followed by the delay the chip needs: reads of the status register) */
	void writeRegister(uint8_t reg, uint8_t value);
	/** looks for the chip with the timers; 1 when found */
	uint16_t detect();
	/** resets the chip and the driver's variables */
	void initialise();
	void setRhythmMode(uint16_t on);
	void enableWaveformSelect(uint16_t on);
	void setMasterVolume(uint16_t volume);
	void setDepths(uint8_t tremolo, uint8_t vibrato, uint8_t noteSelect);
	/** loads the standard patches of all operators (and of the rhythm operators when the rhythm mode is on) */
	void loadDefaultPatches();
	/** copies the 13 values into the patch of an operator, sets its 14th byte and programs the chip */
	void loadPatch(uint16_t op, Opl2PatchSource &source, uint16_t extra);
	void applyPatch(uint16_t op);
	void setOperatorVolume(uint16_t op);
	void setNoteSelect();
	void setChannelFeedback(uint16_t op);
	void setOperatorAttackDecay(uint16_t op);
	void setOperatorSustainRelease(uint16_t op);
	void setOperatorModulationFlags(uint16_t op);
	void setOperatorWaveform(uint16_t op);
	void writeRhythmRegister();

private:
	Opl2Host &_host;
};

} // namespace GW

#endif
