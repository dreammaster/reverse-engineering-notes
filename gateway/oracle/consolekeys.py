"""
Key lines that set the four course code dials of the ship console with the (scripted) mouse: one click on a dial's arrow counts the digit up.

    python consolekeys.py 6013          prints the lines  ({MOVE}/{MDOWN}/{MUP} tokens, see README.md)
"""
import sys

DIAL_X = [133, 233, 333, 433]          # per mille of the screen width: the centres of the four up arrows (85, 149, 213, 277 of 640)
ARROW_Y = 383                          # per mille of the screen height (153 of 400)


def click(fx, fy):
    return ["{MOVE %d %d}" % (fx, fy), "{WAIT 3000}", "{MDOWN}", "{WAIT 3000}", "{MUP}", "{WAIT 8000}"]


def dial_lines(code, start=(0, 0, 0, 0)):
    out = []
    for i, ch in enumerate(code):
        n = (int(ch) - start[i]) % 10
        for _ in range(n):
            out += click(DIAL_X[i], ARROW_Y)
    return out


if __name__ == "__main__":
    print("\n".join(dial_lines(sys.argv[1])))
