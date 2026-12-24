"""How the arrays among the saved variables are declared; used by gen_tables.py and gen_names.py."""

# regions that aren't a single number: name in C++, type of an element, dimensions, elements as numbers (size, count)
ARRAYS = {
    "party_list": ("partyList", "PartyMember", "[5]", 4, 10),
    "dialog_node_flags": ("dialogNodeFlags", "uint8", "[1147]", 1, 1147),
    "dialog_item_flags": ("dialogItemFlags", "uint8", "[919]", 1, 919),
    "dialog_menu_flags": ("dialogMenuFlags", "uint8", "[160]", 1, 160),
    "verb_menu_pool": ("verbMenuPool", "int32", "[489]", 4, 489),
    "spells_known": ("spellsKnown", "uint8", "[17]", 1, 17),
    "start_room?": ("lightSource", "int16", "", 2, 1),       # what gives light in the room; not a room at all
    "var_8464c": ("runesKnown", "uint8", "[33]", 1, 33),
    "map_place0_shown": ("mapPlacesShown", "uint8", "[8]", 1, 8),
    "maze_visited": ("mazeVisited", "int32", "[10]", 4, 10),
    "maze_map": ("mazeMap", "int32", "[10][10]", 4, 100),
    "book_pages_read": ("bookPagesRead", "int32", "[3][3]", 4, 9),
}
