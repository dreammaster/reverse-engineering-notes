"""
Generates C++ from Gateway's (or Gateway II's) disassembly with the structured decompiler (Xanth's, via gw_decomp_setup.py): every function that
decompiles becomes one C++ function in a single translation unit that includes rt.h (the small runtime the generated code needs).

    python gen_cpp.py OUT_DIR [--asm ../../gateway2/homemain.asm] [--syms ../ida_scripts]

Writes in OUT_DIR:  symbols.inc   one Var<T> per data symbol the code uses (an address in the flat image of the original program)
                    protos.inc    prototypes of every generated function
                    functions.cpp the functions
                    segments.inc  SEG_<name> paragraph constants
                    functable.inc linear address -> function (for indirect calls through far pointers)
"""
import collections
import os
import re
import sys

import gw_decomp_setup as G

args = sys.argv[1:]
asm = os.path.join(G.HERE, "..", "gatemain.asm")
symdir = os.path.join(G.HERE, "..", "ida_scripts")
out_dir = None
exclude = set()
while args:
    a = args.pop(0)
    if a == "--asm":
        asm = args.pop(0)
    elif a == "--exclude":
        exclude |= set(open(args.pop(0)).read().split())
    elif a == "--syms":
        symdir = args.pop(0)
    else:
        out_dir = a
G.set_asm(asm)
sys.argv = [sys.argv[0]]
import decomp_gen
from decomp_emit import function_text

os.makedirs(out_dir, exist_ok=True)
NL = chr(10)
TAB = chr(9)

# ---------------------------------------------------------------------------------------------------------- symbol / segment tables from IDA
symbols = {}
for line in open(os.path.join(symdir, "symbols.tsv")):
    n, ea, size, kind = line.rstrip(NL).split(TAB)
    symbols[n] = (int(ea, 16), int(size), kind)
segments = {}
segspans = []
for line in open(os.path.join(symdir, "segments.tsv")):
    n, para, size, cls = line.rstrip(NL).split(TAB)
    segments[n] = int(para, 16)
    segspans.append((int(para, 16) * 16, int(size, 16), n))

# ---------------------------------------------------------------------------------------------------------- decompile
names = re.findall(r"^(\S+)\s+proc (?:near|far)", open(G.lift_handlers.ASM, encoding="utf-8", errors="replace").read(), re.M)
ctx = decomp_gen.Ctx()
funcs = collections.OrderedDict()
only = set(os.environ.get("GW_GEN_ONLY", "").split(",")) - {""}          # debugging: decompile only these functions
for n in names:
    if (only and n not in only) or n in funcs or n in exclude or not re.match(r"^[A-Za-z_][A-Za-z_0-9]*\??$", n):
        continue
    try:
        funcs[n] = function_text(ctx, n)
    except BaseException:
        pass

SIG = re.compile(r"^(?:int|void|intptr_t|long)\s+([A-Za-z_][A-Za-z_0-9]*)\(([^)]*)\)\s*\{", re.M)
TYPES = {1: "uint8_t", 2: "uint16_t", 4: "uint32_t"}


_ASM_TEXT = {}


def asm_text(fname):
    """the disassembly of one procedure (the text between `name proc` and `name endp`)"""
    if not _ASM_TEXT:
        cur = None
        buf = []
        for line in open(G.lift_handlers.ASM, encoding="utf-8", errors="replace"):
            m = re.match(r"^(\S+)\s+proc (?:near|far)", line)
            if m:
                cur = m.group(1)
                buf = _ASM_TEXT.setdefault(cur, [])
            if cur is not None:
                buf.append(line)      # (up to the next procedure: a procedure whose stack analysis failed continues behind its `endp`)
    return "".join(_ASM_TEXT.get(fname, []))


def byte_locals(fname):
    """offsets (negative, from bp) of the stack variables a procedure without declarations (the decompiler gives them all the size of a word) accesses as bytes:
    `byte ptr [bp-0Dh]`, or a byte register stored to / loaded from [bp-0Ch]"""
    t = asm_text(fname)
    if re.search(r"^var_[0-9A-F]+\s+= ", t, re.M):
        return set()
    found = set()
    for m in re.finditer(r"byte ptr \[bp-([0-9][0-9A-F]*)h?\]", t):
        found.add(-int(m.group(1), 16))
    for m in re.finditer(r"mov\s+(?:\[bp-([0-9][0-9A-F]*)h?\],\s*[a-d][lh]\b|[a-d][lh],\s*\[bp-([0-9][0-9A-F]*)h?\])", t):
        found.add(-int(m.group(1) or m.group(2), 16))
    for m in re.finditer(r"(?:word ptr \[bp-([0-9][0-9A-F]*)h?\]|mov\s+\[bp-([0-9][0-9A-F]*)h?\],\s*(?:[a-d]x|[sd]i)\b|mov\s+(?:[a-d]x|[sd]i),\s*\[bp-([0-9][0-9A-F]*)h?\])", t):
        found.discard(-int(m.group(1) or m.group(2) or m.group(3), 16))
    return found


def local_decls(fname, body):
    """declarations of the stack variables a function uses: references into the emulated stack frame (rt.h: Frame, Loc)"""
    locs = ctx.locs.get(fname, {})
    used = sorted(set(re.findall(r"\b(var_[0-9A-F]+x*)\b", body)))
    decl = []
    low = 0
    for v in used:
        sz, off, _ = locs.get(v, (2, None, None))
        if off is None:
            m = re.match(r"var_([0-9A-F]+)", v)
            off = -int(m.group(1), 16)
        sz = sz if sz in TYPES else 2
        if sz == 2 and off is not None and off in byte_locals(fname) and not re.search(r"\b%s_hi\b" % v, body):
            sz = 1      # a procedure the decompiler could not analyse has no declared locals: all are words, but the code accesses this one as a byte
        low = min(low, off)
        if sz == 4 and re.search(r"\b%s_hi\b" % v, body):
            sz = 2      # a pointer kept in two words: the variable itself is the low word (a 32-bit value would be used as a whole offset)
        decl.append("Loc<%s> %s(bp + (%d));" % (TYPES[sz], v, off))
        if re.search(r"\b%s_hi\b" % v, body):
            decl.append("Loc<uint16_t> %s_hi(bp + (%d));" % (v, off + 2))
    for v in sorted(set(re.findall(r"\b(var_[0-9A-F]+)_hi\b", body))):
        if v not in used:
            sz, off, _ = locs.get(v, (2, None, None))
            if off is None:
                off = -int(v[4:], 16)
            decl.append("Loc<uint16_t> %s_hi(bp + (%d));" % (v, off + 2))
            low = min(low, off)
    return decl, -low


