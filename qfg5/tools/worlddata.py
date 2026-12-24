#!/usr/bin/env python3
"""Records the starting world QfG5.exe builds for a new game.

QGWorldMgr's builder (0x4D8830) is one long run of constructor calls. This runs it under the unicorn
emulator with the constructors replaced by recorders, and writes what it made to src/world_data.inc:
the pictures rooms move (QG2DObject), the characters standing in rooms, the items lying in them, the
numbers it keeps for them and the stock the new game puts in the inventory. No game text is recorded.
Usage: python tools/worlddata.py [-v] (QFG5_EXE names the executable).
"""
import os, struct, sys
from unicorn import Uc, UC_ARCH_X86, UC_MODE_32, UC_HOOK_CODE
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_ECX, UC_X86_REG_ESP, UC_X86_REG_EIP
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe

BUILDER = 0x4D8830
NAMES_TREE = 10             # QGTalkMgr's own tree (+0xC68)
STACK, HEAP, HOOKS, STOP = 0x10000000, 0x20000000, 0x30000000, 0x30000FF0

mu = Uc(UC_ARCH_X86, UC_MODE_32)
top = max(v + max(vs, rs) for v, vs, ro, rs in pe.SECS)
mu.mem_map(pe.BASE, (top - pe.BASE + 0xFFFF) & ~0xFFFF)
for v, vs, ro, rs in pe.SECS:
    mu.mem_write(v, pe._d[ro:ro + rs])
mu.mem_map(0, 0x1000)                    # fs:0, the exception chain
mu.mem_map(STACK, 0x100000)
mu.mem_map(HEAP, 0x400000)
mu.mem_map(HOOKS, 0x1000)

brk = [HEAP]
def alloc(n):
    p = brk[0]
    brk[0] += (n + 0x4F) & ~0xF
    return p + 0x20
def rd32(a):
    return struct.unpack("<I", mu.mem_read(a, 4))[0]
def wr32(a, v):
    mu.mem_write(a, struct.pack("<I", v & 0xFFFFFFFF))

hooks = {}      # address -> (handler, bytes of arguments the callee pops)
next_hook = [HOOKS]
def hook(handler, pop, at=None):
    if at is None:
        at = next_hook[0]
        next_hook[0] += 4
    hooks[at] = (handler, pop)
    return at

def vtable_object(slots):
    """An object whose virtual functions are the given hooks: {offset: (handler, pop)}."""
    vt = alloc(0x200)
    for off, (handler, pop) in slots.items():
        wr32(vt + off, hook(handler, pop))
    o = alloc(0x20)
    wr32(o, vt)
    return o

def arg(n):
    return rd32(mu.reg_read(UC_X86_REG_ESP) + 4 + 4 * n)

pictures, stock, people, things, others, rooms = [], [], [], [], [], []
texts = []          # message lookups: (tree, a, b, c, d)

def lookup(tree):
    def get():
        key = (tree, arg(0), arg(1), arg(2), arg(3))
        texts.append(key)
        p = alloc(16)
        mu.mem_write(p, b"#%d\0" % (len(texts) - 1))
        return p
    return get

def text_of(p):
    s = bytes(mu.mem_read(p, 16)).split(b"\0")[0]
    return texts[int(s[1:])] if s.startswith(b"#") else s.decode("latin1")

def character(kind):
    slots = {0x34: (lambda: 0, 4), 0xE8: (lambda: 0, 4)}
    o = vtable_object(slots)
    wr32(o + 0x10, rd32(vtable_object(slots)))
    return o

# the functions the builder calls
def heap_alloc():
    return alloc(arg(1)) - 0x20          # the caller adds the header size
def op_new():
    return alloc(arg(0))
def picture():                           # QG2DObject(id, graphic, views, frame, heading)
    o = mu.reg_read(UC_X86_REG_ECX)
    pictures.append({"o": o, "id": arg(0), "graphic": arg(1), "views": arg(2), "frame": arg(3), "heading": arg(4), "room": None})
    return o
def thing():                             # a plain world object of type 5(id, value)
    o = mu.reg_read(UC_X86_REG_ECX)
    things.append({"o": o, "id": arg(0), "value": arg(1), "room": None})
    return o
def put():                               # QGWorldMgr add(room, object, ?)
    room, o = arg(0), arg(1)
    for list_ in (pictures, things):
        for p in list_:
            if p["o"] == o and p["room"] is None:
                p["room"] = room
                return 0
    others.append((room, o))
    return 0
def person(kind):
    def make():
        a = [arg(i) for i in range(6)]
        o = character(kind)
        # an item's fourth argument is its entry point, a character's is its name
        name = a[3] if kind == "actor" else text_of(a[3])
        people.append({"o": o, "kind": kind, "room": a[0], "a1": a[1], "a2": a[2], "name": name, "tree": a[4], "a5": a[5]})
        return o
    return make
def add_item():                          # QGInventory AddItem(id, count, owner)
    stock.append((arg(0), arg(1), arg(2)))
    return 0
def message_tree():
    number = arg(0)
    return vtable_object({4: (lookup(number), 16)})

def actor():                             # QGActorNode-like object of sub_4D8040(room, a1, a2, name, tree, a5)
    return person("actor")()

for at, handler, pop in [(0x4818A0, heap_alloc, 0), (0x481C00, op_new, 0), (0x481C20, lambda: 0, 0),
                         (0x4D6B20, picture, 20), (0x4D7AA0, thing, 8), (0x4D7BF0, put, 12),
                         (0x4D7F80, person("character"), 24), (0x4D8040, actor, 24)]:
    hook(handler, pop, at)

