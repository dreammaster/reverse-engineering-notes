#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#include "baselib/matroska.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); failures++; } } while (0)

typedef std::vector<unsigned char> Bytes;

// The Ogg movies of The Whispered World (2009) as the reader of Matroska files reads them (baselib/matroskaOgg.cpp): a Theora video and a
// Vorbis audio track made here, with the headers on pages of their own, packets that end in a page and one that goes on in the next, and the
// file with its first 0x12C bytes scrambled as the files "video.vvNNN" are.

static void put(Bytes &out, const Bytes &more) {
	out.insert(out.end(), more.begin(), more.end());
}

static Bytes bytesOf(const char *text, size_t size) {
	return Bytes(text, text + size);
}

/** A page of the stream `serial`: `segments` are the lacing values, the payload is as long as they say. */
static Bytes page(unsigned serial, int flags, unsigned long long granule, const std::vector<int> &segments, const Bytes &payload) {
	Bytes out = bytesOf("OggS", 4);

	out.push_back(0);
	out.push_back(static_cast<unsigned char>(flags));

	for (int i = 0; i < 8; i++)
		out.push_back(static_cast<unsigned char>(granule >> (8 * i)));

	for (int i = 0; i < 4; i++)
		out.push_back(static_cast<unsigned char>(serial >> (8 * i)));

	for (int i = 0; i < 8; i++)
		out.push_back(0);   // the number of the page and the checksum (not looked at)

	out.push_back(static_cast<unsigned char>(segments.size()));

	for (int length : segments)
		out.push_back(static_cast<unsigned char>(length));

	put(out, payload);
	return out;
}

/** A packet of `size` bytes whose first bytes are `head` and the rest is `fill`. */
static Bytes packet(const Bytes &head, size_t size, unsigned char fill) {
	Bytes out = head;

	out.resize(size, fill);
	return out;
}

static Bytes theoraIdent() {
	Bytes out = packet(bytesOf("\x80theora", 7), 42, 0);

	out[14] = 0;
	out[15] = 0;
	out[16] = 64;    // the picture is 64 x 48
	out[17] = 0;
	out[18] = 0;
	out[19] = 48;
	out[25] = 25;    // 25 pictures a second (the numerator is at 22, four bytes)
	out[29] = 1;
	return out;
}

static Bytes vorbisIdent() {
	Bytes out = packet(bytesOf("\x01vorbis", 7), 30, 0);

	out[11] = 2;     // channels
	out[12] = 0x44;  // 44100 (little endian)
	out[13] = 0xAC;
	out[14] = 0;
	out[15] = 0;
	return out;
}

static Bytes makeFile() {
	Bytes file;
	const Bytes tIdent = theoraIdent(), tComment = packet(bytesOf("\x81theora", 7), 20, 1), tSetup = packet(bytesOf("\x82theora", 7), 100, 2);
	const Bytes vIdent = vorbisIdent(), vComment = packet(bytesOf("\x03vorbis", 7), 20, 3), vSetup = packet(bytesOf("\x05vorbis", 7), 100, 4);

	// the first pages: the beginning of both streams, then the other headers
	put(file, page(1, 2, 0, {static_cast<int>(tIdent.size())}, tIdent));
	put(file, page(2, 2, 0, {static_cast<int>(vIdent.size())}, vIdent));

	Bytes both = tComment;

	put(both, tSetup);
	put(file, page(1, 0, 0, {static_cast<int>(tComment.size()), static_cast<int>(tSetup.size())}, both));
	both = vComment;
	put(both, vSetup);
	put(file, page(2, 0, 0, {static_cast<int>(vComment.size()), static_cast<int>(vSetup.size())}, both));

	// the video: a key frame (the first byte has no 0x40), an inter frame, a packet with nothing in it (the picture is shown again), another key frame
	Bytes video = packet(Bytes{0x00}, 4, 9);

	put(video, packet(Bytes{0x40}, 3, 8));
	put(video, packet(Bytes{0x40}, 0, 0));
	put(video, packet(Bytes{0x00}, 2, 7));
	put(file, page(1, 0, 3, {4, 3, 0, 2}, video));

	// the audio: two packets that end in a page that ends at 44100 samples
	Bytes audio = packet(Bytes{0x77}, 10, 5);

	put(audio, packet(Bytes{0x78}, 12, 6));
	put(file, page(2, 0, 44100, {10, 12}, audio));

	// a packet of 300 bytes that is split in two pages (255 and 45), the second page ending at 88200 samples
	Bytes big = packet(Bytes{0x79}, 300, 0);

	for (size_t i = 1; i < big.size(); i++)
		big[i] = static_cast<unsigned char>(i);

	put(file, page(2, 0, ~0ULL, {255}, Bytes(big.begin(), big.begin() + 255)));
	put(file, page(2, 5, 88200, {45}, Bytes(big.begin() + 255, big.end())));
	return file;
}