NPARAMS = 20
CONFLICTS = set()
RENAME = {"errno": "g_errno", "_errno": "g__errno", "main": "gw_main", "scene_update?": "scene_update", "thunk_scene_update?": "thunk_scene_update"}      # names that clash with the C library of the host, or are no C identifiers


# Corrections of structuring mistakes of the decompiler (a `break` where the original returns): function -> [(regular expression, replacement)]. Every pattern must
# match exactly once; add an entry only after checking the disassembly.
MANUAL_FIXES = {
    # `jz loc_611C2 / sub ax, ax / jmp <epilogue>` after the "doesn't seem to be any X here" message: the parse fails (returns 0)
    # open_file returns the handle in ax; the decompiler also used dx (unchanged name pointer) and repeated the call inside the expression (opened the file twice)
    "open_file2": [(r"return TextRef_fromWords\(var_52, hi\(open_file\([^;]*\)\)\);", "return var_52;", 2)],
    "Parser_proc6": [(r"(goto L48;\s*\} else \{\s*)break;", r"\g<1>return 0;")],
    # `mov ax, <id> / mov dx, 0F000h / jmp <epilogue>`: a handler that returns a message id (a far pointer with the segment 0F000h in dx:ax); the decompiler returned ax only
    "sub_79D17": [(r"return 0x4842;", "return TextRef_fromWords(0x4842, 0xF000);")],
    "sub_7BC9A": [(r"return 0x4C3F;", "return TextRef_fromWords(0x4C3F, 0xF000);"), (r"return 0x4C40;", "return TextRef_fromWords(0x4C40, 0xF000);")],
    "sub_A1DE7": [(r"return 0x40BB;", "return TextRef_fromWords(0x40BB, 0xF000);")],
    "sub_B287C": [(r"return 0x183C;", "return TextRef_fromWords(0x183C, 0xF000);")],
    # The oracle runs in the graphics layout, where the cutscene screens (sub_7179E: the tech's monologue ...) print into a window other than the text window
    # that the transcript follows; the port has the text layout only (one window, so the ids coincide): the cutscene text stays out of the transcript.
    # `mov al, byte ptr [bp+arg_0]; sub ah, ah`: the video mode is the low byte of the argument (the high byte holds flags)
    # `mov al, byte ptr [bp+arg_0]; sub ah, ah` lost its low-byte mask: the picture number within the file is the low byte of the argument
    # the second far pointer argument ([bp+0Ah], [bp+0Ch]) of the unanalysed procedure is named arg_4 / arg_6 (offset - 6), colliding with the first one (IDA: arg_2 / arg_4)
    # `push cs / call sub_1621F`: IDA calls sub_1621F near although it returns with retf; the decompiler took the pushed cs for the first argument and dropped the last one (the width, [bp-2])
    # `mov al, byte ptr [bp+var_1C] / mov [bp+var_6], ax` (ah = 0 from the high byte just read): the track number is the low byte of the word (the file number is the high byte)
    "Sound_loadAndStartTrack": [(r"var_6 = (var_1C|word_C8580);", r"var_6 = \1 & 0xFF;", 2)],
    # the MIDI set-tempo event: three bytes are shifted into a dword (`mov dh,dl / mov dl,ah / mov ah,al / sub al,al` = shl 8), which the decompiler lost, and `push cs / call
    # sub_1E312` (the callee returns with retf) became an extra first argument; the call is sub_1E312(division, tempo lo, tempo hi)
    "sub_1E694": [(r"(?s)var_4 = \(Midi_peekByte\(0\)\) & 0xFF;.*?return sub_1E312\(SEG_CS, word_D209A, r4_5 & 0xFF\);",
                   "{ uint32_t tempo_ = ((uint32_t)(Midi_peekByte(0) & 0xFF) << 16) | ((uint32_t)(Midi_peekByte(1) & 0xFF) << 8) | (uint32_t)(Midi_peekByte(2) & 0xFF);\n"
                   "\t\tword_D20A0 += 3;\n\t\treturn sub_1E312(word_D209A, tempo_ & 0xFFFF, tempo_ >> 16); }")],
    # the timbre copy loop of the sysex handler fills a buffer on the stack through `mov [si], ax` (the original has DS = SS; the port's stack segment is a segment of its own)
    "sub_1E60C": [(r"mem16\(DS, si\) = mem8\(arg_2_hi", "mem16(SEG_SS, si) = mem8(arg_2_hi")],
    # Windows_ReserveRegions: the next region id is the highest id in use + 1; the unused slots hold 0xFF, which the original skips (`mov al, [bx] / cbw / cmp ax, counter / jl`: -1 is
    # below any counter), but the byte local was compared unsigned (255), so the counter wrapped to 0 and the regions of the room reused the ids of the list boxes (white boxes)
    # the start-up check of the memory (sub_65927: "This game needs another N bytes of RAM memory", a key press to go on): not a concern of the port, which has all the memory it asks for
    "gatemain_start": [(r"\tsub_65927\(\);\r?\n", "")],
    "sub_601C8": [(r"\tsub_5FF5C\(\);\r?\n", "")],          # the same in Gateway II (its start function and memory check)
    # Gateway II: offsets into an overlay data segment that the disassembly names after an address of the wrong segment
    # Gateway II's PictureDecoder_load: the same missing arguments (decoder seg128:976h, copy function seg038:23Eh/3CCh/124h/162h by format, read function seg038:106h)
    "sub_25098": [(r"(word_ACC6C = word_ACC66 \* 4;\s*var_2 = )PictureDecoder_load2\(\);", r"\g<1>PictureDecoder_load2(0x976, SEG(seg128), 0x23E, SEG(seg038), 0x106, SEG(seg038));"),
                  (r"(L12:;\s*var_2 = )PictureDecoder_load2\(\);", r"\g<1>PictureDecoder_load2(0x976, SEG(seg128), 0x3CC, SEG(seg038), 0x106, SEG(seg038));"),
                  (r"(L18:;\s*var_2 = )PictureDecoder_load2\(\);", r"\g<1>PictureDecoder_load2(0x976, SEG(seg128), 0x124, SEG(seg038), 0x106, SEG(seg038));"),
                  (r"(word_ACC66 = word_AE14C \+ 1;\s*var_2 = )PictureDecoder_load2\(\);", r"\g<1>PictureDecoder_load2(0x976, SEG(seg128), 0x162, SEG(seg038), 0x106, SEG(seg038));")],
    # Gateway II: the description routine of a room: the far pointer from its table is stored in a local one word at a time, which the decompiler loses
    "sub_1533E": [(r"callIndirect\(var_C, ", "callIndirect(mem32(seg_AC2D0, (((uint16)(r2_1) - 1) * 4) & 0xFFFF), ")],
    "sub_909A6": [(r"\bword_4851A\b", "0x12A"), (r"\bword_4851C\b", "0x12C")],
    "sub_76850": [(r"\bloc_4C1F0\b", "0")],
    "sub_64DA4": [(r"\bbyte_449FA\b", "0xA")],
    "sub_6943A": [(r"\bword_4381C\b", "0x42C"), (r"\bword_4381E\b", "0x42E")],
    "Windows_ReserveRegions": [(r"if \(\(int16\)var_6 < byte_C9710\)", "if ((int16)(int8)var_6 < byte_C9710)")],
    # sub_71756 (wait for a key, a click or the clock to reach a 32-bit time): the high word of the time is an argument that holds a 16-bit value in a wider variable, and the original compares it
    # signed as a word; the port must too, or a time whose high word is 0x8000 or more (the clock of the C library counts from a base that the port starts at 0) never arrives
    "sub_71756": [(r"< arg_2\)", "< (int16)arg_2)"), (r"> arg_2\)", "> (int16)arg_2)")],
    "Listbox_mouseButtonDown": [(r"sub_16CBE\(SEG_CS\)", "sub_16CBE(arg_4)")],
    "sub_19A7E": [(r"fprint\(SEG_CS, var_8\)", "fprint(var_8)")],
    "sub_1E2E3": [(r"sub_1E312\(SEG_CS, 0, 0xA120\)", "sub_1E312(0, 0xA120, 7)")],
    "sub_1E2E4": [(r"sub_1E312\(SEG_CS, 0, 0xA120\)", "sub_1E312(0, 0xA120, 7)")],
    "sub_16124": [(r"sub_1621F\(SEG_CS, word_D30F0, word_D30EE, \(intptr_t\)&var_74, SEG_SS\)", "sub_1621F(word_D30F0, word_D30EE, (intptr_t)&var_74, SEG_SS, var_2)")],
    "sub_160E1": [(r"var_8 = arg_4;", "var_8 = p2;"), (r"var_6 = arg_6;", "var_6 = p3;"), (r"sub_1621F\(SEG_CS, word_D30F0, word_D30EE, \(intptr_t\)&var_74, SEG_SS\)", "sub_1621F(word_D30F0, word_D30EE, (intptr_t)&var_74, SEG_SS, var_2)")],
    "load_picture": [(r"fsetpos\(([^;]*?), arg_0 \* 0xC, sext\(arg_0 \* 0xC\)\)", r"fsetpos(\g<1>, (arg_0 & 0xFF) * 0xC, 0)")],
    "graphics_init": [(r"var_2 = arg_0;", "var_2 = arg_0 & 0xFF;"), (r"if \(\(arg_0 != 4 \|\|", "if ((var_2 != 4 ||")],
    # the arguments of `call j_PictureDecoder_load2` (an RTLink far-call thunk whose stack effect the decompiler could not follow): decoder (seg091:0), copy function
    # (seg040:2Ah / 6Ah), read function (seg040:6); PictureDecoder_load2 is interpreted (its helpers take their arguments in registers)
    "PictureDecoder_load": [(r"(word_D22C4 = 0x80;\s*dword_D22C6 = arg_0;\s*dword_D22C6_hi = arg_2;\s*var_2 = )PictureDecoder_load2\(\);", r"\g<1>PictureDecoder_load2(0, SEG(seg091), 0x6A, SEG(seg040), 6, SEG(seg040));"),
                            (r"(L3:;\s*dword_D22C6 = arg_0;\s*dword_D22C6_hi = arg_2;\s*var_2 = )PictureDecoder_load2\(\);", r"\g<1>PictureDecoder_load2(0, SEG(seg091), 0x2A, SEG(seg040), 6, SEG(seg040));")],
    "sub_7179E": [(r"\A", "struct NoLog_ { NoLog_() { g_noLog++; } ~NoLog_() { g_noLog--; } } noLog_; ")],
    "LogFile_write": [(r"if \(arg_0 == word_C979E\) \{", "if (arg_0 == word_C979E && !g_noLog) {")],
}


