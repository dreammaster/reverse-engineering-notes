"""
Gives the same commands to the engine's rules (tools/rules_ops.cpp) and to the original, and compares texts, everything asked of screen and sound, results and
the state afterwards.

    python src/tests/compare_rules.py <rules_ops> [states] [first state]      # from dgate/; needs unicorn. Exit code 77: something is missing
    python src/tests/compare_rules.py <rules_ops> all [state]                 # every verb with every object, half a minute
    python src/tests/compare_rules.py <rules_ops> aimed [seed]                # each function in the situations that its conditions ask about
    python src/tests/compare_rules.py <rules_ops> talk [seed] [part]          # conversations: every line, every text, and whole series of them;
                                                                              # part: so many 48ths of it
    python src/tests/compare_rules.py <rules_ops> only <state> <command>      # one command again, with what differs in the state;
                                                                              # changes before it, separated by ";", as in the output

State 0 is the start of the game. The others are made from it at random: another room, things in the player's hands, attributes, variables, events.
Functions of the original that draw, play or ask are replaced by notes of their arguments; where the rules look at the result, both sides get the same number.
Conversations run in the original as they are, with keys pressed for the player; what is said has a voice or not, by its number.
"""
import collections
import concurrent.futures
import csv
import os
import random
import re
import struct
import subprocess
import sys
import tempfile
import zlib

sys.dont_write_bytecode = True
HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.join(ROOT, "reversing", "scripts"), os.path.join(ROOT, "src", "tools")]
try:
    import le_image
    from original import SCRATCH, Original
    from unicorn.x86_const import UC_X86_REG_EBP, UC_X86_REG_EIP, UC_X86_REG_ESP
except ImportError as e:
    print("skipped:", e)
    sys.exit(77)

GAME = os.path.join(ROOT, "game", "DGATE")
COUNT = 487
DATA, DATA_SIZE = 0x80000, 0x80000
RAND, SRAND = 0x6B299, 0x6B2BD
RECORD = [0, 29, 42, 48, 24, 49]
VERBS = 87
PLACES = [-1, 43, 93, 201, 251, 303, 338, 357, 394, 471]
# results that the rules look at: how many different ones, and what they become
ASKED = {"drawOverlays": 3, "loadAnimation": 8, "isSoundPlaying": 2, "waitForInput": 2, "readBook": 6, "pipePuzzle": 2, "valvePuzzle": 2, "clockPuzzle": 2,
         "boardPuzzle": 2, "focusPuzzle": 2, "gatewayVideo": 2}
SILENT = ["sub_68A64", "push_mouse", "pop_mouse", "sub_68A30", "sub_68A98", "save_game", "sub_107BD", "sub_67D54", "remove_windows", "set_offsets", "sub_199DC",
          "load_pic", "display_pic", "clear_pic", "fade_in_palette"]
# only for conversations: drawing, with the number of arguments that the function takes from the stack
TALK_SILENT = {"set_font": 0, "set_font_color": 0, "draw_background": 0, "make_xwindow": 0, "remove_window": 0, "select_window": 0, "draw_bevel": 1, "save_display": 1,
               "sub_612F8": 0, "put_pic_in": 0, "display_palette": 0, "sub_69004": 0, "sub_68FF4": 0, "get_string_width": 0, "get_window_y2": 0,
               "set_window_font": 0, "set_window_xy": 0, "get_current_xy": 0, "get_mouse": 0, "get_clock": 0, "sub_66480": 0, "sub_63C58": 0, "sub_61220": 0,
               "enable_window_buffer": 0, "sub_660EC": 0, "update_sound": 0}
# what a conversation draws with, and the engine leaves to the stage
TALK_STAGE = {"selectPictureWindow", "loadAnimation", "startAnimations", "stopAnimations", "unloadPictures", "waitForRelease"}
PLAY_SCENE, PLAY_SCENE_END, IDLE = 0x22480, 0x23876, 0x22318        # play_scene?, its last part, and what it calls while waiting
MOST_CHOICES = 25                                                   # then the conversation is broken off
RESULT_PHASES = {1, 2, 3, 4, 5, 6, 0x0F, 0x16, 0x1A, 0x1B, 0x1D, 0x1E}
# variables that are used as an index: outside of these limits the original reads something else
LIMITS = {"windowContinent": (0, 5), "handprintStep": (0, 1), "rhymePage": (1, 6), "clockMark": (1, 16), "mazeRow": (1, 8), "mazeColumn": (1, 8),
          "houseLockStep": (0, 3), "towerLockStep": (0, 3), "vortexStage": (0, 4), "dogGrowlStep": (0, 3), "poisonStep": (0, 5), "edmundPoisonStep": (0, 4),
          "dogMealStep": (0, 2), "catacombPursuitStep": (0, 3)}


def signed(x, bits=32):
    x &= (1 << bits) - 1
    return x - (1 << bits) if x >> bits - 1 else x


def table(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as f:
        return list(csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE))


