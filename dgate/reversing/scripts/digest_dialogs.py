"""
Tabulates the conversations: the lines of every menu, when they are offered, what they do, and where they lead.

    python reversing/scripts/digest_dialogs.py            # from dgate/, after digest_handlers.py; takes a few seconds

Needs Dgate.asm, Dgate.LE and handler_digest.txt. Writes to reversing/analysis:
    dialog_digest.txt   per menu, for reading
    dialog_lines.tsv    one row per line the player can choose
    dialog_texts.tsv    one row per piece of text
    dialog_scenes.tsv   where the game starts a conversation, and under which conditions
How to read them is described in reversing/analysis/dialog_digest.md.
"""
import collections
import re
import sys

import digest_handlers as D

OUT = D.OUT
END = 0xFFFF
NEGATED = {"==": "!=", "!=": "==", "<": ">=", ">=": "<", ">": "<=", "<=": ">"}


NUMERIC = re.compile(r"(.*) (==|!=|<|>=|>|<=) (-?\d+)((?::.*)?)")


def flag(c):
    c = re.sub(r"dialog_flag_is_set\((\d+), (\d+)\)", lambda m: ref(int(m[1]), int(m[2])) + " is on", c)
    return re.sub(r"^not (0x[0-9a-f]+\.\d+) is on$", r"\1 is off", c)


def simplify(conds, name=lambda left, n: ""):
    """joins the comparisons of the same value with numbers; of contradictory ones the first counts, the value has changed since"""
    found, out = {}, []
    for c in conds:
        m = re.fullmatch(r"\(?(\w+)(?: - (\d+)\))? in \((\d+)\)", c)
        if m:                           # a case of a switch
            c = "%s == %d%s" % (m[1], int(m[2] or 0) + int(m[3]), ":" if m[2] else "")
        elif re.fullmatch(r"\(\w+ - \d+\) (<=|>) \d+", c):
            m = re.fullmatch(r"\((\w+) - (\d+)\) (<=|>) (\d+)", c)
            if m[3] == "<=" and any(re.match(re.escape("(%s - %s) in (" % (m[1], m[2])), x) for x in conds):
                continue
        m = NUMERIC.fullmatch(c)
        if not m:
            if c not in out and negate(c) not in out:
                out.append(c)
            continue
        left, op, n = m[1], m[2], int(m[3])
        if left not in found:
            found[left] = [-1 << 40, 1 << 40, set(), set()]
            out.append((left,))
        r = found[left]
        if not (r[0] <= n <= r[1] and n not in r[2] if op == "==" else r[0] < n if op == "<" else r[0] <= n if op == "<=" else r[1] > n if op == ">" else
                r[1] >= n if op == ">=" else not r[0] == r[1] == n):
            continue
        if op == "!=":
            r[2].add(n)
        if op in ("==", ">=", ">"):
            r[0] = max(r[0], n + (op == ">"))
        if op in ("==", "<=", "<"):
            r[1] = min(r[1], n - (op == "<"))
        r[3].add((op, n, m[4]))
    result = []
    for c in out:
        if isinstance(c, str):
            result.append(c)
            continue
        lo, hi, no, given = found[c[0]]
        names = {n: s for _, n, s in given}
        while lo in no:
            lo += 1
        while hi in no:
            hi -= 1
        show = lambda n: "%d%s" % (n, name(c[0], n) or names.get(n) or "" if any(names.values()) else "")
        assert lo <= hi
        if lo == hi:
            result.append("%s == %s" % (c[0], show(lo)))
            continue
        if lo > -1 << 40:
            result.append("%s >= %s" % (c[0], show(lo)))
        if hi < 1 << 40:
            result.append("%s <= %s" % (c[0], show(hi)))
        result += ["%s != %s" % (c[0], show(n)) for n in sorted(no) if lo < n < hi]
    return [flag(c) for c in result]


def merge(sets):
    """drops conditions that make no difference: (a, b) and (a, not b) are (a)"""
    order = list(dict.fromkeys(c for s in sets for c in s))
    sets = [frozenset(s) for s in dict.fromkeys(map(tuple, sets))]
    changed = True
    while changed:
        changed = False
        for i, a in enumerate(sets):
            for b in sets[i + 1:]:
                if a <= b or b <= a:
                    keep = [a if a <= b else b]
                elif len(a - b) == len(b - a) == 1 and negate(next(iter(a - b))) == next(iter(b - a)):
                    keep = [a & b]
                else:
                    continue
                sets = [s for s in sets if s not in (a, b)] + keep
                changed = True
                break
            if changed:
                break
    return [tuple(sorted(s, key=order.index)) for s in sets]


