r"""
Finish the jump tables of the main programs' databases (GAME.EXE of either game).
Run after apply_renames.py, which names the tables and their targets:

    .\run_ida_script.ps1 -Idb cadaver1\cad -ScriptName fix_tables.py

  * each table of near pointers becomes one word per line, shown as
    `offset <routine>`;
  * verb_operate, which IDA takes into the function in front of it
    (verb_operate_4 jumps into it), becomes a function of its own.

Tables are found by name, so the script works on both games and re-running it
changes nothing.  Words that do not lead to a named address stay numbers.
"""
import idc
import ida_auto
import ida_bytes
import ida_funcs

CODE_BASE = 0x10000


def every(count):
    return range(count)


# table name -> (number of words, indices of the words that are pointers)
TABLES = {
    "sprite_blit_mode_table": (10, every(10)),
    "blit_clear_region_table": (12, every(12)),
    "blit_copy_to_buffer_table": (12, every(12)),
    "blit_masked_to_buffer_table": (11, every(11)),
    "blit_masked_buffer_to_screen_table": (12, every(12)),
    "blit_buffer_to_screen_table": (12, every(12)),
    "blit_mask_out_table": (11, every(11)),
    "verb_handler_table": (17, every(17)),
    "arrival_step_table": (25, range(1, 24, 2)),    # mask, pointer, ..., FFFFh
    "room_zone_test_table": (5, range(1, 5)),       # zone 0 is unused
}


def make_table(name, count, pointers):
    ea = idc.get_name_ea_simple(name)
    if ea == idc.BADADDR:
        print("no %s here" % name)
        return
    ida_bytes.del_items(ea, ida_bytes.DELIT_SIMPLE, 2 * count)
    named = 0
    for i in range(count):
        item = ea + 2 * i
        ida_bytes.create_data(item, ida_bytes.FF_WORD, 2, idc.BADADDR)
        target = CODE_BASE + ida_bytes.get_wide_word(item)
        if i in pointers and idc.get_name(target):
            idc.op_plain_offset(item, 0, CODE_BASE)
            named += 1
    print("%s: %d words, %d of %d pointers named" % (name, count, named, len(pointers)))


def split_function(name):
    """Make `name` a function when it is inside the one in front of it."""
    ea = idc.get_name_ea_simple(name)
    if ea == idc.BADADDR:
        return
    f = ida_funcs.get_func(ea)
    if f is not None and f.start_ea == ea:
        return
    if f is not None and f.start_ea < ea < f.end_ea:
        ida_funcs.set_func_end(f.start_ea, ea)
    ok = ida_funcs.add_func(ea)
    print("%s: %s" % (name, "made a function" if ok else "could NOT make a function"))


split_function("verb_operate")
ida_auto.auto_wait()
for table, (count, pointers) in TABLES.items():
    make_table(table, count, pointers)
ida_auto.auto_wait()