def fields():
    """[(name, size, count)] of the saved variables, [(address, type)] of the others"""
    text = open(os.path.join(ROOT, "src/dgate/tables/initial_state.cpp")).read()
    saved = [(m[4], int(m[3]), int(m[2]), int(m[1], 16))
             for m in re.finditer(r"\{(0x\w+), offsetof\(SavedVars, \w+\), (\d+), (\d+), \"(\w+)\"\}", text)]
    scene = [(int(a, 16), int(t[-2:].strip("t")) // 8, n) for a, t, n in
             re.findall(r"V\((0x\w+), (\w+), (\w+),", open(os.path.join(ROOT, "src/dgate/logic/scenevars.h")).read())]
    return saved, scene


class Rules:
    """the original"""

    def __init__(self, tool):
        self.o = o = Original(os.path.join(ROOT, "Dgate.LE"), os.path.join(ROOT, "reversing", "analysis", "symbols_Dgate.tsv"), le_image)
        o.write(o.names["object_name_pool"], open(os.path.join(GAME, "OBJECT.DAT"), "rb").read()[2:])
        run = subprocess.run([tool, GAME], input=b"texts\n", capture_output=True)
        self.messages = {}
        for line in run.stdout.decode().split("\n"):
            i, _, t = line.strip().partition(" ")
            if i:
                self.messages[int(i)] = bytes.fromhex(t)
        self.turn, self.out, self.text = 0, [], []
        self.talking, self.stuck = False, set()
        self.answers, self.scripted = [], False                     # walk.py: what the next questions are answered with
        self.saved, self.scene = fields()
        self.objects = [struct.unpack("<BI", o.read(o.names["object_table"] + 5 * i, 5)) for i in range(COUNT)]
        o.write(0x99F18, struct.pack("<I", 0))                      # there is a current window
        o.write(0x9E7CE, struct.pack("<H", 1))                      # voices are on
        o.write(0x9E7D2, struct.pack("<H", 1))                      # and texts are shown as well
        self.hooks()
        self.start = o.read(DATA, DATA_SIZE)
        self.base = self.start

    def hooks(self):
        import gen_names
        o = self.o
        o.hook(0x147E6, self.message)
        o.hook("write_window", lambda o: self.text.append(o.cstr(o.arg(1))))
        o.hook("wputchar", lambda o: self.text.append(bytes([o.arg(0) & 0xFF])))
        o.hook("show_text_window", self.window)
        o.hook("post_event_value", lambda o: self.log("speak", signed(o.arg(1))))
        o.hook("post_command", lambda o: self.posted.append((o.arg(0), signed(o.arg(1), 16), signed(o.arg(2), 16))) or 1)
        o.hook("game_over", lambda o: self.log("gameOver"))
        o.hook("sub_60B70", lambda o: self.log("drawPicture", signed(o.arg(0)), signed(o.arg(1))))
        o.hook("unload_pic", lambda o: None if self.talking else self.log("fullScreenPicture", signed(o.arg(1))))
        o.hook("get_event", self.event)
        o.hook("sub_608E4", self.talk_starts)
        o.uc.hook_add(4, lambda uc, a, n, d: self.talk_ends(), begin=PLAY_SCENE_END, end=PLAY_SCENE_END)
        o.hook(RAND, lambda o: 0 if self.from_talk() else False)  # how the picture moves
        o.hook("sub_5F464", lambda o: 1)
        o.hook("sub_5F6B0", lambda o: int((o.arg(0) * 7 + self.seed & 0xFFFFFFFF) % 5 != 0))
        o.hook("sub_60B64", lambda o: None if self.from_talk() else self.log("changePalette", o.arg(0)))
        o.hook("load_pic_in", lambda o: self.log("changePortrait", o.arg(1), o.arg(2)))
        for name, pops in TALK_SILENT.items():
            o.skip(name, pops)
        o.hook("update_animation", self.animate)
        o.hook("sub_55540", lambda o: (lambda i: i - 1 if i < 2 else i + 29)(self.ask("chooseSpell", 19)))
        o.skip("draw_rect", 1)
        o.uc.hook_add(4, lambda uc, a, n, d: uc.reg_write(UC_X86_REG_EIP, 0x15301), begin=0x1525E, end=0x1525E)     # the end of process_command: input
        for name in SILENT:
            o.skip(name)
        for original, (name, kinds) in gen_names.FUNCTIONS.items():
            if name.startswith("_stage.") and original.rstrip("?") not in SILENT and name != "_stage.black":
                self.host(original.rstrip("?"), name[7:], len(kinds))

    def host(self, original, name, count):
        def run(o):
            stack = o.uc.reg_read(UC_X86_REG_ESP) + 4
            args = [signed(o.arg(i)) if i < 4 else signed(o.u32(stack + 4 * (i - 4))) for i in range(count)]
            if self.talking and name in TALK_STAGE:
                return 0
            if self.talking and name == "speakNow":
                return self.log("say", args[0])
            if name == "drawParty":
                o.write(o.names["party_count"], struct.pack("<I", args[0] & 0xFFFFFFFF))
                args[1] = int(args[1] != 0)
            if name == "choosePlace":
                return PLACES[self.ask(name, 10, *args)]
            if name in ASKED:
                return self.ask(name, ASKED[name], *args)
            self.log(name, *args)
            return 0x12345678                                       # nobody looks at it

        self.o.hook(original, run, pops=max(0, count - 4))

    # ---- notes
    def flush(self):
        if any(self.text):
            self.out.append("text:" + b"".join(self.text).hex())
        self.text = []

    def log(self, name, *args):
        self.flush()
        self.out.append(",".join([name] + [str(a) for a in args]))

    def ask(self, name, choices, *args):
        self.log(name, *args)
        self.asked += 1
        if self.answers:
            answer = self.answers.pop(0)
            return min(answer, choices - 1) if name == "choose" else answer
        if self.scripted:
            return choices - 1 if name == "choose" else 0
        return (((self.seed + self.asked) * 2654435761 & 0xFFFFFFFF) >> 16) % choices

    def message(self, o):
        a = o.arg(0)
        if a >> 24 != 0xF0:
            return a
        self.turn = (self.turn + 1) % 16
        where = SCRATCH + 0x10000 + 0x2000 * self.turn
        o.write(where, self.messages.get(a, b"")[:0x1FFF] + b"\0")
        return where

    def window(self, o):
        a = o.arg(0)
        self.flush()
        self.out.append("window:" + (self.messages[a] if a >> 24 == 0xF0 else o.cstr(a)).hex())

    # ---- conversations
    def from_talk(self):
        a = self.o.u32(self.o.uc.reg_read(UC_X86_REG_ESP))
        return IDLE <= a < PLAY_SCENE_END + 0x100

    def talk_starts(self, o):
        if self.from_talk():
            self.log("conversation", signed(o.uc.reg_read(UC_X86_REG_EBP)))
            self.talking, self.choices, self.keys = True, 0, None

    def talk_ends(self):
        self.log("conversationEnds")
        self.talking = False

    def event(self, o):
        """what the player does: presses a key to go on, or chooses a line with the arrows"""
        if not self.talking:
            return 0
        if o.arg(0) == 5:
            self.log("wait")
            return 1
        esp = o.uc.reg_read(UC_X86_REG_ESP) + 4
        local = lambda n: esp + 0x234 - n
        if self.keys is None:
            count, selected = o.u32(local(0x68)), o.u32(local(0x44)) & 0xFFFF
            self.choices += 1
            if count > 16:                                          # there is only room for 16, more go over other variables
                self.crowded = o.u32(local(0x18)) & 0xFFFF
                return esp, PLAY_SCENE_END
            if not count:
                self.stuck.add(o.u32(local(0x18)) & 0xFFFF)
                return esp, PLAY_SCENE_END
            choice = self.ask("choose", count, selected)
            if self.choices > MOST_CHOICES:
                return esp, PLAY_SCENE_END
            self.keys = [0x150 if choice > selected else 0x148] * abs(choice - selected) + [0x0D]
        self.text = []                                              # the lines are drawn again
        o.write(o.arg(1), struct.pack("<4I", 1, 0, 0, self.keys[0]))
        self.keys = self.keys[1:] or None
        return 1

    def animate(self, o):
        """waiting for one of the two flags of event 5"""
        if self.talking:
            return 0
        for a in (0x9E80E, 0x9E80D):
            if not o.read(a, 1)[0]:
                self.log("animateUntil")
                o.write(a, b"\1")
                break

    # ---- state
    def bytes(self):
        d = self.o.read(DATA, DATA_SIZE)
        at = lambda a, n: d[a - DATA:a - DATA + n]
        out = [at(a, RECORD[t]) for t, a in self.objects]
        for name, size, count, a in self.saved:
            out.append(at(a, 32) + bytes(8) if name == "partyList" else at(a, size * count))
        n = struct.unpack("<I", at(self.o.names["event_count"], 4))[0]
        out += [struct.pack("<I", n), at(self.o.names["events"], 3 * n)]
        out += [at(a, size) for a, size, _ in self.scene]
        return b"".join(out)

    def names(self):
        """what is where in bytes()"""
        out, at = [], 0
        for i, (t, _) in enumerate(self.objects):
            out.append((at, RECORD[t], "object %d" % (i + 1)))
            at += RECORD[t]
        for name, size, count, a in self.saved:
            out.append((at, size * count, name))
            at += size * count
        out.append((at, 4, "event count"))
        return out

    def savegame(self):
        o = self.o
        d = b"".join(o.read(a, RECORD[t]) for t, a in self.objects)
        d += b"".join(o.read(a, size * count) for _, size, count, a in self.saved)
        return bytes(32) + d + o.read(o.names["event_count"], 4) + o.read(o.names["events"], 48)

    def set(self, name, value, index=0):
        for n, size, count, a in self.saved:
            if n == name:
                self.o.write(a + size * index, (value & (1 << 8 * size) - 1).to_bytes(size, "little"))

    def randomize(self, rnd):
        """a state that could be, more or less"""
        o = self.o
        self.begin(1)
        room = rnd.choice(ROOMS)
        self.set("currentRoom", room)
        self.set("previousRoom", rnd.choice(ROOMS))
        o.call("object_move", 1, room, 0)
        o.write(SCRATCH, struct.pack("<I", room))
        for _ in range(rnd.randrange(12)):
            thing = rnd.randrange(2, COUNT + 1)
            if self.objects[thing - 1][0] != 1:
                o.call("object_move", thing, 1, rnd.randrange(8) == 0)
        for _ in range(rnd.randrange(30)):
            thing, holder = rnd.randrange(2, COUNT + 1), rnd.choice([0, room, room, rnd.randrange(1, COUNT + 1)])
            if self.objects[thing - 1][0] != 1 and thing != holder and not o.call("object_is_inside", holder, thing):
                slots = {1: 1, 2: 1, 3: 2, 4: 1, 5: 3}[self.objects[holder - 1][0]] if holder else 1
                o.call("object_move", thing, holder, rnd.randrange(slots))
        for _ in range(rnd.randrange(150)):
            o.call(rnd.choice(["object_set_attr", "object_clear_attr"]), rnd.randrange(1, COUNT + 1), rnd.randrange(1, 23))
        some = rnd.choice([.05, .2, .5])
        for name, size, count, a in self.saved:
            if rnd.random() > some or name in ("currentRoom", "previousRoom", "partyCount", "partyList", "verbMenuPool", "stashedInventory", "stashedWornItems",
                                               "lightSource", "mazeMap", "followerObj"):
                continue
            if name in LIMITS:
                low, high = LIMITS[name]
                self.set(name, rnd.randint(low, high))
            elif name == "shipPlace":
                self.set(name, rnd.choice(PLACES[1:]))
            elif name == "bookPagesRead":
                for i in range(rnd.randrange(4)):
                    for j, v in enumerate((rnd.randrange(8), rnd.randrange(15), rnd.randrange(2))):
                        self.set(name, v, 3 * i + j)
            else:
                for i in range(count):
                    self.set(name, rnd.randrange(2) if size == 1 or rnd.random() < .5 else rnd.randrange(6), i)
        if rnd.random() < .3:
            seat = rnd.choice([326, 180, 328, rnd.randrange(2, COUNT)])
            if not o.call("object_is_inside", seat, 1):
                o.call("object_move", 1, seat, 0)
        for obj in rnd.sample([235, 305, 317, 326, 369, 370, 374], rnd.randrange(4)):
            o.call("party_add", obj)
        if rnd.random() < .1:
            self.set("followerObj", rnd.choice([235, 317, 369]))
        for _ in range(rnd.randrange(6)):
            o.call("event_set", rnd.randrange(1, 41), rnd.choice([-1, 0, 1, 1, 2, 3, 10]))
        extra = []
        for a, size, name in self.scene:
            if rnd.random() < .15 and not name.endswith("Slot"):
                v = rnd.randrange(2)
                o.write(a, v.to_bytes(size, "little"))
        shown = rnd.choice([0, 0x20C, 0x304, 0x1303])
        o.write(0x9BF90, struct.pack("<I", shown))
        self.base = o.read(DATA, DATA_SIZE)
        extra = ["scene %d %d" % (a, signed(int.from_bytes(o.read(a, size), "little"), 8 * size)) for a, size, _ in self.scene]
        return extra + ["shown %d" % shown]

    # ---- commands
    def begin(self, seed):
        self.seed, self.asked, self.posted, self.out, self.text = seed, 0, [], [], []
        self.talking, self.crowded = False, None

    def change(self, op, *a):
        o = self.o
        if op == "var":
            self.set(a[0], a[2], a[1])
        elif op == "sceneset":
            size = next(size for x, size, _ in self.scene if x == a[0])
            o.write(a[0], (a[1] & (1 << 8 * size) - 1).to_bytes(size, "little"))
        elif op == "lines":
            o.write(o.names["dialog_item_flags"], bytes(int(x) for x in a[0][1:]))
        else:
            name = {"move": "object_move", "pending": "event_set", "party": "party_add", "attr": "object_set_attr" if a[-1] else "object_clear_attr"}[op]
            o.call(name, *a[:2] if op == "attr" else a)

    def do(self, op, seed, *a, changes=()):
        o = self.o
        if changes is not None:
            o.write(DATA, self.base)
        for c in changes or ():
            self.change(*c)
        self.begin(seed)
        o.call(SRAND, seed)
        kind = "none"
        if op == "run":
            r, kind = o.call("run_command", *a), "all"
        elif op == "turn":
            for name, v in zip(("input_verb", "input_dobj", "input_iobj"), a):
                o.write(o.names[name], struct.pack("<I", v) if name == "input_verb" else struct.pack("<H", v))
            r = o.call("process_command")
        elif op == "call":
            r, kind = o.call("call_object_handler", *a), "all" if a[1] in RESULT_PHASES else "none"
        elif op == "ask":
            for name, v in zip(("current_verb", "current_dobj", "current_iobj"), a):
                o.write(o.names[name], struct.pack("<I", v) if name == "current_verb" else struct.pack("<H", v))
            for name, v in (("dobj_type", a[1]), ("iobj_type", a[2])):
                o.write(o.names[name], struct.pack("<I", self.objects[v - 1][0] if v else 0))
            r, kind = o.call("call_object_handler", a[3], a[4]), "all" if a[4] in RESULT_PHASES else "none"
        elif op == "exit":
            o.write(o.names["exit_direction"], bytes([a[2]]))
            r, kind = o.call("call_exit_handler", a[0], 0x0F if a[1] else 1), "word"
        elif op == "talk":
            r = o.call("play_scene", *a)
        elif op == "event":
            r, kind = o.call("fire_timed_event", a[0]), "all"
        elif op == "time":
            r = o.call("advance_time", *a)
        elif op == "room":
            r, kind = o.call("go_to_room", a[0]), "all"
        elif op == "go":
            r, kind = o.call("go_direction", a[0]), "all"
        elif op == "dirs":
            r, kind = o.call("get_exit_directions"), "all"
        elif op == "light":
            r, kind = o.call("update_room_light", a[0]), "word"
        if self.crowded:
            raise RuntimeError("more than 16 lines in menu 0x%X" % self.crowded)
        for p in self.posted:
            self.log("post", *p)
        self.flush()
        r = None if kind == "none" else signed(r, 16) if kind == "word" else signed(r)
        return r, self.out


HANDLERS = [r for r in table("reversing/analysis/handler_features.tsv") if r["function"].startswith("objh_")]
OBJECTS = {}
for _r in HANDLERS:
    for _x in re.findall(r"(\d+):", _r["of"]):
        OBJECTS[int(_x)] = _r
EXITS = table("reversing/analysis/exits.tsv")
ROOMS = sorted({int(r["room"]) for r in EXITS})
DIRECTIONS = "- n ne e se s sw w nw up down".split()
TWO = [int(r["verb"]) for r in table("reversing/analysis/verbs.tsv") if r["objects"] == "2"]


def numbers(text, base=10):
    out = []
    for part in filter(None, text.split(",")):
        a, _, b = part.partition("-")
        out += range(int(a, base), int(b or a, base) + 1)
    return out


def commands(rnd, state):
    """what is tried in a state: each function of an object with the verbs it knows, and a bit of everything else"""
    seed = lambda: rnd.randrange(1, 1 << 30)
    thing = lambda: rnd.randrange(1, COUNT + 1)
    for obj, r in sorted(OBJECTS.items()):
        for verb in rnd.sample(numbers(r["verbs_direct"]), min(4, len(numbers(r["verbs_direct"])))):
            yield "run", seed(), verb, obj, thing() if verb in TWO else 0
        for verb in rnd.sample(numbers(r["verbs_indirect"]), min(2, len(numbers(r["verbs_indirect"])))):
            yield "run", seed(), verb, thing(), obj
        for phase in numbers(r["phases"], 16):
            if phase > 6 and rnd.random() < .4:
                yield "call", seed(), obj, phase
    for r in EXITS:
        if r["kind"] == "function" and rnd.random() < .7:
            yield "exit", seed(), int(r["target"][-2:]), rnd.randrange(2), DIRECTIONS.index(r["direction"])
    for i in range(1, 41):
        yield "event", seed(), i
    for i in range(1, 11):
        yield "go", seed(), i
        yield "turn", seed(), 17, i, 0
    for i in range(30):
        yield "room", seed(), rnd.choice(ROOMS)
        yield "turn", seed(), rnd.randrange(1, VERBS + 1), rnd.choice([0, thing(), thing()]), rnd.choice([0, thing()])
        yield "run", seed(), rnd.randrange(1, VERBS + 1), rnd.choice([0, thing(), thing()]), rnd.choice([0, thing()])
        yield "run", seed(), rnd.choice(TWO), thing(), thing()
    for i in (0, 1):
        yield "light", seed(), i
        yield "time", seed(), i, rnd.choice([1, 5, 20])
        yield "turn", seed(), 16, 0, 0
        yield "turn", seed(), 7, 0, 0
    yield "dirs", seed()


def numbered(path, pattern):
    return {m[1]: int(m[2]) for m in re.finditer(pattern, open(os.path.join(ROOT, path)).read())}


class Aim:
    """what the functions of the rules ask about, read from their source"""

    def __init__(self, rules):
        names = open(os.path.join(ROOT, "src/dgate/tables/names.h")).read()
        part = lambda n: {m[1]: int(m[2], 0) for m in re.finditer(r"(\w+) = (\w+)", re.search(r"namespace %s \{(.*?)\n\}" % n, names, re.S)[1])}
        self.obj, self.verb, self.phase = part("Obj"), part("Verb"), part("Phase")
        self.attr = numbered("src/dgate/world.h", r"(kAttr\w+) = (\d+)")
        self.saved = {n: count for n, _, count, _ in rules.saved}
        self.scene = {n: a for a, _, n in rules.scene}
        self.types = [t for t, _ in rules.objects]
        self.bodies = {}
        folder = os.path.join(ROOT, "src/dgate/logic")
        for f in sorted(os.listdir(folder)):
            if f.endswith(".cpp"):
                for m in re.finditer(r"^[\w:]+ Logic::(\w+)\([^\n]*\) (?:const )?\{\n(.*?)^\}", open(os.path.join(folder, f), encoding="utf-8").read(), re.S | re.M):
                    body = m[2]
                    for new, old in re.findall(r"const \w+ (\w+) = (_[vx]\.\w+);", body):      # a copy of a variable asks about the variable
                        body = re.sub(r"(?<=[(!])%s\b" % new, old, body)
                    self.bodies[m[1]] = body

    def case(self, body, label):
        """the parts of a function that belong to a case"""
        out, lines = [], body.split("\n")
        for i, line in enumerate(lines):
            if line.strip().rstrip("{ ") == "case %s:" % label:
                pad = line[:len(line) - len(line.lstrip())]
                j = i + 1
                while j < len(lines) and re.match(pad + r"(case .*|default):", lines[j]):
                    j += 1
                while j < len(lines) and not re.match(pad + r"(case |default:|\})", lines[j]):
                    out.append(lines[j])
                    j += 1
        return "\n".join(out)

    def object(self, word):
        return self.obj.get(word.strip()[5:]) if word.strip().startswith("Obj::") else None

    def questions(self, text):
        """[(kind, ...)] of what a piece of source asks"""
        for m in set(re.findall(r"\b(\w+)\(", text)):
            if m in self.bodies and not re.match(r"object\d|goToRoom|run$|callObject|describeRoom|take$", m):
                text += self.bodies[m]
        out, switched = {}, {}
        for where, name in re.findall(r"\b(_v|_x)\.(\w+)", text):
            values = {0, 1}
            for v in re.findall(r"\b%s(?:\[\w+\])? (?:[<>=!]=|[<>]) (-?\w+(?:::\w+)?)" % name, text):
                n = self.object(v) if v.startswith("Obj") else int(v) if re.match(r"-?\d+$", v) else None
                if n is not None:
                    values |= {n} if v.startswith("Obj") else {n - 1, n, n + 1}
            out[where, name] = values
        for pad, what, cases in re.findall(r"^(\t*)switch \(([\w.]+)\) \{\n(.*?)^\1\}", text, re.S | re.M):
            values = {self.object(v) if v.startswith("Obj") else int(v) for v in re.findall(r"^%scase (Obj::\w+|\d+):" % pad, cases, re.M)}
            if what in ("_dobj", "_iobj"):
                switched.setdefault(what, set()).update(values)
            elif what[:3] in ("_v.", "_x."):
                out.setdefault((what[:2], what[3:]), set()).update(values)
        for f, what, place in re.findall(r"_w\.(isIn|isInside)\(([^(),]+), ([^(),]+)", text):
            out.setdefault(("place", what.strip()), set()).add(place.strip())
        for what, attr in re.findall(r"_w\.hasAttr\(([^(),]+), (\w+)\)", text):
            out["attr", what.strip(), attr] = {0, 1}
        for n in re.findall(r"(?:eventPending|turnsLeft)\((\d+)\)", text):
            out["event", int(n)] = {0, 1}
        for v in re.findall(r"inParty\((Obj::\w+)\)", text):
            out["party", self.object(v)] = {0, 1}
        for side in ("_dobj", "_iobj"):
            found = {self.object(v) for v in re.findall(side + r" [=!]= (Obj::\w+)", text)} - {None} | switched.get(side, set())
            for v in re.findall(side + r" (?:[<>]=?) (Obj::\w+)", text):
                found |= {max(1, self.object(v) + i) for i in (-1, 0, 1)}
            if found:
                out[side] = found
        if "_direction" in text:
            out["_direction"] = {0}
        return out

    def goals(self, rnd, text):
        """[(condition, wanted)] that lead to some line of a piece of source"""
        lines = [x for x in text.split("\n") if x.strip()]
        if not lines:
            return []
        i, out = rnd.randrange(len(lines)), []
        indent = lambda x: len(x) - len(x.lstrip("\t"))
        level = indent(lines[i])
        test = lambda line: re.search(r"\bif \((.*)\)(?: \{)?$", line)
        while i > 0:
            i -= 1
            line, here = lines[i], indent(lines[i])
            if here > level:
                continue
            body = line.strip()
            if here == level:                                        # something before it that could end the function
                if body.startswith("if (") and test(line) and i + 1 < len(lines) and rnd.random() < .5:
                    out.append((test(line)[1], False))
                continue
            level = here
            if body.startswith("case "):
                k = i
                while k > 0 and not (indent(lines[k]) == here and lines[k].strip().startswith("switch (")):
                    k -= 1
                subject = re.match(r"switch \((.*)\) \{", lines[k].strip())
                if subject:
                    out.append(("%s == %s" % (subject[1], body[5:].rstrip(" {").rstrip(":")), True))
                    i = k
                continue
            if test(line):
                out.append((test(line)[1], True))
            while re.match(r"(\} )?else\b", lines[i].strip()) and i > 0:  # not what comes before
                i -= 1
                while i > 0 and indent(lines[i]) > here:
                    i -= 1
                if test(lines[i]):
                    out.append((test(lines[i])[1], False))
        return out[::-1]

    def atoms(self, rnd, condition, wanted):
        """[(simple condition, wanted)]: one way to get there"""
        def split(c, by):
            out, depth, start = [], 0, 0
            for i, ch in enumerate(c):
                depth += (ch == "(") - (ch == ")")
                if not depth and c.startswith(by, i):
                    out.append(c[start:i])
                    start = i + len(by)
            return [x.strip() for x in out + [c[start:]]]

        condition = condition.strip()
        while condition.startswith("!(") and condition.endswith(")") and len(split(condition[1:], ")")) <= 2:
            condition, wanted = condition[2:-1], not wanted
        while condition.startswith("(") and condition.endswith(")") and all(condition[:i].count("(") > condition[:i].count(")") for i in range(1, len(condition))):
            condition = condition[1:-1]
        for by, every in ((" || ", not wanted), (" && ", wanted)):
            parts = split(condition, by)
            if len(parts) > 1:
                return [a for x in (parts if every else [rnd.choice(parts)]) for a in self.atoms(rnd, x, wanted)]
        if condition.startswith("!"):
            return [(condition[1:], not wanted)]
        return [(condition, wanted)]

    def reach(self, rnd, goals):
        """({"_dobj": ..., "_iobj": ..., "_direction": ...}, function that makes the changes)"""
        atoms = [a for g in goals for a in self.atoms(rnd, *g)]
        chosen = {}
        for a, wanted in atoms:
            m = re.match(r"(_dobj|_iobj|_direction) ([<>=!]=|[<>]) (Obj::\w+|\d+)$", a)
            if not m:
                continue
            value = self.object(m[3]) if m[3].startswith("Obj") else int(m[3])
            if m[2] in ("==", "!="):
                if (m[2] == "==") == wanted:
                    chosen[m[1]] = value
            else:                                                    # at the border; what an == asks for goes first
                chosen.setdefault(m[1], value if ("=" in m[2]) == wanted else value - 1 if ("<" in m[2]) == wanted else value + 1)

        def make(dobj, iobj, room):
            who = lambda x: {"_dobj": dobj, "_iobj": iobj, "kPlayer": 1, "_v.currentRoom": room}.get(x, self.object(x))
            out = []
            for a, wanted in atoms:
                m = re.match(r"(_v|_x)\.(\w+)(?:\[\w+\])?(?: ([<>=!]=|[<>]) (-?\d+|Obj::\w+))?$", a)
                if m:
                    n, op = m[2], m[3] or "!="
                    x = 0 if not m[4] else self.object(m[4]) if m[4].startswith("Obj") else int(m[4])
                    if not wanted:
                        op = {"==": "!=", "!=": "==", "<": ">=", ">=": "<", ">": "<=", "<=": ">"}[op]
                    value = {"==": x, "!=": rnd.choice(ROOMS) if n.endswith("Room") else 1 if x == 0 else rnd.choice([0, x + 1]), "<": x - 1, "<=": x, ">": x + 1, ">=": x}[op]
                    if n in LIMITS and not LIMITS[n][0] <= value <= LIMITS[n][1] or n in ("partyCount", "lightSource", "followerObj", "stashedInventory"):
                        continue
                    if n == "currentRoom":
                        if value in ROOMS:
                            out += [("var", n, 0, value), ("move", 1, value, 0)]
                            room = value
                    elif m[1] == "_v" and n in self.saved:
                        out.append(("var", n, 0, value))
                    elif n in self.scene and not n.endswith("Slot"):
                        out.append(("sceneset", self.scene[n], value))
                    continue
                m = re.match(r"_w\.(?:isIn|isInside)\(([\w.:]+), ([\w.:]+)(?:, (\d+))?\)$", a)
                if m and who(m[1]) and who(m[2]) and self.types[who(m[1]) - 1] != 1 and who(m[1]) not in (1, who(m[2])):
                    out.append(("move", who(m[1]), who(m[2]) if wanted else 0, int(m[3] or 0) if wanted else 0))
                m = re.match(r"_w\.hasAttr\(([\w.:]+), (\w+)\)$", a)
                if m and who(m[1]):
                    out.append(("attr", who(m[1]), self.attr[m[2]], int(wanted)))
                m = re.match(r"_s\.eventPending\((\d+)\)$", a)
                if m and wanted:
                    out.append(("pending", int(m[1]), 3))
                m = re.match(r"inParty\((Obj::\w+)\)$", a)
                if m and wanted:
                    out.append(("party", self.object(m[1])))
            return out

        return chosen, make

    def changes(self, rnd, questions, dobj, iobj):
        """a situation for these questions"""
        out, room = [], None
        rooms = [r for r in questions.get(("_v", "currentRoom"), ()) if r > 1]
        room = rnd.choice(rooms) if rooms and rnd.random() < .7 else rnd.choice(ROOMS)
        out += [("var", "currentRoom", 0, room), ("move", 1, room, 0)]
        for obj in (iobj, dobj):
            if obj > 1 and self.types[obj - 1] != 1:
                k = rnd.random()
                if k < .8:
                    out.append(("move", obj, room if k < .4 else 1, 0))
        parties = []
        for q, values in sorted(questions.items(), key=str):
            if rnd.random() < .25:
                continue
            if q[0] in ("_v", "_x"):
                name = q[1]
                if name in ("currentRoom", "partyList", "partyCount", "partyChanged", "stashedInventory", "stashedWornItems", "lightSource", "mazeMap", "verbMenuPool",
                            "followerObj", "bookPagesRead") or name.endswith("Slot"):
                    continue
                value = rnd.choice(sorted(values))
                if name == "shipPlace":
                    value = rnd.choice(sorted(set(values) - {0, 1}) + PLACES[1:])
                elif name in LIMITS:
                    value = rnd.randint(*LIMITS[name])
                if q[0] == "_v" and name in self.saved:
                    for i in range(min(self.saved[name], 40)):
                        out.append(("var", name, i, value if i == 0 else rnd.choice(sorted(values))))
                elif name in self.scene:
                    out.append(("sceneset", self.scene[name], value))
            elif q[0] == "place":
                what = {"_dobj": dobj, "_iobj": iobj, "kPlayer": 1}.get(q[1], self.object(q[1]))
                place = rnd.choice(sorted(values))
                place = {"kPlayer": 1, "_v.currentRoom": room, "_dobj": dobj, "_iobj": iobj}.get(place, self.object(place))
                if rnd.random() < .4:
                    place = rnd.choice([0, 0, room, 1])
                if what and what > 1 and place is not None and self.types[what - 1] != 1 and what != place:
                    out.append(("move", what, place, 0))
            elif q[0] == "attr":
                what = {"_dobj": dobj, "_iobj": iobj, "kPlayer": 1, "_v.currentRoom": room}.get(q[1], self.object(q[1]))
                if what:
                    out.append(("attr", what, self.attr[q[2]], rnd.randrange(2)))
            elif q[0] == "event":
                if rnd.random() < .5:
                    out.append(("pending", q[1], rnd.choice([1, 2, 3, 10])))
            elif q[0] == "party" and rnd.random() < .6 and len(parties) < 3:
                parties.append(("party", q[1]))
        return out + parties

    def commands(self, rnd, part, parts):
        """(changes, command)"""
        seed = lambda: rnd.randrange(1, 1 << 30)
        tasks = []
        verb_name = {v: k for k, v in self.verb.items()}
        phase_name = {v: k for k, v in self.phase.items()}
        for obj, r in sorted(OBJECTS.items()):
            body = self.bodies["object" + r["function"][5:]]
            before = [p for p in numbers(r["phases"], 16) if p in (1, 2, 3, 5)] or [2]
            for side, column in (("Direct", "verbs_direct"), ("Indirect", "verbs_indirect"), ("", "verbs_other")):
                verbs = set(numbers(r[column]))
                if not side:
                    verbs |= {self.verb[v] for v in re.findall(r"Verb::(\w+)", body) if v in self.verb and self.verb[v]} if verbs else set()
                for verb in sorted(verbs):
                    text = self.case(body, "Phase::" + side) if side else body
                    tasks.append(("run", obj, verb, side, self.case(text, "Verb::" + verb_name[verb]) or text, before))
            for phase in numbers(r["phases"], 16):
                if phase > 6:
                    tasks.append(("call", obj, phase, "", self.case(body, "Phase::" + phase_name[phase]) if phase in phase_name else body))
        for r in EXITS:
            if r["kind"] == "function":
                tasks.append(("exit", int(r["target"][-2:]), int(r["room"]), DIRECTIONS.index(r["direction"]), self.bodies["exit" + r["target"][-2:]]))
        for i in range(1, 41):
            if "event%02d" % i in self.bodies:
                tasks.append(("event", i, 0, "", self.bodies["event%02d" % i]))
        for name, verb in self.verb.items():
            if "verb" + name in self.bodies:
                tasks.append(("default", 0, verb, "", self.bodies["verb" + name]))
        for op, obj, what, side, text, *before in tasks[part::parts]:
            before = before and before[0]
            questions = self.questions(text)
            pool = lambda key: rnd.choice(sorted(questions[key])) if key in questions and rnd.random() < .75 else rnd.randrange(1, COUNT + 1)
            for _ in range((3 + min(60, 2 * len(questions) + text.count("\n") * 2 // 3)) * (3 if op == "default" else 1)):
                dobj, iobj = 0, 0
                chosen, make = self.reach(rnd, self.goals(rnd, text) if rnd.random() < .85 else [])
                if op == "run":
                    dobj, iobj = (pool("_dobj"), obj) if side == "Indirect" else (obj, pool("_iobj") if what in TWO or "_iobj" in questions else 0)
                    if not side:
                        dobj, iobj = pool("_dobj"), rnd.choice([0, pool("_iobj")])
                elif op == "default":
                    dobj, iobj = pool("_dobj"), pool("_iobj") if what in TWO else 0
                if op in ("run", "default"):
                    if side != "Direct" and "_dobj" in chosen:
                        dobj = chosen["_dobj"]
                    if side != "Indirect" and "_iobj" in chosen:
                        iobj = chosen["_iobj"]
                changes = self.changes(rnd, questions, dobj, iobj)
                changes += make(dobj, iobj, changes[0][3])
                if op in ("run", "default"):
                    if not side and op == "run":                     # the room or holder that answers first
                        if self.types[obj - 1] == 1:
                            changes += [("var", "currentRoom", 0, obj), ("move", 1, obj, 0)]
                        elif dobj > 1 and self.types[dobj - 1] != 1 and dobj != obj:
                            changes.append(("move", dobj, obj, 0))
                    command = ("run", seed(), what, dobj, iobj)
                    if op == "run" and rnd.random() < .5:            # directly, or others could answer first
                        command = ("ask", seed(), what, dobj, iobj, obj, {"Direct": 6, "Indirect": 4}.get(side) or rnd.choice(before))
                elif op == "call":
                    if self.types[obj - 1] == 1 and rnd.random() < .9:
                        changes += [("var", "currentRoom", 0, obj), ("move", 1, obj, 0)]
                        if "_direction" in questions:                # what happens on leaving can depend on the way
                            yield changes, ("go", seed(), chosen.get("_direction") or rnd.randrange(1, 11))
                    command = ("call", seed(), obj, what)
                elif op == "exit":
                    if rnd.random() < .9:
                        changes += [("var", "currentRoom", 0, what), ("move", 1, what, 0)]
                    command = ("exit", seed(), obj, rnd.randrange(2), side)
                else:
                    command = ("event", seed(), obj)
                yield changes, command


def talks(ref, seed, part, parts):
    """(changes, command) for conversations; changes None: go on in the state after the last command"""
    rnd = random.Random("%s %d" % (seed, part))
    n = lambda: rnd.randrange(1, 1 << 30)
    aim = Aim(ref)
    lines = collections.defaultdict(list)
    for r in table("reversing/analysis/dialog_lines.tsv"):
        lines[int(r["menu"], 16)].append(sum(map(len, lines.values())))
    scenes = [(int(r["scene"], 0), int(m[1]) << 8 | int(m[2])) for r in table("reversing/analysis/dialog_scenes.tsv")
              for m in [re.search(r"pic\((\d+):(\d+)\)", r["picture"])] if r["scene"].isalnum()]
    picture = lambda: rnd.choice(scenes)[1]

    first = {menu: all_[0] for menu, all_ in lines.items()}

    def switches(on=(), off=()):
        some = rnd.choice([.1, .3, .6, .9])
        return "lines", "b" + "".join(str(int(i in on or i not in off and rnd.random() < some)) for i in range(919))

    # each line, chosen for certain, in situations its menu asks about
    tasks = [("line", menu, i) for menu, all_ in sorted(lines.items()) for i in all_] + [("text", i, 0) for i in range(1147)] + [("series", i, 0) for i in range(48)]
    for kind, what, line in tasks[part::parts]:
        body = aim.bodies.get("menu%02X" % (what - 0x8000), "") if kind == "line" else aim.bodies["chooseText"]
        if kind == "line":
            body = aim.case(body.replace(" case ", "\n\tcase "), line - first[what]) if "switch" in body else body
        questions = aim.questions(re.sub(r"dialogFlag\([^()]*\)|allOff\([^()]*\)", "0", body) + (aim.bodies["princeStillWants"] if "prince" in body else ""))
        if kind == "line":
            for n_try in range(3 + 3 * body.count("if (")):
                on, off = {line}, set()
                if n_try == 0:                                      # nothing else in this menu
                    off = set(lines[what]) - on
                goals = [a for g in aim.goals(rnd, body) for a in aim.atoms(rnd, *g)]
                for atom, wanted in goals:
                    m = re.match(r"dialogFlag\((0x\w+), (\d+)\)$", atom)
                    if m:
                        (on if wanted else off).add(first[int(m[1], 16)] + int(m[2]))
                    m = re.match(r"allOff\((0x\w+), (\d+), (\d+)\)$", atom)
                    if m and wanted:
                        off |= {first[int(m[1], 16)] + i for i in range(int(m[2]), int(m[3]) + 1)}
                yield [switches({line} | on - off, off)] + aim.changes(rnd, questions, 0, 0), ("talk", n(), what, picture())
        elif kind == "text":
            silent = [("var", "dialogNodeFlags", what + i, 0) for i in (0, 1) if rnd.random() < .1 and what + i < 1147]
            yield [switches()] + silent + aim.changes(rnd, questions, 0, 0), ("talk", n(), what, picture())
        else:                                                       # as in the game: one after the other, from the start; most people are asked again
            before, scene = [], rnd.choice(scenes)
            for i in range(25):
                yield before, ("talk", n(), scene[0], scene[1])
                before = None
                if rnd.random() < .6:
                    scene = rnd.choice(scenes)


def every(part, parts):
    for n in range(part, VERBS * COUNT, parts):
        yield "run", n + 1, n % VERBS + 1, n // VERBS + 1, 0


RULES = None


def compare(job):
    global RULES
    tool, state, only, part, parts = job
    RULES = RULES or Rules(tool)
    ref, rnd = RULES, random.Random(state)
    ref.o.write(DATA, ref.start)
    ref.base = ref.start
    extra = ref.randomize(rnd) if state and not isinstance(state, str) else []
    if only:
        todo = [only]
    elif isinstance(state, str) and state.startswith("talk"):
        todo = list(talks(ref, state, part, parts))
    elif isinstance(state, str):
        todo = list(Aim(ref).commands(random.Random("%s %d" % (state, part)), part, parts))
        # Nothing into itself: the original would go round for ever
        for changes, _ in todo:
            inside = {}
            for c in changes[:]:
                if c[0] == "move":
                    at, seen = c[2], set()
                    while at in inside and at not in seen:
                        seen.add(at)
                        at = inside[at]
                    if c[1] in seen or at == c[1] or c[2] > 1 and c[1] != 1 and ref.o.call("object_is_inside", c[2], c[1]):
                        changes.remove(c)
                    else:
                        inside[c[1]] = c[2]
    else:
        todo = [((), c) for c in (every(part, parts) if parts else commands(rnd, state))]
    with tempfile.TemporaryDirectory() as folder:
        save = os.path.join(folder, "state.sav")
        with open(save, "wb") as f:
            f.write(ref.savegame())
        lines = ["load " + save] + extra
        for changes, c in todo:
            lines += ["fresh"] * (changes is not None) + [" ".join(map(str, x)) for x in [*(changes or ()), c]]
            if only:
                lines.append("state")
        run = subprocess.run([tool, GAME], input="\n".join(lines).encode() + b"\n", capture_output=True)
    answers = run.stdout.decode().replace("\r", "").strip("\n").split("\n")
    bad, lost = [], []
    if run.returncode:
        bad.append("state %s: rules_ops ends with %d after %d commands: %s" % (state, run.returncode, len(answers), todo[min(len(answers), len(todo) - 1)]))
    for (changes, c), line in zip(todo, answers[::2] if only else answers):
        what = "%s %s" % (state, " ".join(map(str, c)))
        try:
            r, log = ref.do(*c, changes=changes)
        except RuntimeError as e:
            lost.append("%s%s: %s" % (what, "" if changes else " in a series", e))
            continue
        if changes and c[0] == "talk":                              # only what a series of conversations leads to is interesting
            ref.stuck.clear()
        result, crc, *ours = line.split(" ")
        if ours != log:
            i = next((i for i, (x, y) in enumerate(zip(ours, log)) if x != y), min(len(ours), len(log)))
            show = lambda l: ", ".join(re.sub(r"(text|window):(\w+)", lambda m: "%s %r" % (m[1], bytes.fromhex(m[2]).decode("cp437")), x) for x in l[i:i + 3]) or "nothing"
            bad.append("%s\n    note %d: original %s\n            engine   %s" % (what, i, show(log)[:300], show(ours)[:300]))
        elif r is not None and int(result) != r:
            bad.append("%s\n    result: original %d, engine %s" % (what, r, result))
        elif zlib.crc32(ref.bytes()) != int(crc):
            bad.append("%s\n    state" % what)
        if changes and len(bad) and bad[-1].startswith(what):
            bad[-1] += "\n    after: " + "; ".join(" ".join(map(str, x)) for x in changes)
        if only:
            mine, theirs = bytes.fromhex(answers[1]), ref.bytes()
            print("result", r, result, "\n" + "\n".join("%s | %s" % x for x in zip(log, ours)))
            for at, n, name in ref.names():
                if mine[at:at + n] != theirs[at:at + n]:
                    k = [j for j in range(n) if mine[at + j] != theirs[at + j]]
                    print("  %s: original %s, engine %s, at %s" % (name, theirs[at:at + n].hex()[:200], mine[at:at + n].hex()[:200], k[:10]))
            tail = sum(s for _, s, _ in ref.scene)
            for a, size, name in ref.scene:
                x, y = theirs[len(theirs) - tail:][:size], mine[len(mine) - tail:][:size]
                if x != y:
                    print("  %s: original %s, engine %s" % (name, x.hex(), y.hex()))
                tail -= size
    return len(todo), bad, lost + ["menu 0x%X has nothing to say" % m for m in sorted(ref.stuck)] if os.environ.get("STUCK") else lost


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    if not os.path.exists(os.path.join(ROOT, "Dgate.LE")) or not os.path.exists(os.path.join(GAME, "OBJECT.DAT")):
        print("skipped: no Dgate.LE or game files")
        sys.exit(77)
    tool, args = os.path.abspath(sys.argv[1]), sys.argv[2:]
    if args and args[0] == "only":
        c = args[2:]
        steps = [tuple(int(x) if re.match(r"-?\d+$", x) else x for x in part.split()) for part in " ".join(c).split(";")]     # changes; command
        _, bad, lost = compare((tool, int(args[1]), (steps[:-1], steps[-1]), 0, 0))
        print("\n".join(bad + lost))
        return
    if args and args[0] == "talk":
        jobs = [(tool, "talk" + (args[1] if len(args) > 1 else "0"), None, i, 48) for i in range(int(args[2]) if len(args) > 2 else 48)]
    elif args and args[0] == "aimed":
        jobs = [(tool, "aimed" + (args[1] if len(args) > 1 else "0"), None, i, 64) for i in range(64)]
    elif args and args[0] == "all":
        first, parts = int(args[1]) if len(args) > 1 else 0, 48
        jobs = [(tool, first, None, i, parts) for i in range(parts)]
    else:
        n, first = int(args[0]) if args else 40, int(args[1]) if len(args) > 1 else 0
        jobs = [(tool, s, None, 0, 0) for s in range(first, first + n)]
    count, bad, lost = 0, [], []
    with concurrent.futures.ProcessPoolExecutor(min(8, max(1, os.cpu_count() * 2 // 3))) as pool:
        for c, b, x in pool.map(compare, jobs):
            count += c
            bad += b
            lost += x
    print("\n".join(bad[:int(os.environ.get("SHOW", 25))]))
    if lost:
        print("%d commands the original doesn't survive, such as\n    %s" % (len(lost), "\n    ".join(lost[:3])))
    print("%d states, %d commands, %d differences" % (len(jobs), count, len(bad)))
    sys.exit(bool(bad))


if __name__ == "__main__":
    main()