def pump_loops(body):
    """a backward `goto Lk;` closes a loop: it calls loopTick() first, which now and then lets the host run what the original's interrupts do meanwhile (the timer interrupt
    of the sound driver counts down the values that a loop of the game waits for: without a host call in the loop nothing would ever change them)"""
    seen = set()
    out = []
    for line in body.split(NL):
        m = re.match(r"^(\s*)L(\d+):;", line)
        if m:
            seen.add(m.group(2))
        g = re.match(r"^(\s*)goto L(\d+);\s*$", line)
        if g and g.group(2) in seen:
            line = "%s{ loopTick(); goto L%s; }" % (g.group(1), g.group(2))
        out.append(line)
    return NL.join(out)


def apply_manual_fixes(fname, body):
    for fix in MANUAL_FIXES.get(fname, ()):
        pat, rep = fix[0], fix[1]
        body, n = re.subn(pat, rep, body)
        if n != (fix[2] if len(fix) > 2 else 1):
            print("manual fix for %s matched %d times: %s" % (fname, n, pat))
    return body



def fix_dec_condition(body):
    """`dec si / jnz`: the decompiler states the zero test of the result in terms of the value before the decrement (`si != 1`), but the register variable has already been
    decremented in place when the condition is evaluated (`si--; ... if (si != 1)`): the test is on the decremented value, i.e. against 0"""
    lines = body.split(NL)
    for i, l in enumerate(lines):
        m = re.match(r"^\s*([a-z][a-z0-9_]*)--;\s*$", l)
        if not m or m.group(1).startswith(("var_", "arg_")):
            continue
        v = m.group(1)
        for j in range(i + 1, min(i + 8, len(lines))):
            c = re.match(r"^(\s*if \(%s) (==|!=) 1(\) \{)$" % re.escape(v), lines[j])
            if c:
                lines[j] = "%s %s 0%s" % (c.group(1), c.group(2), c.group(3))
                break
            if re.match(r"^\s*%s\s*(=|--|\+\+)" % re.escape(v), lines[j]):
                break
    return NL.join(lines)


