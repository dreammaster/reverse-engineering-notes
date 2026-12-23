r"""
Apply the rename table for the open database (IDA 8.3, headless or Alt+F7).

    .\run_ida_script.ps1 -Idb cadaver1\cad -ScriptName apply_renames.py

The table is renames/<game>/<stem>.tsv, derived from the IDB path
(disasm/<game>/<stem>.idb).  See renames/README.md for the column meanings.

Safety rules, so re-running is harmless and nothing of yours is overwritten:
  * a row is skipped if its `sig` bytes do not match what is at `ea`
    (wrong executable build / wrong address);
  * an address that already has a name that is neither IDA's auto name, the
    row's `old` name nor the `new` name is a CONFLICT and is skipped (you
    renamed it yourself);
  * comments are only written when the location has no comment yet;
  * rows below the minimum confidence are skipped;
  * the whole table is refused when fewer than 70% of its informative
    signatures (>= 8 bytes, not all the same byte) match the database -
    i.e. this is the wrong executable build;
  * a `func` row whose address is not the start of an instruction (code that was never
    disassembled, e.g. handlers only reached through a table and lying inside a data
    blob that IDA made part of the preceding function) turns that blob into code: the
    function that swallowed it is cut off in front of it, `data` rows inside the blob
    (the tables) are recreated, and the routines are disassembled and made functions;
  * a `data` row that points into the middle of a larger data item (the data
    segment above the image is one big byte array in a fresh database, and a
    name cannot be put on the tail of an item) splits that item: the named
    ranges become items of their own and the gaps between them stay byte arrays.

Environment variables (set before launching idat/IDA):
    CADAVER_RENAMES_DRY=1       report only, change nothing (also pass -NoExport)
    CADAVER_RENAMES_MIN=guess   lowest confidence to apply: verified | likely (default) | guess
    CADAVER_RENAMES_FORCE=1     ignore sig mismatches and name conflicts
"""
import os
import sys

import idc
import ida_auto
import ida_bytes
import ida_funcs
import ida_name
import ida_ua

_here = os.path.dirname(os.path.abspath(__file__))
_root = os.path.dirname(_here)
sys.path.insert(0, os.path.join(_root, "tools"))
import renames_lib as R  # noqa: E402

DRY = os.environ.get("CADAVER_RENAMES_DRY") == "1"
FORCE = os.environ.get("CADAVER_RENAMES_FORCE") == "1"
MIN_CONF = os.environ.get("CADAVER_RENAMES_MIN", "likely")


def table_path():
    idb = idc.get_idb_path()
    game = os.path.basename(os.path.dirname(idb))
    stem = os.path.splitext(os.path.basename(idb))[0]
    return os.path.join(_root, "renames", game, stem + ".tsv"), "%s/%s" % (game, stem)


def _is_text(b):
    return len(b) >= 2 and b[-1] == 0 and all(0x20 <= c < 0x7F for c in b[:-1])


def _make_data(r, have):
    """Create the item of a data row: words for a table of near pointers, a string, a word / dword, else bytes."""
    size = max(r.size or 1, 1)
    words = [int.from_bytes(have[i:i + 2], "little") for i in range(0, len(have) - 1, 2)] if size % 2 == 0 and size > 2 else []
    if words and all(0x100 <= w < 0xF000 for w in words):
        ida_bytes.create_data(r.ea, ida_bytes.FF_WORD, size, idc.BADADDR)
    elif size in (2, 4) and not _is_text(have):
        ida_bytes.create_data(r.ea, ida_bytes.FF_WORD if size == 2 else ida_bytes.FF_DWORD, size, idc.BADADDR)
    elif _is_text(have):
        ida_bytes.create_strlit(r.ea, size, idc.STRTYPE_C)
    else:
        ida_bytes.create_data(r.ea, ida_bytes.FF_BYTE, size, idc.BADADDR)


