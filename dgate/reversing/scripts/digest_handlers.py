"""
Tabulates what the game's handlers do: object handlers, verb defaults, computed exits, timed events, computed names, and the
functions they call that print text or change saved variables.

    python reversing/scripts/digest_handlers.py            # from dgate/, needs Dgate.asm, Dgate.LE and the .tsv files

Writes to reversing/analysis:
    handler_digest.txt      what each function does, by phase and verb, as nested conditions
    handler_features.tsv    one line per function: phases, verbs, messages, voice lines, flags
    variables.tsv           the game's variables: who sets them to what, who tests them

Every handler is run with every phase and verb, see asm_eval.py. Text is given as message ids, msg(block:index).
How to read the digest is described in reversing/analysis/handler_digest.md.
"""
import collections
import concurrent.futures
import csv
import multiprocessing
import re
import sys
import threading
import time

from asm_eval import Evaluator, Listing, State, TooBig
from le_image import LEImage

OUT = "reversing/analysis/"
PHASES = range(0x21)
VERB_PHASES = (1, 2, 3, 4, 5, 6, 7, 0x1D, 0x1E)
VERBS = range(1, 88)
DATA = 0x80000
GAME_CODE = (0x16000, 0x5E000)      # the game layer; engine and libraries lie outside

# Results only: shown inside conditions and arguments, not as actions
SILENT = {"object_has_attr", "object_get_location", "object_get_slot", "object_get_list_head", "object_get_next_sibling", "object_get_size",
          "object_get_capacity", "object_get_icon", "object_get_default_verb", "object_get_verb_menu", "object_get_points", "object_get_name",
          "object_get_desc", "object_parent_is", "object_parent_slot_is", "object_is_inside", "object_check_capacity", "object_contents_visible",
          "object_contents_reachable", "event_pending", "event_time_left", "party_contains?", "dialog_flag_is_set", "print_obj", "random_pick",
          "rand_", "get_clock?", "sound_is_playing", "sprintf_", "verb_get_name", "room_get_exit_count", "room_get_first_exit"}
# Actions that don't change the state conditions are about
PURE = SILENT | {"wprintf", "wputchar", "post_event_value", "make_sound", "stop_sound", "stop_animation", "unload_pics", "select_pic_window",
                 "mouse_wait", "push_mouse", "pop_mouse", "setup_pic_regions?", "disable_hidden_overlays?", "load_pic_sequence?",
                 "wait_for_input", "clear_pic", "redraw_screen?", "set_animation_callback?", "sub_67D54", "draw_rect", "show_text_window"}
CDECL = {"wprintf", "print_obj", "sprintf_"}
# o object, v verb, n number, p picture, t text, a attribute
SIGNATURE = dict(object_has_attr="oa", object_set_attr="oa", object_clear_attr="oa", object_move="oon", object_parent_is="oo", object_is_inside="oo",
                 object_parent_slot_is="oon", object_check_capacity="oon", run_command="voo", post_command="voo", print_obj="no", go_to_room="o",
                 move_to_player="o", verb_menu_add="ov", verb_menu_remove="ov", verb_menu_clear="o", object_set_default_verb="ov",
                 object_set_icon="op", set_room_music="o", learn_spell="v", call_object_handler="on", object_get_location="o",
                 object_set_location="oo", object_contents_visible="on", object_contents_reachable="on", object_set_list_head="ono",
                 object_get_next_sibling="o", object_get_list_head="on", object_set_next_sibling="oo", object_set_points="on",
                 **{"party_add?": "o", "party_remove?": "o", "party_contains?": "o", "load_pic_sequence?": "p"},
                 object_get_default_verb="o", object_get_slot="o", object_get_icon="o", object_get_points="o", object_get_name="o",
                 object_get_desc="o", object_get_size="o", describe_room="on")
OBJECT_VARS = {"current_room", "current_dobj", "current_iobj", "actor", "player_obj", "player_body?", "follower_obj", "previous_room",
               "input_dobj", "input_iobj", "black_disk_place", "clothes_line_room", "ship_place", "stashed_inventory",
               "stashed_worn_items"}
VERB_VARS = {"current_verb", "input_verb"}