def fix_signed_byte_compare(body):
    """`mov al, [x] / cbw / cmp ax, 0FFFFh`: the decompiler compares the sign extended byte (an int) with 0xFFFF as a 65535; the word compare is on the 16-bit value"""
    return re.sub(r"\(\(int8\)\(([^()]*(?:\([^()]*\)[^()]*)*)\)\) (==|!=) 0xFFFF", r"((uint16)(int8)(\1)) \2 0xFFFF", body)


def _match_close(body, i):
    """index of the `)` that closes the `(` at body[i], or -1"""
    depth = 0
    for j in range(i, len(body)):
        c = body[j]
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
            if depth == 0:
                return j
    return -1


def _match_open(body, j):
    """index of the `(` that belongs to the `)` at body[j], or -1"""
    depth = 0
    for i in range(j, -1, -1):
        c = body[i]
        if c == ")":
            depth += 1
        elif c == "(":
            depth -= 1
            if depth == 0:
                return i
    return -1


def _has_arith(group):
    """true when the parenthesised text does 16-bit arithmetic at its top level (a +, - or * between operands)"""
    depth = 0
    for k in range(len(group)):
        c = group[k]
        if c == "(":
            depth += 1
        elif c == ")":
            depth -= 1
        elif depth == 1 and c in "+-*" and group[k - 1] == " " and group[k + 1:k + 2] == " ":
            return True
    return False


def fix_wrapped_compare(body):
    """a signed 16-bit compare (`cmp ax, bx / jg`): the decompiler casts one operand with (int16) and leaves the other one as the int that the C++ arithmetic produced,
    so a sum or difference that wrapped around 16 bits (a left window edge of -4 is the word 0xFFFC) is compared as 65532 instead of -4; wrap the plain side as well"""
    pos = 0
    out = []
    pat = re.compile(r" (<=|>=|<|>) (?=\()")
    while True:
        m = pat.search(body, pos)
        if not m:
            break
        r = m.end()
        e = _match_close(body, r)
        right = body[r:e + 1] if e > 0 else ""
        nxt = body[e + 1:e + 4] if e > 0 else ""
        ok = e > 0 and re.match(r"^(\)| &&| \|\||;)", nxt) and not re.match(r"^\((?:u?int\d+|intptr_t)\)", right) and _has_arith(right)
        left_signed = False
        if ok:
            j = m.start() - 1
            if body[j] == ")":
                i = _match_open(body, j)
                left_signed = i >= 7 and body[i - 7:i] == "(int16)"
            else:
                left_signed = re.search(r"\(int16\)\w+$", body[:m.start()]) is not None
        if ok and left_signed:
            out.append(body[pos:r])
            out.append("(int16)" + right)
            pos = e + 1
        else:
            out.append(body[pos:m.end()])
            pos = m.end()
    out.append(body[pos:])
    body = "".join(out)
    # the mirror: a plain parenthesised sum or difference on the left of a compare with an (int16) operand
    pos = 0
    out = []
    pat = re.compile(r" (<=|>=|<|>) \(int16\)")
    while True:
        m = pat.search(body, pos)
        if not m:
            break
        j = m.start() - 1
        i = _match_open(body, j) if body[j] == ")" else -1
        if i > 0 and body[i - 1] in " (" and _has_arith(body[i:j + 1]) and not body[i + 1:i + 8] == "(int16)" and body[max(0, i - 7):i] != "(int16)":
            out.append(body[pos:i])
            out.append("(int16)" + body[i:m.end()])
            pos = m.end()
        else:
            out.append(body[pos:m.end()])
            pos = m.end()
    out.append(body[pos:])
    return "".join(out)


def fix_wrapped_equal(body):
    """`sub cx, x / cmp cx, 0FFFFh`: a difference or sum compared for equality with 0xFFFF is the 16-bit value (-1 is not 65535 in the int that the C++ arithmetic produces)"""
    pos = 0
    out = []
    for m in re.finditer(r"\) (==|!=) 0xFFFF\b", body):
        i = _match_open(body, m.start())
        if i > 0 and body[i - 1] in " (" and _has_arith(body[i:m.start() + 1]) and not re.search(r"\(u?int16\)$", body[:i]):
            out.append(body[pos:i] + "(uint16)")
            pos = i
    out.append(body[pos:])
    return "".join(out)


