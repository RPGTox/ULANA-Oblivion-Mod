"""Writes ULANA.esp:

- the four lesser powers the player casts to talk to ULANA (the mod gives them to the player). Each casts Restore
  Fatigue 1 point for 1 second on self: a harmless effect the plugin sees appear on the player, then it runs the
  power's command;
- the quest ULANAEvents, whose script only declares the variables other mods set to send ULANA an event (the
  plugin reads them; the script has no block and runs nothing);
- the package ULANAFollowPlayer, which the Follow action gives a character (follow the player, any time);
- two dialogue topics, "Let's talk." (add the character to the conversation) and "That will be all." (remove them),
  shown by their conditions while the global ULANAAddDialogues is 1, to characters out of / in the faction
  ULANAParticipantFaction. The plugin acts on the click; the responses have no script.

Usage: python tools/make_esp.py <out.esp>
"""
import struct
import sys

# Form ids in the file: the file's own index is its master count (Oblivion.esm only: 01), then the local id. The
# plugin (src/game/Powers.h) uses the same local ids, in Command order.
POWERS = [
    (0x000800, "ULANAPowerAdd", "ULANA: Add to conversation"),
    (0x000801, "ULANAPowerRemove", "ULANA: Remove from conversation"),
    (0x000802, "ULANAPowerEnd", "ULANA: End conversation"),
    (0x000803, "ULANAPowerAddCompanions", "ULANA: Add Companions to Conversation"),
]
EVENTS_QUEST = (0x000804, "ULANAEvents")
EVENTS_SCRIPT = (0x000805, "ULANAEventsScript")
FOLLOW_PACKAGE = (0x000806, "ULANAFollowPlayer")
# The dialogue lines (setting add_dialogues): the plugin keeps the global at the setting's value and the
# participants in the faction; src/game/OblivionAdapter.cpp knows the topics' local ids.
ADD_DIALOGUES_GLOBAL = (0x000807, "ULANAAddDialogues")
PARTICIPANT_FACTION = (0x000808, "ULANAParticipantFaction")
DIALOGUE_QUEST = (0x000809, "ULANADialogue")
# (topic id, editor id, response id, topic text, the character's answer, shown to a participant)
TOPICS = [
    (0x00080A, "ULANATalk", 0x00080C, "Let's talk. (Add to ULANA conversation)", "Of course.", False),
    (0x00080B, "ULANALeave", 0x00080D, "That will be all. (Remove from ULANA conversation)", "As you wish.", True),
]
DIAL_TYPE_TOPIC = 0
INFO_FLAG_GOODBYE = 0x01        # the dialogue closes after the answer
FACTION_FLAG_HIDDEN = 0x01      # not shown to the player
FN_GET_IN_FACTION = 71          # condition functions: the command's opcode - 0x1000
FN_GET_GLOBAL_VALUE = 74
CTDA_EQUAL = 0x00
# The events script's variables, in index order (src/game/ModEvents.cpp reads them by index).
EVENTS_VARS = [
    ("string_var", "Text"),
    ("string_var", "Source"),
    ("short", "Reaction"),
    ("short", "Send"),
    ("short", "Listening"),
]
MASTERS = ["Oblivion.esm"]
PLAYER_REF = 0x000014

SCRIPT_TYPE_QUEST = 1
SCRIPT_OPCODE_NAME = 0x1D        # the compiled "ScriptName" line, the only code of a script without blocks
VAR_FLAG_INTEGER = 0x01          # short / long; float, ref and xOBSE's string_var (a string id) are 0
QUEST_FLAG_START_ENABLED = 0x01
PACKAGE_TYPE_FOLLOW = 1
PACKAGE_FLAGS_FOLLOW = 0x00400000  # as the game's own follow-the-player packages
PACKAGE_TARGET_REF = 0
FOLLOW_DISTANCE = 256            # units

SPELL_TYPE_LESSER_POWER = 3
SPELL_FLAG_MANUAL_COST = 0x01  # cost 0, as written
RANGE_SELF = 0
AV_FATIGUE = 0x0A