def table(name):
    return list(csv.DictReader(open(OUT + name, encoding="utf-8"), delimiter="\t", quoting=csv.QUOTE_NONE))


class Game:
    def __init__(self):
        self.symbols = {r["name"]: int(r["address"], 16) for r in table("symbols_Dgate.tsv")}
        for r in table("manual_symbols.tsv"):
            old = [n for n, a in self.symbols.items() if a == int(r["address"], 16)]
            for n in old:
                del self.symbols[n]
            self.symbols[r["name"]] = int(r["address"], 16)
        self.comment = {r["name"]: r["comment"] for r in table("symbols_Dgate.tsv")}
        self.listing = Listing("Dgate.asm", self.symbols)
        # the listing may still have a tentative name for a function that is confirmed now
        self.objects = {int(r["id"]): r["name"] for r in table("objects.tsv")}
        self.verbs = {int(r["verb"]): r["name"] for r in table("verbs.tsv")}
        self.verb_default = collections.defaultdict(list)
        for r in table("verbs.tsv"):
            if r["default_handler"]:
                self.verb_default[int(r["default_handler"], 16)].append(int(r["verb"]))
        self.img = LEImage("Dgate.LE")
        self.sym = {k: self.symbols[k] for k in ("current_verb", "current_dobj", "current_iobj")}
        self.ev = Evaluator(self.listing, PURE, SILENT, set(self.sym.values()), CDECL)
        self.ev.arity_cache["sub_1998B"] = self.ev.arity_cache["game_over"] = ()     # saves ebx halves, which looks like reading them

    # ---- text -----------------------------------------------------------------------------------
    def obj(self, i):
        return "%d:%s" % (i, self.objects[i]) if i in self.objects else str(i - (1 << 32) if i >> 31 else i)

    def verb(self, i):
        return "%d:%s" % (i, self.verbs[i]) if i in self.verbs else str(i)

    def var(self, a, size):
        return self.listing.name.get(a) or "%s_%X" % ({1: "byte", 2: "word"}.get(size, "dword"), a)

    def value(self, v, kind="n"):
        if isinstance(v, int):
            if v >> 24 == 0xF0:
                return "msg(%d:%d)" % (v >> 16 & 0xFF, v & 0xFFFF)
            if kind == "o":
                return self.obj(v)
            if kind == "v":
                return self.verb(v)
            if kind == "a":
                return "attr%d" % v
            if kind == "p" and v < 0x10000:
                return "pic(%d:%d)" % (v >> 8, v & 0xFF)
            return str(v - (1 << 32) if v >> 31 else v)
        t = v[0]
        if t == "m":
            return self.var(v[1], v[2])
        if t == "l":
            return "local_%X" % (v[1] & 0xFFF)
        if t == "&":
            return "&" + (self.listing.name.get(v[1]) or "%X" % v[1])
        if t == "name":
            return "&" + v[1]
        if t == "arg":
            return v[1]
        if t == "call":
            return self.call(v[1], v[2])
        if t == "old":
            return "old " + self.value(v[1])
        if t == "cond":
            return "(%s)" % self.cond(*v[1:4])
        if t == "op":
            return "(%s %s %s)" % (self.value(v[2]), v[1], self.value(v[3]))
        if t in ("deref", "lea"):
            text = v[1][0]
            for x in v[1][1:]:
                text = text.replace("{}", self.value(x), 1)
            return ("&" if t == "lea" else "") + text
        return "?"

    def call(self, name, args):
        if name == "post_event_value" and args[:1] == (0x800,):
            return "speak(%s)" % self.value(args[1])
        kinds = SIGNATURE.get(name, "")
        return "%s(%s)" % (name, ", ".join(self.value(a, kinds[i] if i < len(kinds) else "n") for i, a in enumerate(args)))

    def kind(self, v):
        if v[0] == "m":
            n = self.listing.name.get(v[1])
            return "o" if n in OBJECT_VARS else "v" if n in VERB_VARS else "n"
        return "o" if v[0] == "call" and v[1] in ("object_get_location", "object_get_list_head", "object_get_next_sibling") else "n"

    def cond(self, op, a, b):
        ka = self.kind(a) if isinstance(a, tuple) else "n"
        kb = self.kind(b) if isinstance(b, tuple) else "n"
        if b == 0 and op in ("==", "!=") and a[0] == "call":
            return ("not " if op == "==" else "") + self.value(a)
        return "%s %s %s" % (self.value(a, kb), op, self.value(b, ka))

    def effect(self, e):
        if e[0] == "call":
            return self.call(e[1], e[2])
        if e[0] == "set":
            return "%s = %s" % (self.value(e[1]), self.value(e[2], self.kind(e[1])))
        if e[0] == "ret":
            return "-> " + self.value(e[1])
        return e[0] if len(e) == 1 else "%s: %s" % e[:2]

    def cases(self, v, cases):
        if isinstance(v, tuple) and v[0] == "scan" and v[1][0] == "&" and isinstance(v[2], int):
            # ecx = entries left after the match; 0 = the last entry, or none
            table, n, x = v[1][1], v[2], v[3]
            kind = self.kind(x) if isinstance(x, tuple) else "n"
            return "%s in (%s)" % (self.value(x), ", ".join(self.value(self.img.u16(table + 2 * (n - 1 - c)), kind) if c else "others" for c in cases))
        return "%s in (%s)" % (self.value(v), ", ".join(map(str, cases)))

    def lines(self, tree, depth=0):
        out, pad = [], "  " * depth
        for e in tree:
            if e[0] == "if":
                _, c, yes, no = e
                if not yes:
                    c, yes, no = ({"==": "!=", "<": ">=", "<=": ">", "!=": "==", ">": "<=", ">=": "<"}[c[0]], c[1], c[2]), no, []
                out.append(pad + "if %s:" % self.cond(*c))
                out += self.lines(yes, depth + 1)
                while len(no) == 1 and no[0][0] == "if" and no[0][2]:
                    _, c, yes, no = no[0]
                    out.append(pad + "elif %s:" % self.cond(*c))
                    out += self.lines(yes, depth + 1)
                if no:
                    out.append(pad + "else:")
                    out += self.lines(no, depth + 1)
            elif e[0] == "switch":
                for cases, part in e[2]:
                    out.append(pad + "switch " + self.cases(e[1], cases) + ":")
                    out += self.lines(part, depth + 1)
            else:
                out.append(pad + self.effect(e))
        return out

    # ---- running a function ---------------------------------------------------------------------
    def state(self, regs=None, verb=None):
        s = State()
        s.regs.update(regs or {})
        if verb is not None:
            s.mem[self.sym["current_verb"]] = verb
        return s

    def run(self, name, regs=None, verb=None):
        """(text lines, reached, effects, compared)"""
        ip = self.listing.funcs[name]
        reached, effects, compared = self.ev.reach(ip, self.state(regs, verb))
        try:
            lines = self.lines(self.ev.tree(ip, self.state(regs, verb)))
        except (TooBig, RecursionError):
            lines = ["(too many paths to write out; in no particular order)"] + sorted({self.effect(e) for e in effects})
        return lines, reached, effects, compared

    def verb_groups(self, name, regs):
        """[(verbs, result)]; verbs None = the function doesn't look at the verb"""
        whole = self.run(name, regs)
        verb = ("m", self.sym["current_verb"], 4)
        points, every, used = set(), False, False
        for op, a, b in whole[3]:
            if a == verb and isinstance(b, int):
                points |= {b, b + 1}
                used = True
            elif self.contains(a, verb) or self.contains(b, verb):
                every = used = True
        if not used:
            return [(None, whole)]
        groups, last = {}, None
        for v in VERBS:
            if last is None or every or v in points:
                last = self.run(name, regs, v)
                key = tuple(last[0])
                if key in groups:
                    old = groups[key][1]
                    last = groups[key][1] = (last[0], old[1] | last[1], old[2] | last[2], old[3] | last[3])
                else:
                    groups[key] = [[], last]
            groups[tuple(last[0])][0].append(v)
        return [tuple(g) for g in groups.values()]

    @staticmethod
    def contains(v, x):
        return v == x or isinstance(v, tuple) and any(Game.contains(y, x) for y in v if isinstance(y, tuple))


