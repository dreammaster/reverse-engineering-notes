"""
The names that gen_logic.py uses in C++: objects, verbs, attributes, variables and functions of the original.

    python src/tools/gen_names.py       # from dgate/; writes dgate/tables/names.h
"""
import collections
import csv
import re
import sys

sys.dont_write_bytecode = True

# original function: (name in class Logic, kinds of its arguments)
# o object, v verb, a attribute, n number, p picture, f form of a name, s text, b yes/no; * = any number of texts
FUNCTIONS = {
    # state
    "object_parent_is": ("_w.isIn", "oo"), "object_parent_slot_is": ("_w.isIn", "oon"), "object_move": ("_w.move", "oon"), "object_has_attr": ("_w.hasAttr", "oa"),
    "object_set_attr": ("_w.setAttr", "oa"), "object_clear_attr": ("_w.clearAttr", "oa"), "object_is_inside": ("_w.isInside", "oo"),
    "object_get_location": ("_w.location", "o"), "object_set_location": ("_w.setLocation", "oo"), "object_get_slot": ("_w.slot", "o"),
    "object_get_list_head": ("_w.first", "on"), "object_set_list_head": ("_w.setFirst", "ono"), "object_get_next_sibling": ("_w.next", "o"),
    "object_set_next_sibling": ("_w.setNext", "oo"), "object_get_points": ("_w.points", "o"), "object_set_points": ("_w.setPoints", "on"),
    "object_get_default_verb": ("_w.defaultVerb", "o"), "object_set_default_verb": ("_w.setDefaultVerb", "ov"), "object_set_icon": ("_w.setIcon", "op"),
    "object_check_capacity": ("_w.checkFit", "oon"), "object_contents_visible": ("_w.contentsVisible", "on"),
    "object_contents_reachable": ("_w.contentsReachable", "on"),
    "verb_menu_add": ("_w.addVerb", "ov"), "verb_menu_remove": ("_w.removeVerb", "ov"), "verb_menu_clear": ("_w.clearVerbs", "o"),
    "event_set": ("setEvent", "nn"), "event_remove": ("removeEvent", "n"), "event_pending": ("_s.eventPending", "n"), "event_time_left": ("turnsLeft", "n"),
    "dialog_set_flag": ("setDialogFlag", "nnb"), "dialog_flag_is_set": ("dialogFlag", "nn"),
    "party_add?": ("joinParty", "o"), "party_remove?": ("leaveParty", "o"), "party_contains?": ("inParty", "o"), "learn_spell": ("learnSpell", "v"),
    "add_score": ("addScore", "nbb"), "object_type": ("_w.type", "o"),
    "sub_608E4": ("_stage.black", ""), "push_mouse": ("_stage.hidePointer", ""), "pop_mouse": ("_stage.showPointer", ""), "set_timeout": ("_stage.setTimeout", "n"),
    "sub_10872": ("playAsDog", "b"), "sub_1B4B6": ("countContents", "on"), "sub_591E9": ("spellPage", "nn"), "sub_4FC91": ("shipLampLit", ""),
    # commands
    "run_command": ("run", "voo"), "post_command": ("postCommand", "voo"), "go_to_room": ("goToRoom", "o"), "go_direction": ("goDirection", "n"),
    "move_to_player": ("take", "o"), "call_object_handler": ("callObject", "on"), "advance_time?": ("advanceTime", "nn"), "game_over": ("gameOver", ""),
    "update_room_light": ("updateLight", "b"), "describe_contents?": ("describeContents", "obb"), "sub_162CA": ("listContents", "on"),
    "verbdef_07_Look": ("verbLook", ""), "play_scene?": ("converse", "np"), "rand_": ("_random.next", ""), "sub_1E3A0": ("numberInWords", "n"),
    "sub_4B5BE": ("printBottleOwner", "o"),
    # text
    "wprintf": ("print", "*"), "wputchar": ("printChar", "n"), "show_text_window": ("showWindow", "s"),
    # stage: pictures, sound, input
    "disable_hidden_overlays?": ("_stage.hideOverlays", "hn"), "setup_pic_regions?": ("_stage.drawOverlays", "hn"), "make_sound": ("_stage.playSound", "nnh"),
    "unload_pics": ("_stage.unloadPictures", ""), "stop_animation": ("_stage.stopAnimations", ""), "wait_for_input": ("_stage.waitForInput", "n"),
    "redraw_screen?": ("_stage.redraw", "n"), "select_pic_window": ("_stage.selectPictureWindow", "n"), "load_pic_sequence?": ("_stage.loadAnimation", "pnnn"),
    "stop_sound": ("_stage.stopSound", "n"), "set_animation_callback?": ("_stage.setAnimationCallback", "nh"), "sub_61500": ("_stage.showPictures", "npn"),
    "set_room_music": ("startRoomMusic", "o"), "sub_5F878": ("_stage.playMusic", "nn"), "sub_61C80": ("_stage.removeAnimation", "n"),
    "sub_61934": ("_stage.startAnimation", "n"), "sub_61958": ("_stage.pauseAnimation", "n"), "sub_619AC": ("_stage.startAnimations", ""),
    "sub_615DC": ("_stage.showFrame", "pnn"), "sub_15775": ("_stage.clearHighlights", ""), "sub_156F8": ("_stage.highlight", "h"),
    "sound_is_playing": ("_stage.isSoundPlaying", "n"), "fade_in_sound": ("_stage.fadeInSound", "n"), "fade_out_palette?": ("_stage.fadeOutSound", "n"),
    "run_animation_or_wait?": ("_stage.animate", "n"), "run_animation_until_input": ("_stage.animateUntilInput", "n"), "sub_109CF": ("_stage.drawParty", "nn"),
    "sub_68A64": ("_stage.busyPointer", ""), "sub_5FCB8": ("_stage.onSoundEnd", "h"), "update_music_volume": ("_stage.setMusicVolume", "nn"),
    "make_voice?": ("_stage.loadVoice", "nn"), "mouse_wait": ("_stage.waitForRelease", ""), "sub_105CE": ("_stage.showCommand", "nvoooo"),
    "sub_11109": ("_stage.drawRoom", ""), "sub_27F47": ("_stage.nextFrame010", ""), "sub_28080": ("_stage.animateDwarf", ""),
    "sub_3F71A": ("_stage.drawWorker", "n"), "sub_68B5C": ("_stage.quit", ""),
    # special screens
    "sub_5A502": ("_stage.readBook", "nn"), "sub_5CCAD": ("_stage.choosePlace", "nnn"), "sub_53B55": ("_stage.playCutscene", "hnh"),
    "sub_58AD4": ("_stage.pipePuzzle", ""), "sub_294E5": ("_stage.valvePuzzle", ""), "sub_56284": ("_stage.clockPuzzle", ""),
    "sub_5B340": ("_stage.boardPuzzle", ""), "sub_5BEDD": ("_stage.focusPuzzle", "n"), "sub_31DEB": ("pressHand", "o"),
    "sub_5034E": ("_stage.shipLeaves", "n"), "sub_5DA5F": ("_stage.nexusVideo", ""), "sub_5DB1F": ("_stage.ending", ""), "sub_5101E": ("_stage.gatewayVideo", ""),
    "sub_27425": ("figurinesLit", ""), "sub_2ED29": ("wineLeft", ""), "sub_3F705": ("workerNotInParty", ""), "sub_40414": ("snakeFree", ""),
    "sub_496AE": ("bottleFull", ""), "sub_50147": ("opposite", "n"), "sub_52D14": ("mazeCellDone", ""), "sub_52D31": ("mazeWays", ""),
}
BOOLEANS = {"object_parent_is", "object_parent_slot_is", "object_has_attr", "object_is_inside", "object_contents_visible", "object_contents_reachable",
            "event_pending", "dialog_flag_is_set", "party_contains?", "sound_is_playing", "sub_4FC91", "sub_27425", "sub_2ED29", "sub_3F705", "sub_40414",
            "sub_496AE", "sub_4FC91"}