def ref(menu, line=None):
    return "%#x" % menu + ("" if line is None else ".%d" % line)


class Game(D.Game):
    """writes flag changes as `0x8013.2 on`"""

    def call(self, name, args):
        if name in ("dialog_set_flag", "dialog_flag_is_set") and all(isinstance(a, int) for a in args):
            return ref(*args[:2]) + (" is on" if name == "dialog_flag_is_set" else " on" if args[2] else " off")
        return super().call(name, args)


    def cond(self, op, a, b):
        return flag(super().cond(op, a, b))

    def lines(self, tree, depth=0):
        """conditions directly within conditions are joined with `and`"""
        out, i = super().lines(tree, depth), 0
        while i + 1 < len(out):
            pad = len(out[i]) - len(out[i].lstrip())
            inner = out[i + 1]
            if out[i].lstrip().startswith("if ") and inner.startswith(" " * (pad + 2) + "if "):
                k = i + 2
                while k < len(out) and len(out[k]) - len(out[k].lstrip()) > pad + 2:
                    k += 1
                after = len(out[k]) - len(out[k].lstrip()) if k < len(out) else -1
                if after <= pad and not (after == pad and out[k].lstrip().startswith(("elif ", "else:"))):
                    out[i] = out[i][:-1] + " and " + inner.strip()[3:]
                    out[i + 1:k] = [s[2:] for s in out[i + 2:k]]
                    continue
            i += 1
        return out


def paths(g, tree, conds=()):
    """(conditions, effect) for everything that happens in a digest"""
    for e in tree:
        if e[0] == "if":
            _, (op, a, b), yes, no = e
            yield from paths(g, yes, conds + (g.cond(op, a, b),))
            yield from paths(g, no, conds + (g.cond(NEGATED[op], a, b),))
        elif e[0] == "switch":
            for cases, part in e[2]:
                yield from paths(g, part, conds + (g.cases(e[1], cases),))
        else:
            yield conds, e


def drop_results(tree):
    """without the return values, which the conversation code ignores"""
    out = []
    for e in tree:
        if e[0] == "if":
            e = e[:2] + (drop_results(e[2]), drop_results(e[3]))
            if not e[2] and not e[3]:
                continue
        elif e[0] == "ret":
            continue
        out.append(e)
    return out