GAME = None


def setup():
    global GAME
    sys.setrecursionlimit(8000)
    GAME = Game()


def digest(name):
    start = time.time()
    """[(heading, phase or None, verbs or None, lines, reached, effects, compared)]"""
    g = GAME
    parts = []
    if name.startswith("objh_"):
        for ph in PHASES:
            if ph in VERB_PHASES:
                runs = g.verb_groups(name, {"eax": ph})
            else:
                runs = [(None, g.run(name, {"eax": ph}))]
            biggest = max((len(v) for v, _ in runs if v), default=0)
            for verbs, r in runs:
                parts.append((ph, verbs, verbs is not None and len(verbs) == biggest and biggest > 40, *r))
    elif name.startswith("exit_fn_"):
        parts = [(m, None, False, *g.run(name, {"eax": m})) for m in (1, 0x0F)]
    elif name.startswith("objname_"):
        parts = [(m, None, False, *g.run(name, {"eax": m})) for m in range(0x10, 0x14)]
    elif name.startswith("verbdef_"):
        verbs = g.verb_default[g.symbols[name]]
        parts = [(None, [v] if len(verbs) > 1 else None, False, *g.run(name, {}, v)) for v in verbs]
    elif name == "run_verb_prehandler":
        parts = [(None, [v], False, *g.run(name, {"eax": v}, v)) for v in VERBS]
    else:
        g.ev.rounds = 5, 12         # puzzle screens and the like, with many loops
        parts = [(None, None, False, *g.run(name))]
        g.ev.rounds = 30, 100
    unknown, g.ev.unknown = g.ev.unknown, 0
    return name, parts, unknown, time.time() - start


