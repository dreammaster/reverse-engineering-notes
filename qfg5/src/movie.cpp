/*
 * QuickTime and Cinepak, as far as the game's films need them. See movie.h.
 */
#include "movie.h"
#include <algorithm>
#include <string.h>

namespace {

uint32_t be16(const uint8_t *p) {
	return (uint32_t)p[0] << 8 | p[1];
}

uint32_t be24(const uint8_t *p) {
	return (uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2];
}

uint32_t be32(const uint8_t *p) {
	return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

uint8_t clip(int v) {
	return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
}

/// The atom called `name` among those of `data`: its contents, or NULL.
const uint8_t *findAtom(const uint8_t *data, size_t size, const char *name, size_t *length, size_t skip = 0) {
	for (size_t p = 0; p + 8 <= size;) {
		const size_t n = be32(data + p);
		if (n < 8 || n > size - p)
			break;
		if (!memcmp(data + p + 4, name, 4) && !skip--) {
			*length = n - 8;
			return data + p + 8;
		}
		p += n;
	}
	return 0;
}

/// What the sample tables of a track say.
struct Track {
	uint32_t timescale;
	char type[5];                        // the handler: "vide" or "soun"
	char codec[5];
	int width, height;                   // of the pictures
	int channels, bits, rate;            // of the sound
	std::vector<uint32_t> offsets;       // of the chunks
	std::vector<uint32_t> sizes;         // of the samples; empty if they are all `sampleSize`
	uint32_t sampleSize, sampleCount;
	std::vector<std::pair<uint32_t, uint32_t> > toChunk;   // first chunk, samples in each from there
	std::vector<std::pair<uint32_t, uint32_t> > times;     // samples, the duration of each

	Track() : timescale(1), width(0), height(0), channels(0), bits(0), rate(0), sampleSize(0), sampleCount(0) {
		type[0] = codec[0] = 0;
		type[4] = codec[4] = 0;
	}
};

bool readTrack(const uint8_t *trak, size_t size, Track &t) {
	size_t mediaSize, n, infoSize, tableSize;
	const uint8_t *media = findAtom(trak, size, "mdia", &mediaSize);
	if (!media)
		return false;
	const uint8_t *p = findAtom(media, mediaSize, "mdhd", &n);
	if (p && n >= 16)
		t.timescale = be32(p + 12);
	p = findAtom(media, mediaSize, "hdlr", &n);
	if (p && n >= 12)
		memcpy(t.type, p + 8, 4);
	const uint8_t *info = findAtom(media, mediaSize, "minf", &infoSize);
	const uint8_t *table = info ? findAtom(info, infoSize, "stbl", &tableSize) : 0;
	if (!table)
		return false;
	p = findAtom(table, tableSize, "stsd", &n);
	if (p && n >= 8 + 36) {
		const uint8_t *d = p + 8;      // the first description
		memcpy(t.codec, d + 4, 4);
		t.width = (int)be16(d + 32);
		t.height = (int)be16(d + 34);
		t.channels = (int)be16(d + 24);
		t.bits = (int)be16(d + 26);
		t.rate = (int)be16(d + 32);    // 16.16
	}
	p = findAtom(table, tableSize, "stco", &n);
	for (size_t i = 0; p && n >= 8 && i < be32(p + 4) && 8 + 4 * i + 4 <= n; i++)
		t.offsets.push_back(be32(p + 8 + 4 * i));
	p = findAtom(table, tableSize, "stsz", &n);
	if (p && n >= 12) {
		t.sampleSize = be32(p + 4);
		t.sampleCount = be32(p + 8);
		for (size_t i = 0; !t.sampleSize && i < t.sampleCount && 12 + 4 * i + 4 <= n; i++)
			t.sizes.push_back(be32(p + 12 + 4 * i));
	}
	p = findAtom(table, tableSize, "stsc", &n);
	for (size_t i = 0; p && n >= 8 && i < be32(p + 4) && 8 + 12 * i + 12 <= n; i++)
		t.toChunk.push_back(std::make_pair(be32(p + 8 + 12 * i), be32(p + 8 + 12 * i + 4)));
	p = findAtom(table, tableSize, "stts", &n);
	for (size_t i = 0; p && n >= 8 && i < be32(p + 4) && 8 + 8 * i + 8 <= n; i++)
		t.times.push_back(std::make_pair(be32(p + 8 + 8 * i), be32(p + 8 + 8 * i + 4)));
	return !t.offsets.empty() && !t.toChunk.empty() && t.timescale;
}

/// How many samples chunk `chunk` (from 0) holds.
uint32_t samplesInChunk(const Track &t, size_t chunk) {
	uint32_t count = 0;
	for (size_t i = 0; i < t.toChunk.size() && t.toChunk[i].first <= chunk + 1; i++)
		count = t.toChunk[i].second;
	return count;
}

} // End of anonymous namespace

/* A frame is a header and strips, each a band of the picture with its own two codebooks (of 2x2 squares of colour) and the choice of entries
 * for its 4x4 blocks: one entry scaled up (V1) or four (V4). */
bool Cinepak::decode(const uint8_t *data, size_t size) {
	if (size < 10)
		return false;
	const int flags = data[0];
	const int width = (int)be16(data + 4), height = (int)be16(data + 6);
	const size_t strips = be16(data + 8);
	if (!width || !height || width > 2048 || height > 2048 || strips > 64)
		return false;
	if (width != _width || height != _height) {
		_width = width;
		_height = height;
		_picture.assign((size_t)width * height * 3, 0);
		_strips.clear();
	}
	if (_strips.size() < strips)
		_strips.resize(strips);
	size_t p = 10;
	int bottom = 0;
	for (size_t s = 0; s < strips && p + 12 <= size; s++) {
		const size_t length = be16(data + p + 2);
		int y1 = (int)be16(data + p + 4), x1 = (int)be16(data + p + 6), y2 = (int)be16(data + p + 8), x2 = (int)be16(data + p + 10);
		if (!y1) {      // placed under the one before
			y1 = bottom;
			y2 += y1;
		}
		bottom = y2;
		if (length < 12 || x2 > width || y2 > height || x1 > x2 || y1 > y2)
			return false;
		// a strip starts from the codebooks of the one above unless the frame says they are its own
		if (s && !(flags & 1))
			_strips[s] = _strips[s - 1];
		const size_t end = std::min(size, p + length);
		for (size_t c = p + 12; c + 4 <= end;) {
			const int id = (int)be16(data + c);
			const size_t n = be16(data + c + 2);
			if (n < 4)
				break;
			const size_t body = std::min(n - 4, end - c - 4);
			if (id >= 0x2000 && id <= 0x2700)
				codebook((id & 0x200) ? _strips[s].v1 : _strips[s].v4, id, data + c + 4, body);
			else if (id >= 0x3000 && id <= 0x3200)
				vectors(_strips[s], id, data + c + 4, body, x1, y1, x2, y2);
			c += n;
		}
		p += length;
	}
	return true;
}

/* 0x100 in the id: only the entries a bit mask names are replaced; 0x400: grey, without the two colour bytes. */
void Cinepak::codebook(Entry *book, int id, const uint8_t *data, size_t size) {
	const size_t entry = (id & 0x400) ? 4 : 6;
	size_t p = 0;
	uint32_t mask = 0;
	for (int i = 0; i < 256; i++) {
		if (id & 0x100) {
			if (!(i & 31)) {
				if (p + 4 > size)
					return;
				mask = be32(data + p);
				p += 4;
			}
			if (!(mask & (0x80000000u >> (i & 31))))
				continue;
		}
		if (p + entry > size)
			return;
		const int u = entry == 6 ? (int8_t)data[p + 4] : 0, v = entry == 6 ? (int8_t)data[p + 5] : 0;
		for (int k = 0; k < 4; k++) {
			const int y = data[p + k];
			book[i].rgb[k][0] = clip(y + v * 2);
			book[i].rgb[k][1] = clip(y - u / 2 - v);
			book[i].rgb[k][2] = clip(y + u * 2);
		}
		p += entry;
	}
}

void Cinepak::put(int x, int y, const uint8_t *rgb, int scale) {
	for (int j = y; j < y + scale && j < _height; j++) {
		for (int i = x; i < x + scale && i < _width; i++)
			memcpy(&_picture[((size_t)j * _width + i) * 3], rgb, 3);
	}
}

/* 0x3000: every block, a bit saying whether it is V4; 0x3100: a bit says whether the block changes first; 0x3200: every block V1. */
void Cinepak::vectors(const Strip &strip, int id, const uint8_t *data, size_t size, int x1, int y1, int x2, int y2) {
	size_t p = 0;
	uint32_t mask = 0, bits = 0;
	auto bit = [&]() {
		if (!bits) {
			mask = p + 4 <= size ? be32(data + p) : 0;
			p += 4;
			bits = 32;
		}
		return (mask >> --bits) & 1;
	};
	for (int y = y1; y < y2; y += 4) {
		for (int x = x1; x < x2; x += 4) {
			if (id == 0x3100 && !bit())
				continue;
			const bool four = id != 0x3200 && bit();
			if (p + (four ? 4 : 1) > size)
				return;
			if (four) {
				for (int q = 0; q < 4; q++) {
					const Entry &e = strip.v4[data[p++]];
					for (int k = 0; k < 4; k++)
						put(x + (q & 1) * 2 + (k & 1), y + (q >> 1) * 2 + (k >> 1), e.rgb[k], 1);
				}
			} else {
				const Entry &e = strip.v1[data[p++]];
				for (int k = 0; k < 4; k++)
					put(x + (k & 1) * 2, y + (k >> 1) * 2, e.rgb[k], 2);
			}
		}
	}
}

Movie::Movie() : _file(0), _width(0), _height(0), _durationMs(0), _next(0) {
}

Movie::~Movie() {
	close();
}

void Movie::close() {
	if (_file)
		fclose(_file);
	_file = 0;
	_frames.clear();
	_sound.reset();
	_width = _height = 0;
	_durationMs = 0;
	_next = 0;
	_video = Cinepak();
}

bool Movie::open(const std::string &path, std::string *err) {
	close();
	_file = fopen(path.c_str(), "rb");
	if (!_file) {
		*err = "cannot open " + path;
		return false;
	}
	// the description ("moov") comes after the data here
	std::vector<uint8_t> moov;
	uint8_t head[8];
	for (long at = 0; !fseek(_file, at, SEEK_SET) && fread(head, 1, 8, _file) == 8;) {
		const uint32_t n = be32(head);
		if (n < 8)
			break;
		if (!memcmp(head + 4, "moov", 4)) {
			moov.resize(n - 8);
			if (fread(moov.data(), 1, moov.size(), _file) != moov.size())
				moov.clear();
			break;
		}
		at += (long)n;
	}
	size_t n;
	for (size_t i = 0;; i++) {
		const uint8_t *trak = findAtom(moov.data(), moov.size(), "trak", &n, i);
		if (!trak)
			break;
		Track t;
		if (!readTrack(trak, n, t))
			continue;
		if (!strcmp(t.type, "vide") && !strcmp(t.codec, "cvid")) {
			_width = t.width;
			_height = t.height;
			uint64_t time = 0;
			size_t sample = 0, run = 0, inRun = 0;
			for (size_t c = 0; c < t.offsets.size(); c++) {
				uint32_t offset = t.offsets[c];
				for (uint32_t k = samplesInChunk(t, c); k && sample < t.sampleCount; k--, sample++) {
					const uint32_t size = t.sampleSize ? t.sampleSize : sample < t.sizes.size() ? t.sizes[sample] : 0;
					const Frame f = {offset, size, (uint32_t)(time * 1000 / t.timescale)};
					_frames.push_back(f);
					offset += size;
					while (run < t.times.size() && inRun >= t.times[run].first) {
						run++;
						inRun = 0;
					}
					time += run < t.times.size() ? t.times[run].second : 0;
					inRun++;
				}
			}
			_durationMs = (uint32_t)(time * 1000 / t.timescale);
		} else if (!strcmp(t.type, "soun") && !strcmp(t.codec, "twos") && t.bits == 16 && t.channels > 0) {
			_sound.reset(new PcmAudio());
			_sound->rate = t.rate;
			_sound->channels = t.channels;
			for (size_t c = 0; c < t.offsets.size(); c++) {
				// a sample of this kind of track is one value of every channel
				std::vector<uint8_t> bytes((size_t)samplesInChunk(t, c) * 2 * t.channels);
				if (bytes.empty() || fseek(_file, (long)t.offsets[c], SEEK_SET))
					continue;
				const size_t got = fread(bytes.data(), 1, bytes.size(), _file);
				for (size_t b = 0; b + 1 < got; b += 2)
					_sound->samples.push_back((int16_t)be16(&bytes[b]));
			}
		}
	}
	if (_frames.empty()) {
		*err = "no Cinepak video in " + path;
		close();
		return false;
	}
	return true;
}

size_t Movie::frameAt(uint32_t ms) const {
	size_t lo = 0, hi = _frames.size();
	while (lo + 1 < hi) {
		const size_t mid = (lo + hi) / 2;
		if (_frames[mid].timeMs <= ms)
			lo = mid;
		else
			hi = mid;
	}
	return lo;
}

const std::vector<uint8_t> *Movie::picture(size_t i) {
	if (!_file || _frames.empty())
		return 0;
	i = std::min(i, _frames.size() - 1);
	for (; _next <= i; _next++) {
		std::vector<uint8_t> data(_frames[_next].size);
		if (data.empty())
			continue;       // the picture stays
		if (fseek(_file, (long)_frames[_next].offset, SEEK_SET) || fread(data.data(), 1, data.size(), _file) != data.size())
			return 0;
		_video.decode(data.data(), data.size());
	}
	return _video.picture().empty() ? 0 : &_video.picture();
}
