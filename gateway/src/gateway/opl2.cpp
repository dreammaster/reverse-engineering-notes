#include "gateway/opl2.h"

namespace GW {

namespace {

/** the driver's variables in the data segment */
enum {
	kTremoloDepth = 0x9D32, kRhythmEnabled = 0x9D33, kNoteSelectFlag = 0x9D34, kWaveformSelect = 0x9D36, kVibratoDepth = 0x9D38, kRhythmInstruments = 0x9D39,
	kChannelVolume = 0x9D3A, kChannelNote = 0x9D46, kChannelFrequency = 0x9D50, kChannelCount = 0x9D62, kChannelKeyOn = 0x9D64,
	kBasePort = 0xBCB0, kMasterVolume = 0xBCB2
};

/** the patch segment's layout: 14 bytes per operator, then tables per operator or per channel */
enum {
	kPatchSize = 14,
	kBuiltinMelodic = 0xFC, kBuiltinMelodicCarrier = 0x10A,                                   // the standard patches (two kinds of operator)
	kBuiltinRhythm0 = 0x118, kBuiltinRhythm1 = 0x126, kBuiltinRhythm2 = 0x134, kBuiltinRhythm3 = 0x142, kBuiltinRhythm4 = 0x150, kBuiltinRhythm5 = 0x15E,
	kOperatorRegister = 0x194,                                                               // the register offset of every operator
	kOperatorIsCarrier = 0x1A6, kOperatorChannel = 0x1B8, kOperatorRhythmChannel = 0x1CA,
	kOperatorCount = 18
};

/** a patch's bytes */
enum {
	kPatchLevelScale = 0, kPatchMultiple = 1, kPatchFeedback = 2, kPatchAttack = 3, kPatchSustain = 4, kPatchSustainSound = 5, kPatchDecay = 6, kPatchRelease = 7, kPatchLevel = 8,
	kPatchTremolo = 9, kPatchVibrato = 10, kPatchScaleEnvelope = 11, kPatchConnection = 12, kPatchWaveform = 13
};

const uint16_t kBuiltinSegmentOffsets[6] = {kBuiltinRhythm0, kBuiltinRhythm1, kBuiltinRhythm2, kBuiltinRhythm3, kBuiltinRhythm4, kBuiltinRhythm5};
const uint16_t kBuiltinRhythmOperators[6] = {0x0C, 0x0F, 0x10, 0x0E, 0x11, 0x0D};

/** the patch bytes of the built in tables as a source of values */
class BuiltinSource : public Opl2PatchSource {
public:
	BuiltinSource(Opl2Host &host, uint16_t offset) : _host(host), _offset(offset) {}
	virtual uint8_t value(unsigned index) { return _host.builtinPatch8((uint16_t)(_offset + index)); }
private:
	Opl2Host &_host;
	uint16_t _offset;
};

uint16_t patchOffset(uint16_t op) {
	return (uint16_t)(op * kPatchSize);
}

} // namespace

void Opl2Driver::writeRegister(uint8_t reg, uint8_t value) {
	const uint16_t port = _host.variable16(kBasePort);
	_host.portOut(port, reg);
	for (int i = 0; i < 6; i++)                              // the chip needs 3.3 microseconds after an address ...
		_host.portIn(port);
	_host.portOut((uint16_t)(port + 1), value);
	for (int i = 0; i < 35; i++)                             // ... and 23 microseconds after the data (the reads of the status register take that long)
		_host.portIn(port);
}

uint16_t Opl2Driver::detect() {
	const uint16_t port = _host.variable16(kBasePort);
	writeRegister(4, 0x60);                                  // reset the timers
	writeRegister(4, 0x80);                                  // reset the interrupt flags
	const uint8_t before = _host.portIn(port);
	writeRegister(2, 0xFF);                                  // timer 1 overflows after one count
	writeRegister(4, 0x21);                                  // start timer 1
	for (int i = 0; i < 200; i++)
		_host.portIn(port);
	const uint8_t after = _host.portIn(port);
	writeRegister(4, 0x60);
	writeRegister(4, 0x80);
	return (before & 0xE0) == 0 && (after & 0xE0) == 0xC0 ? 1 : 0;
}

void Opl2Driver::initialise() {
	for (uint16_t reg = 1; reg <= 0xF5; reg++)
		writeRegister((uint8_t)reg, 0);
	writeRegister(4, 6);
	for (int ch = 0; ch < 9; ch++)
		_host.setVariable16((uint16_t)(kChannelFrequency + 2 * ch), 0x2000);
	for (int ch = 0; ch < 9; ch++)
		_host.setVariable8((uint16_t)(kChannelKeyOn + ch), 0);
	for (int ch = 0; ch < 9; ch++)
		_host.setVariable8((uint16_t)(kChannelNote + ch), 0);
	for (int ch = 0; ch < 11; ch++)
		_host.setVariable8((uint16_t)(kChannelVolume + ch), 0x7F);
	setRhythmMode(0);
	setDepths(0, 0, 0);
	setMasterVolume(1);
	enableWaveformSelect(1);
}

void Opl2Driver::setRhythmMode(uint16_t on) {
	if (on) {                                                // the two cymbal/hi-hat channels start on fixed notes
		_host.setVariable8((uint16_t)(kChannelNote + 8), 0x18);
		_host.setVariable16((uint16_t)(kChannelFrequency + 2 * 8), 0x2000);
		_host.updateChannelFrequency(8);
		_host.setVariable8((uint16_t)(kChannelNote + 7), 0x1F);
		_host.setVariable16((uint16_t)(kChannelFrequency + 2 * 7), 0x2000);
		_host.updateChannelFrequency(7);
	}
	_host.setVariable8(kRhythmEnabled, (uint8_t)on);
	_host.setVariable16(kChannelCount, on ? 11 : 9);
	_host.setVariable8(kRhythmInstruments, 0);
	loadDefaultPatches();
	writeRhythmRegister();
}

void Opl2Driver::enableWaveformSelect(uint16_t on) {
	const uint16_t value = on ? 0x20 : 0;
	_host.setVariable16(kWaveformSelect, value);
	for (uint16_t i = 0; i < kOperatorCount; i++)
		writeRegister((uint8_t)(0xE0 + _host.patch8((uint16_t)(kOperatorRegister + i))), 0);
	writeRegister(1, (uint8_t)value);
}

void Opl2Driver::setMasterVolume(uint16_t volume) {
	if (volume > 12)
		volume = 12;
	if (volume < 1)
		volume = 1;
	_host.setVariable16(kMasterVolume, volume);
}

void Opl2Driver::setDepths(uint8_t tremolo, uint8_t vibrato, uint8_t noteSelect) {
	_host.setVariable8(kTremoloDepth, tremolo);
	_host.setVariable8(kVibratoDepth, vibrato);
	_host.setVariable8(kNoteSelectFlag, noteSelect);
	writeRhythmRegister();
	setNoteSelect();
}

void Opl2Driver::loadDefaultPatches() {
	for (uint16_t op = 0; op < kOperatorCount; op++) {
		BuiltinSource source(_host, _host.patch8((uint16_t)(kOperatorIsCarrier + op)) ? kBuiltinMelodicCarrier : kBuiltinMelodic);
		loadPatch(op, source, 0);
	}
	if (_host.variable8(kRhythmEnabled)) {
		for (int i = 0; i < 6; i++) {
			BuiltinSource source(_host, kBuiltinSegmentOffsets[i]);
			loadPatch(kBuiltinRhythmOperators[i], source, 0);
		}
	}
}

void Opl2Driver::loadPatch(uint16_t op, Opl2PatchSource &source, uint16_t extra) {
	const uint16_t at = patchOffset(op);
	for (unsigned i = 0; i < 13; i++)
		_host.setBuiltinPatch8((uint16_t)(at + i), source.value(i));
	_host.setBuiltinPatch8((uint16_t)(at + kPatchWaveform), (uint8_t)(extra & 3));
	applyPatch(op);
}

void Opl2Driver::applyPatch(uint16_t op) {
	writeRhythmRegister();
	setNoteSelect();
	setOperatorVolume(op);
	setChannelFeedback(op);
	setOperatorAttackDecay(op);
	setOperatorSustainRelease(op);
	setOperatorModulationFlags(op);
	setOperatorWaveform(op);
}

void Opl2Driver::setOperatorVolume(uint16_t op) {
	const bool rhythm = _host.variable8(kRhythmEnabled) != 0;
	const uint16_t channel = _host.patch8((uint16_t)((rhythm ? kOperatorRhythmChannel : kOperatorChannel) + op));
	const uint16_t at = patchOffset(op);
	uint16_t level = (uint16_t)(0x3F - (_host.patch8((uint16_t)(at + kPatchLevel)) & 0x3F));
	const bool rhythmVoice = rhythm && channel > 6;
	// the level is scaled by the volume of the channel for a carrier, for an operator without a connection bit and for the rhythm voices
	if (_host.patch8((uint16_t)(kOperatorIsCarrier + op)) != 0 || _host.patch8((uint16_t)(at + kPatchConnection)) == 0 || rhythmVoice)
		level = (uint16_t)((_host.variable8((uint16_t)(kChannelVolume + channel)) * level + 0x40) >> 7);
	level = (uint16_t)(0x3F - level);
	level |= (uint16_t)(_host.patch8((uint16_t)(at + kPatchLevelScale)) << 6);
	writeRegister((uint8_t)(0x40 + _host.patch8((uint16_t)(kOperatorRegister + op))), (uint8_t)level);
}

void Opl2Driver::setNoteSelect() {
	_host.callWriteRegister(8, _host.variable8(kNoteSelectFlag) ? 0x40 : 0);
}

void Opl2Driver::setChannelFeedback(uint16_t op) {
	if (_host.patch8((uint16_t)(kOperatorIsCarrier + op)) != 0)
		return;
	const uint16_t at = patchOffset(op);
	const uint16_t value = (uint16_t)((_host.patch8((uint16_t)(at + kPatchFeedback)) << 1) | (_host.patch8((uint16_t)(at + kPatchConnection)) == 0 ? 1 : 0));
	_host.callWriteRegister((uint8_t)(0xC0 + _host.patch8((uint16_t)(kOperatorChannel + op))), (uint8_t)value);
}

void Opl2Driver::setOperatorAttackDecay(uint16_t op) {
	const uint16_t at = patchOffset(op);
	const uint16_t value = (uint16_t)((_host.patch8((uint16_t)(at + kPatchAttack)) << 4) | (_host.patch8((uint16_t)(at + kPatchDecay)) & 0x0F));
	_host.callWriteRegister((uint8_t)(0x60 + _host.patch8((uint16_t)(kOperatorRegister + op))), (uint8_t)value);
}

void Opl2Driver::setOperatorSustainRelease(uint16_t op) {
	const uint16_t at = patchOffset(op);
	const uint16_t value = (uint16_t)((_host.patch8((uint16_t)(at + kPatchSustain)) << 4) | (_host.patch8((uint16_t)(at + kPatchRelease)) & 0x0F));
	_host.callWriteRegister((uint8_t)(0x80 + _host.patch8((uint16_t)(kOperatorRegister + op))), (uint8_t)value);
}

void Opl2Driver::setOperatorModulationFlags(uint16_t op) {
	const uint16_t at = patchOffset(op);
	uint16_t value = _host.patch8((uint16_t)(at + kPatchTremolo)) ? 0x80 : 0;
	value = (uint16_t)(value + (_host.patch8((uint16_t)(at + kPatchVibrato)) ? 0x40 : 0));
	value = (uint16_t)(value + (_host.patch8((uint16_t)(at + kPatchSustainSound)) ? 0x20 : 0));
	value = (uint16_t)(value + (_host.patch8((uint16_t)(at + kPatchScaleEnvelope)) ? 0x10 : 0));
	value = (uint16_t)(value + (_host.patch8((uint16_t)(at + kPatchMultiple)) & 0x0F));
	_host.callWriteRegister((uint8_t)(0x20 + _host.patch8((uint16_t)(kOperatorRegister + op))), (uint8_t)value);
}

void Opl2Driver::setOperatorWaveform(uint16_t op) {
	const uint16_t value = _host.variable16(kWaveformSelect) != 0 ? (uint16_t)(_host.patch8((uint16_t)(patchOffset(op) + kPatchWaveform)) & 3) : 0;
	_host.callWriteRegister((uint8_t)(0xE0 + _host.patch8((uint16_t)(kOperatorRegister + op))), (uint8_t)value);
}

void Opl2Driver::writeRhythmRegister() {
	uint16_t value = _host.variable8(kTremoloDepth) ? 0x80 : 0;
	value |= _host.variable8(kVibratoDepth) ? 0x40 : 0;
	value |= _host.variable8(kRhythmEnabled) ? 0x20 : 0;
	value |= _host.variable8(kRhythmInstruments);
	_host.callWriteRegister(0xBD, (uint8_t)value);
}

} // namespace GW
