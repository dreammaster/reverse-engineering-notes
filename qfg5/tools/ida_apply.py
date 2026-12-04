"""IDAPython: apply annotations/*.tsv to the open database and export asm/idc.

Run headless through tools/ida.py (env QFG5_ROOT = qfg5 directory).

Annotation files are tab separated, '#' starts a comment line:
    ADDR <tab> NAME <tab> [C declaration or '-'] <tab> [comment]
ADDR is a hex virtual address.  NAME of '-' leaves the name alone.  The
declaration (e.g. 'int __cdecl foo(int a, char *b)') is applied with
set_type.  A '@data' prefix on NAME is not needed: any address works.
Lines of the form  'struct <tab> <C declaration text>'  define types.
"""
import os, glob, idc, idaapi, idautils, ida_auto, ida_name, ida_typeinf, ida_loader, ida_bytes, ida_funcs

ROOT = os.environ["QFG5_ROOT"]
ida_auto.auto_wait()

def log(msg):
    print("[qfg5] " + msg)

def parse_decl(text):
    til = ida_typeinf.get_idati()
    return ida_typeinf.parse_decl(til, text if text.endswith(";") else text + ";", ida_typeinf.PT_SIL)

def apply_all():
    n_ok = n_bad = 0
    files = sorted(glob.glob(os.path.join(ROOT, "annotations", "*.tsv")))
    # pass 1: type definitions
    for fn in files:
        for line in open(fn, encoding="utf-8"):
            line = line.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            cols = line.split("\t")
            if cols[0] == "struct":
                r = idc.parse_decls(cols[1], idc.PT_SILENT)
                if r:
                    log("type parse failed (%d errors): %s" % (r, cols[1][:60])); n_bad += 1
    # pass 2: names, types, comments
    for fn in files:
        for line in open(fn, encoding="utf-8"):
            line = line.rstrip("\n")
            if not line.strip() or line.lstrip().startswith("#"):
                continue
            cols = line.split("\t") + [""] * 4
            if cols[0] == "struct":
                continue
            try:
                ea = int(cols[0], 16)
            except ValueError:
                log("bad address: %r" % cols[0]); n_bad += 1; continue
            name, decl, cmt = cols[1].strip(), cols[2].strip(), cols[3].strip()
            if name and name != "-":
                if not idc.set_name(ea, name, idc.SN_CHECK | idc.SN_NOWARN):
                    cur = idc.get_name(ea)
                    if cur != name:
                        log("rename failed %08x -> %s (is %s)" % (ea, name, cur)); n_bad += 1; continue
            if decl and decl != "-":
                if not idc.SetType(ea, decl if decl.endswith(";") else decl + ";"):
                    log("set_type failed %08x: %s" % (ea, decl)); n_bad += 1; continue
            if cmt:
                if ida_funcs.get_func(ea) and ida_funcs.get_func(ea).start_ea == ea:
                    idc.set_func_cmt(ea, cmt, 0)
                else:
                    idc.set_cmt(ea, cmt, 0)
            n_ok += 1
    log("applied %d annotations, %d problems" % (n_ok, n_bad))

def unhide():
    """Collapsed ('hidden') functions are written to the .asm as a one-line placeholder; expand them all."""
    n = 0
    for fea in idautils.Functions():
        f = ida_funcs.get_func(fea)
        if f and (f.flags & ida_funcs.FUNC_HIDDEN):
            f.flags &= ~ida_funcs.FUNC_HIDDEN
            ida_funcs.update_func(f)
            n += 1
    r = ida_bytes.get_next_hidden_range(0)
    while r:
        start = r.start_ea
        ida_bytes.del_hidden_range(start)
        n += 1
        r = ida_bytes.get_next_hidden_range(start)
    log("unhid %d collapsed functions/ranges" % n)

def export():
    out = os.path.join(ROOT, "ida")
    ida_auto.auto_wait()
    unhide()
    for ext, kind in (("idc", ida_loader.OFILE_IDC), ("asm", ida_loader.OFILE_ASM)):
        p = os.path.join(out, "QfG5." + ext)
        f = idc.gen_file(kind, p, 0, idaapi.BADADDR, 0)
        log("wrote %s (%s)" % (p, f))

apply_all()
if os.environ.get("QFG5_EXPORT", "1") == "1":
    export()
ida_loader.save_database(ida_loader.get_path(ida_loader.PATH_TYPE_IDB), 0)
idc.qexit(0)
