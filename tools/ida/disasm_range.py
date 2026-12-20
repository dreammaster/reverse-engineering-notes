"""Writes the disassembly of the ranges in build/tww/range_in.txt (lines of "start end", hexadecimal) to build/tww/range_out.txt."""
import idc
import idautils

with open(r"C:\dev\visionnaire\build\tww\range_out.txt", "w") as out:
    for line in open(r"C:\dev\visionnaire\build\tww\range_in.txt"):
        words = line.split()

        if len(words) < 2:
            continue

        start, end = int(words[0], 16), int(words[1], 16)
        ea = start

        while ea < end:
            out.write("%x  %s\n" % (ea, idc.generate_disasm_line(ea, 0)))
            ea = idc.next_head(ea, end)

        out.write("\n")

print("disasm done")
