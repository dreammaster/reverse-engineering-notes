#!/usr/bin/env python3
"""Decodes the VBIN project of engine 5.x (the compiled game description: scenes, characters, texts ...).

    python tools/vbin.py <project.raw> <manifest dir>            checks the whole file reads, and counts the records of each table
    python tools/vbin.py <project.raw> <manifest dir> --dump     one line per record: table, id, name, the fields that are set
    python tools/vbin.py <project.raw> <manifest dir> --json out.json

<project.raw> is the unpacked data of the VBIN (tools/vis5.py <file.vis> --vbin <project.raw>; the container entry begins "VBIN",
0x00011004, the unpacked and the packed size, then a zlib stream), <manifest dir> holds schema_groups.tsv and schema_fields.tsv of the
engine (tools/extract_schema.py for 5.0.x, tools/extract_schema53.py for 5.3.x).

Layout (TVisionaire::BinaryLoad; the same in 5.0.3 and 5.3, only the ids and the limits are more):
  the schema: a node is an id (u16), a count (u16) and that many children; the root (0x64) has the children 0x35, 0x36, 0x11 (project
    type, revision, version), the Game object (0x74: its children are the ids of its fields) and one node for each table (its only child
    is the node of the record type: name, id, order, last-modified, then the ids of the fields in the order they are written)
  the project type, the revision and the version (i32 each; in a file of 5.3 the project type is preceded by the marker 0x06054AB6
    and the fields of the Game object by its last-modified stamp, i32), then the fields of the Game object
  every table: the number 0x06054AB5 (0x06054AB6 in 5.3, followed by the versioned id of the table, i32), the number of records, each record: its name (a string), id, order and time stamp (i32) and the
    fields of its type in the order of the schema
  strings are an i32 length (with the terminator) and the bytes; every number is little endian.
The kind of a field (what to read) is not in the file: it is in the engine's tables (schema_fields.tsv, column kind).
"""
import csv
import json
import os
import struct
import sys

HEADER_FIELDS = (0x0C, 0x0D, 0x0E, 0x37)   # name, id, order, last modified (as the schema lists them)
TABLE_MAGIC = 0x06054AB5
HEADER_MARKER = 0x06054AB6   # a file of engine 5.3 starts the project type with it; the Game object then begins with its last-modified stamp


class Reader:
    def __init__(self, data):
        self.data = data
        self.at = 0

    def take(self, size):
        if self.at + size > len(self.data):
            raise EOFError("read of %d bytes at %d of %d" % (size, self.at, len(self.data)))

        chunk = self.data[self.at:self.at + size]
        self.at += size
        return chunk

    def u8(self):
        return self.take(1)[0]

    def u16(self):
        return struct.unpack("<H", self.take(2))[0]

    def i32(self):
        return struct.unpack("<i", self.take(4))[0]

    def f32(self):
        return struct.unpack("<f", self.take(4))[0]

    def string(self):
        length = self.i32()

        if length < 0 or self.at + length > len(self.data):
            raise EOFError("string of %d at %d" % (length, self.at))

        raw = self.take(length)
        return raw.rstrip(b"\0").decode("utf-8", "replace")

    def count(self):
        count = self.i32()

        if count < 0 or count > len(self.data) - self.at:
            raise EOFError("count %d at %d" % (count, self.at))

        return count


def read_node(reader):
    ident = reader.u16()
    count = struct.unpack("<h", reader.take(2))[0]

    if count < 0 or count > 999 or ident > 0x3E7:
        raise ValueError("bad node %#x with %d children at %d" % (ident, count, reader.at))

    return (ident, [read_node(reader) for _ in range(count)])


def read_sprite(r):
    path = r.string()
    pause = r.i32()
    name = r.string()
    return {"path": path, "pause": pause, "name": name, "x": r.i32(), "y": r.i32(), "mode": r.i32(), "color": r.i32()}


def read_link(r):
    ident = r.i32()
    table = r.i32()
    any_ = r.u8()
    parent = r.u8()
    return [ident, table, any_, parent]


def read_vector(r, one):
    return [one(r) for _ in range(r.count())]


