# ULANA for Oblivion

Talk with the characters of *The Elder Scrolls IV: Oblivion* through **ULANA**, the desktop app for AI conversations
(speech-to-text, a language model, text-to-speech, memories and an overlay).

This mod is the game's side. It tells ULANA who is there and what happens, plays the characters' lines from their
mouths with lip sync, and carries out ULANA's commands in the game. ULANA keeps the dialogue, the voices, the memories
and every setting.

## Requirements

| | |
|---|---|
| Game | Oblivion **1.2.0.416** (GOG, Steam or disc GOTY / Deluxe), any language |
| Script extender | [xOBSE](https://github.com/llde/xOBSE) 22 or later |
| ULANA | running on the same computer, a build that speaks version 1 of the game protocol |
| Windows | 10 or 11 (voices play through XAudio2 2.9) |
| Display | windowed or borderless (see *Display mode*) |

## Install

1. Install xOBSE.
2. Install `ULANA-Oblivion-<version>.zip` with your mod manager (Mod Organizer 2, Wrye Bash), or by hand into
   `Oblivion\Data`. It holds `OBSE\Plugins\ULANA.dll`, `ULANA.esp` and this file.
3. Activate `ULANA.esp` (anywhere in the load order).
4. In ULANA, open **Settings > Game > Import game** and choose `oblivion-profile-<version>.zip`. It replaces ULANA's
   built-in profile for this game with the one made for this mod (characters, lore, actions and the mod's settings).
5. Start ULANA, then the game, and load a save:
   - **Mod Organizer 2:** run **`Oblivion.exe`**, not `obse_loader.exe`. MO2 loads xOBSE itself, once its virtual `Data`
     folder is in place. Through `obse_loader.exe`, xOBSE looks for plugins too early and finds none.
   - **Without a mod manager:** run `obse_loader.exe`.

### Display mode

ULANA's overlay (subtitles, text box, participants) cannot show over a game in exclusive fullscreen. In `Oblivion.ini`,
set `bFull Screen=0` (the launcher's *Windowed* box). The mod warns you in game when it finds exclusive fullscreen.

### Connection

There is nothing to configure. The mod talks to ULANA over a local WebSocket. It connects once a game is loaded.
Without ULANA the game plays normally, and the mod keeps looking for it in the background.

## Use

### Commands

Look at a character, or talk to them, and use **Add to Conversation**. Each command has a key and a lesser power:

| Command | Default key | Lesser power | What it does |
|---|---|---|---|
| Add to Conversation | not assigned | *ULANA: Add to conversation* | Starts a conversation with the target, or brings them into the running one. |
| Remove from Conversation | not assigned | *ULANA: Remove from conversation* | The target leaves. The last one leaving ends the conversation. |
| End Conversation | not assigned | *ULANA: End conversation* | Ends the conversation. |
| Add Companions to Conversation | not assigned | *ULANA: Add Companions to Conversation* | Brings every companion close by into the conversation at once. |

The powers are given to your character when a game loads. Characters also have two lines in their own dialogue:
"Let's talk. (Add to ULANA conversation)" and, for a participant, "That will be all. (Remove from ULANA conversation)".

### Speaking

You speak with ULANA's own keys. This game's profile sets them to:

| Key | |
|---|---|
| **Alt Gr+U** | type a line |
| **Alt Gr+I** | microphone |
| **Alt Gr+O** | the character speaks again |
| **Alt Gr+G** | describe an event |
| **Alt Gr+H** | history |
| **Alt Gr+P** | participants panel |

### During a conversation

- **Who leaves.** A participant who dies, is left behind out of earshot or unloads leaves the conversation. Essential
  characters who fall unconscious stay in it and get up again. Fast travel and doors keep the conversation and the
  companions who travel with you. Loading a save or going back to the main menu ends it.
- **Voices.** The game plays ULANA's lines, with lip sync from the phoneme timings or, without them, from the voice's
  loudness.
- **Subtitles.** ULANA's lines show in the game's own subtitle line as `Name: text`, unless ULANA is set to show
  subtitles in its overlay only. Like the game's subtitles they do not show in menus, and a line the game says
  replaces the one shown.
- **Pauses.** While ULANA's text box or panels are open, the game is paused. Voices and lip sync stop with the game
  and go on after it.
- **Notifications.** The game shows ULANA's messages.

### Actions

Characters can act on what is said. Each action can be switched off in ULANA's **Actions** tab.

| Action | In the game |
|---|---|
| Follow | the character follows you, through doors and fast travel |
| Stop following | the character goes back to their own business (only when following through ULANA, never a quest's escort) |
| Offended | the character's disposition toward you drops by 15, never to within 10 of their aggression (where they would attack) |
| Forgiven | the disposition taken by *Offended* comes back |

## Settings

Every setting is in ULANA, under **Settings > Game Mod**, with Oblivion selected. Changes reach the game at once. The
mod has no settings file and no in-game menu.

### Mod settings

| Setting | Default | |
|---|---|---|
| Add to Conversation / Remove from Conversation / End Conversation / Add Companions to Conversation | not assigned | the command keys; `Ctrl`, `Alt`, `Shift` and `AltGr` combinations allowed |
| Target | dialogue_first | the character you talk to, else the one in the crosshair; or crosshair only |
| Give ULANA lesser powers | on | gives your character the four commands as lesser powers |
| Add ULANA dialogues | on | the two lines in everyone's dialogue |
| Automatically start a conversation with Followers on load | off | after a game is loaded, a conversation starts with every companion close by |
| Add companions radius (m) | 50 | companions farther away are not added (5 to 200) |
| Earshot (m) | 100 | a participant farther away leaves the conversation (0 to 200); 0 turns this off |
| Position updates per second | 8 | speakers' positions, for spatial voices (5 to 10) |
| Lip sync | phonemes | phonemes: the mouth follows the words, else the loudness; envelope: always the loudness |
| Vanilla dialogue blacklist | empty | game lines never sent to ULANA: texts separated by `;`. A line containing one is left out (case ignored) |
| Debug log | off | more detail in the mod's log |

### Game events

Each kind has two switches: whether the characters are told, and **Participants react** (they answer at once instead
of with your next message). Events are told only during a conversation.

| Event | Told by default | React by default | |
|---|---|---|---|
| `participant_death` | yes | yes | a participant dies and leaves the conversation, with the killer's name when known |
| `participant_kill` | yes | no | your character or a participant kills someone who is not a participant, with the weapon when known |
| `participant_hit` | no | yes | your character or a participant is hit, with who struck, never with what; at most once every 5 seconds per character |
| `combat` | no | yes | a participant starts or stops fighting |
| `location` | yes | no | your character arrives in a new place (a city, a dungeon, a building) |
| `vanilla_dialogue` | no | no | experimental: what a participant says in the game's own dialogues, and the topics you choose, are added to the conversation (not combat taunts) |

### Character and world context

What ULANA is told about the characters and the world. Equipment has one switch for your character and one for the
others.

| Context | Default | |
|---|---|---|
| equipment | off | what each character wears, wields and holds |
| location | on | the interior's or the city's name; in the unnamed wilderness, ULANA uses the profile's default location (Cyrodiil) |
| time | on | the game's clock, e.g. "21:15" |
| weather | on | outdoors only, e.g. "It is snowing." |

## For mod authors

Other mods can tell ULANA something that happened. The event reaches the conversation only while one runs and
**External mods game_event** is on in ULANA's Game Mod tab (it is by default). Three kinds:

| Reaction | Event name | Effect |
|---|---|---|
| 0 | `RoleplayEvent` | context for the participants' next line |
| 1 | `RoleplayEventNeedingReaction` | the participants answer it |
| 2 | `RoleplayEventNeedingImmediateReaction` | the reply in progress is cut short, then the participants answer |

The text is a sentence written for the characters.

**From a script (xOBSE).** Use the quest `ULANAEvents` from `ULANA.esp` (make `ULANA.esp` a master of your plugin, or
reach the quest with xOBSE's `GetFormFromMod "ULANA.esp" "000804"`). Its variables:

| Variable | Type | |
|---|---|---|
| `Text` | `string_var` | what happened, in a sentence |
| `Source` | `string_var` | your mod's name (optional; ULANA is told `unknown` without it) |
| `Reaction` | `short` | 0, 1 or 2 (above) |
| `Send` | `short` | set to 1 when the rest is set; ULANA's plugin reads the event on the next frame and sets it back to 0 |
| `Listening` | `short` | 1 while ULANA is connected and a conversation runs (read only) |

```
if ULANAEvents.Send == 0 && ULANAEvents.Listening
    let ULANAEvents.Text := "The bells of the Chapel of Akatosh ring out."
    let ULANAEvents.Source := "MyBells.esp"
    set ULANAEvents.Reaction to 1
    set ULANAEvents.Send to 1
endif
```

One event per frame: while `Send` is still 1, wait a frame.

**From an xOBSE plugin.** Send a message to the plugin `ULANA` through xOBSE's messaging interface:
`messaging->Dispatch(myHandle, type, text, strlen(text) + 1, "ULANA")`, where `type` is 1, 2 or 3 (reaction 0, 1 or
2 above) and `text` is UTF-8. The sending plugin's name is the event's source.

## Limitations

- **Lip sync** shows on the player and on the characters nearest to you (the engine animates about ten faces at once).
  Characters farther away speak without moving their mouths.
- **Damage with no attacker** (a fall, a trap, a poison over time) is told as "Martin is hurt.".
- **Forgiven** gives back only the disposition taken by *Offended* since the game was started.
- **Follow** uses a script package: a quest that gives the character its own package afterwards takes over.
- **Oblivion's own chatter** (greetings, combat taunts) is not silenced while a character speaks for ULANA.
- **Characters from other plugins** are identified by their form id without the load-order byte (6 hex digits), like
  the profile's `characters.csv`.
- **The Construction Set** does not load the plugin.

## Troubleshooting

| Problem | What to check |
|---|---|
| Logs | `Documents\My Games\Oblivion\ULANA\`: `ULANA.log` (the mod) and `ULANA_protocol.log` (every message). Turn on *Debug log* for more. ULANA logs the same messages in its `user\logs\protocol.log`. |
| Nothing happens, no `ULANA` folder in `My Games\Oblivion` | The plugin did not load. `obse.log` (next to the game or in `My Games\Oblivion`) must show `checking plugin ...ULANA.dll`. With MO2, start `Oblivion.exe`, not `obse_loader.exe`. |
| Still nothing | Check that `ULANA.dll` is in `Data\OBSE\Plugins` and that the mod's log says `capabilities:`. |
| "the frame hook could not be installed" | Not Oblivion 1.2.0.416 with xOBSE: the mod stays off. |
| "ULANA's pause is off" | Another plugin patched the same engine function: ULANA cannot pause the game. Everything else works. |
| "... hook: ... is not the expected code" | Another plugin patched the same engine spot: that part (attackers, game dialogue, choices) is off. The rest works. |
| No powers | `ULANA.esp` is not active, or *Give ULANA lesser powers* is off. |
| Follow does nothing | `ULANA.esp` is not active. |
| No voice | The mod's log says why (`voices:`): no audio device, or a clip that is not PCM WAV. |
| Overlay missing | The game is in exclusive fullscreen: use borderless or windowed. |

## For developers

### Build and test

`tools\build.ps1` is the single entry point. It needs Visual Studio 2022 (C++ x86 tools), CMake 3.21+, Ninja, Python 3
and the [xOBSE source](https://github.com/llde/xOBSE) (compiled in, not copied here). The scenario and reconnect tests
also need ULANA's `bench` build (`fake_game.exe`).

| Command | Does |
|---|---|
| `powershell -ExecutionPolicy Bypass -File tools\build.ps1` | builds `ULANA.dll` and the tests, runs the unit tests |
| `tools\build.ps1 -Test` | + the scenario test: a whole session against ULANA's fake (`fake_game.exe --as-ulana`) |
| `tools\build.ps1 -Reconnect` | + the reconnect test: the fake is killed and restarted while the mod runs |
| `tools\build.ps1 -Package` | build, unit and scenario tests, then `ULANA.esp`, `dist\ULANA-Oblivion-<version>.zip` and `dist\oblivion-profile-<version>.zip` |
| `-Clean` | wipes `build\` first |

No machine path is stored in the repository. Each one comes from its parameter, else its environment variable, else
`tools\build.local.ps1` (git-ignored: copy `tools\build.local.example.ps1`):

| Parameter | Variable | |
|---|---|---|
| `-ObseSource` | `OBSE_SOURCE_DIR` | the xOBSE source folder holding `common\` and `obse\` (required) |
| `-Ulana` | `ULANA_REPO` | the ULANA repository |
| `-Tools` | `ULANA_TOOLS` | a folder holding `CMake_64\bin` and `Ninja`, when they are not on the PATH |
| `-Mingw` | `ULANA_MINGW` | the fake's runtime DLLs, when they are not on the PATH |

The unit tests check every message against ULANA's protocol schemas, and the profile's `mod_settings` against the
manifest. When ULANA itself is running, the scenario and reconnect tests use the file bridge in `build\bridge` instead
of the WebSocket.

### Layout

| Path | |
|---|---|
| `src/core` | no game API: manifest, messages, settings, facts, roster, keys, lip sync tracks |
| `src/link` | the only user of the ULANA SDK |
| `src/features` | one module per contract item, each declaring its own capability |
| `src/game` | Oblivion: the adapter, engine access, hooks, voices, faces, powers, the world watcher |
| `src/entry` | the xOBSE plugin entry and the lifecycle mapping |
| `tools/make_esp.py` | writes `ULANA.esp` (the powers, the dialogue lines, the follow package and the events quest) |
| `profile/oblivion/` | the game profile imported in ULANA |
| `tests/` | the unit, scenario (the real link and features with a stub game) and reconnect tests |
| `third_party/ulana_sdk/` | the SDK, unmodified (`VERSION.txt`) |

### Lifecycle mapping

| Game | Mod |
|---|---|
| xOBSE `kMessage_PostLoad` | installs the hooks, the adapter and the features; nothing is sent |
| a save is loaded, a new game starts | `hello_ULANA` (first time), else `game_session` on the running link: a new session, the conversation ends |
| xOBSE `kMessage_SaveGame` | `game_saved` |
| a menu pauses the game / closes | `game_paused` |
| xOBSE `kMessage_ExitToMainMenu` | `goodbye_ULANA` (`main_menu`) |
| xOBSE `kMessage_ExitGame` | `goodbye_ULANA` (`game_closing`) |

## Licence

- **The mod's code:** MIT (`LICENSE`).
- **The ULANA SDK** (`third_party/ulana_sdk`): MIT.
- **The prompts** (`profile/oblivion`): from ULANA, AGPL-3.0, partly derived from
  [Mantella](https://github.com/art-from-the-machine/Mantella) (AGPL-3.0).
- **The character bios** (`profile/oblivion/characters.csv`): adapted from the Elder Scrolls Wiki, CC BY-SA 3.0. See
  `profile/oblivion/characters_csv_attribution.txt`, which must stay with them.