def make_code_rows(rows):
    """Make every `func` row start an instruction (see the module docstring)."""
    is_code = getattr(ida_bytes, "is_code", None)
    if DRY or is_code is None or not hasattr(ida_bytes, "get_item_head"):
        return
    for d in rows:      # a table that was disassembled as code
        if d.kind == "data" and (d.size or 0) > 1 and is_code(ida_bytes.get_flags(d.ea)):
            ida_bytes.del_items(d.ea, ida_bytes.DELIT_SIMPLE, d.size)
            _make_data(d, ida_bytes.get_bytes(d.ea, d.size) or b"")
            print("made data from code at %#x for %s" % (d.ea, d.new))
    groups = {}
    for r in rows:
        if r.kind == "func" and not (is_code(ida_bytes.get_flags(r.ea)) and ida_bytes.get_item_head(r.ea) == r.ea):
            groups.setdefault(ida_bytes.get_item_head(r.ea), []).append(r)
    for head, rs in sorted(groups.items()):
        end = head + ida_bytes.get_item_size(head)
        f = ida_funcs.get_func(head)
        if f is not None and f.start_ea < head < f.end_ea:
            ida_funcs.set_func_end(f.start_ea, head)
        ida_bytes.del_items(head, ida_bytes.DELIT_SIMPLE, end - head)
        for d in rows:
            if d.kind == "data" and head <= d.ea < end and (d.size or 0) > 1:
                _make_data(d, ida_bytes.get_bytes(d.ea, d.size) or b"")
        for r in sorted(rs, key=lambda r: r.ea):
            if not ida_ua.create_insn(r.ea):
                # misaligned instructions IDA made from the data: clear up to the next row
                nxt = min([x.ea for x in rows if x.ea > r.ea] + [r.ea + 0x40])
                ida_bytes.del_items(r.ea, ida_bytes.DELIT_SIMPLE, nxt - r.ea)
                ida_ua.create_insn(r.ea)
        ida_auto.auto_wait()
        for r in sorted(rs, key=lambda r: r.ea):
            fn = ida_funcs.get_func(r.ea)
            if fn is None or fn.start_ea != r.ea:
                idc.add_func(r.ea)
        print("made code from data item %#x..%#x for %d routine(s)" % (head, end, len(rs)))


def split_data_items(rows):
    """Make every `data` row start an item of its own (see the module docstring)."""
    is_tail = getattr(ida_bytes, "is_tail", None)
    if DRY or is_tail is None:
        return
    groups = {}
    for r in rows:
        if r.kind != "data":
            continue
        head = ida_bytes.get_item_head(r.ea)
        # inside a bigger item, or in bytes IDA took for alignment filler
        if is_tail(ida_bytes.get_flags(r.ea)) or ida_bytes.is_align(ida_bytes.get_flags(head)):
            groups.setdefault(head, []).append(r)
    for head, rs in sorted(groups.items()):
        end = head + ida_bytes.get_item_size(head)
        rs = sorted(rs, key=lambda r: r.ea)
        ida_bytes.del_items(head, ida_bytes.DELIT_SIMPLE, end - head)
        pos = head
        for r in rs:
            size = max(r.size or 1, 1)
            if r.ea < pos or r.ea + size > end:
                print("WARN  %#x %s: overlaps the previous row or the item, data type not changed" % (r.ea, r.new))
                continue
            if r.ea > pos:
                ida_bytes.create_data(pos, ida_bytes.FF_BYTE, r.ea - pos, idc.BADADDR)
            _make_data(r, ida_bytes.get_bytes(r.ea, size) or b"")
            pos = r.ea + size
        if pos < end:
            ida_bytes.create_data(pos, ida_bytes.FF_BYTE, end - pos, idc.BADADDR)
        print("split data item %#x..%#x around %d named range(s)" % (head, end, len(rs)))


def widen_data_items(rows):
    """Give a `data` row its whole size, so that the bytes inside an array show as name+N."""
    if DRY or getattr(ida_bytes, "is_tail", None) is None:
        return
    for r in rows:
        size = r.size or 0
        if r.kind != "data" or size <= 1 or ida_bytes.get_item_head(r.ea) != r.ea:
            continue
        if ida_bytes.is_code(ida_bytes.get_flags(r.ea)) or ida_bytes.get_item_size(r.ea) >= size:
            continue
        if any(r.ea < x.ea < r.ea + size for x in rows):        # another row starts inside it
            continue
        if size > 4 and all(ida_bytes.is_word(ida_bytes.get_flags(a)) and ida_bytes.get_item_size(a) == 2
                            for a in range(r.ea, r.ea + size, 2)):
            continue                                            # already a table of words (fix_tables.py)
        ida_bytes.del_items(r.ea, ida_bytes.DELIT_SIMPLE, size)
        _make_data(r, ida_bytes.get_bytes(r.ea, size) or b"")
        print("widened %#x %s to %d bytes" % (r.ea, r.new, size))