def sub(tag, data):
    return tag.encode("ascii") + struct.pack("<H", len(data)) + data


def zstr(text):
    return text.encode("cp1252") + b"\0"


def record(tag, form_id, body, flags=0):
    # Oblivion's record header: type, data size, flags, form id, version control info (20 bytes).
    return tag.encode("ascii") + struct.pack("<IIII", len(body), flags, form_id, 0) + body


def group(label, contents):
    # Top group: "GRUP", size with its 20-byte header, label, type 0 (top), stamp.
    return b"GRUP" + struct.pack("<I", 20 + len(contents)) + label.encode("ascii") + struct.pack("<II", 0, 0) + contents


def spell(local_id, edid, name):
    form_id = (len(MASTERS) << 24) | local_id
    spit = struct.pack("<IIIB3x", SPELL_TYPE_LESSER_POWER, 0, 0, SPELL_FLAG_MANUAL_COST)
    efit = b"REFA" + struct.pack("<IIIII", 1, 0, 1, RANGE_SELF, AV_FATIGUE)  # magnitude, area, duration, range, AV
    body = sub("EDID", zstr(edid)) + sub("FULL", zstr(name)) + sub("SPIT", spit) + sub("EFID", b"REFA") + sub("EFIT", efit)
    return record("SPEL", form_id, body)


def local(local_id):
    return (len(MASTERS) << 24) | local_id


def events_script():
    local_id, edid = EVENTS_SCRIPT
    lines = [f"scn {edid}", "", "; ULANA's events: set Text (and Source, Reaction), then Send to 1. See ULANA-README.md."]
    lines += [f"{t} {n}" for t, n in EVENTS_VARS]
    source = "".join(line + "\r\n" for line in lines).encode("cp1252")
    compiled = struct.pack("<HH", SCRIPT_OPCODE_NAME, 0)
    schr = struct.pack("<IIIII", 0, 0, len(compiled), len(EVENTS_VARS), SCRIPT_TYPE_QUEST)
    body = sub("EDID", zstr(edid)) + sub("SCHR", schr) + sub("SCDA", compiled) + sub("SCTX", source)
    for i, (t, n) in enumerate(EVENTS_VARS, start=1):
        flags = VAR_FLAG_INTEGER if t == "short" else 0
        body += sub("SLSD", struct.pack("<I12sB7s", i, bytes(12), flags, bytes(7))) + sub("SCVR", zstr(n))
    return record("SCPT", local(local_id), body)


def events_quest():
    local_id, edid = EVENTS_QUEST
    body = sub("EDID", zstr(edid)) + sub("SCRI", struct.pack("<I", local(EVENTS_SCRIPT[0])))
    body += sub("DATA", struct.pack("<BB", QUEST_FLAG_START_ENABLED, 0))
    return record("QUST", local(local_id), body)


def follow_package():
    local_id, edid = FOLLOW_PACKAGE
    body = sub("EDID", zstr(edid))
    body += sub("PKDT", struct.pack("<IB3x", PACKAGE_FLAGS_FOLLOW, PACKAGE_TYPE_FOLLOW))
    body += sub("PSDT", struct.pack("<bbBbi", -1, -1, 0, -1, 0))  # any month, day, date, hour; no duration
    body += sub("PTDT", struct.pack("<III", PACKAGE_TARGET_REF, PLAYER_REF, FOLLOW_DISTANCE))
    return record("PACK", local(local_id), body)


def add_dialogues_global():
    local_id, edid = ADD_DIALOGUES_GLOBAL
    body = sub("EDID", zstr(edid)) + sub("FNAM", b"s") + sub("FLTV", struct.pack("<f", 1.0))
    return record("GLOB", local(local_id), body)