static void write(const char *path, const Bytes &data) {
	std::ofstream out(path, std::ios::binary);

	out.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
}

static void checkFile(const char *path) {
	TMatroskaFile ogg;

	CHECK(ogg.Open(path));

	const std::vector<TMatroskaFile::Track> &tracks = ogg.GetTracks();

	CHECK(tracks.size() == 2);

	const TMatroskaFile::Track *video = ogg.FindTrack(TMatroskaFile::kVideo);
	const TMatroskaFile::Track *audio = ogg.FindTrack(TMatroskaFile::kAudio);

	CHECK(video && video->_codecId == "V_THEORA" && video->_width == 64 && video->_height == 48);
	CHECK(video && video->_defaultDurationNs == 40000000 && video->_language == "eng");
	CHECK(audio && audio->_codecId == "A_VORBIS" && audio->_sampleRate == 44100.0 && audio->_channels == 2);

	// the codec private data: three headers with the lacing of Xiph (2, the sizes of the first two, the headers)
	if (video) {
		CHECK(video->_codecPrivate.size() == 1 + 2 + 42 + 20 + 100 && video->_codecPrivate[0] == 2);
		CHECK(video->_codecPrivate[1] == 42 && video->_codecPrivate[2] == 20 && video->_codecPrivate[3] == 0x80);
	}

	const std::vector<TMatroskaFile::Block> &blocks = ogg.GetBlocks();

	CHECK(blocks.size() == 4 + 2 + 1);

	if (blocks.size() == 7 && video && audio) {
		// the pictures: 40 milliseconds each, the key frames told by the first bit of the packet
		CHECK(blocks[0]._track == video->_number && blocks[0]._timeMs == 0 && blocks[0]._keyFrame && blocks[0]._size == 4);
		CHECK(blocks[1]._timeMs == 40 && !blocks[1]._keyFrame && blocks[1]._size == 3);
		CHECK(blocks[2]._timeMs == 80 && !blocks[2]._keyFrame && blocks[2]._size == 0);
		CHECK(blocks[3]._timeMs == 120 && blocks[3]._keyFrame && blocks[3]._size == 2);

		// the audio: the packets of the page that ends at one second share it; the next begins there
		CHECK(blocks[4]._track == audio->_number && blocks[4]._timeMs == 0 && blocks[4]._size == 10);
		CHECK(blocks[5]._timeMs == 500 && blocks[5]._size == 12);
		CHECK(blocks[6]._timeMs == 1000 && blocks[6]._size == 300);

		std::vector<unsigned char> data;

		CHECK(ogg.ReadBlock(blocks[1], data) && data.size() == 3 && data[0] == 0x40 && data[1] == 8);
		CHECK(ogg.ReadBlock(blocks[5], data) && data.size() == 12 && data[0] == 0x78 && data[11] == 6);
		// the packet that was split in two pages comes whole
		CHECK(ogg.ReadBlock(blocks[6], data) && data.size() == 300 && data[0] == 0x79 && data[100] == 100 && data[299] == (299 & 255));
	}

	CHECK(ogg.GetDurationMs() == 2000);   // the audio ends at 88200 samples
	ogg.Close();
}

int main() {
	setvbuf(stdout, nullptr, _IONBF, 0);

	Bytes file = makeFile();

	CHECK(file.size() > 0x12C);

	// the file as it is
	write("ogg_made.ogv", file);
	checkFile("ogg_made.ogv");

	// the file with the first 0x12C bytes scrambled by the key of the movies ("MPGV3VIS": its MD5 in UTF-16, the first 16 hexadecimal digits)
	const char key[] = "fe32af6405d4c825";
	Bytes scrambled = file;

	for (size_t i = 0; i < 0x12C; i++)
		scrambled[i] ^= static_cast<unsigned char>(key[i % 16]);

	write("ogg_scrambled.ogv", scrambled);
	checkFile("ogg_scrambled.ogv");

	// a file that is neither Matroska nor Ogg
	Bytes junk(400, 0x55);

	write("ogg_junk.ogv", junk);

	TMatroskaFile none;

	CHECK(!none.Open("ogg_junk.ogv"));

	// an Ogg file with no video (only audio) is not a movie
	Bytes audioOnly;
	const Bytes vIdent = vorbisIdent();

	put(audioOnly, page(2, 2, 0, {static_cast<int>(vIdent.size())}, vIdent));
	put(audioOnly, page(2, 0, 0, {20, 100}, packet(Bytes{0x03}, 120, 1)));
	audioOnly.resize(500, 0);
	write("ogg_audio.ogv", audioOnly);

	TMatroskaFile audio;

	CHECK(!audio.Open("ogg_audio.ogv"));

	printf("%d failures\n", failures);
	return failures ? 1 : 0;
}
