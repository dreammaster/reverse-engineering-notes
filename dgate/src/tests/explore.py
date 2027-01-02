"""
For writing walk files: plays a walk in the engine alone, and then tries answers to one more command until something is so.

    python src/tests/explore.py <rules_ops> <walk file> "<command>" "<condition>" [most answers [choices]]
    python src/tests/explore.py <rules_ops> <walk file> map -                      # the rooms that can be walked to, and what is in them

The condition is Python, with has(Obj) for "is carried", text for everything printed, var(NAME)... look for the state of affairs. Shorter answers are tried
first; answers that weren't asked for end a branch.
"""
import itertools
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from walk import Walk                                                            # noqa: E402


def main():
    tool, path, command, condition = sys.argv[1:5]
    depth = int(sys.argv[5]) if len(sys.argv) > 5 else 4
    width = int(sys.argv[6]) if len(sys.argv) > 6 else 6
    walk = Walk(os.path.abspath(tool), 0, True, alone=True)
    with open(path, encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            line = line.split("#")[0].strip()
            if line and line not in ("look", "show"):
                walk.line(number, line)
    walk.engine.send("keep", False)
    if command == "map":                                    # the rooms that can be walked to from here, and what is in them
        seen, queue = set(), [[]]
        while queue:
            path = queue.pop(0)
            walk.engine.send("fresh", False)
            for way in path:
                walk.line(0, "go " + way)
            if walk.room() in seen:
                continue
            seen.add(walk.room())
            text = walk.look()
            here = text.split(" carried:")[0]
            print("[go %s]\n%s" % (" ".join(path), here))
            queue += [path + [way] for way in text.split("ways: ")[1].split("\n")[0].split()]
        return
    seen, queue, tries = set(), [[]], 0
    while queue:
        answers = queue.pop(0)
        walk.engine.send("fresh", False)
        log = walk.line(0, "%s | %s" % (command, " ".join(map(str, answers))))
        walk_log = walk.last
        tries += 1
        text = walk.show(walk_log)
        has = lambda name: walk.carried(walk.object(name), 1)
        here = lambda name: walk.there(walk.object(name))
        if eval(condition, {"has": has, "here": here, "text": text, "log": walk_log}):
            print("%s | %s" % (command, " ".join(map(str, answers))))
            print(text)
            return
        key = tuple(walk_log)
        if key not in seen and len(answers) < depth:
            seen.add(key)
            queue += [answers + [i] for i in range(width)]
    print("nothing in %d tries" % tries)


if __name__ == "__main__":
    main()