def participant_faction():
    local_id, edid = PARTICIPANT_FACTION
    body = sub("EDID", zstr(edid)) + sub("FULL", zstr("ULANA conversation participants"))
    body += sub("DATA", struct.pack("<B", FACTION_FLAG_HIDDEN)) + sub("CNAM", struct.pack("<f", 1.0))
    return record("FACT", local(local_id), body)


def dialogue_quest():
    local_id, edid = DIALOGUE_QUEST
    body = sub("EDID", zstr(edid)) + sub("DATA", struct.pack("<BB", QUEST_FLAG_START_ENABLED, 0))
    return record("QUST", local(local_id), body)


def condition(function, param, value, compare=CTDA_EQUAL):
    # Compare flags, value, function index, two parameters, unused (24 bytes).
    return sub("CTDA", struct.pack("<B3xfIIII", compare, value, function, param, 0, 0))


def topic(t):
    dial_id, dial_edid, info_id, name, answer, in_faction = t
    quest = local(DIALOGUE_QUEST[0])
    dial = record("DIAL", local(dial_id), sub("EDID", zstr(dial_edid)) + sub("QSTI", struct.pack("<I", quest)) +
                  sub("FULL", zstr(name)) + sub("DATA", struct.pack("<B", DIAL_TYPE_TOPIC)))
    info = sub("DATA", struct.pack("<BBB", DIAL_TYPE_TOPIC, 0, INFO_FLAG_GOODBYE))
    info += sub("QSTI", struct.pack("<I", quest))
    # Emotion neutral 0, value 50, response number 1; the text; no actor notes.
    info += sub("TRDT", struct.pack("<Ii4xB3x", 0, 50, 1)) + sub("NAM1", zstr(answer)) + sub("NAM2", zstr(""))
    info += condition(FN_GET_GLOBAL_VALUE, local(ADD_DIALOGUES_GLOBAL[0]), 1.0)
    info += condition(FN_GET_IN_FACTION, local(PARTICIPANT_FACTION[0]), 1.0 if in_faction else 0.0)
    info += sub("SCHR", bytes(20))  # no result script
    children = record("INFO", local(info_id), info)
    # The topic's responses: a group of type 7 labelled with the topic's form id, right after it.
    grup = b"GRUP" + struct.pack("<II", 20 + len(children), local(dial_id)) + struct.pack("<II", 7, 0) + children
    return dial + grup


def main():
    out = sys.argv[1]
    spells = b"".join(spell(*p) for p in POWERS)
    # In the game's own top group order.
    groups = [
        group("GLOB", add_dialogues_global()),
        group("FACT", participant_faction()),
        group("SCPT", events_script()),
        group("SPEL", spells),
        group("DIAL", b"".join(topic(t) for t in TOPICS)),
        group("QUST", events_quest() + dialogue_quest()),
        group("PACK", follow_package()),
    ]
    ids = [p[0] for p in POWERS] + [EVENTS_QUEST[0], EVENTS_SCRIPT[0], FOLLOW_PACKAGE[0], ADD_DIALOGUES_GLOBAL[0],
                                    PARTICIPANT_FACTION[0], DIALOGUE_QUEST[0]]
    ids += [t[0] for t in TOPICS] + [t[2] for t in TOPICS]
    next_id = max(ids) + 1
    records = len(ids) + len(groups) + len(TOPICS)  # the records, the top groups, each topic's response group
    header = sub("HEDR", struct.pack("<fII", 1.0, records, next_id))
    header += sub("CNAM", zstr("ULANA"))
    header += sub("SNAM", zstr("ULANA: talk with the characters of Oblivion (requires xOBSE and the ULANA plugin)."))
    for m in MASTERS:
        header += sub("MAST", zstr(m)) + sub("DATA", struct.pack("<Q", 0))
    data = record("TES4", 0, header) + b"".join(groups)
    with open(out, "wb") as f:
        f.write(data)
    print(f"{out}: {len(data)} bytes, {len(POWERS)} lesser powers, the events quest, the follow package, "
          f"{len(TOPICS)} dialogue topics")


if __name__ == "__main__":
    main()
