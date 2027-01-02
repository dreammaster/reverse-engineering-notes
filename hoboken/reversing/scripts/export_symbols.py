"""
Writes every named address of the open IDB, for the logic generator:

    idat.exe -A -S"reversing/scripts/export_symbols.py out.tsv" copy-of.idb

Columns: address, name, item size in bytes, segment start. Segments are listed first,
as lines with size -1.
"""
import ida_bytes
import idautils
import idc

out = idc.ARGV[1] if len(idc.ARGV) > 1 else 'symbols.tsv'
with open(out, 'w', newline='\n') as f:
    for ea in idautils.Segments():
        f.write('0x%x\t%s\t-1\t0x%x\n' % (ea, idc.get_segm_name(ea), ea))
    for ea, name in idautils.Names():
        f.write('0x%x\t%s\t%d\t0x%x\n' % (ea, name, ida_bytes.get_item_size(ea), idc.get_segm_start(ea)))
idc.qexit(0)