class Dialogs:
    def __init__(self, g):
        self.g, img = g, g.img
        s = {k: a for k, a in g.symbols.items() if k.startswith("dialog_")}
        self.menus, self.lines = {}, {}
        voices = {}
        for i in range(img.u32(s["dialog_line_count"])):
            p = s["dialog_line_voices"] + 6 * i
            voices.setdefault((img.u16(p), img.u16(p + 2)), img.u16(p + 4))
        for i in range(img.u32(s["dialog_menu_count"])):
            p = s["dialog_menus"] + 9 * i
            count, first, fn = img.u8(p), img.u32(p + 1), img.u32(p + 5)
            menu = 0x8000 + i
            name = g.listing.name[img.u32(s["dialog_functions"] + 4 * (fn - 1))] if fn else None
            self.menus[menu] = (count, first, name)
            for k in range(count):
                q = s["dialog_lines"] + 8 * (first + k)
                self.lines[menu, k] = dict(index=first + k, string=img.u32(q), next=img.u32(q + 4), voice=voices.get((menu, k), END),
                                           on=img.u8(s["dialog_item_flags"] + first + k) & 1)
        self.texts = {}
        for i in range(img.u32(s["dialog_text_count"])):
            q = s["dialog_texts"] + 8 * i
            self.texts[i] = dict(string=img.u32(q), next=img.u32(q + 4), on=img.u8(s["dialog_node_flags"] + i) & 1)
        assert len(self.lines) == len(voices) == img.u32(s["dialog_line_count"])
        assert all(t["on"] for t in self.texts.values()) and all(m[0] for m in self.menus.values())
        self.strings, self.functions = s["dialog_strings"], s["dialog_text_functions"]

    def string(self, i):
        """the text for a string id: [(text, conditions)]"""
        g = self.g
        if i < 0x8000:
            v = g.img.u32(self.strings + 4 * i)
            return [(g.value(v) if v >> 24 == 0xF0 else "literal(%#x)" % v, "")]
        name = g.listing.name[g.img.u32(self.functions + 4 * (i - 0x8000))]
        tree = g.ev.tree(g.listing.funcs[name], g.state())
        if tree[-1][0] == "ret" and "rand_(" in g.value(tree[-1][1]):
            # one of a list at random
            tables = [re.search(r"(\w+)\[\(rand_\(eax, 0\) % (\d+)\)\*(\d)\]", g.value(e[-1])) for e in tree]
            assert len(tables) == 2
            (voices, n, _), (messages, n2, _) = [t.groups() for t in tables]
            assert n == n2
            voices, messages = map(g.listing.address_of, (voices, messages))
            return [("%s voice %d" % (g.value(g.img.u32(messages + 4 * k)), g.img.u16(voices + 2 * k)), "random") for k in range(int(n))]
        out, voice = [], ""
        for conds, e in paths(g, tree):
            if e[0] == "set" and e[1][1] == g.symbols["dialog_voice"]:
                voice = " voice %s" % g.value(e[2])
                continue
            if e[0] == "ret" and isinstance(e[1], tuple) and e[1][0] == "name":
                # a string in the program, whose address the listing doesn't give
                start = g.symbols[name]
                target, = {t for a, t in g.img.fixups.items() if start <= a < start + 16 and t >= D.DATA}
                out.append(("literal(%#x)" % target + voice, " and ".join(simplify(conds))))
                voice = ""
                continue
            if e[0] != "ret":
                out.append((g.effect(e), " and ".join(simplify(conds))))
                continue
            v = e[1]
            if isinstance(v, tuple) and v[0] == "op" and v[1] == "+" and v[2][0] == "cond" and isinstance(v[3], int):
                _, op, a, b = v[2]
                out.append((g.value(v[3] + 1) + voice, " and ".join(simplify(conds + (g.cond(op, a, b),)))))
                out.append((g.value(v[3]) + voice, " and ".join(simplify(conds + (g.cond(NEGATED[op], a, b),)))))
            else:
                out.append((g.value(v) + voice, " and ".join(simplify(conds))))
            voice = ""
        return out

    def show(self, i):
        parts = self.string(i)
        if all(c == "random" for _, c in parts):
            return "at random " + " / ".join(t for t, _ in parts)
        return " / ".join(t + (" if " + c if c else "") for t, c in self.string(i))

    def reply(self, n):
        """the pieces of text from n on, and the menu they end in or END"""
        out = []
        while n < 0x8000:
            assert n not in out, "texts in a circle"
            out.append(n)
            n = self.texts[n]["next"]
        return out, n


# ---- the rest of the game, from its digest --------------------------------------------------------
def negate(c):
    m = re.fullmatch(r"(0x[0-9a-f]+\.\d+) is (on|off)", c)
    if m:
        return m[1] + " is " + ("off" if m[2] == "on" else "on")
    if c.startswith("not "):
        return c[4:]
    depth = 0
    for i, x in enumerate(c):
        depth += (x in "([") - (x in ")]")
        m = depth == 0 and re.match(r" (==|!=|<=|>=|<|>) ", c[i:])
        if m:
            return c[:i] + " %s " % NEGATED[m[1]] + c[i + m.end():]
    return "not " + c


def handler_actions():
    """(function, what it belongs to, place, conditions, action) of the actions with conversations in handler_digest.txt"""
    fn = of = head = ""
    stack = []          # (indent, conditions of an open branch, conditions if none of the branches so far)
    changed = []        # (indent, variable) assigned on the way
    verb = ""
    for raw in open(OUT + "handler_digest.txt", encoding="utf-8"):
        text = raw.strip()
        if not text:
            continue
        if raw.startswith("== "):
            fn, _, of = text[3:].partition("    ; ")
            head, verb, stack, changed = "", "", [], []
            continue
        indent = len(raw) - len(raw.lstrip())
        if re.match(r"(phase|mode|what) [0-9A-F]{2}(,|$)", text):
            head, verb, stack, changed = text, "", [], []
            continue
        if re.match(r"verb \d+|other verbs$", text):
            verb, stack, changed = text, [], []
            continue
        changed = [x for x in changed if x[0] <= indent]
        while stack and (stack[-1][0] > indent or stack[-1][0] == indent and not text.startswith(("elif ", "else:"))):
            stack.pop()
        m = re.match(r"(\w+) = ", text)
        if m:
            changed.append((indent, m[1]))
        for _, x in changed:
            if text.startswith(("if ", "elif ", "switch ")):
                text = re.sub(r"(?<!old )(?<!new )\b%s\b" % re.escape(x), "new " + x, text)
        m = re.match(r"(if|elif) (.*):$", text)
        if m:
            before = stack.pop()[2] if m[1] == "elif" else ()
            stack.append((indent, before + (m[2],), before + (negate(m[2]),)))
        elif text == "else:":
            before = stack.pop()[2]
            stack.append((indent, before, before))
        elif text.startswith("switch ") and text.endswith(":"):
            stack.append((indent, (text[7:-1],), ()))
        elif text.startswith(("dialog_set_flag(", "play_scene?(")):
            conds = [c for s in stack for c in s[1]]
            # the evaluation doesn't know that a call left a variable alone, and goes on with both ways of a second test of it
            if not any(re.match(r"(?!byte_|word_|dword_|new )\w+ [=!]= ", c) and negate(c) in conds for c in conds):
                yield fn, of.split("; ")[-1], " ".join(x for x in (head, verb) if x), tuple(conds), text