def apply_row(r, stats):
    ea = r.ea
    tag = "%#x %s" % (ea, r.new)
    if not ida_bytes.is_loaded(ea):
        stats["not_loaded"] += 1
        print("SKIP  %s: address not in this database" % tag)
        return
    if r.sig and not FORCE:
        want = R.sig_bytes(r.sig)
        have = ida_bytes.get_bytes(ea, len(want)) or b""
        if not R.sig_matches(have, r.sig):
            stats["sig"] += 1
            print("SKIP  %s: signature mismatch (database has %s)" % (tag, have.hex(" ")))
            return

    if r.kind == "func" and not DRY and ida_funcs.get_func(ea) is None:
        if not idc.add_func(ea):
            print("WARN  %s: could not create a function here, naming the address only" % tag)
    cur = ida_name.get_ea_name(ea)
    if cur == r.new:
        stats["same"] += 1
    else:
        has_auto = getattr(ida_bytes, "has_auto_name", None)   # e.g. aAdlibBin, made by IDA for a string
        usable = ((not cur) or R.AUTO_NAME_RE.match(cur) or cur == r.old
                  or bool(has_auto and has_auto(ida_bytes.get_flags(ea))))
        if not usable and not FORCE:
            stats["conflict"] += 1
            print("CONFLICT %s: already named %r in the database, left alone" % (tag, cur))
            return
        if DRY:
            print("WOULD rename %#x %s -> %s" % (ea, cur or "(none)", r.new))
        else:
            ok = idc.set_name(ea, r.new, idc.SN_NOWARN | idc.SN_CHECK)
            if not ok:
                stats["failed"] += 1
                print("FAIL  %s: set_name refused (name in use elsewhere?)" % tag)
                return
            print("OK    %#x %s -> %s" % (ea, cur or "(none)", r.new))
        stats["renamed"] += 1

    if r.comment and not DRY:
        if r.kind == "func" and ida_funcs.get_func(ea) is not None and ida_funcs.get_func(ea).start_ea == ea:
            if not idc.get_func_cmt(ea, 1):
                idc.set_func_cmt(ea, r.comment, 1)
                stats["comments"] += 1
        elif not idc.get_cmt(ea, 1):
            idc.set_cmt(ea, r.comment, 1)
            stats["comments"] += 1


def main():
    path, key = table_path()
    print("database %s, table %s" % (key, path))
    if not os.path.exists(path):
        print("no rename table for this database")
        return
    rows, errors = R.parse_tsv(path)
    for e in errors:
        print("TABLE ERROR:", e)
    if errors:
        print("table has errors, nothing applied")
        return
    if not FORCE:
        informative = [r for r in rows if r.sig and '??' not in r.sig and len(set(R.sig_bytes(r.sig))) > 2
                       and len(R.sig_bytes(r.sig)) >= 8]
        good = sum(1 for r in informative
                   if R.sig_matches(ida_bytes.get_bytes(r.ea, len(R.sig_bytes(r.sig))) or b"", r.sig))
        if informative and good * 10 < len(informative) * 7:
            print("WRONG BUILD? only %d of %d informative signatures match this database; table refused "
                  "(CADAVER_RENAMES_FORCE=1 overrides)" % (good, len(informative)))
            return
    min_rank = R.CONF_ORDER[MIN_CONF]
    stats = dict(renamed=0, same=0, conflict=0, sig=0, failed=0, not_loaded=0, comments=0, below_conf=0)
    todo = []
    for r in sorted(rows, key=lambda r: r.ea):
        if R.CONF_ORDER[r.conf] < min_rank:
            stats["below_conf"] += 1
            continue
        todo.append(r)
    ok = [r for r in todo if FORCE or not r.sig or
          R.sig_matches(ida_bytes.get_bytes(r.ea, len(R.sig_bytes(r.sig))) or b"", r.sig)]
    make_code_rows(ok)
    split_data_items(ok)
    widen_data_items(ok)
    for r in todo:
        apply_row(r, stats)
    print("%s: %d rows; %s%s" % (key, len(rows), ", ".join("%s=%d" % kv for kv in stats.items()),
                                 "  (DRY RUN)" if DRY else ""))


main()