KINDS = {
    0: lambda r: r.u8() != 0,
    1: lambda r: r.i32(),
    2: lambda r: r.string(),
    3: lambda r: r.string(),
    4: lambda r: r.f32(),
    6: lambda r: read_vector(r, lambda r: [r.i32() for _ in range(4)]),
    7: lambda r: read_vector(r, read_sprite),
    8: lambda r: read_vector(r, lambda r: [r.i32() for _ in range(2)]),
    9: lambda r: read_vector(r, lambda r: r.string()),
    10: lambda r: read_vector(r, lambda r: r.i32()),
    11: lambda r: read_vector(r, lambda r: r.string()),
    12: lambda r: read_vector(r, lambda r: r.f32()),
    13: lambda r: [r.i32() for _ in range(2)],
    14: lambda r: [r.i32() for _ in range(4)],
    15: read_sprite,
    16: read_link,
    17: lambda r: read_vector(r, read_link),
    18: lambda r: read_vector(r, lambda r: {"text": r.string(), "audio": r.string(), "language": r.i32()}),
    20: lambda r: read_vector(r, lambda r: r.u8() != 0),
}


def load_schema(directory):
    classes = {}
    desc_of = {}
    names = {}

    with open(os.path.join(directory, "schema_groups.tsv"), encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            desc_of[int(row["desc"])] = row["class"]

    with open(os.path.join(directory, "schema_fields.tsv"), encoding="utf-8") as stream:
        for row in csv.DictReader(stream, delimiter="\t"):
            classes.setdefault(row["class"], {})[int(row["id"])] = int(row["type"] if "type" in row else row["kind"])
            names[int(row["id"])] = row["name"]

    return desc_of, classes, names


def read_fields(r, node, fields, names, record):
    for ident, _ in node[1]:
        if ident in HEADER_FIELDS:
            continue

        kind = fields.get(ident)

        if kind is None or kind not in KINDS:
            raise ValueError("field %d (%s) of the type %d has no known kind (at %d)" % (ident, names.get(ident), node[0], r.at))

        record[names.get(ident, str(ident))] = KINDS[kind](r)


def decode(data, directory):
    desc_of, classes, names = load_schema(directory)
    r = Reader(data)
    root = read_node(r)
    project_type = r.i32()
    marked = project_type == HEADER_MARKER

    if marked:
        project_type = r.i32()

    revision, version = r.i32(), r.i32()
    result = {"projectType": project_type, "revision": revision, "version": version, "game": {}, "tables": {}}
    game = [n for n in root[1] if n[0] == 0x74][0]

    if marked:
        result["lastModified"] = r.i32()

    read_fields(r, game, classes.get(desc_of[0x74], {}), names, result["game"])

    for table in root[1]:
        if table[0] in (0x35, 0x36, 0x11, 0x74) or not table[1]:
            continue

        kind = table[1][0]
        cls = desc_of.get(kind[0])

        if cls is None:
            raise ValueError("table %#x: record type %d unknown" % (table[0], kind[0]))

        magic = r.i32()

        if magic == HEADER_MARKER:
            r.i32()   # (the versioned id of the table, TTable::SetVersionedId; -1 when the table has none)
        elif magic != TABLE_MAGIC:
            raise ValueError("table %#x (%s): the number %#x at %d is not the table's marker" % (table[0], cls, magic & 0xFFFFFFFF, r.at - 4))

        records = []

        for _ in range(r.count()):
            record = {"name": r.string(), "id": r.i32(), "order": r.i32(), "modified": r.i32()}
            read_fields(r, kind, classes.get(cls, {}), names, record)
            records.append(record)

        result["tables"][cls] = records

    result["unread"] = len(data) - r.at
    return result


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 1

    data = open(sys.argv[1], "rb").read()
    project = decode(data, sys.argv[2])
    print("project type %d, revision %d, version %d (%#x); game fields: %d; unread bytes at the end: %d" % (
        project["projectType"], project["revision"], project["version"], project["version"], len(project["game"]), project["unread"]))

    if "--json" in sys.argv:
        with open(sys.argv[sys.argv.index("--json") + 1], "w", encoding="utf-8") as stream:
            json.dump(project, stream, ensure_ascii=False)
    elif "--dump" in sys.argv:
        for cls, records in project["tables"].items():
            for record in records:
                print(cls, record["id"], repr(record["name"]), {k: v for k, v in record.items() if k not in ("name", "id", "order", "modified") and v not in ([], "", 0, False, -1)})
    else:
        for cls, records in project["tables"].items():
            print("  %-18s %6d records" % (cls, len(records)))

    return 0


if __name__ == "__main__":
    sys.exit(main())
