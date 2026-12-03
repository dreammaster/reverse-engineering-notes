#!/usr/bin/env python3
"""Extracts the id -> name table of engine 5.3 straight from the executable (no IDA listing needed).

In 5.3 the names are narrow strings, added by TXMLNames::InitXMLNamesIntern() and TVisionaireGame::InitXMLNames() with calls of
TXMLNames::AddXMLName(char const *, int, bool) (the clone `.constprop.171` in the first, which has the bool folded in):
    mov esi, <id> ; mov edi, <address of the name> ; [mov edx, <bool>] ; call AddXMLName
so the code is scanned for the two immediates before each call (non-PIE: the addresses are absolute).

Usage: python tools/extract_xml_names53.py <executable> [out.tsv]       (readelf must be on the path)
Output: id (decimal), id (hex), name; the same layout as the tsv of extract_xml_names.py without the label columns.
"""
import re
import struct
import subprocess
import sys


def segments(data):
    phoff = struct.unpack_from("<Q", data, 0x20)[0]
    entsize, num = struct.unpack_from("<HH", data, 0x36)
    result = []

    for k in range(num):
        kind, _, off, vaddr, _, filesz, _, _ = struct.unpack_from("<IIQQQQQQ", data, phoff + k * entsize)

        if kind == 1:
            result.append((off, vaddr, filesz))

    return result


def symbols(path):
    text = subprocess.run(["readelf", "-sW", path], capture_output=True, text=True).stdout
    table = {}

    for line in text.splitlines():
        parts = line.split()

        if len(parts) >= 8 and parts[3] == "FUNC":
            table[parts[7]] = (int(parts[1], 16), int(parts[2]))

    return table


def main():
    path = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else "manifest/xml_names53.tsv"
    data = open(path, "rb").read()
    segs = segments(data)

    def at(vaddr):
        for off, va, size in segs:
            if va <= vaddr < va + size:
                return off + vaddr - va

        return None

    def cstring(vaddr):
        where = at(vaddr)

        if where is None:
            return None

        end = data.index(b"\0", where)
        return data[where:end].decode("utf-8", "replace")

    table = symbols(path)
    # (the compiler made clones of the function, `.constprop.N`, `.isra.N`: calls of any of them add a name)
    adders = {value[0] for key, value in table.items() if key.startswith("_ZN9TXMLNames10AddXMLNameEPKcib")}
    names = {}

    for func in ("_ZN9TXMLNames18InitXMLNamesInternEv", "_ZN15TVisionaireGame12InitXMLNamesEv"):
        start, size = table[func]
        code = data[at(start):at(start) + size]

        # (every position is tried: a 0xE8 byte inside an address or a displacement would otherwise swallow the opcode that follows)
        for call in re.finditer(rb"(?=\xe8(....))", code, re.S):
            target = (start + call.start() + 5 + struct.unpack("<i", call.group(1))[0]) & 0xFFFFFFFF

            if target not in adders:
                continue

            # mov esi, <id> ; mov edi, <address> [; mov edx, <bool>] right before the call (anchored: a stray 0xBE byte inside the
            # displacement of an earlier call must not be taken for the start of the `mov esi`)
            window = code[max(0, call.start() - 20):call.start()]
            found = re.search(rb"\xbe(....)\xbf(....)(?:\xba....)?$", window, re.S)

            if found:
                ident = struct.unpack("<I", found.group(1))[0]
                name = cstring(struct.unpack("<I", found.group(2))[0])
            else:
                # (other orders of the three moves: the last of each, in a wider window)
                window = code[max(0, call.start() - 48):call.start()]
                ids = re.findall(rb"\xbe(....)", window, re.S)
                addrs = re.findall(rb"\xbf(....)", window, re.S)

                if not ids or not addrs:
                    continue

                ident = struct.unpack("<I", ids[-1])[0]
                name = cstring(struct.unpack("<I", addrs[-1])[0])

            if name is not None:
                names.setdefault(ident, name)

    with open(out, "w", encoding="utf-8", newline="\n") as stream:
        stream.write("id\thex\tname\n")

        for ident in sorted(names):
            stream.write("%d\t%x\t%s\n" % (ident, ident, names[ident]))

    print(len(names), "names, ids", min(names), "to", max(names))


main()
