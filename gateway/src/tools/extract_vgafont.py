"""
Extracts the VGA ROM fonts (8x16 and 8x8, 256 characters each) that the BIOS text output (int 10h, AH=09h) draws in graphics modes from the source of DOSBox
(src/ints/int10_memory.cpp: int10_font_16, int10_font_08) into a binary file: 4096 bytes of the 8x16 font, then 2048 bytes of the 8x8 font.

    python extract_vgafont.py <dosbox src dir> <out file>

The port (hw.cpp) reads the file named by GW_VGAFONT, or VGAFONT.BIN in the game folder. The font data is not part of the repository.
"""
import os
import re
import sys


def array(text, name, size):
    m = re.search(r"Bit8u %s\[[^\]]*\]\s*=\s*\{(.*?)\};" % name, text, re.S)
    if not m:
        raise SystemExit("array %s not found" % name)
    body = re.sub(r"/\*.*?\*/", "", m.group(1), flags=re.S)
    body = re.sub(r"//[^\n]*", "", body)
    vals = [int(v, 0) for v in re.findall(r"0x[0-9A-Fa-f]+|\b\d+\b", body)]
    if len(vals) != size:
        raise SystemExit("%s has %d values, expected %d" % (name, len(vals), size))
    return bytes(vals)


def main():
    src = sys.argv[1]
    out = sys.argv[2]
    text = open(os.path.join(src, "ints", "int10_memory.cpp"), encoding="utf-8", errors="replace").read()
    data = array(text, "int10_font_16", 256 * 16) + array(text, "int10_font_08", 256 * 8)
    open(out, "wb").write(data)
    print("wrote", out, len(data), "bytes")


if __name__ == "__main__":
    main()