def fix_far_strings(fname, pre, body):
    """the inlined strlen / strcpy / strcat of Gateway II's compiler on a far pointer held in an argument or local (`les di, [bp+arg_0] / repne scasb`): the decompiler
    passes the offset word alone, which the runtime would take for an offset in the data segment"""
    text = asm_text(fname)
    def far(name):
        if not re.match(r"^(?:arg|var)_[0-9A-F]+$", name) or not re.search(r"\b%s\s*=\s*dword ptr" % name, text):
            return name
        if re.search(r"\b%s_hi\b" % name, pre + body):
            return "FAR(%s_hi, %s)" % (name, name)
        k = re.search(r"\b%s = p(\d+);" % name, pre)
        return "FAR(p%d, %s)" % (int(k.group(1)) + 1, name) if k else name
    pos = 0
    out = []
    for m in re.finditer(r"\b(?:strlen|strcpy|strcat)\(", body):
        e = _match_close(body, m.end() - 1)
        if m.start() < pos or e < 0:
            continue
        args, depth, last = [], 0, m.end()
        for k in range(m.end(), e):
            depth += {"(": 1, ")": -1}.get(body[k], 0)
            if depth == 0 and body[k] == ",":
                args.append(body[last:k])
                last = k + 1
        args.append(body[last:e])
        out.append(body[pos:m.end()] + ", ".join(far(a.strip()) if "(" not in a else a.strip() for a in args))
        pos = e
    out.append(body[pos:])
    return "".join(out)


def fix_abs_idiom(body):
    """`cwd / xor ax, dx / sub ax, dx` (absolute value) and the signed division by a power of two built on it: the decompiler writes ((E ^ sext(E)) - sext(E)) with E as an
    unsigned 16-bit word expression (0xFFFC + 4 stays 0x10000, and a word above 0x7FFF is not negative); E has to be a signed 16-bit value there"""
    out = []
    pos = 0
    key = " ^ (sext("
    while True:
        i = body.find(key, pos)
        if i < 0:
            break
        a = i + len(key)
        depth = 1
        j = a
        while j < len(body) and depth:
            depth += {"(": 1, ")": -1}.get(body[j], 0)
            j += 1
        E = body[a:j - 1]
        left = body[:i]
        if left.endswith("(" + E + ")"):
            start = i - len(E) - 2
        elif left.endswith(E):
            start = i - len(E)
        else:
            out.append(body[pos:j])
            pos = j
            continue
        end = j + 1                 # behind the `)` that closes `(sext(E)`
        nxt = body.find("(sext(" + E + "))", end)
        while nxt >= 0 and re.match(r"^[\) \-\^>0-9\(]*$", body[end:nxt]):
            end = nxt + len("(sext(" + E + "))")
            nxt = body.find("(sext(" + E + "))", end)
        span = body[start:end].replace(E, "(int16)(" + E + ")")
        span = span.replace("(int16)((int16)(", "(int16)((int16)(")
        out.append(body[pos:start])
        out.append(span)
        pos = end
    out.append(body[pos:])
    return "".join(out)


