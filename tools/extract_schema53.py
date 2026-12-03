#!/usr/bin/env python3
"""Extracts the game-data schema of engine 5.3 from an IDA .asm export (what extract_schema.py does for 5.0.x).

In 5.3 a record class TT<Name> has `CreateTypeGroup(TVisionaire *)`, which news the TTypeGroup
(`TTypeGroup(TVisionaire *, int description, eVisionaireTable table, eSaveGame, int, int, int, int)`) and
`InitType(TTypeGroup &, int, int)`, which has one TTypeData constructor + AddType per field. The arguments are plain
`mov`/`xor`/`push` immediates, so the tables can be read off mechanically.

Usage: python tools/extract_schema53.py <listing.asm> <names.tsv> <out dir>
  names.tsv from extract_xml_names53.py. Writes <out dir>/schema_groups.tsv (one row per class) and schema_fields.tsv (one row per
  field, in definition order: id, name, kind (eTypeData: 0 bool, 1 int, 2 string, 3 path, 4 float, 6 rect list, 7 sprite list, 8 point
  list, 9 string list, 10 int list, 11 path list, 12 float list, 13 point, 14 rect, 15 sprite, 16 link, 17 links, 18 text list, 20 bool
  list), the table of a link, the versions in and out, and the savegame values).
"""
import csv
import os
import re
import sys

REGS = ("esi", "edx", "ecx", "r8d", "r9d")


def to_int(token):
    value = int(token[:-1], 16) if token.endswith("h") else int(token)

    if value >= 1 << 63:
        value -= 1 << 64
    elif value >= 1 << 31 and value < 1 << 32:
        value -= 1 << 32

    return value


