"""
Converts the digitized sound effects of the early Legend games (.RS files, "RealSound" style PC speaker samples) to WAV files, or describes them.

    python rs2wav.py <file.RS> [out.wav]        converts (the WAV is 8 bit unsigned mono)
    python rs2wav.py --info <file.RS> ...       prints the header fields

Format (all Gateway .RS files, checked for the 31 files of the game):
    +0   "STEVE"
    +5   version (2)
    +6   timer divisor of the sample rate: the PIT runs at 1193182 Hz, so the rate is 1193182 / divisor (0x48 -> 16572 Hz)
    +7   number of data bytes after the 32 byte header (word), the last one is 0 (terminator)
    +9   2 bytes 0 and 21 bytes of a fixed preamble (CC CC CC CB 33 33 33 33 33 33 8C CC ...); not played by the game
    +32  samples: byte values 1 .. divisor - 4 = the count loaded into the speaker's timer channel (the width of a pulse, i.e. pulse width modulation: the level of a sample
         is the count). Silence is about 31..36. One chunk per file; a file could hold several chunks one after the other.
The samples are therefore unsigned PCM of about 6 bits whose range is 1..68: for 8 bit unsigned PCM (ScummVM's raw audio flags) scale with  (v - 34.5) * 255 / 67 + 128
(or simply play it raw at 16572 Hz as the quiet 6 bit signal it is).
"""
import struct
import sys
import wave


def chunks(d):
    pos = 0
    while pos + 32 <= len(d) and d[pos:pos + 5] == b"STEVE":
        divisor = d[pos + 6]
        count = d[pos + 7] | (d[pos + 8] << 8)
        yield divisor, d[pos + 32:pos + 32 + count], pos
        pos += 32 + count
    if pos != len(d):
        raise ValueError("%d unexpected bytes at the end" % (len(d) - pos))


def convert(path, out):
    d = open(path, "rb").read()
    rate = None
    pcm = bytearray()
    for divisor, data, pos in chunks(d):
        rate = int(round(1193182.0 / divisor))
        end = data.find(0)
        if end >= 0:
            data = data[:end]          # 0 ends the data
        mid, span = (divisor - 3) / 2.0, (divisor - 5) / 2.0
        for v in data:
            pcm.append(max(0, min(255, int(round(128 + (v - mid) / span * 100)))))
    w = wave.open(out, "wb")
    w.setnchannels(1)
    w.setsampwidth(1)
    w.setframerate(rate)
    w.writeframes(bytes(pcm))
    w.close()
    return rate, len(pcm)


def main():
    if len(sys.argv) >= 3 and sys.argv[1] == "--info":
        for p in sys.argv[2:]:
            d = open(p, "rb").read()
            for divisor, data, pos in chunks(d):
                print("%s: chunk at %d, divisor %d (%d Hz), %d bytes, min %d max %d" % (p, pos, divisor, 1193182 // divisor, len(data), min(x for x in data if x), max(data)))
        return
    if len(sys.argv) < 2:
        print(__doc__)
        return
    out = sys.argv[2] if len(sys.argv) > 2 else sys.argv[1].rsplit(".", 1)[0] + ".wav"
    rate, n = convert(sys.argv[1], out)
    print("%s: %d samples at %d Hz" % (out, n, rate))


main()