def convert(fname, text):
    m = SIG.search(text)
    sig_end = text.index(NL, m.start()) if m else 0
    body = text[sig_end:]
    locs = ctx.locs.get(fname, {})
    # a far pointer / dword argument is printed `arg_N_+2` for its high word; a dword global `dword_X_+2` (the word at its address + 2)
    body = re.sub(r"\b(var_[0-9A-F]+)_\+2\b", r"\1_hi", body)
    body = re.sub(r"\b(arg_[0-9A-F]+x*)_\+2\b", r"\1_hi", body)
    body = re.sub(r"\b((?:byte|word|dword|unk|off|seg)_[0-9A-Fa-f]+|_[A-Za-z]\w*)_\+2\b", r"\1_hi", body)
    # `X_+1 = v;`: a store into the high byte of a word variable
    body = re.sub(r"^([ \t]*)(var_[0-9A-F]+|(?:byte|word|dword|unk|off|seg)_[0-9A-Fa-f]+)_\+1 = (.*);$", r"\g<1>\g<2> = (\g<2> & 0xFF) | (((\g<3>) & 0xFF) << 8);", body, flags=re.M)
    # `X_+1`: the byte behind the first one of a word variable = its high byte (read access)
    body = re.sub(r"\b(var_[0-9A-F]+|(?:byte|word|dword|unk|off|seg)_[0-9A-Fa-f]+)_\+1\b(?!\s*=[^=])", r"((\g<1> >> 8) & 0xFF)", body)
    # a call to a code address without a name (`call far ptr 48Eh:0A7Eh`): the function at that linear address (sub_<ea>)
    body = re.sub(r"\b([0-9A-F]+)h_([0-9A-F]+)h\(", lambda m: "sub_%X(" % ((int(m.group(1), 16) << 4) + int(m.group(2), 16)), body)
    # `mem16(word_X_hi, word_X)`: the pointer stored in the global word_X (offset) / word_X+2 (segment), not the memory at the address of word_X
    def ptr_global(m):
        sym, seg = m.group(3), m.group(2)
        ea = int(sym.split("_", 1)[1], 16)
        segea = None
        sm = re.match(r"^seg_([0-9A-Fa-f]+)$", seg)
        if sm:
            segea = int(sm.group(1), 16)
        if seg == sym + "_hi" or segea == ea + 2:
            return "%s(%s, (uint16_t)%s)" % (m.group(1), seg, sym)
        return m.group(0)
    body = re.sub(r"\b(mem(?:8|16|32))\((\w+), ((?:byte|word|dword|off)_[0-9A-Fa-f]+)\)", ptr_global, body)
    # `var_A = r0_1;` stores both words of a call result (dx:ax) into the dword var_A / var_A+2 (the decompiler merged the two stores)
    def two_words(m):
        if ("hi(%s)" % m.group(3)) in body:
            return "%s%s = %s;%s%s%s_hi = hi(%s);" % (m.group(1), m.group(2), m.group(3), NL, m.group(1), m.group(2), m.group(3))
        return m.group(0)
    body = re.sub(r"^([ 	]*)(var_[0-9A-F]+) = (r[0-9]+_[0-9]+);$", two_words, body, flags=re.M)
    body = re.sub(r"\b(argv|envp)_\+2\b", r"\1_hi", body)
    # an RTLink thunk (`call rtlink_thunk / jmp target`) is a tail call that passes its own arguments on unchanged
    body = re.sub(r"(/\* tail call to (\w+) \*/ return \2)\(\);", lambda m: "%s(%s);" % (m.group(1), ", ".join("p%d" % i for i in range(NPARAMS))), body)
    # phi variables that are read but never assigned (si / di values restored by longjmp) and the halves of main's parameters: plain locals
    extra = []
    for tok in sorted(set(re.findall(r"\bp[0-9]+_(?:si|di|ax|dx|bx|cx|es)\b|\br[0-9]+_[0-9]+\b|\b(?:argv|envp)_hi\b", body))):
        if not re.search(r"intptr_t[^;]*\b%s\b[^;]*;" % tok, body):
            extra.append(tok)
    decl, frame = local_decls(fname, body)
    pre = []
    # a function that takes the address of one of its arguments (variadic functions walking their argument words) keeps its arguments in the emulated
    # stack frame, at bp+6 upwards like in the original; the other functions use the parameters directly
    argmem = bool(re.search(r"&arg_[0-9A-F]+", body))
    argpre = []
    for a in sorted(set(re.findall(r"\b(arg_[0-9A-F]+x*)(?:_hi)?\b", body))):
        off = locs.get(a, (2, None, None))[1]
        if off is None:
            off = int(re.match(r"arg_([0-9A-F]+)", a).group(1), 16) + 6
        idx = (off - 6) // 2
        if idx >= NPARAMS - 1:
            idx = NPARAMS - 2
        hi = re.search(r"\b%s_hi\b" % a, body)
        if argmem:
            asz = locs.get(a, (2, None, None))[0]
            argpre.append(TAB + "Loc<%s> %s(bp + %d);" % ("uint8_t" if asz == 1 else "uint16_t", a, off))      # byte arguments (arg_1 = high byte of the word at bp+6) at their own address
            if hi:
                argpre.append(TAB + "Loc<uint16_t> %s_hi(bp + %d);" % (a, off + 2))      # (not from the clamped parameter index: the arguments beyond the 20 words live only in the stack frame)
        else:
            if locs.get(a, (2, None, None))[0] == 1 and (off - 6) % 2 == 1:
                pre.append(TAB + "HiByteRef %s(p%d); (void)%s;" % (a, idx, a))      # the high byte of the word argument before it (`or byte ptr [bp+7], 80h`)
            elif locs.get(a, (2, None, None))[0] == 1:
                pre.append(TAB + "uint8_t %s = (uint8_t)p%d; (void)%s;" % (a, idx, a))      # a byte argument (`mov al, [bp+arg]`): only the low byte of the pushed word counts
            else:
                pre.append(TAB + "intptr_t &%s = p%d; (void)%s;" % (a, idx, a))
            if hi:
                pre.append(TAB + "intptr_t &%s_hi = p%d; (void)%s_hi;" % (a, idx + 1, a))
    head = text[:m.start()] if m else ""
    sig = "intptr_t %s(%s) {" % (RENAME.get(fname, fname), ", ".join("intptr_t p%d" % i for i in range(NPARAMS)))
    if argmem:
        pre += [TAB + "Frame frame(%d, %d); const uint32_t bp = frame.bp; (void)bp;" % ((frame + 3) & ~1, 6 + 2 * NPARAMS)]
        pre += [TAB + "{ intptr_t pv[%d] = {%s}; for (int i = 0; i < %d; i++) mem16(SEG_SS, (bp - kStackBase) + 6 + 2 * i) = (uint16_t)pv[i]; }" % (NPARAMS, ", ".join("p%d" % i for i in range(NPARAMS)), NPARAMS)]
        pre += argpre
    else:
        pre += [TAB + "Frame frame(%d); const uint32_t bp = frame.bp; (void)bp;" % ((frame + 3) & ~1)]
    pre += [TAB + 'if (g_traceFn) traceEnter("%s", p0, p1);' % RENAME.get(fname, fname)]
    pre += [TAB + d for d in decl]
    pre += [TAB + "intptr_t %s = 0;" % t for t in extra]
    body = body.replace("g.exeText(", "exeText(")
    # `cmp byte ptr [..], 0 / jge`: a signed byte compare; the decompiler widened the unsigned byte (mem8) to int16 (e.g. the font flag bytes that are 0xFF)
    body = re.sub(r"\(int16\)\((mem8\((?:[^()]|\([^()]*\))*\))\) (>=|<=|<|>) 0\b", r"(int16)(int8)(\1) \2 0", body)
    body = fix_dec_condition(body)
    body = fix_signed_byte_compare(body)
    body = fix_wrapped_compare(body)
    body = fix_wrapped_equal(body)
    body = fix_abs_idiom(body)
    # the first byte of the commset text line buffer (seg_D13A0:0): IDA took the displacement 0 of `cmp byte ptr es:[0], 0` for a label of the code segment (loc_4830D+3)
    body = body.replace("(&loc_4830D + 3)", "0")
    # `les bx, dword ptr X / mov ax, es:[bx]` with a far pointer held in a global (X, X_hi): `mem16(X_hi, X)` would take the overload for a variable that is a memory
    # operand itself (reads X, not what X points to); the cast selects the pointer value (the undo snapshot buffer was written through the wrong address)
    body = re.sub(r"\b(mem(?:8|16|32))\((\w+)_hi, \2\)", r"\1(\2_hi, (intptr_t)\2)", body)
    for k, v in RENAME.items():
        if k.endswith("?"):      # (the other names are renamed where they are declared and defined; their uses in the body keep the original spelling)
            body = body.replace(k, v)
    body = re.sub(r"\bTextRef (p[0-9]+_\w+(?:, p[0-9]+_\w+)*);", r"intptr_t \1;", body)
    body = body.replace("TextRef::fromWords(", "TextRef_fromWords(")
    # `TextRef_fromWords(F(args), hi(F(args)))`: both words of one call result, the call expression was repeated: call it once
    body = re.sub(r"TextRef_fromWords\((\w+)\(([^()]*(?:\([^()]*\)[^()]*)*)\), hi\(\1\(\2\)\)\)",
                  lambda m: "[&] { intptr_t r_ = %s(%s); return TextRef_fromWords(r_, hi(r_)); }()" % (m.group(1), m.group(2)), body)
    # the BIOS timer tick counter (0040:006C, kept in a far pointer variable): delay loops of the original wait for it to change; the port has no timer interrupt, so it is a host function
    body = body.replace("mem16(mem16(seg_D0FB6, (&dword_4DA92 + 2)), mem16(seg_D0FB6, dword_4DA92))", "biosTicks()")
    # the nine description handlers of the logic tables (sub_79D17 ... sub_93462) return the address of the shared text buffer (DS:0BD82) in dx:ax (`mov dx, seg dseg`); the decompiler
    # kept only ax, so the caller read the text from segment 0 (the sentence "Hundreds of small black luminescent insects ..." of the temple court was missing)
    body = re.sub(r"\breturn 0xBD82;", "return DSEGFAR(0xBD82);", body)
    # a text argument that two branches of the original push as (offset, segment) (`mov ax, 142Ah / mov dx, 0F000h / push dx / jmp` and `mov ax, 4CEEh / push ds / push ax`) became one dword variable
    # (pN_txt): the call passed it as a single argument (the callee read the segment from its next argument: nothing was printed), and the near strings lost their data segment
    body = re.sub(r"(\bp\d+_txt = )TextRef\((0x[0-9A-Fa-f]+|p\d+_ax)\);", r"\1DSEGFAR(\2);", body)
    body = re.sub(r"\bTextWindow_add\((p\d+_txt)\);", r"TextWindow_add(lo(\1), hi(\1));", body)
    body = apply_manual_fixes(fname, body)
    body = pump_loops(body)
    # a word argument that the function uses as two bytes (`and byte ptr [bp+7], 0Fh` / `mov ax, [bp+6]`): the decompiler declared the low byte (arg_0) and the high byte (arg_1)
    # and still writes the word's high byte as `arg_0 >> 8` (0 for a byte)
    for lo_name, k in re.findall(r"uint8_t (arg_[0-9A-F]+) = \(uint8_t\)p(\d+);", NL.join(pre)):
        for hi_name in re.findall(r"HiByteRef (arg_[0-9A-F]+)\(p%s\);" % k, NL.join(pre)):
            body = re.sub(r"\b%s >> 8\b" % lo_name, hi_name, body)
    # `call dword ptr [bp+arg_0]`: a far function pointer passed as two argument words (offset, segment); the decompiler named only the offset word
    def far_arg(m):
        k = re.search(r"\barg_%s = p(\d+);" % m.group(1)[4:], NL.join(pre))
        if not k:
            return m.group(0)
        k = int(k.group(1))
        return "callIndirect(((uint32_t)(p%d & 0xFFFF) << 16) | ((uint32_t)p%d & 0xFFFF))" % (k + 1, k)
    body = re.sub(r"\bcallIndirect\((arg_[0-9A-F]+)\)", far_arg, body)
    # the same with arguments for the routine: only when the disassembly declares the argument as a dword (a far pointer)
    def far_callee(m):
        k = re.search(r"\barg_%s = p(\d+);" % m.group(1)[4:], NL.join(pre))
        if not k or not re.search(r"\b%s\s*=\s*dword ptr" % m.group(1), asm_text(fname)):
            return m.group(0)
        k = int(k.group(1))
        return "callIndirect(((uint32_t)(p%d & 0xFFFF) << 16) | ((uint32_t)p%d & 0xFFFF), " % (k + 1, k)
    body = re.sub(r"\bcallIndirect\((arg_[0-9A-F]+), ", far_callee, body)
    body = fix_far_strings(fname, NL.join(pre), body)
    return head + sig + NL.join([""] + pre) + body