def digest_deep(name):
    """digest() in a thread with a stack large enough for its recursion"""
    result = []
    threading.stack_size(200 << 20)
    t = threading.Thread(target=lambda: result.append(digest(name)))
    t.start()
    t.join()
    return result[0]


def helper_closure(g, roots):
    """functions of the game layer that the handlers call, directly or not, and that print messages or write variables"""
    calls, interesting = collections.defaultdict(set), set()
    for i, ins in enumerate(g.listing.code):
        f = g.listing.func_of[i]
        if f is None or ins == ("data",):
            continue
        if ins[0] in ("call", "jmp") and ins[1][0] in g.listing.funcs:
            calls[f].add(ins[1][0])
        if ins[0] == "push" and re.fullmatch(r"0F0[0-9A-F]{6}h", ins[1][0]):
            interesting.add(f)
        if ins[0] == "mov" and (g.ev.data_address(ins[1][0]) or 0) >= DATA:
            interesting.add(f)
    seen, todo = set(roots), list(roots)
    while todo:
        for c in calls[todo.pop()]:
            a = g.listing.address_of(c)
            if c not in seen and a and GAME_CODE[0] <= a < GAME_CODE[1]:
                seen.add(c)
                todo.append(c)
    known = SILENT | PURE | {"run_command", "process_command", "print_obj", "go_to_room", "go_direction", "describe_room", "call_object_handler"}
    return sorted((c for c in seen - set(roots) if c in interesting and g.listing.canonical(c) not in known), key=g.listing.address_of)


def ranges(ns):
    out = []
    for n in sorted(ns):
        if out and n == out[-1][1] + 1:
            out[-1][1] = n
        else:
            out.append([n, n])
    return ",".join(str(a) if a == b else "%d-%d" % (a, b) for a, b in out)


def walk(v):
    """all tuples inside a value or effect"""
    if isinstance(v, tuple) and v:
        yield v
        for x in v:
            yield from walk(x)


