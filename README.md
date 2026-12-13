# Kerosene v0.11.1-alpha

<p align="center">
  <img src="https://github.com/user-attachments/assets/eb4a60bf-39e7-4843-a749-6da4acd803c0" alt="Kerosene.gg" width="55%">
</p>

<p align="center">
  <img src="https://github.com/user-attachments/assets/e334a487-a930-4397-b0fb-c323354dacf3" alt="Kerosene menu: main menu, Player, Vehicle Mods, Vehicle Spawner and Menu Settings" width="100%">
</p>


<p align="center">
  <a href="https://www.youtube.com/watch?v=_8GTZNQ_laI"><b>▶ Watch the Kerosene 0.9.0 showcase</b></a>
</p>

A story-mode menu for **GTA VI** (Xbox Series build **1.0.2.1**) running under **VIctory**, **foxhound**, **darner**,
**larp** (CNF, and its forks: GIMZZY's build, larp-amd, Nerr, MiniXS, LarpCity, bandaid), **Ocean Drive** or **Vodka**,
built on the **ViceHook** SDK. Offline only.

**[Download the latest release](https://kerosene.gg/download/)** · [kerosene.gg](https://kerosene.gg) · **Source:** [GitHub](https://github.com/ACDevkit/Kerosene) (mirror: [git.kerosene.gg/ACDevKit/Kerosene](https://git.kerosene.gg/ACDevKit/Kerosene))

**Community:** [Discord](https://discord.gg/sDN7XhsYy7) · [Fluxer](https://fluxer.gg/FzUNNmdM) · [YouTube](https://www.youtube.com/@GetKerosene) · [X](https://x.com/KEROSENEGG)

| Your build | You download |
|---|---|
| **VIctory**, **foxhound**, **Ocean Drive**, **darner** | [`Kerosene-<version>-victory-darner.zip`](https://kerosene.gg/download/victory-darner) |
| **larp** (CNF) and its forks: GIMZZY's build, **larp-amd**, **Nerr**, **MiniXS**, LarpCity, **bandaid**; also **Vodka** | `Kerosene-<version>-larp.zip` from [kerosene.gg/download](https://kerosene.gg/download/) |

Not sure? Download either one and run `install.bat`: it finds your game and tells you if it's the wrong zip.

## New in 0.11.1

**The Vehicle section overhauled.** A **Mod Shop** with every slot of the car you're in and every part the game lists
for it, by the game's own names: Full Upgrade (performance only), Random Look, Back to Stock, and the parts no shop
sells for it (its police and service versions' parts, or any part in the game for that slot). **Wheels & Tires**: rims,
81 tire sets, wheel and rim size in inches, width, camber, track width, offset, ride height, tire grip, sidewall and
tread, Bulletproof Tires. **Saved Vehicles**: the car you're in saved 1:1 (version, paint, wrap, every part) in 10
slots, up to 200. **Brake Power** 2x to 10x or Instant. **Every version of every vehicle**: Right on any vehicle in the
Spawner lists its kits and all its presets (3,344 in the game), nine more versions get a row (Police Rhode, Police Garda,
Lifeguard Verus...), and every vehicle has its real English name. Auto Repair no longer turns turrets back (#130). Built
on Gamen0ut's #133 (the game's own part lists, from fraustiz's #128); asked for by kellne (#86).

**Smooth again with Kerosene loaded.** Once Wear Their Look had been used, Kerosene could cost frames every session,
even with the look off: a stutter on a fixed rhythm, and for some players 2 FPS until it was unloaded. That's fixed, and
deleting `wear_look.ini` is no longer needed. Restore Original Character finishes in one go with a nail job on, a look of
Jason's or Lucia's own model no longer leaves a rebuild loop behind, and when the game keeps putting a look back the
guard stays paused until you press Restore. The menu no longer blacks out the game or freezes it (#47), and shows once
with Lossless Scaling or Magpie (#61): ViceHook 0.3.4. A DualSense's adaptive triggers and light bar work again under
LarpCity and larp's other forks (#108: the installer no longer adds SDL3.dll where larp reads PlayStation pads itself,
and takes out the copy it added before). Snow is off by default. A few small hitches every second or two are gone for everyone too, and
The menu window repaints only the part that changed (ViceHook 0.3.4), and `perf_log=1` in `settings.ini` logs what each of
Kerosene's steps costs, and ViceHook's. Thanks to nathanielpj90-ctrl (#116, #117),
GoodSmarts (#124), Syarx (#66), Eisbrecher17, olegend965 and BryanHf2 (#119) and Gage97022751 (#123). Also fixed:
Heat during a chase (Gamen0ut, #114), Traffic and Pedestrian Density None that really empty the streets (akarakalp,
#111; reported by ryleymcc, #52), and deleting a vehicle you sit in (akarakalp, #112). The black screen's cause and fix:
DeVerino-DVR (#47, reported by lol9h); the double menu: SgtBlade and BlueRigby (#61).

## New in 0.11.0

**Become anyone and keep the story, outfits that come back 1:1, any menu row on a key, Auto Drive, Super Jump, Heat,
and the menu in eight languages.**

- **Wear Their Look:** look like any character while staying Jason or Lucia, so missions, the phone and shops keep
  working; **Restore Original Character** always brings you back exactly as you were. A model you become fights like
  your character, and **Phone Guard** stops the Contacts crash.
- **Outfits 1:1:** saved outfits come back piece for piece in about a second, 15 slots and more; all 6,311 wardrobe
  pieces are named and in the right lists, plus Extra Pieces and Jason's and Lucia's mission looks.
- **Key Bindings:** any key, a combination like Alt+E or two pad buttons run any menu row with the menu closed. Every
  hotkey can be a pad combo, and ViceHook's Reload Plugins can leave Insert.
- **Remember Options:** your switches, numbers and lists come back every time you play.
- **Player:** Heat (end the police search after a chase), Fast Health Regeneration, Armour Vest, Super Jump up to 50 m.
- **Vehicles:** Auto Drive to the waypoint or any place, Grip, Vehicle Jump, a Police Siren on any car or bike.
- **Languages:** French, German, Latin American Spanish, Brazilian Portuguese, Russian and Turkish join English and
  Chinese, with the game's own names for clothing, vehicles and weapons.
- **Also:** a reorganized menu (11 pages, each on one screen), an update check, NEW tags, a Christmas banner.

Every change, with credits, is in the [changelog](CHANGELOG.md).

## Install

1. Download the zip for your build (the table at the top) from [kerosene.gg/download](https://kerosene.gg/download/).
2. Extract it and double-click **`install.bat`**: **[1]** finds your game, or **[2]** drag in your emulator's .exe
   ([which one?](#which-exe-do-i-drag-in)). It backs up what it replaces, needs no admin rights and nothing from the
   internet.
3. Start the game and press the menu key:

| Emulator | Menu key |
|---|---|
| VIctory, foxhound, Ocean Drive | **F7** |
| darner | **F6** |
| larp, GIMZZY's build, larp-amd, LarpCity, MiniXS, bandaid, Vodka | **F4** |
| Nerr | **F5** |
| Any, on a pad | **RB + d-pad left** (R1 + left) |

### Which .exe do I drag in?

Start the game, press **Ctrl+Shift+Esc**, go to **Details**, right-click your emulator's .exe and pick **Open file
location**: a folder opens with it selected. Close the game, run `install.bat`, press **2**, drag that .exe in and press
Enter.

**1. Find it.** Start the game, press **Ctrl+Shift+Esc**, go to **Details** and find your emulator's .exe (the table
below says which one).


<p align="center">
  <img src="https://github.com/user-attachments/assets/5c43d157-2083-472a-81ad-18f623a956c4" alt="Task Manager's Details tab with larp.exe selected" width="100%">
</p>

**2. Open its folder.** Right-click it and pick **Open file location**: a folder opens with the .exe selected. Leave
that folder open and close the game.

<p align="center">
  <img src="https://github.com/user-attachments/assets/2d5fd303-1e26-4acd-b3f0-8b48de2f9c75" alt="Right-click larp.exe, Open file location: its folder opens with larp.exe selected" width="100%">
</p>

**3. Drag it in.** Run `install.bat`, press **2**, drag that .exe onto the window and press **Enter**.
<p align="center">
  <img src="https://github.com/user-attachments/assets/3d3e0033-87cf-4ef2-8147-54eb56b41ba0" alt="install.bat: press 2, drag larp.exe in, press Enter" width="100%">
</p>

| Your build | Drag in | Zip |
|---|---|---|
| larp (CNF), GIMZZY's build, larp-amd, LarpCity, Nerr | `larp.exe` | larp |
| Vodka | `vodka.exe` | larp |
| bandaid | `bandaid.exe` | larp |
| MiniXS | `MiniXS.exe` | larp |
| VIctory | `victory.exe` | victory-darner |
| foxhound | `foxhound.exe` | victory-darner |
| Ocean Drive | `OceanDrive.exe` | victory-darner |
| darner | `darner.exe` | victory-darner |

Not a launcher (`vodka-launcher.exe`, `larp-launcher.exe`, `Nerr Launcher.exe`) and not the game's own .exe.

**Updating:** close the game and double-click **`update.bat`** (in the zip and in your `Kerosene` folder). It finds
every copy, checks the download against the release's SHA-256 list and keeps your settings. Installing by hand, per
emulator, uninstalling and troubleshooting: [release/INSTALL.txt](release/INSTALL.txt) (larp and its forks:
[release/INSTALL-larp.txt](release/INSTALL-larp.txt)), also in each zip. Keep only **one** copy of Kerosene in the mods
folder. Linux: a user runs it on larp under Wine/Proton (install into larp's folder inside its Wine prefix).

## Features

- **Player:** God Mode, health regeneration, armour, No Ragdoll, Run Speed up to 5x, Super Jump, Unlimited Focus,
  invisibility, wanted level (6 stars, lock), Heat, Criminal Profile and Relationship, Noclip, First Person, cash and
  BuckMe (with locks)
- **Model Changer:** become any of 2,535 peds (310 animals, with controls to attack, jump, call and fly), Wear Their
  Look, Play as / Copy Nearest NPC, Saved NPCs, Saved Character Looks
- **Wardrobe:** the game's whole 6,311-piece catalog for Jason, Lucia and any ped, outfits 1:1, Character Looks, Take
  Off Everything, Body Shape (EXP)
- **Weapons:** every weapon by name, infinite ammo, explosive / incendiary rounds, one-hit kills, Loadouts
- **Vehicles:** all 327 models by their real names, every version and preset (police, taxi, lifeguard, special kits),
  a Mod Shop with every slot and part, Wheels & Tires, Saved Vehicles (1:1, up to 200), Brake Power, repair and
  performance, custom paint, nitrous, Police Siren, Auto Drive, Grip, Vehicle Jump, fuel and keys, no trackers
- **Spawner:** vehicles, peds and bodyguards that follow you and fight for you
- **Teleport:** waypoint, undo, saved spots, 1,414 named places, coordinates; always lands on the ground
- **World:** time and every weather type, Clear Area, Reveal Map, traffic and ped density, riots, gravity
- **Director tools:** freecam, Ghost Observer, Clean Recording Mode, slow motion, speedometer, ESP and minimap blips,
  1,424 animations, NPC Inspector
- **Menu:** Remember Options, Key Bindings, hotkeys on keyboard or pad, 8 languages, custom themes, addons

Every feature, with its status, is in [docs/FEATURES.md](docs/FEATURES.md).

**Badges:** no badge = checked in the game; **EXP** = built on natives not yet confirmed in game (Settings >
Experimental Options locks them); **N/A** = no native for it in 1.0.2.1 yet (the row names the alternative).
*Settings > Advanced > Diagnostics* checks the natives live.

## Languages

English (default), 简体中文 (by [xuanwoa](https://github.com/xuanwoa)), Français, Deutsch, Español (Latinoamérica),
Português (Brasil), Русский and Türkçe: **Settings > Language**, then reload the plugins (saved as `language=fr-FR` and
so on in `Kerosene\settings.ini`). Clothing, vehicle and weapon names are the game's own in each of its languages;
anything not translated yet shows in English. To translate: [docs/TRANSLATING.md](docs/TRANSLATING.md).

## Controls

| | Keyboard | Pad (Xbox / PlayStation) |
|---|---|---|
| Open / close | F7 / F6 / F4 / F5 (see Install)* | RB + d-pad left (R1 + left)* |
| Move / change value | Arrows (or Num 8 2 4 6) | d-pad |
| Select / Back | Enter (Num 5) / Backspace or - (Num 0) | A / B (cross / circle) |
| Ghost Observer / Noclip / First Person / Clean recording | F9 / F11 / F5 / F8 under VIctory* | two buttons you pick* |
| Any row of the menu (Key Bindings) | a key or combination you pick | two buttons you pick |
| Noclip, freecam | WASD, Space/E up, Ctrl/Q down, Shift fast, Alt slow | sticks, triggers |

\* Change them in **Settings > Hotkeys** (press a row, then the key, or hold one pad button and press another; Esc
gives it no key). The automatic keys avoid each emulator's own; the full list is in
[release/INSTALL.txt](release/INSTALL.txt). Xbox, PlayStation and Switch Pro pads work over USB or Bluetooth with nothing
to install, and WASD still drives while the menu is open.

## Addons

Other plugins can add pages under **Addons**: drop the addon's `.asi` next to `Kerosene.asi`. Each can be switched off
in Settings > Advanced > Addon Settings, and one that keeps crashing is switched off for you. Only install addons you
trust. Making one takes a single C header and two functions: [docs/ADDONS.md](docs/ADDONS.md) and the examples in
`examples\` (addon API by [NaVAWU](https://github.com/NaVAWU), [pull request #30](https://github.com/ACDevkit/Kerosene/pull/30)).

## Known limits (alpha)

Liveries and part upgrades, playing a single animation clip and skipping a mission have no native in 1.0.2.1 yet. While
you play as another model the story can't find Jason or Lucia (use Wear Their Look instead). Cash is for build 1.0.2.1
only. The full list, with reasons: [docs/KNOWN-LIMITS.md](docs/KNOWN-LIMITS.md).

## Building from source

Install Visual Studio 2022+ (or the Build Tools) with **Desktop development with C++** and double-click `build.bat`: it
writes `build\Kerosene.asi`. `release.bat` also makes the two zips and their SHA-256 list in `dist\`. Details, the code
layout and the research notes: [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Credits

- [ViceHook](https://github.com/0x000NULL/vicehook) (MIT): the script hook Kerosene runs on (the zip's build is the
  [`larp-support`](https://github.com/ACDevkit/vicehook/tree/larp-support) branch). ScriptHook VI's GTA VI NativeDB
  (CC BY 4.0): native names. ViceViewerVI / OpenVI-CE name list (MIT): model names. vicerpf: the data scripts' archive
  tool. [GTA VI Landmarks Data](https://map.gtadb.org) (CC BY 4.0) by gtadb.org and contributors: the positions in
  `locations.txt` (reformatted, regions and categories added).
- Code and pull requests: [xuanwoa](https://github.com/xuanwoa) (#15, the translation system and Chinese),
  [wangziyi12939](https://github.com/wangziyi12939) (#15, CJK wrapping), [NaVAWU](https://github.com/NaVAWU) (#30, addons),
  [woxa99](https://github.com/woxa99) (#20, Vodka, Play as Nearest NPC, Saved Character Looks, Add Cash from $0),
  [Gamen0ut](https://github.com/Gamen0ut) (#54-#59, #62, #67, #70-#72, #109: fuel and keys, Criminal Profile, Focus,
  Relationship, Wanted Level, locks, Remember Options, Heat, Super Jump, Police Siren, Grip, Vehicle Jump, Key Bindings;
  #114: Heat during a chase; #133: the game's part lists behind the Mod Shop),
  [fraustiz](https://github.com/fraustiz) (#128, Full Upgrade and the part lists' method),
  [SixEyedVixen](https://github.com/SixEyedVixen) (#68, health regeneration and armour),
  [nathanielpj90-ctrl](https://github.com/nathanielpj90-ctrl) (#116, #117: the Wear Their Look stutter's diagnosis and first fix,
  and the nail job that kept Restore from finishing), [GoodSmarts](https://github.com/GoodSmarts) (#124, no guard after a
  look of your own model), [Syarx](https://github.com/Syarx) (#66, fewer system calls per wardrobe read),
  [DeVerino-DVR](https://github.com/DeVerino-DVR) (#47: why the menu blacked out the game, and the fix),
  [akarakalp](https://github.com/akarakalp) (#94, #92, #51, #111, #112: Auto Drive, hotkeys, Turkish, Density None,
  deleting a vehicle), [urattems](https://github.com/urattems)
  (#80, French), Guilherme (#73, Brazilian Portuguese), [lixiangwuxian](https://github.com/lixiangwuxian) (#35,
  Criminal Profile), [Kyuhl](https://github.com/Kyuhl) (#48, Reveal Map), [Marek-Codex](https://github.com/Marek-Codex)
  (#49, #23: larp keys, Vehicle Mods), [lemonteaau](https://github.com/lemonteaau) (#16, No Ragdoll),
  [dschmidt10](https://github.com/dschmidt10) (#26, Character Looks), [nvianin](https://github.com/nvianin) (#1, wardrobe
  for any ped), [arcalone](https://github.com/arcalone) (#13, Take Off Everything).
- Reports and ideas: [BrianFinch-1](https://github.com/BrianFinch-1) (#75), [Shametal](https://github.com/Shametal) (#25),
  [IAmZT90](https://github.com/IAmZT90) (#76), [xiaomingwa](https://github.com/xiaomingwa) (#89),
  [kleokaye-del](https://github.com/kleokaye-del) (#40), [0x4D6174](https://github.com/0x4D6174) and
  [joe85](https://github.com/joe85) (#41), [gtxyy](https://github.com/gtxyy) (#77, #78), [ryleymcc](https://github.com/ryleymcc)
  (#52), [lol9h](https://github.com/lol9h) (#47), [SgtBlade](https://github.com/SgtBlade) and
  [BlueRigby](https://github.com/BlueRigby) (#61), [PizzaTimeLOL](https://github.com/PizzaTimeLOL) (#135),
  [fentmonster](https://github.com/fentmonster) (#108), TreehunterAPP (Discord), a
  Fluxer community user (the Reload Plugins key), [Eisbrecher17](https://github.com/Eisbrecher17),
  [olegend965](https://github.com/olegend965) and [BryanHf2](https://github.com/BryanHf2) (#119),
  [Gage97022751](https://github.com/Gage97022751) (#123), [kellne](https://github.com/kellne) (#86, vehicle tuning and
  versions), [Maksim1235678901](https://github.com/Maksim1235678901) (#130, Auto Repair and turrets).
- Research (no code taken unless noted): [Modmee Character Editor](https://github.com/Modmee/modmee-character-editor)
  (GPL-3.0-or-later, used with permission; KLVS and Z-ROX's research) for Body Shape; SixNG by holdmysocks (body-control
  names); the [Protagonist Swap Mod](https://github.com/Sweet-Victory/protagonist-swap-mod) by Sweet-Victory; VISE by
  letilav0 and [KillianG/gta6-mod-sdk](https://github.com/KillianG/gta6-mod-sdk) (MIT); [VIper](https://github.com/viper-community/viper);
  [DurtyFree's GTA VI data dumps](https://github.com/DurtyFree/gta-vi-data-dumps) (also the check that all 327 vehicles are listed);
  menyoo-dx12 (MIT, the part lists' method, via #128); worldsmith by worldsmithh;
  [first-person-native](https://github.com/ChuangHoward902/first-person-native) (MIT); [openrage](https://github.com/ragetools/openrage)
  (MIT); [oakboat/gta6master](https://github.com/oakboat/gta6master) (MIT); and the emulators' own sources (LarpCity,
  larp-amd, MiniXS, Vodka, larp-dilih, foxhound, kilo-nvidia, darner, Ocean Drive).

Each finding was checked against the game exe, and Kerosene's code is its own; `release\THIRD-PARTY.txt` has the
details and licences. Not affiliated with Rockstar Games or Take-Two. Story mode only; Kerosene never touches online
play. This repository contains no game files: the scripts in `tools/` read your own copy.

## Licence

Kerosene is MIT-licensed (`LICENSE`), copyright (c) 2026 ACDevkit and the Kerosene contributors. The official source is
[github.com/ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) (mirrored at [git.kerosene.gg/ACDevKit/Kerosene](https://git.kerosene.gg/ACDevKit/Kerosene)) and the official site is [kerosene.gg](https://kerosene.gg).
Forks and rebuilds are welcome under the MIT terms: keep the copyright and permission notice in `LICENSE`, and keep the
third-party credits above and in `release\THIRD-PARTY.txt`, which carry their own terms (the NativeDB and the landmarks
data need attribution under CC BY 4.0). Third-party parts keep their own licences.