body_txt = collections.OrderedDict()
for n, t in funcs.items():
    body_txt[n] = convert(n, t)

# RTLink polymorphic slots: a far call into the overlay area means the routine at the same offset of the overlay that contains the call site (rtlink_slots.py)
import rtlink_slots
addr_name = {}
for n_ in funcs:
    m_ = re.match(r"^sub_([0-9A-F]+)$", n_)
    ea_ = symbols[n_][0] if n_ in symbols else (int(m_.group(1), 16) if m_ else None)
    if ea_ is not None:
        addr_name[ea_] = n_
slot_re = re.compile(r"\b(%s)\(" % "|".join(rtlink_slots.SLOTS))
for n, t in list(body_txt.items()):
    m_ =re.match(r"^sub_([0-9A-F]+)$", n)
    site = symbols[n][0] if n in symbols else (int(m_.group(1), 16) if m_ else None)
    if site is None or not slot_re.search(t):
        continue
    def slot_call(m, site=site, n=n):
        target = rtlink_slots.resolve(site, m.group(1))
        if target is None or target not in addr_name:
            if target is not None:
                print("slot call %s in %s: no function at %05X" % (m.group(1), n, target))
            return m.group(0)
        return "%s(" % RENAME.get(addr_name[target], addr_name[target])
    body_txt[n] = slot_re.sub(slot_call, t)

