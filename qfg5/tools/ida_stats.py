import idc, idautils, ida_funcs, ida_bytes, ida_segment, ida_auto
ida_auto.auto_wait()
funcs = list(idautils.Functions())
print("functions:", len(funcs))
for s in idautils.Segments():
    st, en = idc.get_segm_start(s), idc.get_segm_end(s)
    code = data = unk = 0
    ea = st
    while ea < en:
        f = ida_bytes.get_flags(ea)
        sz = ida_bytes.get_item_size(ea)
        if ida_bytes.is_code(f): code += sz
        elif ida_bytes.is_unknown(f): unk += sz
        else: data += sz
        ea += max(sz, 1)
    print("%-8s %08x-%08x code=%d data=%d unk=%d" % (idc.get_segm_name(st), st, en, code, data, unk))
idc.qexit(0)
