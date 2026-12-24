"""
Extracts the static game tables of Death Gate from the executable: objects, handlers, verbs, exits,
room pictures and music, save regions. No IDA needed.

    python reversing/scripts/dump_tables.py            # from dgate/, needs Dgate.LE, DgateVGA.LE and game/

Writes reversing/analysis/*.tsv, and symbols_<build>.tsv (names for apply_symbols.py) for both builds.
The layouts are described in reversing/analysis/object_model.md.
"""
import collections
import re
import struct
import sys

from le_image import LEImage

OUT = "reversing/analysis/"

# Addresses in the SVGA build 1.2.0; the VGA build's are found with LEImage.map_address.
T = dict(
    save_regions=0x16910, save_region_count=0x16FF8, room_pics=0x16FFC, direction_bits=0x171F4, verbs=0x179A9, verb_defaults=0x17DED,
    type_info=0x1A30F, attrs=0x1A31D, objects=0x1A38B, object_count=0x1AD0E, exits=0x1AD12, room_music=0x84800, verb_menu_pool=0x84ADC,
    exit_handlers=0x85280, computed_names=0x85368, object_handlers=0x853BC,
    timed_events=0x846E0,
    dialog_strings=0x8A1E4, dialog_text_functions=0x8C16C, dialog_texts=0x8C6AF, dialog_text_count=0x8EA87, dialog_lines=0x8EE22,
    dialog_line_count=0x90ADA, dialog_functions=0x90ADE, dialog_menus=0x90DA2, dialog_menu_count=0x91342, dialog_line_voices=0x91719,
)
# Table sizes are constants in the code that walks the tables
N_ROOM_PICS, N_DIRECTIONS, N_VERBS, N_VERB_DEFAULTS, N_MUSIC, N_EXIT_HANDLERS, N_COMPUTED_NAMES, N_HANDLERS, N_EVENTS, N_DIALOG_FUNCTIONS, N_DIALOG_TEXT_FUNCTIONS = \
    84, 10, 84, 86, 0x53, 57, 14, 0x1D6, 40, 136, 49

TABLE_NAME = dict(objects="object_table", attrs="attribute_defs", exits="exit_table", verbs="verb_table", type_info="object_type_info")
TYPE_NAME = {1: "room", 2: "item", 3: "container", 4: "scenery", 5: "character"}
# field offsets by object type (index 0 unused); see the accessor functions 0x13740-0x141D2
LOCATION = (0, 0, 0x0B, 0x0B, 0, 0x0A)
SLOT = (0, 0, 0x0D, 0x0D, 0, 0x0C)
NEXT = (0, 0, 0x0E, 0x0E, 0, 0x0D)
HEADS = (0, 0x0A, 0x10, 0x10, 0x0A, 0x0F)
SIZE = (0, 0, 0x12, 0x14, 0, 0x15)
CAPACITY = (0, 0, 0, 0x18, 0, 0x19)
POINTS = (0, 0x0C, 0x16, 0x1C, 0, 0)
ICON = (0, 0x14, 0x1A, 0x20, 0, 0x21)
DEFAULT_VERB = (0, 0, 0x1E, 0x24, 0x0C, 0x25)
VERB_MENU = (0, 0, 0x22, 0x28, 0x10, 0x29)
HANDLER = (0, 0x10, 0x26, 0x2C, 0x14, 0x2D)
DIRECTION = ("", "n", "ne", "e", "se", "s", "sw", "w", "nw", "up", "down")     # as in the map code's step table at 0x1D2E8
EXIT_KIND = {1: "room", 3: "message", 4: "function"}


def write(name, header, rows):
    with open(OUT + name, "w", newline="\n", encoding="utf-8") as f:
        f.write("\t".join(header) + "\n")
        for r in rows:
            f.write("\t".join("" if c is None else str(c) for c in r) + "\n")
    print("%-24s %d rows" % (name, len(rows)))


def names_pool(path):
    d = open(path, "rb").read()
    n = struct.unpack_from("<H", d)[0]
    assert n + 2 == len(d)
    pool = d[2:]
    return lambda off: pool[off - 1:pool.index(0, off - 1)].decode("cp437") if off else ""