PHASES = {1: "RoomBefore", 2: "ActorBefore", 3: "HolderOfIndirect", 4: "Indirect", 5: "HolderOfDirect", 6: "Direct", 7: "After", 8: "Look",
          9: "FirstVisit", 0x0A: "Visit", 0x0B: "VisitVerbose", 0x0C: "VisitBrief", 0x0D: "Entered", 0x0E: "Described", 0x0F: "Leaving", 0x16: "DrawRoom",
          0x17: "Redrawn", 0x18: "HideRoom", 0x19: "ShowRoom", 0x1A: "Followed", 0x1B: "Turn", 0x1D: "OfferedDirect", 0x1E: "OfferedIndirect"}
ATTRIBUTES = ["MassNoun", "ProperName", "Plural", "TakesAn", "MagicTarget", "Own", "Mentioned", "Done", "TakeOffered", "Animate", "Surface", "Light", "Portable",
              "Transparent", "Open", "CanOpen", "Vehicle", "Container", "Landing", "CannotOpen", "Female", "CanTalk"]
# variables that aren't in savegames
VARIABLES = {"current_verb": "_verb", "current_dobj": "_dobj", "current_iobj": "_iobj", "exit_direction": "_direction", "actor": "kPlayer", "player_obj": "kPlayer",
             "player_body?": "kPlayer", "dobj_type": "_w.type(_dobj)"}


