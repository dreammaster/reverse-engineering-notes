#!/usr/bin/env python3
"""Reads the VIS5 container of engine 5.3.x (Not Another Weekend, Nine Noir Lives, Dude, Where Is My Beer?).

    python tools/vis5.py <file.vis>                       summary: entries by kind (the magic of the data) and size
    python tools/vis5.py <file.vis> --list                one line per entry: index, name hash, container, offset, size, flags, magic
    python tools/vis5.py <file.vis> --extract <dir>       writes every entry to <dir>/<hash>.<ext> (a new directory)
    python tools/vis5.py <file.vis> --vbin <out>          writes the decompressed VBIN (the compiled project: scenes, characters, texts)
    python tools/vis5.py <file.vis> --password <text>     for a container that is not made with the player's own password

Layout (found in TComposedFile::InitEntries of Not Another Weekend's executable, and the same in Nine Noir Lives):
  "VIS5", the big endian count n, then a directory of n * 20 + 6 bytes, then the data.
  The directory is XORed, over and over, with the first 16 hexadecimal digits of the MD5 of the password (TMemoryBuffer::Decrypt with
  MD5String). The player's password is the global `passw` = "AGAME4VISPL4" (set in the static initialisers, the same one for
  Not Another Weekend and Nine Noir Lives; Deponia and earlier have one per game, VIS3, see find_vis_password.py).
  Plain text of the directory: "HDR", n name hashes (big endian, ascending: a binary search finds the entry), n records of
  four big endian 32 bit numbers {container, offset, size, flags}, "END".
  - The hash of a name is Jenkins' one-at-a-time hash of the characters of the path, backslashes turned into slashes
    (TComposedFileManager::GetComposedFileInfo), **computed in 64 bits** (the shifts to the right pull in the bits above the 32nd; the
    low 32 bits are kept at the end): TComposedFile::HashName in src/vis-5.3-2024. The names themselves are not in the container; the paths of the
    project (the strings of the VBIN, e.g. "Interface/Notemap/Notemap_2024_JANUARY.webp") hash to 8,371 of the 8,384 entries of naw.vis.
  - container: 1 in Not Another Weekend (everything is in this file). In Nine Noir Lives it is the number of the file (52, 178,
    192 ...: Character<n>.vc, Scene<n>.vs ... lie beside the .vis) the data is in.
  - offset: absolute in the file (not relative to the end of the directory as in VIS3); size: bytes in the file, stored as they are
    (no compression: the images are WebP "RIFF", sounds Ogg "OggS", movies Matroska 1A45DFA3).
  - flags: 8 image, 64 and 0 other kinds (see the summary).
  - One entry begins with "VBIN": 16 bytes (the magic, 0x00011004, the size it is unpacked to, the size of the zlib stream), then a
    zlib stream. That is the project of the game in binary form (what the XML of the older engines is).
"""
import collections
import hashlib
import os
import struct
import sys
import zlib

PASSWORD = b"AGAME4VISPL4"
MAGICS = {b"RIFF": "webp", b"OggS": "ogg", b"\x1a\x45\xdf\xa3": "mkv", b"VBIN": "vbin", b"\x00\x01\x00\x00": "ttf"}


class Container:
    def __init__(self, path, password=PASSWORD):
        self.path = path
        self.stream = open(path, "rb")

        if self.stream.read(4) != b"VIS5":
            raise ValueError("not a VIS5 container")

        count = struct.unpack(">I", self.stream.read(4))[0]
        size = count * 20 + 6
        key = hashlib.md5(password).hexdigest()[:16].encode()
        cipher = self.stream.read(size)
        plain = bytes(b ^ key[i % 16] for i, b in enumerate(cipher))

        if plain[:3] != b"HDR" or plain[-3:] != b"END":
            raise ValueError("the directory does not read HDR ... END: another password")

        self.hashes = struct.unpack(">%dI" % count, plain[3:3 + 4 * count])
        base = 3 + 4 * count
        self.records = [struct.unpack(">IIII", plain[base + 16 * i:base + 16 * i + 16]) for i in range(count)]

    def read(self, index):
        _, offset, size, _ = self.records[index]
        self.stream.seek(offset)
        return self.stream.read(size)

    def magic(self, index):
        """The first four bytes of the data; b"" when the entry is in another file (container other than 1)."""
        if self.records[index][0] != 1:
            return b""

        self.stream.seek(self.records[index][1])
        return self.stream.read(4)


def kind(magic):
    return MAGICS.get(magic, magic.hex() or "(other file)")


def main():
    args = sys.argv[1:]
    password = PASSWORD

    if "--password" in args:
        at = args.index("--password")
        password = args[at + 1].encode()
        del args[at:at + 2]

    if not args:
        print(__doc__)
        return 1

    container = Container(args[0], password)
    rest = args[1:]
    count = len(container.records)

    if rest[:1] == ["--list"]:
        for i, (hash_, (cont, offset, size, flags)) in enumerate(zip(container.hashes, container.records)):
            print("%6d %08x %4d %10d %9d %3d %s" % (i, hash_, cont, offset, size, flags, kind(container.magic(i))))
    elif rest[:1] == ["--extract"]:
        os.makedirs(rest[1])

        for i in range(count):
            with open(os.path.join(rest[1], "%08x.%s" % (container.hashes[i], kind(container.magic(i)))), "wb") as out:
                out.write(container.read(i))
    elif rest[:1] == ["--vbin"]:
        for i in range(count):
            if container.magic(i) == b"VBIN":
                data = container.read(i)
                version, unpacked, packed = struct.unpack("<III", data[4:16])
                raw = zlib.decompress(data[16:])
                print("VBIN: version %#x, %d bytes unpacked (%d in the header), %d packed" % (version, len(raw), unpacked, packed))

                with open(rest[1], "wb") as out:
                    out.write(raw)
    else:
        sizes = collections.Counter()
        numbers = collections.Counter()
        containers = collections.Counter()

        for i, (cont, _, size, flags) in enumerate(container.records):
            key = (kind(container.magic(i)), flags)
            numbers[key] += 1
            sizes[key] += size
            containers[cont] += 1

        print("%s: %d entries, in %d containers (numbers %s...)" % (args[0], count, len(containers), sorted(containers)[:5]))

        for key, number in numbers.most_common():
            print("  %-8s flags %3d: %6d entries, %12d bytes" % (key[0], key[1], number, sizes[key]))

    return 0


if __name__ == "__main__":
    sys.exit(main())
