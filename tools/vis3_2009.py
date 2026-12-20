#!/usr/bin/env python3
"""Lists and extracts the entries of the VIS3 containers of The Whispered World (2009 build, TWW.exe of 20 Jul 2009).

The 2009 container differs from the one of the Deponia builds: the entry count and the entries of the directory are little endian (Deponia: big
endian) and the key is the MD5 of the UTF-16 form of the password (Deponia 1: the narrow form); the password of the data is VSADV3PL.

Usage:
    tools/vis3_2009.py list <container> [password]            one line for each entry: index, offset, stored size, size, flags, first bytes
    tools/vis3_2009.py extract <container> <index> <out> [password]
    tools/vis3_2009.py survey <game folder> [password]        the flags and the kinds of the entries of all containers of the game

The flags of an entry (the same as in src/vis-5.0.1-2017/baselib/file.h): 1 zlib, 2 XORed with the key (the first 16 hexadecimal digits of the MD5,
over and over), 4 the first 0x12C bytes XORed, 8 the width and height of a PNG header XORed (not decoded here), 0x10 compressed in chunks (not decoded
here). The offsets are relative to the end of the directory ("VIS3", the count, "HDR", the entries, "END").
"""
import hashlib
import os
import struct
import sys
import zlib

PASSWORD = "VSADV3PL"


def key_of(password):
    return hashlib.md5(password.encode("utf-16-le")).hexdigest()[:16].encode()


def xor(data, key):
    # (the key is 16 bytes: the XOR is done on 16 byte blocks with integers, which is quick enough for the 58 MB project)
    if not data:
        return data
    block = int.from_bytes(key, "little")
    count = len(data)
    padded = data + b"\0" * (-count % 16)
    out = bytearray(len(padded))
    view = memoryview(padded)

    for i in range(0, len(padded), 16):
        out[i:i + 16] = (int.from_bytes(view[i:i + 16], "little") ^ block).to_bytes(16, "little")

    return bytes(out[:count])


class Container:
    def __init__(self, path, password=PASSWORD):
        self.path = path
        self.key = key_of(password)

        with open(path, "rb") as f:
            head = f.read(8)

            if head[:4] != b"VIS3":
                raise ValueError("%s is not a VIS3 container" % path)

            self.count = struct.unpack("<I", head[4:])[0]
            directory = xor(f.read(self.count * 16 + 6), self.key)

        if directory[:3] != b"HDR" or directory[-3:] != b"END":
            raise ValueError("%s: the directory does not decrypt (another password, or the big endian count of the later builds)" % path)

        self.base = 8 + self.count * 16 + 6
        self.entries = [struct.unpack_from("<IIII", directory, 3 + i * 16) for i in range(self.count)]

    def raw(self, index):
        offset, size, _, _ = self.entries[index]

        with open(self.path, "rb") as f:
            f.seek(self.base + offset)
            return f.read(size)

    def data(self, index):
        _, _, length, flags = self.entries[index]
        data = self.raw(index)

        if flags & 2:
            data = xor(data, self.key)
        elif flags & 4:
            data = xor(data[:0x12C], self.key) + data[0x12C:]

        if flags & 1:
            data = zlib.decompress(data)

        return data


def kind(data):
    if data[:8] == b"\x89PNG\r\n\x1a\n":
        return "png"
    if data[:4] == b"OggS":
        return "ogg"
    if data[:3] == b"\xff\xd8\xff":
        return "jpeg"
    if data[:5] == b"<?xml":
        return "xml"
    if data[:4] == b"RIFF":
        return "riff"
    if data[:3] == b"ID3" or data[:2] == b"\xff\xfb":
        return "mp3"
    if data[:4] == b"\x1aE\xdf\xa3":
        return "matroska"
    return "?"


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 1

    command = argv[1]

    if command == "list":
        container = Container(argv[2], argv[3] if len(argv) > 3 else PASSWORD)

        for i, (offset, size, length, flags) in enumerate(container.entries):
            try:
                head = container.data(i)[:12] if length < 8 * 1024 * 1024 else b""
            except Exception as error:
                head = b"(%s)" % str(error).encode()

            print("%5d %10d %9d %9d flags %2d %s %r" % (i, offset, size, length, flags, kind(head), head[:8]))
    elif command == "extract":
        container = Container(argv[2], argv[5] if len(argv) > 5 else PASSWORD)

        with open(argv[4], "wb") as out:
            out.write(container.data(int(argv[3])))
    elif command == "survey":
        password = argv[3] if len(argv) > 3 else PASSWORD

        for folder, _, files in os.walk(argv[2]):
            for name in sorted(files):
                path = os.path.join(folder, name)

                with open(path, "rb") as f:
                    if f.read(4) != b"VIS3":
                        continue

                try:
                    container = Container(path, password)
                except ValueError as error:
                    print(os.path.relpath(path, argv[2]), "-", error)
                    continue

                kinds = {}
                flags = {}

                for i, entry in enumerate(container.entries):
                    flags[entry[3]] = flags.get(entry[3], 0) + 1

                    try:
                        label = kind(container.data(i)[:12]) if entry[2] < 8 * 1024 * 1024 else "big"
                    except Exception:
                        label = "error"

                    kinds[label] = kinds.get(label, 0) + 1

                print("%s: %d entries, flags %s, kinds %s" % (os.path.relpath(path, argv[2]), container.count, flags, kinds))
    else:
        print(__doc__)
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