# small tables: (name in logic/data.h, what to add to the index, text?)
ENTRIES = {0x9417A: ("kContinentNames", 0, True), 0x943C2: ("kContinentNames", 0, True), 0x946EA: ("kHouseLockMoves", 0, False),
           0x946F6: ("kTowerLockMoves", 0, False), 0x95050: ("kRhymeTitles", 0, True), 0x95054: ("kRhymeTitles", 1, True), 0x95B4F: ("kOrdinals", 0, True),
           0x95B53: ("kOrdinals", 1, True), 0x95FEF: ("kOrdinals", 0, True), 0x95FF3: ("kOrdinals", 1, True), 0x96037: ("kOrdinals", 1, True),
           0x961B5: ("kDogGrowls", 0, False), 0x967C4: ("kPoisonMessages", 0, False), 0x967DC: ("kEdmundPoisonMessages", 0, False),
           0x967F0: ("kDogMealMessages", 0, False), 0x96CF4: ("kStormNames", 0, True), 0x97615: ("kPursuitMessages", 0, False)}
# variables that aren't in savegames, mostly "the animation of this room is loaded": {address: (type, name, comment)}
SCENE = {
    0x83E28: ("int32", "noAnimations", "a setting (unconfirmed)"),
    0x83E38: ("int32", "roomHidden", "something else is where the room picture goes (unconfirmed)"),
    0x83E5C: ("int32", "partyChanged", ""),
    0x84686: ("int32", "boardHints", "of the puzzle in the cave"),
    0x8468A: ("int32", "boardTries", ""),
    0x846C7: ("uint8", "noRoomText", "the next room is entered without describing it"),
    0x91718: ("uint8", "dialogRedrawRoom", ""),
    0x937DC: ("int32", "steamLoaded", "Valve Room (unconfirmed)"),
    0x937E0: ("uint8", "pipeJustFixed", ""),
    0x937E1: ("uint8", "valveTurned", "set by the animation"),
    0x937E2: ("uint8", "valveSteam", "(unconfirmed)"),
    0x93A04: ("uint8", "dockAlarmLoaded", ""),
    0x93A12: ("int32", "jarresRoomLoaded", ""),
    0x93B36: ("int32", "controlRoomLoaded", ""),
    0x93BCA: ("int32", "limbecksStudyLoaded", ""),
    0x93E4F: ("int32", "galleyLoaded", ""),
    0x9400A: ("uint8", "cellLoaded", ""),
    0x9417D: ("uint8", "treasureRoomLoaded", ""),
    0x944D6: ("int32", "plazaLoaded", ""),
    0x94636: ("int32", "tavernLoaded", ""),
    0x94727: ("uint8", "event10Running", ""),
    0x9480D: ("int32", "kitchenLoaded", ""),
    0x949D9: ("int32", "campsiteLoaded", ""),
    0x94CFA: ("int32", "groveLoaded", ""),
    0x95078: ("uint8", "nurseryLoaded", ""),
    0x951D7: ("int32", "fieldLoaded", ""),
    0x951DB: ("int32", "caveLoaded", ""),
    0x9607B: ("int32", "clockTarget", "mark at which event 19 starts"),
    0x966D3: ("uint8", "dogDropsThings", ""),
    0x9680A: ("uint8", "outsideCityLoaded", ""),
    0x96A45: ("uint8", "pathSpellCast", "(unconfirmed)"),
    0x96A46: ("int32", "pathSpell", "verb id (unconfirmed)"),
    0x96B8E: ("int16", "vortexSound", "the storm that can be heard"),
    0x96D10: ("uint8", "dragonCaveLoaded", ""),
    0x96E1D: ("uint8", "northVinesLoaded", ""),
    0x96E1E: ("uint8", "southVinesLoaded", ""),
    0x9722D: ("int32", "gatewayLoaded", ""),
    0x97285: ("int32", "xarsRoomLoaded", ""),
    0x97548: ("uint8", "colossusRoomFlag", "only set (unconfirmed)"),
    0x97628: ("int16", "redrawAfterCutscene", ""),
    0x98830: ("int16", "bookFlag", "(unconfirmed)"),
    0x9E7E8: ("int32", "limbeckFrame", "animation in Limbeck's Study"),
    0x9E7EC: ("int32", "limbeckSlot", ""),
    0x9E7F0: ("int32", "steamSlot", ""),
    0x9E7F4: ("int32", "limbeckWait", ""),
    0x9E7FC: ("int32", "valveSlot", ""),
    0x9E804: ("int32", "galleySlot", ""),
    0x9E808: ("int32", "plazaSlot", ""),
    0x9E80C: ("uint8", "amuletWasTaken", ""),
    0x9E80D: ("uint8", "plazaRobberyDone", "set by the animation"),
    0x9E80E: ("uint8", "plazaRoundDone", "set by the animation"),
    0x9E810: ("int32", "streetRatSlot", "also used for the kitchen"),
    0x9E814: ("int32", "xarSlot", ""),
    0x9E818: ("int32", "xarFrame", ""),
}