def load_names(path):
    names = {}

    with open(path, encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            names.setdefault(int(row["id"]), row["name"])

    return names


class Tracker:
    """Follows the immediates loaded into the argument registers and pushed for the stack arguments."""

    def __init__(self):
        self.reset()

    def reset(self):
        self.regs = {}
        self.pushed = []

    def feed(self, line):
        m = re.match(r"^\s+mov\s+(esi|edx|ecx|r8d|r9d), (-?[0-9A-F]+h?)\b", line)

        if m and "offset" not in line:
            self.regs[m.group(1)] = to_int(m.group(2))

        m = re.match(r"^\s+xor\s+(esi|edx|ecx|r8d|r9d), (esi|edx|ecx|r8d|r9d)\b", line)

        if m and m.group(1) == m.group(2):
            self.regs[m.group(1)] = 0

        m = re.match(r"^\s+mov\s+(esi|edx|ecx|r8d|r9d), (esi|edx|ecx|r8d|r9d)\b", line)

        if m:
            self.regs[m.group(1)] = self.regs.get(m.group(2))

        m = re.match(r"^\s+push\s+(-?[0-9A-F]+h?)\s*(?:;.*)?$", line)

        if m and not re.match(r"^\s+push\s+(r[a-z0-9]+|e[a-z]+)", line):
            self.pushed.append(to_int(m.group(1)))

        m = re.match(r"^\s+mov\s+(?:dword ptr |qword ptr )?\[rsp\+([0-9A-F]+)h\+var_([0-9A-F]+)\], (-?[0-9A-F]+h?)\b", line)

        if m:
            where = int(m.group(1), 16) - int(m.group(2), 16)

            if where in (0, 8, 16) and "offset" not in line:
                self.stack[where] = to_int(m.group(3))

    stack = {}

    def stack_args(self):
        """The stack arguments in order (GCC 7 pushes them last first; older code moves them to [rsp+...])."""
        if self.pushed:
            return list(reversed(self.pushed))

        return [self.stack.get(0), self.stack.get(8), self.stack.get(16)]


def scan(path):
    groups = {}
    fields = []
    proc = None
    tracker = Tracker()
    order = 0
    cls = None

    with open(path, encoding="utf-8", errors="replace") as stream:
        for line in stream:
            m = re.match(r"^(_ZN\w+) proc near", line)

            if m:
                proc = m.group(1)
                tracker = Tracker()
                tracker.stack = {}
                order = 0
                mc = re.match(r"^_ZN(\d+)(\w+)", proc)
                cls = None

                if mc and (proc.endswith("15CreateTypeGroupEP11TVisionaire") or proc.endswith("8InitTypeER10TTypeGroupii")):
                    cls = mc.group(2)[:int(mc.group(1))]

                continue

            if cls is None:
                continue

            if re.match(r"^_ZN\w+ endp", line):
                cls = None
                continue

            tracker.feed(line)

            if "call" not in line:
                continue

            if proc.endswith("15CreateTypeGroupEP11TVisionaire") and re.search(r"call\s+_ZN10TTypeGroupC2EP11TVisionairei", line):
                s = tracker.stack_args()
                groups[cls] = {"desc": tracker.regs.get("edx"), "table": tracker.regs.get("ecx"), "save": tracker.regs.get("r8d"),
                               "vin": tracker.regs.get("r9d"), "vout": s[0] if len(s) > 0 else None,
                               "sin": s[1] if len(s) > 1 else None, "sout": s[2] if len(s) > 2 else None}
                tracker = Tracker()
                tracker.stack = {}
            elif proc.endswith("8InitTypeER10TTypeGroupii"):
                mt = re.search(r"call\s+(_ZN9TTypeDataC2\w*)", line)

                if mt:
                    name = mt.group(1)
                    s = tracker.stack_args()
                    row = {"class": cls, "order": order, "id": tracker.regs.get("esi"), "kind": tracker.regs.get("edx"),
                           "link": -2, "vin": None, "vout": None, "save": "", "sin": -1, "sout": -1}

                    if "eSaveGame" in name:
                        row.update(save=tracker.regs.get("ecx"), vin=tracker.regs.get("r8d"), vout=tracker.regs.get("r9d"),
                                   sin=s[0] if len(s) > 0 else None, sout=s[1] if len(s) > 1 else None,
                                   link=s[2] if len(s) > 2 else None)
                    elif "eVisionaireTable" in name:
                        row.update(link=tracker.regs.get("ecx"), vin=tracker.regs.get("r8d"), vout=tracker.regs.get("r9d"))
                    else:
                        row.update(vin=tracker.regs.get("ecx"), vout=tracker.regs.get("r8d"))

                    fields.append(row)
                    order += 1
                    tracker = Tracker()
                    tracker.stack = {}
                elif re.search(r"call\s+_ZN10TTypeGroup10ClearTypes", line):
                    tracker = Tracker()
                    tracker.stack = {}

    return groups, fields


def main():
    listing, names_path, out = sys.argv[1:4]
    names = load_names(names_path)
    groups, fields = scan(listing)
    os.makedirs(out, exist_ok=True)

    with open(os.path.join(out, "schema_groups.tsv"), "w", encoding="utf-8", newline="\n") as stream:
        stream.write("class\tdesc\tdesc_name\ttable\tsave\tversion_in\tversion_out\tsave_in\tsave_out\n")

        for cls, g in sorted(groups.items()):
            stream.write("%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" % (cls, g["desc"], names.get(g["desc"], "?"), g["table"], g["save"],
                                                                 g["vin"], g["vout"], g["sin"], g["sout"]))

    with open(os.path.join(out, "schema_fields.tsv"), "w", encoding="utf-8", newline="\n") as stream:
        stream.write("class\torder\tid\tname\tkind\tlink\tversion_in\tversion_out\tsavegame\tsave_in\tsave_out\n")

        for r in fields:
            stream.write("%s\t%d\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n" % (r["class"], r["order"], r["id"], names.get(r["id"], "?"),
                                                                       r["kind"], r["link"], r["vin"], r["vout"], r["save"], r["sin"], r["sout"]))

    print("%d classes, %d fields" % (len(groups), len(fields)))


main()