def main():
    setup()
    g = GAME
    names = [n for n in g.listing.funcs if re.match(r"(objh|exit_fn|event|objname|verbdef|room_music)_\d", n)]
    names += ["run_verb_prehandler"]
    helpers = helper_closure(g, names)
    order = {"objh": 0, "verbdef": 1, "run": 2, "exit": 3, "event": 4, "objname": 5, "room": 6}
    names.sort(key=lambda n: (order[n.split("_")[0]], n))
    with concurrent.futures.ProcessPoolExecutor(max(1, multiprocessing.cpu_count() * 2 // 3), initializer=setup) as pool:
        results = list(pool.map(digest_deep, names + helpers, chunksize=4))

    text, features, problems, toobig = [], [], [], 0
    writes, tests = collections.defaultdict(lambda: collections.defaultdict(set)), collections.defaultdict(set)
    size_of = {}
    for name, parts, _, _ in results:
        shown_name = g.listing.canonical(name)
        text.append("== %s%s" % (shown_name, "    ; " + g.comment[shown_name] if g.comment.get(shown_name) else ""))
        trivial = [["-> 0"], ["-> eax"]] if not name.startswith(("exit_fn", "objname")) else [["-> 0"]]
        reached, effects, compared = set(), set(), set()
        phases, verbs_at = set(), collections.defaultdict(set)
        groups = collections.OrderedDict()
        for ph, verbs, other, lines, r, e, c in parts:
            reached |= r
            effects |= e
            compared |= c
            toobig += lines[0].startswith("(too many")
            # a handler returns its phase untouched in eax when it does nothing for it; that never happens for commands
            if lines in trivial or not lines:
                continue
            if ph is not None:
                phases.add(ph)
            if verbs and not other:
                verbs_at[ph] |= set(verbs)
            key = (tuple(verbs) if verbs else None, other, tuple(lines))
            groups.setdefault(key, []).append(ph)
        last = None
        for (verbs, other, lines), phs in groups.items():
            head = "" if phs == [None] else ("mode " if name.startswith("exit") else "what " if name.startswith("objname") else "phase ") + \
                ",".join("%02X" % p for p in phs)
            if head and head != last:
                text.append(head)
            last = head
            pad = "  " if head else ""
            if other:
                text.append(pad + "other verbs")
                pad += "  "
            elif verbs:
                text.append(pad + "verb " + ", ".join(map(g.verb, verbs)))
                pad += "  "
            text += [pad + x for x in lines]
        if not groups:
            text.append("nothing")
        text.append("")

        # completeness: everything in the function has to be reached with some phase and verb
        body = function_body(g)[name]
        missed = [i for i in body if i not in reached and g.listing.code[i] != ("data",)]
        missed_msgs = [g.listing.code[i][1][0] for i in missed if g.listing.code[i][0] == "push" and re.fullmatch(r"0F0[0-9A-F]{6}h", g.listing.code[i][1][0])]
        if missed:
            problems.append((shown_name, len(missed), len(body), missed_msgs))

        msgs, voices, attrs_t, attrs_s, flags_t, flags_s, called, spells = (set() for _ in range(8))
        pushed = {g.listing.code[i][1][0] for i in reached if g.listing.code[i][0] in ("push", "mov")} | \
                 {g.listing.code[i][1][1] for i in reached if g.listing.code[i][0] == "mov"}
        for op in pushed:
            m = re.fullmatch(r"0?F0([0-9A-F]{2})([0-9A-F]{4})h", op)
            if m:
                msgs.add((int(m.group(1), 16), int(m.group(2), 16)))
        for e in effects:
            for v in walk(e):
                if v[0] == "op" and isinstance(v[-1], int) and v[-1] >> 24 == 0xF0:
                    msgs |= {(v[-1] >> 16 & 0xFF, (v[-1] & 0xFFFF) + k) for k in (0, 1)}
                if v[0] == "call" and len(v) >= 3:
                    n, a = v[1], v[2]
                    if n == "post_event_value" and a[0] == 0x800 and isinstance(a[1], int):
                        voices.add(a[1])
                    elif n in ("object_set_attr", "object_clear_attr"):
                        attrs_s.add(("+" if "set" in n else "-") + g.value(a[0], "o") + "." + g.value(a[1]))
                    elif n not in PURE:
                        called.add(n)
            if e[0] == "set" and e[1][0] == "m" and e[1][1] >= DATA:
                a = e[1][1]
                size_of[a] = max(size_of.get(a, 0), e[1][2])
                writes[a][shown_name].add(g.value(e[2], g.kind(e[1])) if isinstance(e[2], int) or e[2][0] == "m" else "..")
                flags_s.add(g.value(e[1]))
            for v in walk(e[2:] if e[0] == "set" else e):
                if v[0] == "m" and len(v) == 3 and isinstance(v[1], int) and v[1] >= DATA and e[0] == "set":
                    tests[v[1]].add(shown_name)
                    size_of[v[1]] = max(size_of.get(v[1], 0), v[2])
        for c in compared:
            for v in walk(c):
                if v[0] == "m" and len(v) == 3 and isinstance(v[1], int) and v[1] >= DATA:
                    tests[v[1]].add(shown_name)
                    size_of[v[1]] = max(size_of.get(v[1], 0), v[2])
                    flags_t.add(g.value(v))
                if v[0] == "call" and v[1] == "object_has_attr":
                    attrs_t.add(g.value(v[2][0], "o") + "." + g.value(v[2][1]))
        by_block = collections.defaultdict(set)
        for b, i in msgs:
            by_block[b].add(i)
        ownvars = {"current_verb", "current_dobj", "current_iobj"}
        features.append([shown_name, g.comment.get(shown_name, "").split("; ")[-1], ",".join("%02X" % p for p in sorted(phases)),
                         ranges(verbs_at[6]), ranges(verbs_at[4]), ranges(set().union(*[verbs_at[p] for p in verbs_at if p not in (4, 6)] or [set()])),
                         "; ".join("%d:%s" % (b, ranges(x)) for b, x in sorted(by_block.items())), ranges(voices),
                         " ".join(sorted(flags_t - ownvars)), " ".join(sorted(flags_s - ownvars)), ", ".join(sorted(attrs_t)), ", ".join(sorted(attrs_s)),
                         " ".join(sorted(called))])

    def write(name, header, rows):
        with open(OUT + name, "w", newline="\n", encoding="utf-8") as f:
            f.write("\t".join(header) + "\n")
            f.writelines("\t".join(map(str, r)) + "\n" for r in rows)
        print("%-24s %d rows" % (name, len(rows)))

    with open(OUT + "handler_digest.txt", "w", newline="\n", encoding="utf-8") as f:
        f.write("\n".join(text))
    print("handler_digest.txt       %d functions, %d lines, %d parts too big" % (len(results), len(text), toobig))
    write("handler_features.tsv", ["function", "of", "phases", "verbs_direct", "verbs_indirect", "verbs_other", "messages", "voice_lines", "variables_tested",
                                   "variables_set", "attributes_tested", "attributes_set", "calls"], features)

    regions = [(int(r["address"], 16), int(r["bytes"])) for r in table("save_regions.tsv")]
    digested = {g.listing.canonical(n) for n in names + helpers}
    others = collections.defaultdict(set)
    for i, ins in enumerate(g.listing.code):
        f = g.listing.func_of[i]
        if ins != ("data",) and f and g.listing.canonical(f) not in digested:
            for op in ins[1]:
                a = g.ev.data_address(op[7:] if op.startswith("offset ") else op)
                if a and a >= DATA:
                    others[a].add(g.listing.canonical(f))
    rows = []
    for a in sorted(set(writes) | set(tests)):
        saved = any(s <= a < s + n for s, n in regions)
        rows.append([hex(a), g.var(a, size_of[a]), size_of[a], "yes" if saved else "",
                     "; ".join("%s=%s" % (f, "/".join(sorted(v))) for f, v in sorted(writes[a].items())), "; ".join(sorted(tests[a])),
                     "; ".join(sorted(others[a]))])
    write("variables.tsv", ["address", "name", "bytes", "saved", "set_by", "tested_by", "used_by_undigested"], rows)
    print("not reached with any phase and verb: %d functions, %d instructions of %d" %
          (len(problems), sum(p[1] for p in problems), sum(len(function_body(g)[n]) for n in names + helpers)))
    for p in problems:
        if p[3] or p[1] > 3:
            print("  %s: %d of %d instructions, messages %s" % (p[0], p[1], p[2], p[3]))
    print("%d handlers, %d helpers; slowest:" % (len(names), len(helpers)), [(r[0], round(r[3], 1)) for r in sorted(results, key=lambda r: -r[3])[:6]])
    print("instructions not understood:", sum(r[2] for r in results))


_body = {}


def function_body(g):
    """function -> its instructions"""
    if not _body:
        for i, f in enumerate(g.listing.func_of):
            _body.setdefault(f, []).append(i)
    return _body


if __name__ == "__main__":
    main()