def table(name):
    with open("reversing/analysis/" + name, encoding="utf-8") as f:
        return list(csv.DictReader(f, delimiter="\t", quoting=csv.QUOTE_NONE))


def identifiers(rows):
    """{id: Name}; names that occur more than once get the id"""
    out = {}
    for i, name in rows:
        out[i] = "".join(w[0].upper() + w[1:] for w in re.findall(r"[A-Za-z0-9]+", name.replace("'", ""))) or "Object"
        if out[i][0].isdigit():
            out[i] = "The" + out[i]
    count = collections.Counter(n.lower() for n in out.values())
    return {i: n if count[n.lower()] == 1 and n not in ("Object", "None") else "%s%d" % (n, i) for i, n in out.items()}


def objects():
    return identifiers((int(r["id"]), r["name"]) for r in table("objects.tsv"))


def verbs():
    rows = {int(r["verb"]): r for r in table("verbs.tsv") if r["name"]}
    rows[17] = {"name": "Go", "preposition": ""}          # the object is a direction
    out, taken = [], set()
    for i, r in sorted(rows.items()):
        name = re.sub("^(Cast .*) on$", r"\1", r["name"])
        if name in taken:
            name += " " + (r["preposition"] or str(i))
        taken.add(name)
        out.append((i, name))
    return identifiers(out)


