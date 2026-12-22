"""The conversation menus talking to a character opens, walked for tools/room_cast.py (which see).

A menu is a message line whose names are the keys of its choices (the line's text is what the menu shows). A choice's first name is the reply,
and the reply's names are the next choices; flag bit 0 of a line ends the conversation. The room's function for the page decides which choices
are offered (phase 1) and what happens when one is picked (phase 2: 0 = it has done everything itself). The trace host makes those calls:
QFG5_PICK replays the choices leading to a menu, QFG5_ASK asks which of the next ones are offered. See docs/formats.md "Conversation menus".
"""
import os, re
import qgm
from probe_clicks import GAME

# the calls that speak a line: (tree, noun, verb, cond, ...); a script step has its time and delay first
SAY = re.compile(r"(?:Game\+0x(?:124|128|134) \w+\(|QGScript_Say\(0x[0-9A-F]+, 0x[0-9A-F]+, )0x([0-9A-F]+), 0x([0-9A-F]+), 0x([0-9A-F]+), 0x([0-9A-F]+)")
MENU = re.compile(r"== Menu (\d+) (\d+) (\d+) (\d+), (\d+) opened")
NO_LINE = (0, 0, 0, 0)
DEPTH = 8

_trees = {}


def tree(number):
    """{(noun, verb, cond): (flags, [keys named])} of a message tree of CDN.SPK."""
    if not _trees:
        for (kind, ident), data in qgm.spk_resources(os.path.join(GAME, "DATA", "CDN.SPK")).items():
            if data[:4] == b" MGQ":
                _trees[ident] = data
    if isinstance(_trees.get(number), bytes):
        lines = {}
        for r in qgm.parse(_trees[number])["records"]:
            if r["seq"] == 1:
                # a name is a voice file name: prefix, tree, noun, verb . cond, seq in base 36
                keys = [(int(n[4:6], 36), int(n[6:8], 36), int(n[9:11], 36)) for n in r["names"] if len(n) >= 11]
                lines[(r["noun"], r["verb"], r["cond"])] = (r["flags"], keys)
        _trees[number] = lines
    return _trees.get(number) or {}


def said_in(out, trees):
    """The first line spoken in a piece of trace, as (tree, noun, verb, cond)."""
    for m in SAY.finditer(out):
        said = [int(v, 16) for v in m.groups()]
        if said[0] in trees:
            # 16 bit arguments are pushed as whole registers: what is above bit 15 is left over
            return (trees[said[0]], said[1] & 0xFFFF, said[2] & 0xFFFF, said[3] & 0xFFFF)
    return NO_LINE


def tree_objects(out):
    return {int(o, 16): int(n, 16) for n, o in re.findall(r"NewMessageTree\(0x([0-9A-F]+)\) -> 0x([0-9A-F]+)", out)}


def text(key):
    return "%d.%d.%d" % key


class Explorer:
    """The menus of one character. `run(**env)` is the trace host's output for a talk click on it."""

    def __init__(self, run):
        self.run = run
        self.menus = []           # [{"tree": n, "choices": [...]}], the first is the one talking opens
        self.seen = {}

    def explore(self, number, root, path):
        """The index of the menu of line `root` of tree `number`, reached by picking `path`; -1 if it offers nothing."""
        if (number, root) in self.seen:
            return self.seen[(number, root)]
        lines = tree(number)
        keys = lines.get(root, (0, []))[1]
        if not keys or len(path) >= DEPTH:
            return -1
        out = self.run(QFG5_PICK=" ".join(path), QFG5_ASK=" ".join(text(k) for k in keys)) or ""
        offered = {a for a, r in re.findall(r"== Ask (\S+) (\d)", out) if r == "1"}
        keys = [k for k in keys if text(k) in offered]
        if not keys:
            return -1
        index = self.seen[(number, root)] = len(self.menus)
        menu = {"tree": number, "choices": []}
        self.menus.append(menu)
        for key in keys:
            menu["choices"].append(self.pick(number, key, path + [text(key)]))
        return index

    def pick(self, number, key, path):
        choice = {"key": key, "say": NO_LINE, "next": -1}
        out = self.run(QFG5_PICK=" ".join(path))
        if out is None or "== Pick returned" not in out:
            return choice
        before, after = out.rsplit("== Pick %s\n" % path[-1], 1)
        taken = "== Pick returned 0" in after
        opened = MENU.findall(after)
        count = lambda found: int(found[-1][4]) if found else 0
        if opened and count(opened) > count(MENU.findall(before)):
            # the function opened another menu
            choice["say"] = said_in(after, tree_objects(out))
            sub = [int(v) for v in opened[-1][:4]]
            choice["next"] = self.explore(sub[0], tuple(sub[1:]), path)
        elif taken:
            choice["say"] = said_in(after, tree_objects(out))
        else:
            replies = tree(number).get(key, (0, []))[1]
            if replies:
                reply = replies[0]
                flags, more = tree(number).get(reply, (1, []))
                choice["say"] = (number,) + reply
                if more and not flags & 1:
                    choice["next"] = self.explore(number, reply, path)
        return choice