def read_objects(img, t, text):
    objs = {}
    for i in range(img.u32(t["object_count"])):
        e = t["objects"] + 5 * i
        ty, rec = img.u8(e), img.u32(e + 1)
        nheads, size, attr_bytes = img.bytes(t["type_info"] + 3 * (ty - 1), 3)

        def field(tab, get=img.u32):
            return get(rec + tab[ty]) if tab[ty] else None

        o = dict(id=i + 1, type=ty, rec=rec, name=text(img.u32(rec)), short=text(img.u32(rec + 4)), size=size,
                 location=field(LOCATION, img.u16) or 0, slot=field(SLOT, img.u8) or 0, next=field(NEXT, img.u16) or 0,
                 heads=[img.u16(rec + HEADS[ty] + 2 * k) for k in range(nheads)],
                 bulk=field(SIZE), points=field(POINTS), icon=field(ICON), default_verb=field(DEFAULT_VERB), handler=field(HANDLER),
                 capacity=[img.u32(rec + CAPACITY[ty] + 4 * k) for k in range({3: 1, 5: 2}.get(ty, 0))],
                 raw=img.bytes(rec, size).hex())
        attrs = []
        for a in range((t["objects"] - t["attrs"]) // 5):
            bit, mask = img.u8(t["attrs"] + 5 * a), img.u32(t["attrs"] + 5 * a + 1)
            if mask >> (ty - 1) & 1 and img.u8(rec + 8 + bit // 8) >> (bit & 7) & 1:
                attrs.append(a + 1)
        o["attrs"] = attrs
        menu, k = [], field(VERB_MENU)
        if k:
            p = t["verb_menu_pool"] + 4 * (k - 1)
            while img.u32(p):
                menu.append(img.u32(p))
                p += 4
        o["menu"] = menu
        o["exits"] = []
        if ty == 1:
            n, first = img.u8(rec + 0x18), img.u32(rec + 0x19)
            for x in range(n if first else 0):
                p = t["exits"] + 6 * (first - 1 + x)
                o["exits"].append((img.u8(p), img.u8(p + 1), img.u32(p + 2), first + x))
        objs[i + 1] = o
    return objs


def check(objs, img, t):
    """The invariants that would break if a layout was wrong."""
    for o in objs.values():
        where = "object %d" % o["id"]
        assert o["type"] in TYPE_NAME and 0 <= (o["handler"] or 0) <= N_HANDLERS, where
        assert o["location"] <= len(objs) and o["next"] <= len(objs), where
        if o["location"]:
            assert o["slot"] < len(objs[o["location"]]["heads"]), where
    # every child list contains exactly the objects that name the parent and slot as their location
    seen = set()
    for o in objs.values():
        for slot, head in enumerate(o["heads"]):
            c = head
            while c:
                assert c not in seen and objs[c]["location"] == o["id"] and objs[c]["slot"] == slot, "list of %d" % o["id"]
                seen.add(c)
                c = objs[c]["next"]
    assert seen == {o["id"] for o in objs.values() if o["location"]}, "objects missing from their parent's list"
    # the rooms' exits use up the exit table without gaps or overlaps
    used = [x[3] for o in objs.values() for x in o["exits"]]
    assert len(used) == len(set(used)), "exits shared"
    end = t["exits"] + 6 * max(used)
    assert sorted(used) == list(range(1, len(used) + 1)), "gaps in the exit table"
    print("checks passed: %d objects, %d in containment lists, %d exits ending at %#x" % (len(objs), len(seen), len(used), end))


def listing_messages(path):
    """function start -> message ids (0xF0BBIIII) it uses, from the exported listing"""
    msgs, cur = collections.defaultdict(list), None
    try:
        f = open(path, encoding="utf-8", errors="replace")
    except FileNotFoundError:
        return None
    for line in f:
        m = re.match(r"(\S+)\s+proc near", line)
        if m:
            cur = m.group(1)
        if cur:
            for x in re.findall(r"\b0?F0([0-9A-F]{2})([0-9A-F]{4})h", line):
                msgs[cur].append((int(x[0], 16), int(x[1], 16)))
        if cur and re.match(re.escape(cur) + r"\s+endp", line):
            cur = None
    return msgs


def main():
    img = LEImage("Dgate.LE")
    vga = LEImage("DgateVGA.LE")
    text = names_pool("game/DGATE/OBJECT.DAT")
    objs = read_objects(img, T, text)
    check(objs, img, T)

    tv = {k: img.map_address(vga, a) for k, a in T.items()}
    # these are referenced at a field inside, or an entry before, the first record
    for k, delta in dict(objects=1, attrs=1, timed_events=-4).items():
        tv[k] = tv[k] or (img.map_address(vga, T[k] + delta) or delta) - delta
    # the conversation tables are one block, partly reached through biased addresses only
    for k in T:
        if k.startswith("dialog_"):
            tv[k] = tv[k] or T[k] + tv["dialog_menu_count"] - T["dialog_menu_count"]
    missing = [k for k, a in tv.items() if not a]
    if missing:
        sys.exit("not found in the VGA build: %s" % missing)
    objs_vga = read_objects(vga, tv, text)
    check(objs_vga, vga, tv)
    diff = [i for i in objs if any(objs[i][k] != objs_vga[i][k] for k in objs[i] if k != "rec")]
    print("objects that differ in the VGA build:", diff or "none")

    size = dict(dialog_texts=8 * img.u32(T["dialog_text_count"]), dialog_lines=8 * img.u32(T["dialog_line_count"]),
                dialog_menus=9 * img.u32(T["dialog_menu_count"]), dialog_line_voices=6 * img.u32(T["dialog_line_count"]))
    diff = [k for k, n in size.items() if img.bytes(T[k], n) != vga.bytes(tv[k], n)]
    print("conversation tables that differ in the VGA build:", diff or "none")

    verbs = {}
    for i in range(N_VERBS):
        p = T["verbs"] + 13 * i
        prep = img.u32(p + 4)
        verbs[img.u32(p + 9)] = (img.cstr(img.u32(p)), img.cstr(prep) if prep else "", img.u8(p + 8))
    defaults = [(img.u32(T["verb_defaults"] + 8 * i), img.u32(T["verb_defaults"] + 8 * i + 4)) for i in range(N_VERB_DEFAULTS)]
    vname = lambda v: "%d:%s" % (v, verbs[v][0]) if v in verbs else str(v)
    oname = lambda i: "%d:%s" % (i, objs[i]["name"])

    write("objects.tsv", ["id", "type", "name", "short_name", "location", "slot", "next", "size", "capacity", "points", "icon", "default_verb",
                          "verb_menu", "attributes", "handler", "record"],
          [[o["id"], TYPE_NAME[o["type"]], o["name"], o["short"], o["location"] or "", o["slot"] if o["location"] else "", o["next"] or "", o["bulk"],
            ",".join(map(str, o["capacity"])), o["points"], o["icon"], vname(o["default_verb"]) if o["default_verb"] else "",
            ",".join(vname(v) for v in o["menu"]), ",".join(map(str, o["attrs"])), o["handler"] or "", hex(o["rec"])] for o in objs.values()])

    owners = collections.defaultdict(list)
    for o in objs.values():
        if o["handler"]:
            owners[o["handler"]].append(o["id"])
    handlers = [img.u32(T["object_handlers"] + 4 * i) for i in range(N_HANDLERS)]
    msgs = listing_messages("Dgate.asm")

    symbols = []        # (address, name, comment)
    by_addr = collections.defaultdict(list)
    for i, a in enumerate(handlers):
        by_addr[a].append(i + 1)
    for a, idx in sorted(by_addr.items()):
        o = [x for i in idx for x in owners[i]]
        c = "object handler%s, called with the phase; %s" % (
            "s " + ",".join(map(str, idx)) if len(idx) > 1 else "", ", ".join(oname(x) for x in o[:12]) + (" ..." if len(o) > 12 else "") or "no object")
        symbols.append((a, "objh_%03d" % idx[0], c))
    by_addr = collections.defaultdict(list)
    for v, a in defaults:
        by_addr[a].append(v)
    for a, vs in sorted(by_addr.items()):
        n = re.sub(r"\W+", "_", verbs[vs[0]][0]) if vs[0] in verbs else "unlisted"
        symbols.append((a, "verbdef_%02d_%s" % (vs[0], n), "default action of verb " + ", ".join(map(vname, vs))))
    exit_owner = collections.defaultdict(list)
    for o in objs.values():
        for d, kind, v, _ in o["exits"]:
            if kind == 4:
                exit_owner[v].append("%s %s" % (oname(o["id"]), DIRECTION[d]))
    exit_fns = [img.u32(T["exit_handlers"] + 4 * i) for i in range(N_EXIT_HANDLERS)]
    done = set()
    for i, a in enumerate(exit_fns):
        if a not in done:
            done.add(a)
            symbols.append((a, "exit_fn_%02d" % i, "computed exit; " + ", ".join(x for j, b in enumerate(exit_fns) if b == a for x in exit_owner[j])))
    done = set()
    for i in range(N_COMPUTED_NAMES):
        p = T["computed_names"] + 6 * i
        o, a = img.u16(p), img.u32(p + 2)
        if a not in done:
            done.add(a)
            symbols.append((a, "objname_%03d" % o, "computed name of object " + oname(o)))

    events = [img.u32(T["timed_events"] + 4 * i) for i in range(N_EVENTS)]
    for i, a in enumerate(events):
        if a not in events[:i]:
            symbols.append((a, "event_%02d" % (i + 1), "timed event " + ", ".join(str(j + 1) for j, b in enumerate(events) if b == a)))

    menus = collections.defaultdict(list)
    for i in range(img.u32(T["dialog_menu_count"])):
        menus[img.u32(T["dialog_menus"] + 9 * i + 5)].append("%#x" % (0x8000 + i))
    # conversations; a function may stand in several slots
    for table, name, count, comment in (("dialog_functions", "dlgfn_%03d", N_DIALOG_FUNCTIONS, "(menu, line): effects of the lines of menu "),
                                        ("dialog_text_functions", "dlgtext_%02d", N_DIALOG_TEXT_FUNCTIONS, "chooses a text of a conversation")):
        slots = [img.u32(T[table] + 4 * i) for i in range(count)]
        for i, a in enumerate(slots):
            if a not in slots[:i]:
                same = [m for j, b in enumerate(slots) if a == b for m in menus[j + 1]]
                symbols.append((a, name % (i + (count == N_DIALOG_FUNCTIONS)), comment + (", ".join(same) if count == N_DIALOG_FUNCTIONS else "")))

    asm_name = {}
    if msgs is not None:
        # the listing may have been exported before or after the names were applied
        for a, n, _ in symbols:
            for cand in (n, "sub_%X" % a):
                if cand in msgs:
                    asm_name[a] = cand

    def blocks(a):
        c = collections.Counter(b for b, _ in msgs.get(asm_name.get(a), [])) if msgs is not None else {}
        return ",".join("%d(%d)" % x for x in sorted(c.items()))

    write("object_handlers.tsv", ["handler", "address", "objects", "message_blocks(count)"],
          [[i + 1, hex(a), ",".join(oname(x) for x in owners[i + 1]), blocks(a)] for i, a in enumerate(handlers)])
    write("timed_events.tsv", ["event", "address", "message_blocks(count)"], [[i + 1, hex(a), blocks(a)] for i, a in enumerate(events)])
    write("verbs.tsv", ["verb", "name", "preposition", "objects", "default_handler"],
          [[v, *verbs.get(v, ("", "", "")), hex(dict(defaults)[v]) if v in dict(defaults) else ""] for v in sorted(set(verbs) | set(dict(defaults)))])
    write("exits.tsv", ["room", "room_name", "direction", "kind", "target", "target_name"],
          [[o["id"], o["name"], DIRECTION[d], EXIT_KIND.get(kind, kind), v if kind != 4 else "exit_fn_%02d" % exit_fns.index(exit_fns[v]),
            objs[v]["name"] if kind == 1 else ""] for o in objs.values() for d, kind, v, _ in o["exits"]])

    pics = {}
    for i in range(N_ROOM_PICS):
        p = T["room_pics"] + 6 * i
        pics.setdefault(img.u16(p), []).append(img.u32(p + 2))
    music, choosers = {}, collections.defaultdict(list)
    for i in range(N_MUSIC):
        p = T["room_music"] + 8 * i
        music.setdefault(img.u16(p), []).append((img.s16(p + 2), img.u32(p + 4)))
        if img.s16(p + 2) < 0 and img.u32(p + 4):
            choosers[img.u32(p + 4)].append(img.u16(p))
    for a, rooms in choosers.items():
        symbols.append((a, "room_music_%03d" % rooms[0], "chooses the music of room " + ", ".join(map(oname, rooms))))
    write("rooms.tsv", ["room", "name", "picture_file", "picture_entry", "music", "music_arg"],
          [[r, objs[r]["name"], ",".join(str(x >> 8) for x in pics.get(r, [])), ",".join(str(x & 255) for x in pics.get(r, [])),
            ",".join(str(m) for m, _ in music.get(r, [])), ",".join(hex(a) for _, a in music.get(r, []))]
           for r in sorted(set(pics) | set(music) | {o["id"] for o in objs.values() if o["type"] == 1})])
    regions = [(img.u32(T["save_regions"] + 8 * i), img.u32(T["save_regions"] + 8 * i + 4)) for i in range(img.u32(T["save_region_count"]))]
    write("save_regions.tsv", ["index", "address", "bytes"], [[i, hex(a), n] for i, (a, n) in enumerate(regions)])
    print("saved state: objects %d bytes, regions %d bytes" % (sum(o["size"] for o in objs.values()), sum(n for _, n in regions)))

    for k, a in T.items():
        symbols.append((a, TABLE_NAME.get(k, k), "see object_model.md"))
    # hand-made names (functions and variables read so far) complete the generated ones
    for line in open(OUT + "manual_symbols.tsv", encoding="utf-8").read().splitlines()[1:]:
        a, n, c = (line.split("\t") + [""])[:3]
        symbols.append((int(a, 16), n, c))
    addr = [s[0] for s in symbols]
    names = [s[1] for s in symbols]
    dup = [hex(a) for a, n in collections.Counter(addr).items() if n > 1] + [n for n, k in collections.Counter(names).items() if k > 1]
    if dup:
        print("NOTE named twice, first wins:", dup)
    first = {}
    for a, n, c in symbols:
        first.setdefault(a, (n, c))
    symbols = [(a, n, c) for a, (n, c) in sorted(first.items())]
    write("symbols_Dgate.tsv", ["address", "name", "comment"], [[hex(a), n, c] for a, n, c in symbols])

    # the same table slots give the VGA build's handlers directly; the rest goes by code matching
    slot = {}
    for k, stride, off, count in (("object_handlers", 4, 0, N_HANDLERS), ("exit_handlers", 4, 0, N_EXIT_HANDLERS), ("verb_defaults", 8, 4, N_VERB_DEFAULTS),
                                  ("computed_names", 6, 2, N_COMPUTED_NAMES), ("timed_events", 4, 0, N_EVENTS), ("room_music", 8, 4, N_MUSIC),
                                  ("dialog_functions", 4, 0, N_DIALOG_FUNCTIONS), ("dialog_text_functions", 4, 0, N_DIALOG_TEXT_FUNCTIONS)):
        for i in range(count):
            slot[img.u32(T[k] + stride * i + off)] = vga.u32(tv[k] + stride * i + off)
    slot.update((T[k], tv[k]) for k in T)
    rows, lost = [], []
    for a, n, c in symbols:
        b = slot.get(a) or img.map_address(vga, a)
        (rows.append([hex(b), n, c]) if b else lost.append(n))
    write("symbols_DgateVGA.tsv", ["address", "name", "comment"], rows)
    print("not located in the VGA build:", lost or "none")


main()
