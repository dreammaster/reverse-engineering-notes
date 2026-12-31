#include "soundengine/audioDataSource.h"

#include <opusfile.h>
#include <vorbis/vorbisfile.h>

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "stubs/WxStub.h"

namespace Visionnaire {
namespace Shared {

namespace soundengine {

// The OpenAL formats of the multichannel extension (alGetEnumValue("AL_FORMAT_QUAD16") ... in the original).
static const int kFormatMono16 = 0x1101;
static const int kFormatStereo16 = 0x1103;
static const int kFormatQuad16 = 0x1205;
static const int kFormat51Chn16 = 0x120B;
static const int kFormat61Chn16 = 0x120E;
static const int kFormat71Chn16 = 0x1211;

// Confirmed (asm lines 1053920-1054049; 5.3: AudioDataSource::TestOpen(char *, ulong), asm 1788240-1788560): the kind of sound file is told
// from its first bytes: "OggS" (whose first packet starts with 'O' at 0x1C: "OpusHead") is an Opus, other "OggS" a Vorbis, "RIFF" a
// wave, the rest is left to FFmpeg. The Opus and the Vorbis are reconstructed, the wave is read by a reader of our own.
AudioDataSource *AudioDataSource::TestOpen(char *data, size_t size) {
	if (size > 0x1C && data[0] == 'O' && data[1] == 'g' && data[2] == 'g' && data[3] == 'S' && data[0x1C] == 'O') {
		AudioDataSourceOggOpus *source = new AudioDataSourceOggOpus();

		if (!source->Open(data, size)) {
			delete source;
			return nullptr;
		}
		return source;
	}
	if (size > 0x1C && data[0] == 'O' && data[1] == 'g' && data[2] == 'g' && data[3] == 'S') {
		AudioDataSourceOggVorbis *source = new AudioDataSourceOggVorbis();

		if (!source->Open(data, size)) {
			delete source;
			return nullptr;
		}
		return source;
	}
	if (size > 12 && std::memcmp(data, "RIFF", 4) == 0 && std::memcmp(data + 8, "WAVE", 4) == 0) {
		AudioDataSourceWave *source = new AudioDataSourceWave();

		if (!source->Open(data, size)) {
			delete source;
			return nullptr;
		}
		return source;
	}
	return nullptr;
}

/** A little-endian number of a wave file. */
static uint32_t readWaveNumber(const unsigned char *data, int bytes) {
	uint32_t value = 0;

	for (int i = 0; i < bytes; i++)
		value |= static_cast<uint32_t>(data[i]) << (i * 8);

	return value;
}

bool AudioDataSourceWave::Open(char *data, size_t size) {
	const unsigned char *bytes = reinterpret_cast<const unsigned char *>(data);
	bool formatKnown = false;

	// the chunks after "RIFF" <size> "WAVE": "fmt " says what the samples of "data" are
	for (size_t at = 12; at + 8 <= size;) {
		const uint32_t length = readWaveNumber(bytes + at + 4, 4);
		const unsigned char *chunk = bytes + at + 8;
		const size_t left = size - at - 8;

		if (std::memcmp(bytes + at, "fmt ", 4) == 0 && length >= 16 && left >= 16) {
			const uint32_t encoding = readWaveNumber(chunk, 2);

			_channels = static_cast<int>(readWaveNumber(chunk + 2, 2));
			_sampleRate = static_cast<int>(readWaveNumber(chunk + 4, 4));
			_bits = static_cast<int>(readWaveNumber(chunk + 14, 2));
			// (1 is PCM, 0xFFFE the extensible form of it)
			formatKnown = (encoding == 1 || encoding == 0xFFFE) && (_bits == 8 || _bits == 16);
		} else if (std::memcmp(bytes + at, "data", 4) == 0) {
			_samples = chunk;
			_length = std::min<size_t>(length, left);
		}

		if (length > left)
			break;

		// (a chunk of an odd length has a byte after it)
		at += 8 + length + (length & 1);
	}

	if (!formatKnown || !_samples || _sampleRate <= 0 || (_channels != 1 && _channels != 2))
		return false;

	_format = _channels == 1 ? 0x1101 : 0x1103;
	_bytesPerSample = 2;
	return true;
}

int AudioDataSourceWave::FillBuffer(char *buffer, size_t size) {
	const size_t width = _bits / 8;
	const size_t frame = width * _channels;
	const size_t frames = std::min(size / (sizeof(int16_t) * _channels), (_length - _position) / frame);
	int16_t *out = reinterpret_cast<int16_t *>(buffer);

	for (size_t i = 0; i < frames * _channels; i++) {
		const unsigned char *sample = _samples + _position + i * width;

		// (8 bit samples are unsigned)
		out[i] = _bits == 8 ? static_cast<int16_t>((*sample - 128) * 256) : static_cast<int16_t>(readWaveNumber(sample, 2));
	}

	_position += frames * frame;
	return static_cast<int>(frames * _channels * sizeof(int16_t));
}

int AudioDataSourceWave::GetDuration() {
	return static_cast<int>(_length / (_bits / 8 * _channels) * 1000 / _sampleRate);
}

int AudioDataSourceWave::GetOffset() {
	return static_cast<int>(_position / (_bits / 8 * _channels) * 1000 / _sampleRate);
}

int AudioDataSourceWave::Seek(int milliseconds) {
	const size_t frame = _bits / 8 * _channels;
	const size_t wanted = static_cast<size_t>(std::max(milliseconds, 0)) * _sampleRate / 1000;

	_position = std::min(wanted, _length / frame) * frame;
	return 0;
}

// Confirmed (asm lines 1053880-1053888 and 1051234-1051259)
AudioDataSourceOggOpus::~AudioDataSourceOggOpus() {
	if (_file)
		op_free(_file);
	_file = nullptr;
}

// Confirmed (asm lines 1052089-1052279). The file is read from memory; the channels decide the format (1, 2, 4, 6, 7 and 8 are
// supported); the rate is 48000 whatever the file says (libopusfile decodes to it).
bool AudioDataSourceOggOpus::Open(char *data, size_t size) {
	int error = 0;

	_file = op_open_memory(reinterpret_cast<const unsigned char *>(data), size, &error);

	if (error != 0) {
		if (wxLog::loglevel >= 0)
			wxLog::logexpanded(L"Ogg/Opus failed");
		return false;
	}

	_channels = op_channel_count(_file, -1);

	switch (_channels) {
	case 1:
		_format = kFormatMono16;
		break;
	case 2:
		_format = kFormatStereo16;
		break;
	case 4:
		_format = kFormatQuad16;
		break;
	case 6:
		_format = kFormat51Chn16;
		break;
	case 7:
		_format = kFormat61Chn16;
		break;
	case 8:
		_format = kFormat71Chn16;
		break;
	default:
		_format = -1;
		break;
	}

	if (_format == -1) {
		if (wxLog::loglevel >= 0)
			wxLog::logexpanded(L"File contained more channels than we support (%d)", _channels);
		return false;
	}

	_sampleRate = 48000;
	_bytesPerSample = 2;
	return true;
}

// Confirmed (asm lines 1051958-1052079): reads until the buffer is full or the file is over; the bytes made, or the (negative)
// error of the decoder after it has been logged.
int AudioDataSourceOggOpus::FillBuffer(char *buffer, size_t size) {
	if (!_file || size == 0)
		return 0;

	int filled = 0;

	while (static_cast<size_t>(filled) < size) {
		int samples = op_read(_file, reinterpret_cast<opus_int16 *>(buffer + filled), static_cast<int>((size - filled) / 2), nullptr);

		if (samples < 0) {
			if (wxLog::loglevel >= 0)
				wxLog::logexpanded(L"Ogg/Opus decode error: Error %d ()", samples);
			return samples;
		}
		if (samples == 0)
			break;

		filled += samples * _channels * 2;
	}
	return filled;
}

// Confirmed (asm lines 1051132-1051158): the samples (at 48000 a second) as milliseconds; 1 without a file.
int AudioDataSourceOggOpus::GetDuration() {
	if (!_file)
		return 1;
	return static_cast<int>(op_pcm_total(_file, -1) / 48);
}

// Confirmed (asm lines 1051168-1051193)
int AudioDataSourceOggOpus::GetOffset() {
	if (!_file)
		return 0;
	return static_cast<int>(op_pcm_tell(_file) / 48);
}

// Confirmed (asm lines 1051203-1051224)
int AudioDataSourceOggOpus::Seek(int milliseconds) {
	if (_file)
		op_pcm_seek(_file, static_cast<ogg_int64_t>(milliseconds) * 48);
	return 0;
}

// The reading of the file from memory (the original's ogg_fread, ogg_fseek, ogg_fclose and ogg_ftell: the source is the datasource).
static size_t oggRead(void *buffer, size_t size, size_t count, void *source) {
	AudioDataSourceOggVorbis *file = static_cast<AudioDataSourceOggVorbis *>(source);
	size_t wanted = size * count;
	size_t left = file->_size - file->_position;

	if (wanted > left)
		wanted = left;

	std::memcpy(buffer, file->_data + file->_position, wanted);
	file->_position += wanted;
	return size ? wanted / size : 0;
}

static int oggSeek(void *source, ogg_int64_t offset, int whence) {
	AudioDataSourceOggVorbis *file = static_cast<AudioDataSourceOggVorbis *>(source);
	ogg_int64_t target = offset;

	if (whence == SEEK_CUR)
		target += static_cast<ogg_int64_t>(file->_position);
	else if (whence == SEEK_END)
		target += static_cast<ogg_int64_t>(file->_size);

	if (target < 0 || target > static_cast<ogg_int64_t>(file->_size))
		return -1;

	file->_position = static_cast<size_t>(target);
	return 0;
}

static int oggClose(void * /*source*/) {
	return 0;
}

static long oggTell(void *source) {
	return static_cast<long>(static_cast<AudioDataSourceOggVorbis *>(source)->_position);
}

// Confirmed (5.3, AudioDataSourceOggVorbis::~AudioDataSourceOggVorbis)
AudioDataSourceOggVorbis::~AudioDataSourceOggVorbis() {
	if (_file) {
		ov_clear(_file);
		delete _file;
	}
	_file = nullptr;
}

// Confirmed (5.3, asm 1782433-1782660). The file is read from memory with ov_open_callbacks; the rate and the channels are the file's, the
// channels decide the format as for the Opus (1, 2, 4, 6, 7 and 8 are supported).
bool AudioDataSourceOggVorbis::Open(char *data, size_t size) {
	_data = data;
	_size = size;
	_position = 0;
	_file = new OggVorbis_File();
	std::memset(_file, 0, sizeof(*_file));

	ov_callbacks callbacks = {oggRead, oggSeek, oggClose, oggTell};

	if (ov_open_callbacks(this, _file, nullptr, 0, callbacks) < 0) {
		if (wxLog::loglevel >= 0)
			wxLog::logexpanded(L"Ogg/Vorbis failed");
		delete _file;
		_file = nullptr;
		return false;
	}

	vorbis_info *info = ov_info(_file, -1);

	_channels = info->channels;
	_sampleRate = static_cast<int>(info->rate);

	switch (_channels) {
	case 1:
		_format = kFormatMono16;
		break;
	case 2:
		_format = kFormatStereo16;
		break;
	case 4:
		_format = kFormatQuad16;
		break;
	case 6:
		_format = kFormat51Chn16;
		break;
	case 7:
		_format = kFormat61Chn16;
		break;
	case 8:
		_format = kFormat71Chn16;
		break;
	default:
		_format = -1;
		break;
	}

	if (_format == -1) {
		if (wxLog::loglevel >= 0)
			wxLog::logexpanded(L"File contained more channels than we support (%d)", _channels);
		return false;
	}

	_bytesPerSample = 2;
	return true;
}

// Confirmed (5.3, asm 1780268-1780330): reads until the buffer is full or the file is over (ov_read: little endian, 16 bit, signed); the bytes
// made, or the (negative) error of the decoder.
int AudioDataSourceOggVorbis::FillBuffer(char *buffer, size_t size) {
	if (!_file || size == 0)
		return 0;

	int filled = 0;

	while (static_cast<size_t>(filled) < size) {
		int bitstream = 0;
		long made = ov_read(_file, buffer + filled, static_cast<int>(size) - filled, 0, 2, 1, &bitstream);

		if (made < 0)
			return static_cast<int>(made);
		if (made == 0)
			break;

		filled += static_cast<int>(made);
	}
	return filled;
}

// Confirmed (5.3, asm 1779557-1779580): the samples as milliseconds; 1 without a file.
int AudioDataSourceOggVorbis::GetDuration() {
	if (!_file)
		return 1;
	return static_cast<int>(ov_pcm_total(_file, -1) * 1000 / _sampleRate);
}

// Confirmed (5.3, asm 1779524-1779545)
int AudioDataSourceOggVorbis::GetOffset() {
	if (!_file)
		return 0;
	return static_cast<int>(ov_pcm_tell(_file) * 1000 / _sampleRate);
}

// Confirmed (5.3, asm 1779485-1779512)
int AudioDataSourceOggVorbis::Seek(int milliseconds) {
	if (_file)
		ov_pcm_seek(_file, static_cast<ogg_int64_t>(_sampleRate) * milliseconds / 1000);
	return 0;
}

} // End of namespace soundengine

} // End of namespace Shared
} // End of namespace Visionnaire
