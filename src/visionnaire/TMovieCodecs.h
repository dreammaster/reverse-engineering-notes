// The codecs of the movies of the game (what the player of TMoviePlayerMkv.cpp reads out of a Matroska file): the video decoders
// (VP8, Theora, H.264) and the audio decoders (Vorbis, AAC). The original reads them with the libavcodec of its FFmpeg 2.8, which
// has all of them; here each has a library of its own (third_party/libvpx, libtheora, openh264, vorbis, faad2). The movies of the
// Deponia games and of The Whispered World Special Edition are VP8 and Vorbis, with three exceptions in the latter (the Daedalic logo
// is Theora, the ending trailer H.264 with AAC).
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "baselib/matroska.h"

namespace Visionnaire {
namespace Shared {

/** A decoded picture: planes of Y, Cb and Cr (the chroma planes are smaller by `_chromaShiftX`/`_chromaShiftY` bits). It is only valid
 *  until the next call of the decoder that made it. */
struct TMovieImage {
	int _width = 0;
	int _height = 0;
	const uint8_t *_planes[3] = {nullptr, nullptr, nullptr};
	int _strides[3] = {0, 0, 0};
	int _chromaShiftX = 1;               ///< 1: 4:2:0 and 4:2:2, 0: 4:4:4
	int _chromaShiftY = 1;               ///< 1: 4:2:0, 0: 4:2:2 and 4:4:4
	long long _timeMs = 0;               ///< the time the decoder was given with the block this picture was made of
};

class TVideoDecoder {
public:
	virtual ~TVideoDecoder() {
	}

	/** Starts the decoder for a track (its codec private data holds the headers or the parameter sets). */
	virtual bool Open(const TMatroskaFile::Track &track) = 0;
	/** The size of the pictures (known after Open(); the track's own size is not always the one of the pictures). */
	virtual int GetWidth() const = 0;
	virtual int GetHeight() const = 0;
	/** Gives the data of a block (in the order of the file) to the decoder; false when it could not be decoded. */
	virtual bool Decode(const std::vector<uint8_t> &data, long long timeMs) = 0;
	/** The next picture that is ready, in the order of display (a picture can come after later blocks have been given: H.264 with
	 *  B frames). With `flush` set the pictures that the decoder holds back are given too, when there are no more blocks. */
	virtual bool GetImage(TMovieImage &image, bool flush) = 0;
	/** Forgets what was decoded (a seek: the next block must be a key frame). */
	virtual void Reset() = 0;
};

class TAudioDecoder {
public:
	virtual ~TAudioDecoder() {
	}

	virtual bool Open(const TMatroskaFile::Track &track) = 0;
	/** The sampling rate of what Decode() gives (an AAC with implicit SBR doubles the rate of the file: known after the first block). */
	virtual int GetRate() const = 0;
	/** Decodes a block; the samples (stereo, interleaved, -1 to 1) are added to `samples`. */
	virtual void Decode(const std::vector<uint8_t> &data, std::vector<float> &samples) = 0;
	virtual void Reset() = 0;
};

/** The decoder for a codec id of Matroska ("V_VP8", "V_THEORA", "V_MPEG4/ISO/AVC"); null for another. */
std::unique_ptr<TVideoDecoder> CreateVideoDecoder(const std::string &codecId);
/** The decoder for an audio codec id ("A_VORBIS", "A_AAC"); null for another. */
std::unique_ptr<TAudioDecoder> CreateAudioDecoder(const std::string &codecId);

} // End of namespace Shared
} // End of namespace Visionnaire