# ---------------------------------------------------------------------------------------------------------- what the code references
alltext = NL.join(body_txt.values())
used = set(re.findall(r"\b((?:byte|word|dword|unk|off|seg|stru|asc|flt|qword)_[0-9A-Fa-f]+|_[A-Za-z]\w*)\b", alltext))
idents = set(re.findall(r"\b[A-Za-z_]\w*\b", alltext)) - set(funcs)
used |= set(i for i in idents if i in symbols and symbols[i][2] != "code")
used |= set(re.findall(r"\b(loc_[0-9A-F]+)\b(?!\()", alltext))
decls = []
unknown = []
for s in sorted(used):
    if s in funcs or s in CONFLICTS:
        continue
    kind_prefix = s.split("_")[0] if not s.startswith("_") else ""
    if s in symbols:
        ea, size, kind = symbols[s]
        if kind == "code":
            continue
    else:
        m = re.match(r"^[a-z]+_([0-9A-Fa-f]+)$", s)
        if not m:
            unknown.append(s)
            continue
        ea, size = int(m.group(1), 16), {"byte": 1, "word": 2, "dword": 4, "seg": 2, "off": 2}.get(kind_prefix, 1)
    t = TYPES.get(size, "uint16_t" if size == 0 else "uint8_t")
    if kind_prefix == "seg":
        t = "uint16_t"
    segbase = 0
    for st_, sz_, nm_ in segspans:
        if st_ <= ea < st_ + sz_:
            segbase = st_
            break
    if size == 4 and re.search(r"\b%s_hi\b" % re.escape(s), alltext):
        t = "uint16_t"          # the code accesses the two words separately: the symbol itself is the low word (a 32-bit value would be passed as a whole offset)
    decls.append("static const Var<%s> %s(0x%X, 0x%X);" % (t, RENAME.get(s, s), ea, segbase))
    if re.search(r"\b%s_hi\b" % re.escape(s), alltext):
        decls.append("static const Var<uint16_t> %s_hi(0x%X);" % (s, ea + 2))
open(os.path.join(out_dir, "symbols.inc"), "w").write(NL.join(decls) + NL)

# seg098 (resident code area) is a polymorphic slot too: the code that edits the line of commset text in place addresses a scratch buffer at offset 0 of it (past the
# end of the overlay that is loaded there, so it is free memory in the original). It gets a paragraph of its own in the unused low memory of the image (see image.cpp).
SEG_FIXES = {"seg098": 0x0800}
segments.update(SEG_FIXES)
segs = sorted(set(re.findall(r"\bSEG\((\w+)\)", alltext)))
open(os.path.join(out_dir, "segments.inc"), "w").write(NL.join("#define SEG_%s 0x%X" % (s, segments[s]) for s in segs if s in segments) + NL)

protos = []
for n, t in body_txt.items():
    if True:
        protos.append("intptr_t %s(%s);" % (RENAME.get(n, n), ", ".join("intptr_t p%d = 0" % i for i in range(NPARAMS))))
open(os.path.join(out_dir, "protos.inc"), "w").write(NL.join(protos) + NL)

open(os.path.join(out_dir, "functions.cpp"), "w").write(
    '#include "rt.h"' + NL + '#include "segments.inc"' + NL + '#include "symbols.inc"' + NL + '#include "hostfns.inc"' + NL + '#include "protos.inc"' + NL + NL
    + (NL + NL).join(body_txt.values()) + NL)

BUILTIN = {"DSEGFAR", "TextRef_fromWords", "exeText", "sext", "mem8", "mem16", "mem32", "if", "while", "for", "switch", "return", "sizeof", "FAR", "SEG", "DSEG", "MSG", "TextRef", "hi", "lo", "callIndirect", "memcpy", "memset",
           "intptr_t", "int16", "uint16", "uint8", "int8", "int32", "uint32", "int", "long", "char", "short", "unsigned"}
called = set(re.findall(r"\b([A-Za-z_][A-Za-z_0-9]*)\(", alltext))
declared = set(re.findall(r"Var<[a-z0-9_]+> (\w+)\(", NL.join(decls)))
host = sorted(c for c in called if c not in funcs and c not in BUILTIN and c not in declared and not re.match(r"^(var_|arg_|p[0-9]+_|t[0-9]+$|r[0-9]+_)", c) and not c.endswith(("_hi", "_lo")))
open(os.path.join(out_dir, "hostfns.inc"), "w").write(NL.join("GW_HOSTFN(%s)" % h for h in host) + NL)

ft = []
for n in body_txt:
    if n in symbols:
        ft.append("{0x%X, (void *)(GenFn)&%s, \"%s\"}," % (symbols[n][0], RENAME.get(n, n), n))
    elif re.match(r"^sub_[0-9A-F]+$", n):        # a function created from orphan code (gw_decomp_setup.ORPHAN_PROCS): the name carries the address
        ft.append("{0x%s, (void *)(GenFn)&%s, \"%s\"}," % (n[4:], n, n))
open(os.path.join(out_dir, "functable.inc"), "w").write(NL.join(ft) + NL)
# the functions that were not generated (hand written assembly, runtime library, drivers): the interpreter of cpu86.cpp runs them
kinds = dict(re.findall(r"^(\S+)\s+proc (near|far)", open(G.lift_handlers.ASM, encoding="utf-8", errors="replace").read(), re.M))
emu = []
for n in names:
    if n in funcs or n not in kinds:
        continue
    m_ = re.match(r"^sub_([0-9A-F]+)$", n)
    ea_ = symbols[n][0] if n in symbols else (int(m_.group(1), 16) if m_ else None)
    if ea_ is None:
        continue
    para = 0
    for st_, sz_, nm_ in segspans:
        if st_ <= ea_ < st_ + max(sz_, 1):
            para = st_ >> 4
            break
    # a result that the generated code uses as a dword (dx:ax) -> hi(r)
    dword = False
    for fm in re.finditer(r"\b(r[0-9]+_[0-9]+) = %s\(" % re.escape(n), alltext):
        if re.search(r"\bhi\(%s\)" % fm.group(1), alltext):
            dword = True
    emu.append('{0x%X, 0x%X, "%s", %s, %s},' % (ea_, para, RENAME.get(n, n), "true" if kinds[n] == "far" else "false", "true" if dword else "false"))
open(os.path.join(out_dir, "emutable.inc"), "w").write(NL.join(emu) + NL)
print("%d interpreted functions" % len(emu))
print("%d host functions" % len(host), "TextWindow_add" in funcs, len(called), "TextWindow_add" in called)
print("%d functions, %d data symbols, %d unresolved identifiers: %s" % (len(body_txt), len(decls), len(unknown), unknown[:12]))

import gen_pops
print("%d procedures pop their arguments" % gen_pops.write(out_dir, G.lift_handlers.ASM, symdir))
