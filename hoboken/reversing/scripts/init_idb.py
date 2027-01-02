"""
First pass over a freshly loaded slh.idb (run by create_idb.sh).

IDA does not follow the RTLink call stubs (`call rtlink_thunk; jmp far target`)
well enough on its own, so most overlay code would stay undefined. This defines
every stub and its target, then looks for the remaining functions in the overlays.
Reads overlays.tsv and stubs.tsv (see layout.py) from the current directory.
"""
import csv

import ida_auto
import ida_bytes
import ida_funcs
import ida_ida
import ida_loader
import ida_name
import ida_nalt
import ida_offset
import ida_segment
import ida_segregs
import ida_ua
import idautils
import idc

log = open('init_idb.log', 'w')
TEXT = set(range(32, 127)) | {9, 10, 13}


def rows(name):
    with open(name) as f:
        return list(csv.DictReader(f, delimiter='\t'))


def ea_of(offset):
    ea = ida_loader.get_fileregion_ea(offset)
    if ea == idc.BADADDR:
        raise RuntimeError('file offset 0x%x is not loaded' % offset)
    return ea


def make_func(ea, end=idc.BADADDR):
    chunk = ida_funcs.get_fchunk(ea)
    if chunk and chunk.flags & ida_funcs.FUNC_TAIL:
        # swallowed as the tail of whatever jumps to it (its own call stub)
        owner = ida_funcs.get_func(chunk.owner)
        ida_funcs.remove_func_tail(owner, ea)
        if ida_funcs.add_func(ea):
            return True
    f = ida_funcs.get_func(ea)
    if f and f.start_ea == ea:
        return True
    if f:
        # split a function that ran into this one
        ida_funcs.set_func_end(f.start_ea, ea)
    ida_bytes.del_items(ea, ida_bytes.DELIT_SIMPLE, 1)
    if not ida_ua.create_insn(ea):
        return False
    return bool(ida_funcs.add_func(ea, end))


def set_data_segment():
    """DS is DGROUP throughout; without knowing that IDA finds no string references"""
    data = [r for r in rows('overlays.tsv') if r['segment'] == 'data'][0]
    dgroup = ida_segment.getseg(ea_of(int(data['offset'], 16)))
    for n in range(ida_segment.get_segm_qty()):
        seg = ida_segment.getnseg(n)
        ida_segregs.set_default_sreg_value(seg, idautils.procregs.ds.reg, dgroup.sel)


def dgroup_base():
    data = [r for r in rows('overlays.tsv') if r['segment'] == 'data'][0]
    start = ea_of(int(data['offset'], 16))
    return start, start + int(data['size'], 16)


def mark_strings():
    """String arguments are `mov reg, imm; push ds; push reg` (or the push of DS
    first). IDA leaves the number alone, so nothing would refer to the strings."""
    base, end = dgroup_base()
    count = 0
    for f in idautils.Functions():
        heads = list(idautils.FuncItems(f))
        for i, ea in enumerate(heads):
            if idc.print_insn_mnem(ea) != 'mov' or idc.get_operand_type(ea, 1) != idc.o_imm:
                continue
            if idc.get_operand_type(ea, 0) != idc.o_reg:
                continue
            reg = idc.print_operand(ea, 0)
            near = [(idc.print_insn_mnem(x), idc.print_operand(x, 0)) for x in heads[max(i - 1, 0):i + 4]]
            if ('push', 'ds') not in near or ('push', reg) not in near:
                continue
            target = base + idc.get_operand_value(ea, 1)
            if not base < target < end:
                continue
            # the start of a NUL terminated run of text
            if ida_bytes.get_byte(target - 1) != 0:
                continue
            n = 0
            while ida_bytes.get_byte(target + n) in TEXT:
                n += 1
            if ida_bytes.get_byte(target + n) != 0:
                continue
            ida_offset.op_plain_offset(ea, 1, base)
            if n >= 2 and not ida_bytes.is_strlit(ida_bytes.get_flags(target)):
                ida_bytes.del_items(target, ida_bytes.DELIT_SIMPLE, n + 1)
                ida_bytes.create_strlit(target, n + 1, ida_nalt.STRTYPE_C)
            idc.add_dref(ea, target, idc.dr_O)
            count += 1
    ida_auto.auto_wait()
    log.write('%d string arguments marked\n' % count)