def scene_ids(action):
    """[(id, condition or None)], picture"""
    m = re.fullmatch(r"play_scene\?\((\d+), (\d+)\)", action)
    if m:
        return [(int(m[1]), None)], int(m[2])
    m = re.fullmatch(r"play_scene\?\(\(\((.*)\) \+ (\d+)\), (\d+)\)", action)
    return [(int(m[2]) + 1, m[1]), (int(m[2]), negate(m[1]))], int(m[3])


def callers(listing, targets):
    return {listing.func_of[i] for i, ins in enumerate(listing.code) if ins[0] in ("call", "jmp") and ins[1][0] in targets}


def write(name, header, rows):
    with open(OUT + name, "w", newline="\n", encoding="utf-8") as f:
        f.write("\t".join(header) + "\n")
        f.writelines("\t".join(map(str, r)) + "\n" for r in rows)
    print("%-20s %d rows" % (name, len(rows)))


def main():
    sys.setrecursionlimit(8000)
    g = Game()
    d = Dialogs(g)

    # what every line does
    changes = collections.defaultdict(list)     # (menu, line) -> [(on, by, conditions)]
    effects = {}
    for (menu, k) in d.lines:
        fn = d.menus[menu][2]
        tree = drop_results(g.ev.tree(g.listing.funcs[fn], g.state({"eax": menu, "edx": k}))) if fn else []
        effects[menu, k] = tree
        for conds, e in paths(g, tree):
            if e[:2] == ("call", "dialog_set_flag"):
                changes[tuple(e[2][:2])].append((e[2][2], ref(menu, k), " and ".join(simplify(conds))))

    # what the handlers do with conversations
    def name(left, n):
        return ":" + g.objects[n] if n in g.objects else ""
    outside = {}        # (menu, line, on, by) -> [conditions]
    scenes, covered = {}, {m[2] for m in d.menus.values()}
    for fn, of, place, conds, action in handler_actions():
        covered.add(fn)
        if action.startswith("dialog_set_flag"):
            menu, line, on = map(int, re.findall(r"\d+", action))
            outside.setdefault((menu, line, on, "%s (%s) %s" % (fn, of, place)), []).append(simplify(conds, name))
        else:
            ids, pic = scene_ids(action)
            for i, c in ids:
                scenes.setdefault((i, pic, fn, of), {}).setdefault(place, []).append(simplify(conds + ((c,) if c else ()), name))
    for (menu, line, on, by), when in outside.items():
        changes[menu, line] += [(on, by, " and ".join(c)) for c in merge(when)]
    left = {g.listing.canonical(f) for f in callers(g.listing, ("dialog_set_flag", "play_scene?"))} - covered
    assert set(changes) <= set(d.lines), "flag of a line that doesn't exist"
    print("functions with conversations that aren't covered:", sorted(left) or "none")

    # who the menus belong to: follow everything from the scenes
    def after(n):
        texts, end = d.reply(n) if n != END else ([], END)
        return texts, end
    owner, opened, text_from = collections.defaultdict(set), collections.defaultdict(set), collections.defaultdict(set)
    for (i, pic, fn, of) in scenes:
        texts, menu = after(i)
        for t in texts:
            text_from[t].add("scene %s" % (ref(i) if i >= 0x8000 else i))
        if menu != END:
            opened[menu].add("scene " + (ref(i) if i >= 0x8000 else str(i)))
        todo = [menu]
        seen = set()
        while todo:
            m = todo.pop()
            if m == END or m in seen:
                continue
            seen.add(m)
            owner[m].add((fn, of, pic))
            todo += [after(d.lines[m, k]["next"])[1] for k in range(d.menus[m][0])]
    for (menu, k), x in d.lines.items():
        texts, end = after(x["next"])
        for t in texts:
            text_from[t].add(ref(menu, k))
        if end != END and end != menu:
            opened[end].add(ref(menu, k))

    def target(n):
        return "end" if n == END else ref(n)

    out, line_rows = [], []
    never, unreached = [], [m for m in d.menus if m not in owner]
    order = lambda s: sorted(s, key=lambda x: [int(y, 16 if y.startswith("0x") else 10) if re.fullmatch(r"0x[0-9a-f]+|\d+", y) else 0
                                               for y in re.split(r"[ .]", x)])
    for menu, (count, first, fn) in d.menus.items():
        who = sorted({(f, o) for f, o, _ in owner[menu]})
        pics = sorted({p for _, _, p in owner[menu]})
        out.append("== %s%s" % (ref(menu), "    ; " + fn if fn else ""))
        out.append("in     " + (", ".join("%s (%s)" % x for x in who) + "; " + ", ".join("pic(%d:%d)" % (p >> 8, p & 255) for p in pics)
                                if who else "nothing leads here"))
        out.append("from   " + (", ".join(order(opened[menu])) or "nothing"))
        for k in range(count):
            x = d.lines[menu, k]
            texts, end = after(x["next"])
            own = changes[menu, k]
            on, off = [c for c in own if c[0]], [c for c in own if not c[0]]
            if not x["on"] and not on:
                never.append((menu, k))
            tree = effects[menu, k]
            out.append("line %d%s" % (k, "" if x["on"] else "  (off at first%s)" % ("" if on else ", never switched on")))
            out.append("    says   %s voice %d" % (d.show(x["string"]), x["voice"]))
            if tree:
                shown = g.lines(tree)
                out.append("    does   " + shown[0])
                out += ["           " + s for s in shown[1:]]
            out.append("    then   " + "".join("%d %s, " % (t, d.show(d.texts[t]["string"])) for t in texts) + target(end))
            for label, cs in (("on by ", on), ("off by", off)):
                by = [c for c in cs if c[1:] != (ref(menu, k), "")]
                for _, w, c in by:
                    out.append("    %s %s%s" % (label, w.strip(), " if " + c if c else ""))
            fmt = lambda cs: "; ".join(w.strip() + (" if " + c if c else "") for _, w, c in cs)
            line_rows.append([ref(menu), k, "on" if x["on"] else "off", d.show(x["string"]), x["voice"], fmt(on), fmt(off),
                              "; ".join((" and ".join(simplify(c)) + ": " if c else "") + g.effect(e) for c, e in paths(g, tree)),
                              ",".join(map(str, texts)), target(end)])
        out.append("")
    with open(OUT + "dialog_digest.txt", "w", newline="\n", encoding="utf-8") as f:
        f.write("\n".join(out))
    print("dialog_digest.txt    %d menus, %d lines" % (len(d.menus), len(out)))
    write("dialog_lines.tsv", ["menu", "line", "at_first", "message", "voice", "switched_on_by", "switched_off_by", "effects", "texts", "leads_to"], line_rows)
    write("dialog_texts.tsv", ["text", "message", "next", "from"],
          [[t, d.show(x["string"]), target(x["next"]) if x["next"] >= 0x8000 else x["next"], ", ".join(order(text_from[t]))] for t, x in d.texts.items()])
    rows = []
    for (i, pic, fn, of), when in sorted(scenes.items()):
        texts, end = after(i)
        places = collections.OrderedDict()
        for place, sets in when.items():
            for c in merge(sets):
                places.setdefault(" and ".join(c), []).append(place)
        for c, places in places.items():
            rows.append([ref(i) if i >= 0x8000 else i, "pic(%d:%d)" % (pic >> 8, pic & 255), ",".join(map(str, texts)), target(end), fn, of,
                         "; ".join(places), c])
    write("dialog_scenes.tsv", ["scene", "picture", "texts", "leads_to", "function", "of", "where", "conditions"], rows)

    print("menus nothing leads to:", " ".join(map(ref, unreached)) or "none")
    print("lines that are never offered:", " ".join(ref(*x) for x in never) or "none")
    print("texts nothing leads to:", " ".join(str(t) for t in d.texts if not text_from[t]) or "none")
    print("scenes: %d ids in %d places; lines that start switched off: %d" % (len({k[0] for k in scenes}), len(scenes), sum(not x["on"] for x in d.lines.values())))
    odd = [ref(*k) for k, t in effects.items() if any(e[0] in ("loop", "stop", "switch") for _, e in paths(g, t)) or "?" in " ".join(g.lines(t)).replace("party_add?", "").replace("party_remove?", "").replace("advance_time?", "").replace("redraw_screen?", "").replace("play_scene?", "")]
    print("lines with something the evaluation couldn't follow:", " ".join(odd) or "none")


if __name__ == "__main__":
    main()