def camel(name):
    return re.sub(r"_(\w)", lambda m: m.group(1).upper(), name.rstrip("?"))


class Names:
    def __init__(self, game):
        self.g = game
        self.objects, self.verbs = objects(), verbs()
        self.attributes = {i + 1: "kAttr" + n for i, n in enumerate(ATTRIBUTES)}
        self.phases = {i: "Phase::" + PHASES[i] if i in PHASES else hex(i) for i in range(0x21)}
        self.functions = FUNCTIONS
        self.booleans = BOOLEANS
        self.texts_seen = set()
        self.saved = {}
        self.regions = []
        self.labels = {}
        with open("Dgate.asm", encoding="utf-8", errors="replace") as f:
            for line in f:
                m = re.match(r"(a[A-Z]\w*)\s+db ([\"'].*)", line)
                if m:
                    text = b""
                    for q, n in re.findall(r"""("[^"]*"|'[^']*')|\b([0-9A-F]+h?)\b""", m[2].split(" ; ")[0]):
                        c = q[1:-1].encode("cp437") if q else bytes([int(n[:-1], 16) if n[-1] == "h" else int(n)])
                        text += c
                        if c == b"\0":
                            break
                    self.labels[m[1]] = text
        self.data = bytes(game.img.bytes(0x80000, 0x3000))
        from gen_arrays import ARRAYS
        for r in table("save_regions.tsv"):
            a, n = int(r["address"], 16), int(r["bytes"])
            name = game.listing.name.get(a, "var_%x" % a)
            self.regions.append((a, n, ARRAYS.get(name) or (camel(name), "", "", n, 1)))

    def form(self, f):
        names = {1: "Name", 2: "The", 3: "A", 4: "Subject", 5: "Possessive", 6: "Object", 7: "Reflexive"}
        out = [names[f & 7]] if f & 7 else []
        out += [n for b, n in ((0x10, "Capital"), (0x20, "Period"), (0x40, "Verb"), (0x80, "Bit7")) if f & b]
        return " | ".join("k" + x for x in out) or "0"

    def string(self, a):
        b = b""
        while not b.endswith(b"\0") and len(b) < 300:
            b += bytes([self.g.img.u8(a + len(b))])
        return b[:-1].decode("cp437")

    def label(self, name):
        """address of a string that the listing names without telling where it is"""
        t = self.labels.get(name)
        if t and t.endswith(b"\0"):
            i = self.data.find(b"\0" + t)
            if i >= 0:
                return 0x80001 + i
        return self.g.listing.address_of(name)

    def is_text(self, a):
        if a < 0x80000 or a > 0x83000:
            return False
        return all(0x20 <= ord(c) < 0x7F or c in "\n\t\v" for c in self.string(a))

    def text(self, a):
        if isinstance(a, tuple):
            raise ValueError
        s = self.string(a) if self.is_text(a) else None
        if s is not None and not re.search("[A-Za-z]", s):
            return '"%s"' % s.replace("\n", "\\n").replace("\v", "\\v").replace("\t", "\\t")
        return "text(0x%X%s)" % (a, " /* %s */" % s.strip() if s and len(s.split()) <= 2 else "")

    def variable(self, a, size):
        name = self.g.listing.name.get(a)
        if name in VARIABLES:
            return VARIABLES[name]
        for start, n, (cname, ctype, dims, esize, count) in self.regions:
            if start <= a < start + n:
                i = (a - start) // esize
                if ctype == "PartyMember":
                    return "_v.partyList[%d].%s" % (i // 2, ("picture", "object")[i % 2])
                if not dims:
                    return "_v." + cname
                ds = list(map(int, re.findall(r"\d+", dims)))
                return "_v." + cname + ("[%d]" % i if len(ds) == 1 else "[%d][%d]" % divmod(i, ds[1]))
        if a in SCENE:
            return "_x." + SCENE[a][1]
        return "_x." + (camel(name) if name else "var%X" % a)

    def temp_name(self, v):
        if v[0] == "m":
            n = self.variable(v[1], v[2]).split(".")[-1].strip("_)")
            n = re.sub(r"\W+", "", n)
            return "old" + n[0].upper() + n[1:]
        if v[0] == "call":
            return {"rand_": "roll", "run_command": "done", "load_pic_sequence?": "slot", "object_get_location": "place", "object_get_next_sibling": "next",
                    "object_get_list_head": "first", "print_obj": "words", "object_has_attr": "had", "object_parent_is": "wasThere",
                    "event_pending": "pending"}.get(v[1], "result")
        return "value"


def scene_vars():
    """logic/scenevars.h; the values at the start come from the program"""
    sys.path.insert(0, "reversing/scripts")
    from le_image import LEImage
    img = LEImage("Dgate.LE")
    out = ["/* Generated by tools/gen_names.py. Do not edit. */", "#ifndef DGATE_LOGIC_SCENEVARS_H", "#define DGATE_LOGIC_SCENEVARS_H", "",
           '#include "common/types.h"', "", "namespace DGate {", "",
           "/** Variables of the rooms that aren't in savegames. V(address in the original, type, name, value at the start) */",
           "#define DGATE_SCENE_VARS(V) \\"]
    rows = []
    for a, (t, n, c) in sorted(SCENE.items()):
        size = {"uint8": 1, "int16": 2, "int32": 4}[t]
        start = int.from_bytes(img.bytes(a, size), "little", signed=t[0] == "i") if a < 0x9A000 else 0
        rows.append("\tV(0x%X, %s, %s, %d)%s" % (a, t, n, start, " /* %s */" % c if c else ""))
    out += [" \\\n".join(rows), "", "struct SceneVars {", "#define DGATE_MEMBER(address, type, name, start) type name = start;",
            "\tDGATE_SCENE_VARS(DGATE_MEMBER)", "#undef DGATE_MEMBER",
            "\tint32 figurineUsed[16] = {};                  // Control Room: animations that have been chosen",
            "\tint32 figurineSlot[2] = {}, figurineAnimation[2] = {};", "};", "", "} // namespace DGate", "", "#endif", ""]
    with open("src/dgate/logic/scenevars.h", "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))


def main():
    scene_vars()

    def enum(name, rows, comment):
        lines, line = [], "\t"
        for i, n in rows:
            item = "%s = %d, " % (n, i)
            if len(line) + len(item) > 150:
                lines.append(line.rstrip())
                line = "\t"
            line += item
        lines.append(line.rstrip().rstrip(","))
        return "/** %s */\nnamespace %s {\nenum {\n%s\n};\n}\n\n" % (comment, name, "\n".join(lines))
    with open("src/dgate/tables/names.h", "w", encoding="utf-8", newline="\n") as f:
        f.write("/* Generated by tools/gen_names.py. Do not edit. */\n#ifndef DGATE_TABLES_NAMES_H\n#define DGATE_TABLES_NAMES_H\n\nnamespace DGate {\n\n")
        f.write(enum("Obj", [(0, "None")] + sorted(objects().items()), "The objects, rooms included. A number at the end is the id, where a name occurs more than once."))
        f.write(enum("Verb", [(0, "None")] + sorted(verbs().items()), "The verbs; each spell is one."))
        f.write(enum("Phase", sorted(PHASES.items()), "What an object's function is called for: see reversing/analysis/object_model.md."))
        f.write("} // namespace DGate\n\n#endif\n")


if __name__ == "__main__":
    main()