def main():
    set_data_segment()
    ida_auto.auto_wait()
    set_data_segment()
    ida_auto.plan_and_wait(ida_ida.inf_get_min_ea(), ida_ida.inf_get_max_ea())
    stubs = rows('stubs.tsv')
    overlays = [r for r in rows('overlays.tsv') if r['segment'] != 'data']

    # IDA makes segments from the fixups, so an overlay nothing refers to by its
    # first paragraph ends up inside its neighbour
    for r in overlays:
        start = ea_of(int(r['offset'], 16))
        seg = ida_segment.getseg(start)
        if seg.start_ea != start:
            end = seg.end_ea
            ida_segment.add_segm(start >> 4, start, end, 'ovl%s' % r['segment'], 'CODE')
            ida_segment.set_segm_addressing(ida_segment.getseg(start), 0)  # 16 bit
            ida_bytes.del_items(start, ida_bytes.DELIT_SIMPLE, end - start)
            ida_auto.plan_and_wait(start, end)
    ida_funcs.plan_to_apply_idasgn('mv16rdos')  # Microsoft C runtime
    ida_auto.auto_wait()

    failed = []
    # the targets come first: a stub defined before its target swallows it as a tail
    for r in stubs:
        target = ea_of(int(r['target'], 16))
        if not make_func(target):
            failed.append(('target', target))
    ida_auto.auto_wait()

    for r in stubs:
        stub = ea_of(int(r['stub'], 16))
        f = ida_funcs.get_func(stub)
        if f and f.start_ea != stub:
            ida_funcs.set_func_end(f.start_ea, stub)
        ida_bytes.del_items(stub, ida_bytes.DELIT_SIMPLE, 10)
        ida_ua.create_insn(stub)
        ida_ua.create_insn(stub + 5)
        if not ida_funcs.add_func(stub, stub + 10) and not ida_funcs.get_func(stub):
            failed.append(('stub', stub))
    for x in idautils.XrefsFrom(ea_of(int(stubs[0]['stub'], 16))):
        if x.type in (idc.fl_CF, idc.fl_CN):
            ida_name.set_name(x.to, 'rtlink_thunk', ida_name.SN_NOWARN)
    ida_auto.auto_wait()
    # anything a stub still holds as its tail gets one more try
    failed = [(what, ea) for what, ea in failed if what != 'target' or not make_func(ea)]
    ida_auto.auto_wait()

    # Functions only reached through data, or not at all: standard prologue
    # right after a return or padding
    added = 0
    for r in overlays:
        start = ea_of(int(r['offset'], 16))
        end = start + int(r['size'], 16)
        ea = start
        while ea < end - 3:
            if (ida_bytes.get_bytes(ea, 3) == b'\x55\x8b\xec' and not ida_funcs.get_func(ea)
                    and ida_bytes.get_byte(ea - 1) in (0x90, 0xCB)):
                if make_func(ea):
                    added += 1
                    ida_auto.auto_wait()
            ea += 1
    ida_auto.auto_wait()

    for r in stubs:
        stub = ea_of(int(r['stub'], 16))
        target = ea_of(int(r['target'], 16))
        name = ida_name.get_name(target)
        if not name:
            name = 'loc_%X' % target
        ida_name.set_name(stub, 'thunk_' + name, ida_name.SN_NOWARN | ida_name.SN_FORCE)
        if int(r['overlay']):
            ida_funcs.set_func_cmt(ida_funcs.get_func(target) or ida_funcs.get_func(stub),
                                   'overlay segment %s:%s' % (r['overlay'], r['offset_in_segment']), True)

    # a stub is its two instructions; give back any code IDA hung on it as a tail
    for r in stubs:
        stub = ea_of(int(r['stub'], 16))
        f = ida_funcs.get_func(stub)
        tails = []
        it = ida_funcs.func_tail_iterator_t(f)
        ok = it.first()
        while ok:
            tails.append(it.chunk().start_ea)
            ok = it.next()
        for ea in tails:
            ida_funcs.remove_func_tail(f, ea)
        if tails:
            owner = ida_funcs.get_func(ea_of(int(r['target'], 16)))
            ida_funcs.reanalyze_function(owner)
            ida_auto.auto_wait()

    for r in overlays:
        start = ea_of(int(r['offset'], 16))
        seg = ida_segment.getseg(start)
        if seg.start_ea != start:
            log.write('overlay %s at 0x%x is inside segment 0x%x\n' % (r['segment'], start, seg.start_ea))

    mark_strings()

    funcs = list(idautils.Functions())
    ovl_start = ea_of(int(overlays[0]['offset'], 16))
    log.write('%d stubs, %d extra functions found by prologue\n' % (len(stubs), added))
    log.write('%d functions (%d at or above the first overlay, 0x%x), %d library\n' % (
        len(funcs), sum(1 for f in funcs if f >= ovl_start), ovl_start,
        sum(1 for f in funcs if ida_funcs.get_func(f).flags & ida_funcs.FUNC_LIB)))
    for what, ea in failed:
        log.write('could not define %s at 0x%x\n' % (what, ea))
    log.close()


main()
idc.save_database(idc.get_idb_path(), 0)
idc.qexit(0)
