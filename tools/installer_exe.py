#!/usr/bin/env python3
"""Looks at the engine executable of a GOG Linux installer (.sh) without unpacking the game.

A GOG installer is a shell script with a zip appended, so the zip's directory can be read and one file taken out of it.

    python tools/installer_exe.py <installer.sh>                  lists the executables in it (a file with the execute bit, over 500 KB)
    python tools/installer_exe.py <installer.sh> <member> <dir>   takes one out into <dir> (a new directory; the file is never run) and
                                                                  reports on it
    python tools/installer_exe.py --report <elf file>             reports on an executable that is already out

The report says what the engine's own start-up code logs: "Engine Version: %s (Build %d from Build date: %s)" is a wide string in .rodata,
and the code that logs it loads the date, the build number and the version as three immediate addresses/numbers next to the one of the
format string (the strings themselves are not next to each other, so a search for "5.0.1" finds other things: Lua's, a library's). It also
says which of .symtab and DWARF the file has and whether the DWARF is of the engine or of a library that is linked in statically
(what the DWARF names, from .debug_str: SDL2 for Deponia 1 and many others, Assimp for Not Another Weekend; none of the files looked at
so far has DWARF for the engine itself).
"""
import os
import re
import struct
import subprocess
import sys
import zipfile


def segments(data):
    phoff = struct.unpack_from("<Q", data, 0x20)[0]
    entsize, num = struct.unpack_from("<HH", data, 0x36)
    result = []

    for k in range(num):
        kind, flags, off, vaddr, _, filesz, _, _ = struct.unpack_from("<IIQQQQQQ", data, phoff + k * entsize)

        if kind == 1:
            result.append((off, vaddr, filesz, flags))

    return result


def file_to_vaddr(segs, offset):
    for off, vaddr, size, _ in segs:
        if off <= offset < off + size:
            return vaddr + offset - off

    return None


def vaddr_to_file(segs, vaddr):
    for off, va, size, _ in segs:
        if va <= vaddr < va + size:
            return off + vaddr - va

    return None


def wide_string(data, offset):
    chars = []

    while offset + 4 <= len(data):
        code = struct.unpack_from("<I", data, offset)[0]

        if code == 0 or code > 0x10FFFF:
            break

        chars.append(chr(code))
        offset += 4

    return "".join(chars)


def engine_version(data):
    """[(date, build number, version)] from the code that logs the engine version (one per reference to the format string)."""
    segs = segments(data)
    at = data.find("Engine Version: %s".encode("utf-32-le"))

    if at < 0:
        return None

    target = file_to_vaddr(segs, at)
    found = []

    for off, vaddr, size, flags in segs:
        if not flags & 1:
            continue

        code = data[off:off + size]

        for ref in re.finditer(re.escape(struct.pack("<I", target)), code):
            start = max(0, ref.start() - 100)
            window = code[start:ref.start() + 120]
            strings = []
            numbers = []

            # (mov r32, imm32: the arguments of the call are loaded one by one)
            for mov in re.finditer(rb"[\xb8-\xbf](....)", window, re.S):
                value = struct.unpack("<I", mov.group(1))[0]
                where = vaddr_to_file(segs, value) if value > 0x400000 else None

                if where is not None:
                    text = wide_string(data, where)

                    if text and all(32 <= ord(c) < 127 for c in text):
                        strings.append(text)
                elif 1000 < value < 1400:
                    numbers.append(value)

            date = [s for s in strings if re.fullmatch(r"[A-Z][a-z]{2} [ 0-9][0-9] [0-9]{4}", s)]
            version = [s for s in strings if re.fullmatch(r"[0-9]+(\.[0-9]+){1,2}", s)]
            # (the build number is the number right after the date's address in the call; the first one found before the format string is
            # something else in some builds, so the last one is taken)
            found.append((date[0] if date else None, numbers[-1] if numbers else None, version[0] if version else None))

    return found


def sections(path):
    text = subprocess.run(["readelf", "-SW", path], capture_output=True, text=True).stdout
    return sorted(set(re.findall(r"\.debug_[a-z_]+|\.symtab", text)))


def debug_names(path):
    """What the DWARF is of: the directories of the source files named in .debug_str, by how many."""
    text = subprocess.run(["readelf", "-p", ".debug_str", "-W", path], capture_output=True, text=True).stdout
    names = re.findall(r"\]\s+(/[^\s]*\.(?:cpp|c|cc|h))$", text, re.M)
    counts = {}

    for name in names:
        directory = os.path.dirname(name)
        counts[directory] = counts.get(directory, 0) + 1

    engine = len(re.findall(r"vsplayer|vscommon|TGameControl", text))
    return sorted(counts.items(), key=lambda item: -item[1])[:4], engine


def report(path):
    with open(path, "rb") as stream:
        data = stream.read()

    print(os.path.basename(path), len(data), "bytes")
    print("  engine version (date, build, release):", engine_version(data))
    secs = sections(path)
    print("  sections:", " ".join(secs) or "none")
    symbols = subprocess.run(["readelf", "-s", "-W", path], capture_output=True, text=True).stdout
    defined = [line.split()[-1] for line in symbols.splitlines() if " FUNC " in line and " UND " not in line]
    print("  defined functions: %d, methods of T classes: %d" % (len(defined), sum(1 for n in defined if re.match(r"_ZN\d+T[A-Z]", n))))

    if any(s.startswith(".debug_info") for s in secs):
        top, engine = debug_names(path)
        print("  DWARF names (directory, files):", top, "| mentions of the engine's own names in .debug_str:", engine)


def main():
    args = sys.argv[1:]

    if len(args) == 2 and args[0] == "--report":
        report(args[1])
    elif len(args) == 1:
        for info in zipfile.ZipFile(args[0]).infolist():
            if (info.external_attr >> 16) & 0o111 and info.file_size > 500000 and ".so" not in info.filename:
                print("%12d %s" % (info.file_size, info.filename))
    elif len(args) == 3:
        os.makedirs(args[2])   # new: it fails when the directory is there
        out = os.path.join(args[2], os.path.basename(args[1]))

        with open(out, "wb") as stream:
            stream.write(zipfile.ZipFile(args[0]).read(args[1]))

        report(out)
    else:
        print(__doc__)


if __name__ == "__main__":
    main()
