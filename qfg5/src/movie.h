/*
 * The game's films, DATA/MOV/NN.MOV (QG_PlayMovie, 0x493830, hands them to QuickTime): QuickTime files with Cinepak video and 16-bit
 * big-endian PCM audio. ScummVM has decoders for both of its own; this is what the viewer uses.
 */
#ifndef QFG5_MOVIE_H
#define QFG5_MOVIE_H

#include "audio.h"
#include <memory>
#include <stdio.h>
#include <string>

/// A Cinepak decoder. Frames build on the ones before, so they have to be given in order.
class Cinepak {
public:
	Cinepak() : _width(0), _height(0) {
	}
	/// Decode a frame into the picture. False if the data is not a frame.
	bool decode(const uint8_t *data, size_t size);
	int width() const {
		return _width;
	}
	int height() const {
		return _height;
	}
	/// width() * height() pixels of R, G, B.
	const std::vector<uint8_t> &picture() const {
		return _picture;
	}

private:
	/// Four pixels of a 2x2 square, the entry of a codebook.
	struct Entry {
		uint8_t rgb[4][3];
	};
	struct Strip {
		Entry v4[256], v1[256];
	};

	void codebook(Entry *book, int id, const uint8_t *data, size_t size);
	void vectors(const Strip &strip, int id, const uint8_t *data, size_t size, int x1, int y1, int x2, int y2);
	void put(int x, int y, const uint8_t *rgb, int scale);

	int _width, _height;
	std::vector<uint8_t> _picture;
	std::vector<Strip> _strips;
};

class Movie {
public:
	Movie();
	~Movie();

	bool open(const std::string &path, std::string *err);
	void close();

	int width() const {
		return _width;
	}
	int height() const {
		return _height;
	}
	size_t frames() const {
		return _frames.size();
	}
	/// When frame `i` is to be shown, in milliseconds from the start.
	uint32_t frameTime(size_t i) const {
		return i < _frames.size() ? _frames[i].timeMs : durationMs();
	}
	uint32_t durationMs() const {
		return _durationMs;
	}
	/// The frame on screen `ms` after the start.
	size_t frameAt(uint32_t ms) const;
	/// Decode up to and including frame `i`, going forwards only, and return the picture (R, G, B). NULL on a read error.
	const std::vector<uint8_t> *picture(size_t i);
	/// The whole sound track, decoded when the film is opened.
	const std::shared_ptr<PcmAudio> &sound() const {
		return _sound;
	}

private:
	struct Frame {
		uint32_t offset, size, timeMs;
	};

	FILE *_file;
	int _width, _height;
	uint32_t _durationMs;
	std::vector<Frame> _frames;
	size_t _next;                     ///< the first frame not decoded yet
	Cinepak _video;
	std::shared_ptr<PcmAudio> _sound;
};

#endif
