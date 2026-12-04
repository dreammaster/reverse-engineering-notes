"""
Resolution of the RTLink "polymorphic slots" of Gateway (gatemain.idb lines commented `rtlink_decode: polymorphic slot`).

The overlay segments of the program (the RTLinkSeg records that rtlink_thunk's overlay manager works with, 18 bytes each at 2CF4:0C1F of the flattened
image) are loaded one at a time into the overlay area at paragraph 0x4A56.  Some overlays (the "parents") stay while other overlays (their "children") are
loaded behind them at the paragraph named by the record.  Code of an overlay calls routines of its parent through far calls to 4A56:xxxx, where xxxx is the
offset in the parent (or, past its end, in the child itself).  The flattening tool cannot tell which overlay these calls mean, and linked them to whatever
the flat image holds at 0x4A560+xxxx, which is not the code the original runs.

The flat image has the overlay segments one after the other in the order of the records, from paragraph 0x5C0B.  So a call site is resolved by finding the
record that contains it, and the target is the same offset in the loaded layout of that record: parent base + offset, or the record's own base for the part
that lies behind the parent.

Records: (load paragraph, parent record or 0xFFFF, size in paragraphs); the first nine load into other areas (below 0x4A56) and have no slots.
"""

FIRST_PARAGRAPH = 0x5C0B
AREA = 0x4A56

RECORDS = [(0x43DF, 0xFFFF, 0x348), (0x43DF, 0xFFFF, 0x343), (0x43DF, 0xFFFF, 0x1B1), (0x43DF, 0xFFFF, 0x1C3), (0x43DF, 0xFFFF, 0x1AC),
           (0x4727, 0xFFFF, 0x30A), (0x4727, 0xFFFF, 0x2EF), (0x4727, 0xFFFF, 0x32F), (0x4727, 0xFFFF, 0x10A),
           (0x4A56, 0xFFFF, 0x1F9), (0x4A56, 0xFFFF, 0x1CD), (0x4A56, 0xFFFF, 0xD9), (0x4A56, 0xFFFF, 0xF),
           (0x4A65, 0xC, 0xB6), (0x4A65, 0xC, 0x10B), (0x4A65, 0xC, 0x26B), (0x4A65, 0xC, 0x304), (0x4A65, 0xC, 0x323),
           (0x4A56, 0xFFFF, 0x21),
           (0x4A77, 0x12, 0x233), (0x4A77, 0x12, 0x288), (0x4A77, 0x12, 0x187), (0x4A77, 0x12, 0x189), (0x4A77, 0x12, 0x151), (0x4A77, 0x12, 0x23D), (0x4A77, 0x12, 0x122),
           (0x4A56, 0xFFFF, 0x274), (0x4A56, 0xFFFF, 0x247), (0x4A56, 0xFFFF, 0x19A), (0x4A56, 0xFFFF, 0x9D), (0x4A56, 0xFFFF, 0x128), (0x4A56, 0xFFFF, 0x1AD),
           (0x4A56, 0xFFFF, 0x1E9), (0x4A56, 0xFFFF, 0x25F), (0x4A56, 0xFFFF, 0x34E), (0x4A56, 0xFFFF, 0x32F), (0x4A56, 0xFFFF, 0x188), (0x4A56, 0xFFFF, 0x49),
           (0x4A9F, 0x25, 0x296), (0x4A9F, 0x25, 0x24D),
           (0x4A56, 0xFFFF, 0x194), (0x4A56, 0xFFFF, 0xBF), (0x4A56, 0xFFFF, 0x290), (0x4A56, 0xFFFF, 0x114), (0x4A56, 0xFFFF, 0x18E), (0x4A56, 0xFFFF, 0x114),
           (0x4A56, 0xFFFF, 0x227), (0x4A56, 0xFFFF, 0x1B9), (0x4A56, 0xFFFF, 0x1F7), (0x4A56, 0xFFFF, 0x1F6), (0x4A56, 0xFFFF, 0x163), (0x4A56, 0xFFFF, 0x2F6),
           (0x4A56, 0xFFFF, 0xB5), (0x4A56, 0xFFFF, 0x224), (0x4A56, 0xFFFF, 0x185), (0x4A56, 0xFFFF, 0x269), (0x4A56, 0xFFFF, 0x275), (0x4A56, 0xFFFF, 0x132)]

_BASES = []
_pos = FIRST_PARAGRAPH
for _mem, _par, _size in RECORDS:
    _BASES.append(_pos)
    _pos += _size

# the names of the calls the disassembly gives them -> the linear address the flattening tool linked them to (4A56:0 + offset in the overlay area)
SLOTS = {"loc_4A55D_3": 0x4A560, "loc_4A584_2": 0x4A586, "sub_4A722": 0x4A722, "sub_4A794": 0x4A794, "loc_4A7BA": 0x4A7BA}


def record_of(linear):
    for i, (mem, par, size) in enumerate(RECORDS):
        if _BASES[i] * 16 <= linear < (_BASES[i] + size) * 16:
            return i
    return None


def resolve(site_linear, slot_name):
    """Linear address of the routine that a slot call at site_linear reaches, or None (the site is outside of the overlays, or the record has no area)."""
    i = record_of(site_linear)
    if i is None:
        return None
    mem, par, size = RECORDS[i]
    if mem < AREA:
        return None
    ea = SLOTS[slot_name]
    if par == 0xFFFF or mem == AREA:
        return _BASES[i] * 16 + (ea - AREA * 16)
    if ea < mem * 16:
        return _BASES[par] * 16 + (ea - AREA * 16)
    return _BASES[i] * 16 + (ea - mem * 16)