def message_tree_ctor():
    o = mu.reg_read(UC_X86_REG_ECX)
    number = arg(0)
    vt = alloc(0x20)
    wr32(vt + 0, hook(lambda: 0, 4))
    wr32(vt + 4, hook(lookup(number), 16))
    wr32(o, vt)
    return o
hook(message_tree_ctor, 4, 0x4D59A0)

def run(player_word):
    for l in (pictures, stock, people, things, others, rooms, texts):
        del l[:]
    brk[0] = HEAP
    mu.mem_write(HEAP, b"\0" * 0x400000)
    # g_app->+0x144->+0x2C picks one of the items
    app, player = alloc(0x600), alloc(0x600)
    wr32(app + 0x144, player)
    wr32(player + 0x2C, player_word)
    wr32(0x5665B8, app)
    wr32(0x5684BC, alloc(0x100))                                    # g_net: single player
    wr32(0x568054, vtable_object({0x10: (add_item, 12)}))           # g_inventory
    talk = alloc(0xD00)
    wr32(talk + 0xC68, vtable_object({4: (lookup(0), 16)}))         # the tree of talkers' names
    wr32(0x567394, talk)
    world = alloc(0x700)
    esp = STACK + 0xF0000
    wr32(esp, STOP)
    mu.reg_write(UC_X86_REG_ESP, esp)
    mu.reg_write(UC_X86_REG_ECX, world)
    mu.emu_start(BUILDER, STOP, count=2000000)
    if mu.reg_read(UC_X86_REG_EIP) != STOP:
        raise RuntimeError("the builder did not return (eip %x)" % mu.reg_read(UC_X86_REG_EIP))

def on_code(uc, address, size, user):
    h = hooks.get(address)
    if not h:
        return
    result = h[0]()
    esp = uc.reg_read(UC_X86_REG_ESP)
    uc.reg_write(UC_X86_REG_EIP, rd32(esp))
    uc.reg_write(UC_X86_REG_ESP, esp + 4 + h[1])
    uc.reg_write(UC_X86_REG_EAX, result or 0)
mu.hook_add(UC_HOOK_CODE, on_code)

def signed(v):
    return v - (1 << 32) if v >= 1 << 31 else v

def main():
    verbose = "-v" in sys.argv
    run(0)
    first = list(stock)
    pics = [(p["room"], p["id"], p["graphic"], p["views"], signed(p["frame"]), signed(p["heading"])) for p in pictures]
    run(0x14)
    other = list(stock)
    print("%d pictures, %d characters, %d other objects, %d plain, %d item additions" %
          (len(pics), len(people), len(others), len(things), len(first)))
    if verbose:
        for p in pics:
            print("picture", p)
        for p in people:
            print(p["kind"], p["room"], p["a1"], p["a2"], p["name"], hex(p["tree"]), p["a5"])
        for t in things:
            print("plain", t["room"], t["id"], t["value"])
        for r, o in others:
            print("other", r, hex(o))
        for a, b in zip(first, other):
            if a != b:
                print("differs", [hex(v) for v in a], [hex(v) for v in b])
    totals = {}
    for item, count, owner in first:
        totals[(owner, item)] = totals.get((owner, item), 0) + signed(count)
    differ = [(a, b) for a, b in zip(first, other) if a != b]
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "world_data.inc")
    with open(out, "w", newline="\n") as f:
        f.write("// Generated by tools/worlddata.py from QfG5.exe: what the new game's world builder (0x4D8830) makes.\n\n")
        f.write("// {room, id, graphic, views, frame, heading}\n")
        f.write("static const WorldPicture kWorldPictures[] = {\n")
        for p in sorted(pics):
            f.write("\t{%d, %d, %d, %d, %d, %d},\n" % p)
        f.write("};\n\n")
        # characters: the model, the entry point they stand at and where their name is (message tree, noun, verb, cond, seq)
        f.write("// {room, id, model, entry, tree, noun, verb, cond, seq}\n")
        f.write("static const WorldPerson kWorldPeople[] = {\n")
        for p in sorted((p for p in people if p["kind"] == "character"), key=lambda p: (p["room"], p["a1"])):
            # a few are named by a word in the program itself, which is not recorded
            tree, noun, verb, cond, seq = p["name"] if isinstance(p["name"], tuple) else (-1, 0, 0, 0, 0)
            f.write("\t{%d, %d, %d, %d, %d, %d, %d, %d, %d},\n" %
                    (p["room"], p["a1"], p["a2"], p["tree"], max(tree, -1) or NAMES_TREE, noun, verb, cond, seq))
        # items lying in rooms: what, at which entry point and how many
        f.write("};\n\n// the numbers the world keeps for its rooms: {id, first value}\n")
        f.write("static const WorldValue kWorldValues[] = {\n")
        for v in sorted((t["id"], signed(t["value"])) for t in things):
            f.write("\t{%d, %d},\n" % v)
        f.write("};\n\n// {room, id, item, entry, count}\n")
        f.write("static const WorldItem kWorldItems[] = {\n")
        for p in sorted({(p["room"], p["a1"], p["a2"], p["name"], p["tree"]) for p in people if p["kind"] == "actor"}):
            f.write("\t{%d, %d, 0x%X, %d, %d},\n" % p)
        f.write("};\n\n// {owner, item, count}\n")
        f.write("static const WorldStock kWorldStock[] = {\n")
        for (owner, item), count in sorted(totals.items()):
            f.write("\t{%d, 0x%X, %d},\n" % (owner, item, count))
        f.write("};\n")
    for a, b in differ:
        print("depends on the player: item %X or %X for owner %d" % (a[0], b[0], a[2]))

if __name__ == "__main__":
    main()
