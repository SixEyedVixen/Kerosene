# Kerosene v0.15.6-alpha

<p align="center">
  <img src="https://github.com/user-attachments/assets/eb4a60bf-39e7-4843-a749-6da4acd803c0" alt="Kerosene.gg" width="55%">
</p>

<p align="center">
  <img src="https://github.com/user-attachments/assets/aadce566-5bf6-4934-87b0-90f92bcfca14" alt="Kerosene menu: Main Menu, Search All, Favorites, Give Weapons and Item Spawner" width="100%">
</p>

<p align="center">
  <a href="https://www.youtube.com/watch?v=_8GTZNQ_laI"><b>▶ Watch the showcase</b></a>
</p>

<p align="center">A free, open-source story-mode menu for <b>GTA VI</b>, built on <b>ViceHook</b>.</p>

<p align="center">
  <b><a href="https://kerosene.gg/download/">Download</a></b> · <a href="https://kerosene.gg">kerosene.gg</a> · <a href="https://kerosene.gg/docs/">Docs</a> · <b>Source:</b> <a href="https://github.com/ACDevkit/Kerosene">GitHub</a> (mirror: <a href="https://git.kerosene.gg/ACDevKit/Kerosene">git.kerosene.gg</a>)
</p>

<p align="center">
  <b>Community:</b> <a href="https://discord.gg/sDN7XhsYy7">Discord</a> · <a href="https://fluxer.gg/FzUNNmdM">Fluxer</a> · <a href="https://www.youtube.com/@GetKerosene">YouTube</a> · <a href="https://x.com/KEROSENEGG">X</a>
</p>

## Which download

Kerosene runs on GTA VI 1.0.2.1 (the Xbox Series build). Pick the zip for the emulator you play on:

| You play on | Download |
|---|---|
| **larp** and its forks (GIMZZY's build, larp-amd, larp-more-better, Nerr, MiniXS, LarpCity, bandaid), **Vodka**, **Vodka Continued**, **Tequila**, **vodka-rdna**, **SHADDER** | `Kerosene-<version>-larp.zip` from [kerosene.gg/download](https://kerosene.gg/download/) |
| **VIctory**, **foxhound**, **Ocean Drive**, **darner** | [`Kerosene-<version>-victory-darner.zip`](https://kerosene.gg/download/victory-darner) |
| **DarlingLucia**, **VIctory Bogdy**, and new in 0.15.5: **Coroq**, **Suspect**, **Leila**, **clancy-larp**, **Mandy**, **vcrr**, **Kestrel Next**, **ReVIve** | Either one |

Not sure? Download either one and run `install.bat`: it finds your game and tells you if it's the wrong zip.

## New in 0.15.6

- **Mod Shop Anywhere opens on Tequila 1.0**, by [vulcan-raven](https://github.com/vulcan-raven) ([#646](https://github.com/ACDevkit/Kerosene/pull/646); [#638](https://github.com/ACDevkit/Kerosene/issues/638), reported by [jonaaa20](https://github.com/jonaaa20))
- **No more "Kerosene was just reloaded" every time** you open an Anywhere menu ([#637](https://github.com/ACDevkit/Kerosene/issues/637), reported by [tw1st31337](https://github.com/tw1st31337))
- **No more big FPS drop** when Mod Shop Anywhere opens: it loads at your frame rate now, in about 2 seconds. Barber, Nails, Tattoo and Clothes Anywhere do the same
- **The weather you pick stays:** it no longer changes back by itself on Coroq, Vodka Continued and other launchers with a weather fix of their own, and Keep This Weather puts a changed one back at once ([#644](https://github.com/ACDevkit/Kerosene/issues/644), reported by [IAmZT90](https://github.com/IAmZT90))
- **Training locks** no longer wear out your health and stamina ([#617](https://github.com/ACDevkit/Kerosene/issues/617), found by [RadicalInquisitor](https://github.com/RadicalInquisitor))
- **KERO Radio with VISE** should no longer crash the game, by [Ruslik31](https://github.com/Ruslik31) ([#616](https://github.com/ACDevkit/Kerosene/pull/616); [#614](https://github.com/ACDevkit/Kerosene/issues/614))
- **Make It My Personal Vehicle** no longer makes the car disappear, by [fraustiz](https://github.com/fraustiz) ([#419](https://github.com/ACDevkit/Kerosene/pull/419))
- **Searches** find every Turkish i and accented capitals, by [3150214587](https://github.com/3150214587) ([#610](https://github.com/ACDevkit/Kerosene/pull/610); [#542](https://github.com/ACDevkit/Kerosene/issues/542), reported by [bugycugy](https://github.com/bugycugy))
- **No more false virus alarm** over `install.bat`: VirusTotal finds nothing in it or in `update.bat` (0 of 62)
- **ViceHook 0.38.1** in both zips, with [one crash fix](https://github.com/0x000NULL/vicehook/releases/tag/v0.38.1): the game could close when you loaded a save after a failed spawn

## New in 0.15.5

The full list of changes, and who reported what, is in the [changelog](CHANGELOG.md).

**New**
- **Barber, Nails, Tattoo, Clothes and Mod Shop Anywhere** (EXP): the game's own shop menus right where you stand, free of charge, by [D-E-N-U](https://github.com/D-E-N-U) ([#446](https://github.com/ACDevkit/Kerosene/pull/446)). Save your game before you try them
- **Remove Tattoos**, and put any you own back on ([#471](https://github.com/ACDevkit/Kerosene/issues/471))
- **Make It My Personal Vehicle** (EXP): the car you're driving becomes Jason's or Lucia's own, by [fraustiz](https://github.com/fraustiz) ([#419](https://github.com/ACDevkit/Kerosene/pull/419); [#279](https://github.com/ACDevkit/Kerosene/issues/279), [#450](https://github.com/ACDevkit/Kerosene/issues/450), [#582](https://github.com/ACDevkit/Kerosene/issues/582))
- **Pause Mission Timers** ([#536](https://github.com/ACDevkit/Kerosene/pull/536); [#387](https://github.com/ACDevkit/Kerosene/issues/387), [#466](https://github.com/ACDevkit/Kerosene/issues/466)), **Match PC Clock, Faster Clock and Random Weather** ([#523](https://github.com/ACDevkit/Kerosene/pull/523); [#569](https://github.com/ACDevkit/Kerosene/issues/569)), all EXP, and **Add All** for one kind of clothing ([#495](https://github.com/ACDevkit/Kerosene/pull/495); [#250](https://github.com/ACDevkit/Kerosene/issues/250)), by [maqrashi](https://github.com/maqrashi)
- **Nine more launchers:** Coroq ([#475](https://github.com/ACDevkit/Kerosene/issues/475)), Suspect, Leila and SHADDER Native, all played, and clancy-larp ([#568](https://github.com/ACDevkit/Kerosene/issues/568), [#588](https://github.com/ACDevkit/Kerosene/issues/588)), Mandy, vcrr, Kestrel Next and ReVIve, not played yet. Suspect's own keys: [molotovah](https://github.com/molotovah) ([#625](https://github.com/ACDevkit/Kerosene/pull/625)). `install.bat` also takes launchers it doesn't know by name
- **Room for 30,000 clothes** instead of 5,700, and what only passers-by wear (Wardrobe > Anywhere Options, off at first)
- **Show Startup Notification:** switch the ready message off, by [timorjay](https://github.com/timorjay) ([#577](https://github.com/ACDevkit/Kerosene/pull/577); [#573](https://github.com/ACDevkit/Kerosene/issues/573))
- **Translations:** Chinese by [ReSerendipity](https://github.com/ReSerendipity) ([#561](https://github.com/ACDevkit/Kerosene/pull/561)) and [juzi730](https://github.com/juzi730) ([#602](https://github.com/ACDevkit/Kerosene/pull/602)), Korean by [reikys](https://github.com/reikys) ([#540](https://github.com/ACDevkit/Kerosene/pull/540)), Turkish by [bugycugy](https://github.com/bugycugy) ([#541](https://github.com/ACDevkit/Kerosene/pull/541))

**Fixed**
- **Guns** Kerosene gives you stay after a save, with their parts ([#432](https://github.com/ACDevkit/Kerosene/issues/432), found by [esurfing-BYG](https://github.com/esurfing-BYG)), and Customize Weapons knows the gun you hold ([DineshSolanki](https://github.com/DineshSolanki), [#575](https://github.com/ACDevkit/Kerosene/pull/575))
- **Missions in someone else's look** keep their checkpoints, a likely cause of the emptied inventory ([#454](https://github.com/ACDevkit/Kerosene/issues/454))
- **Outfits** remember a hood up, tucked in and rolled up ([#546](https://github.com/ACDevkit/Kerosene/issues/546)), and take everything of the last one off
- **Looks:** Revert to Yourself brings back tattoos, make-up and nails, hair no longer flickers, Body Shape stays after a load ([akarakalp](https://github.com/akarakalp), [#421](https://github.com/ACDevkit/Kerosene/pull/421); [#415](https://github.com/ACDevkit/Kerosene/issues/415), [#452](https://github.com/ACDevkit/Kerosene/issues/452)), and children always keep their clothes ([maqrashi](https://github.com/maqrashi), [#494](https://github.com/ACDevkit/Kerosene/pull/494))
- **Auto Drive** slows down for bends, brakes for people and goes round stopped cars ([chendaleiQ](https://github.com/chendaleiQ), [#181](https://github.com/ACDevkit/Kerosene/pull/181); [D-E-N-U](https://github.com/D-E-N-U), [#229](https://github.com/ACDevkit/Kerosene/pull/229); [akarakalp](https://github.com/akarakalp), [#420](https://github.com/ACDevkit/Kerosene/pull/420); [#351](https://github.com/ACDevkit/Kerosene/issues/351), [#572](https://github.com/ACDevkit/Kerosene/issues/572))
- **Vehicles:** saved ones come back with every part ([#490](https://github.com/ACDevkit/Kerosene/pull/490)), tire sets go on whole ([#488](https://github.com/ACDevkit/Kerosene/pull/488)), both by [maqrashi](https://github.com/maqrashi), and wheels no longer scrape the road ([#363](https://github.com/ACDevkit/Kerosene/issues/363), [#146](https://github.com/ACDevkit/Kerosene/issues/146))
- **Crashes and freezes:** after about a thousand pieces of clothing, or a 65th on one person ([Infiexe](https://github.com/Infiexe), [#551](https://github.com/ACDevkit/Kerosene/pull/551)), with VI Emotes ([#564](https://github.com/ACDevkit/Kerosene/issues/564)), and possible ones with Drivetrain & Sound ([#486](https://github.com/ACDevkit/Kerosene/pull/486)) and vehicles that can't hold parts ([#492](https://github.com/ACDevkit/Kerosene/pull/492)), by [maqrashi](https://github.com/maqrashi), and Saved Character Looks ([sadlynotbased](https://github.com/sadlynotbased), [#444](https://github.com/ACDevkit/Kerosene/pull/444))
- **Keys and controllers:** in native versions the menu's arrow keys no longer open the phone ([UnexpectedRobot](https://github.com/UnexpectedRobot), [#558](https://github.com/ACDevkit/Kerosene/pull/558); [#574](https://github.com/ACDevkit/Kerosene/issues/574), [#576](https://github.com/ACDevkit/Kerosene/issues/576), [#624](https://github.com/ACDevkit/Kerosene/issues/624)), and B and pad combos stay out of the game ([A6uh](https://github.com/A6uh), [#533](https://github.com/ACDevkit/Kerosene/pull/533), [#548](https://github.com/ACDevkit/Kerosene/pull/548); [#566](https://github.com/ACDevkit/Kerosene/issues/566))
- **LARP More Better 0.9** installs and updates again ([#570](https://github.com/ACDevkit/Kerosene/issues/570)), an old loader that can stop it at the start is taken out ([#594](https://github.com/ACDevkit/Kerosene/issues/594), not confirmed yet), and **Vodka Continued** and **Tequila** work, native versions and Linux scripts included
- **Cash & Bank** keeps working next to WardrobeStudio ([Paradox101](https://github.com/Paradox101), [#579](https://github.com/ACDevkit/Kerosene/pull/579))
- **Stutters:** less work each frame, and **ViceHook 0.38.0** in both zips ([#438](https://github.com/ACDevkit/Kerosene/issues/438), [#549](https://github.com/ACDevkit/Kerosene/issues/549), [#585](https://github.com/ACDevkit/Kerosene/issues/585); not confirmed yet)

Copied Kerosene into LARP More Better 0.9 by hand? Run `install.bat` from the new zip once. After that, `update.bat` works.

**Changed:** the description box fits its text, one pad button as a hotkey says what you lose, and `update.bat` looks again with the newest installer before it gives up.

**Not fixed yet:** a saved police car's paint ([#412](https://github.com/ACDevkit/Kerosene/issues/412)). Thank you to everyone who sent code, translations and reports: [credits](docs/CREDITS.md).

## New in 0.15.0

- **KERO Radio:** your own songs as a station on the car radio (the idea: [akarakalp](https://github.com/akarakalp), [#166](https://github.com/ACDevkit/Kerosene/pull/166))
- **Handling Tuner**, with **Surface Grip** by [Daniel210191](https://github.com/Daniel210191) ([#302](https://github.com/ACDevkit/Kerosene/pull/302)), a **Police Siren** you can take off again by [Zenitharr-git](https://github.com/Zenitharr-git) ([#458](https://github.com/ACDevkit/Kerosene/pull/458), [#459](https://github.com/ACDevkit/Kerosene/pull/459)), and **My License Plate**
- **Police heat** clears again, by [Bungeetaco](https://github.com/Bungeetaco) ([#394](https://github.com/ACDevkit/Kerosene/pull/394)), and **Never Hungry** by [selebate](https://github.com/selebate) ([#328](https://github.com/ACDevkit/Kerosene/pull/328))
- **Body Presets** by [akarakalp](https://github.com/akarakalp) ([#165](https://github.com/ACDevkit/Kerosene/pull/165)), **Clothes Only** outfits by [Syarx](https://github.com/Syarx) ([#313](https://github.com/ACDevkit/Kerosene/pull/313)), **Always Shoeless** by [mokkamokacaffe](https://github.com/mokkamokacaffe) ([#374](https://github.com/ACDevkit/Kerosene/pull/374)), **Skip Cutscenes** by [SixEyedVixen](https://github.com/SixEyedVixen) ([#400](https://github.com/ACDevkit/Kerosene/pull/400))
- **Addon API 1.4:** [the addons guide](https://kerosene.gg/docs/addons/)

Everything else, with credits, and older releases: the [changelog](CHANGELOG.md).

## Install and update

**New: the [Kerosene Installer](https://github.com/ACDevkit/Kerosene-Installer/releases/latest)**, an app that installs and updates Kerosene for you.
LARP More Better 0.9 and the launchers new in 0.15.5 need version 2.0.0 or newer. With the zip:

1. Download the zip for your emulator (above) and extract it anywhere, such as Downloads.
2. Double-click **`install.bat`**. Press **1** to let it find your game, or **2** and drag in your emulator's `.exe`
   (`vodka.exe`, `larp.exe`, `victory.exe`, `darner.exe`, `Shadder.exe`...). It backs up anything it replaces and
   needs no admin rights.
3. Start the game and press the menu key:

| Emulator | Menu key |
|---|---|
| larp and its forks, Vodka, Vodka Continued, Tequila, vodka-rdna, SHADDER | **F4** |
| Nerr | **F11** on Nerr 7, **F5** on older ones |
| darner | **F6** |
| VIctory, foxhound, Ocean Drive, Coroq | **F7** |
| Suspect | **F6** with Suspect Native, **F4** with Suspect Classic |
| Leila | **F3** |
| clancy-larp, vcrr, Kestrel Next, ReVIve | **F4** (clancy-larp's native version: **F6**) |
| Mandy | **F2** |
| DarlingLucia | **F9** |
| Any emulator, on a pad | **RB + d-pad left** (R1 + left) |

**To update:** close the game and double-click **`update.bat`** in your `Kerosene` folder. Your settings, saved
outfits, vehicles and weapons are kept.

**On Linux** (Wine, Proton, Steam Deck): use the same zips and run **`bash install.sh`**, and later
**`bash update.sh`**.

Installing by hand, which `.exe` to drag in, and troubleshooting: the [install docs](https://kerosene.gg/docs/#install),
or `INSTALL.txt` in the zip ([release/INSTALL.txt](release/INSTALL.txt); larp and its forks:
[release/INSTALL-larp.txt](release/INSTALL-larp.txt)). Keep only **one** copy of Kerosene in your mods folder.

## Features

- **Player:** God Mode, health regeneration, armour, consumables, Never Hungry, No Ragdoll, No Vehicle Ejection, Run Speed up to 5x,
  Sprint Indoors, Super Jump with Explosive Landing, Unlimited Focus, Clean Up, invisibility, wanted level (up to 6 stars, with a
  lock), Heat, Criminal Profile, Training Levels, Relationship, Swap Character, Noclip, First Person, cash and BuckMe
- **Model Changer:** become any of 2,540 peds, 304 animals among them (with controls to attack, jump, call and fly);
  Wear Their Look, Play as or Copy the Nearest NPC, Saved NPCs, Saved Character Looks, Restore Character
- **Wardrobe:** the game's whole 6,311-piece catalog for Jason, Lucia and any ped, plus 10,001 NPC pieces (police, SWAT
  and military gear, novelty masks, animal costumes); outfits saved 1:1, changes kept in your save, Add All to
  Wardrobe, Character Looks, Take Off Everything, Body Layers, Body Shape (EXP) with Body Presets, Clothes Only outfits, Always Shoeless, and the game's own
  Wardrobe, Clothes, Barber, Nails and Tattoo menus anywhere (EXP)
- **Weapons:** all 130 weapons and their 130 unique variants, with pictures; Customize Weapons (every part, finish,
  colour and camo, with stats and the game's own builds); Saved Weapons and Loadouts (200 each, saved 1:1); No Spread
  and No Recoil, infinite ammo, Aim Assist, explosive and incendiary rounds, one-hit kills
- **Vehicles:** all 327 models by their real names, each with its picture from the game, every version and preset
  (police, taxi, lifeguard...); a Mod Shop with every slot, part and rim style; Wheels & Tires, Saved Vehicles (up to
  200), Brake Power, repair and performance, Always Clean, custom paint, nitrous, Police Siren, KERO Radio, Auto Drive, Handling Tuner, your own license plate, Surface Grip, Vehicle Jump, fuel
  and keys, Mod Shop Anywhere (EXP) and Make It My Personal Vehicle (EXP). **Drivetrain & Sound:** manual gearbox and clutch, launch control, traction and stability control, exhaust
  pops and burble, and a tachometer
- **Spawner:** vehicles, peds and bodyguards who follow and fight for you, and Heal Bodyguards; Spawn by Hash for anything the game has, by
  hash or name; the Item Spawner's 1,627 items (STAKS cards, treasures, magazines, books, valuables, story items)
- **Teleport:** to the waypoint or 1,414 named places, saved spots, coordinates, and undo; always lands on the ground
- **World:** time and every weather, Match PC Clock, Faster Clock and Random Weather (EXP), falling snow (EXP), Fix Game Weather, No Restricted Areas (EXP), Clear Area, Reveal
  Map, Open Nearest Vault, traffic and ped density, riots, gravity
- **Mission:** Auto-Skip When You Fail, Skip Cutscenes, Pause Mission Timers (EXP), Force Mission Fail (EXP)
- **Director tools:** screenshots, freecam, Ghost Observer, Clean Recording Mode, slow motion, speedometer, ESP and minimap blips,
  1,424 animations, NPC Inspector
- **Spooner:** place, drag, rotate, freeze and attach objects, vehicles and peds from a free camera, with a searchable
  browser of about 4,800 objects and every vehicle and ped; works on a controller too
- **Sandbox:** 24 toys, from Tornado, Black Hole and Vehicle Gun to Super Punch, Telekinesis, Meteor Shower and Zombie
  Mode
- **Menu:** Search All (type to find anything in the menu), Favorites, Remember Options, Key Bindings, hotkeys on
  keyboard or pad, 11 languages, themes, addons, the Workshop, Export Diagnostic Log, and Reset Kerosene

Every feature and its status: [docs/FEATURES.md](docs/FEATURES.md) and [kerosene.gg](https://kerosene.gg/#status).
No badge means checked in game; **EXP** means built on game functions not yet confirmed in game (Settings >
Experimental Options can lock them); **N/A** means the game has no function for it yet in 1.0.2.1. *Settings > Advanced
> Diagnostics* checks them live.

## Languages

English, 简体中文, 한국어, Français, Deutsch, Italiano, Polski, Español (Latinoamérica), Português (Brasil), Русский and
Türkçe. Choose one in **Settings > Language**, then reload the plugins. Newer texts still show in English: about 200 in Chinese, Korean and Turkish, about 1,250 in the others.
Item, weapon, vehicle and clothing names are the game's own in each language where Kerosene has them; people's and
places' names stay in English. To translate or fix a translation: [docs/TRANSLATING.md](docs/TRANSLATING.md).

## Controls

| | Keyboard | Pad (Xbox / PlayStation) |
|---|---|---|
| Open / close | your emulator's key (see Install)* | RB + d-pad left (R1 + left)* |
| Move / change a value | Arrows (or Num 8 2 4 6) | d-pad |
| Select / back | Enter (Num 5) / Backspace or - (Num 0) | A / B (cross / circle) |
| Search All / Favorites | / on any page / = on any row (Shift+= for the page) | Main Menu > Search All / Favorites |
| Noclip and freecam | WASD; Space or E up, Ctrl or Q down; Shift fast, Alt slow; in Noclip . is faster and , slower | sticks and triggers |
| Take Screenshot | none until you pick one in Settings > Hotkeys | the same |
| Hotkeys and Key Bindings | keys you choose* | one or two buttons you choose* |

\* Change them in **Settings > Hotkeys** (addons' own: **Settings > Hotkeys > Addon Hotkeys**). The default keys avoid
your emulator's own. The full list, and the Spooner's controls: the [hotkey docs](https://kerosene.gg/docs/#hotkeys).
Xbox, PlayStation and Switch Pro pads work over USB or Bluetooth with nothing extra to install, and WASD still drives
while the menu is open.

## Workshop, themes and addons

- **Workshop:** Main Menu > Workshop installs and updates themes and addons from
  [kerosene.gg/workshop](https://kerosene.gg/workshop/). Every file is checked against a list kerosene.gg signs, and
  your addon settings survive updates. To publish something there: [docs/WORKSHOP.md](docs/WORKSHOP.md).
- **Themes:** pick one in Settings > Appearance > Theme, make your own in the Theme Studio, or write a `.ini` by hand
  (the [themes guide](https://kerosene.gg/docs/themes/), also `Kerosene\themes\README.txt`).
- **Addons:** plugins that add pages, spawn things, draw on screen and have hotkeys. Put the addon's `.asi` next to
  `Kerosene.asi`, or install it from the Workshop; only install addons you trust. Making one takes one C header and two
  functions. **Addons > Addon Details** shows what each one is changing. Since 0.15.0 what an addon changed
  through Kerosene goes back when it stops; what it spawned, and plates it set, stay. For makers: the [addons guide](https://kerosene.gg/docs/addons/), [docs/ADDONS.md](docs/ADDONS.md) and `examples\`, where **[Street Race](examples/street-race/README.md)** is a whole game made with addon API 1.4
  (addon API by [NaVAWU](https://github.com/NaVAWU), #30; spawning by [Kyuhl](https://github.com/Kyuhl), #102).

## Building from source

Install Visual Studio 2022 or newer (or the Build Tools) with **Desktop development with C++**, then double-click
`build.bat`: it writes `build\Kerosene.asi` (the ViceHook SDK is in `sdk\vicehook`). `release.bat` makes the two zips
and their SHA-256 list in `dist\`. On Linux or macOS, `make` builds the same `Kerosene.asi` with clang-cl and
[xwin](https://github.com/Jake-Shadle/xwin) (saucecode's #118). The first build downloads the pinned SafetyHook 0.7.0
source zip that Drivetrain & Sound uses (hash-checked; put it in `build\` to build offline). The code layout and research
notes: [docs/DEVELOPING.md](docs/DEVELOPING.md).

## Credits

- [ViceHook](https://github.com/0x000NULL/vicehook) (MIT): the script hook Kerosene runs on (the zips include it).
- ScriptHook VI's GTA VI NativeDB (CC BY 4.0): native names. ViceViewerVI / OpenVI-CE name list (MIT): model names.
  [vicerpf](https://github.com/0x000NULL/vicerpf) by Ethan Aldrich (MIT): the archive tool behind the data scripts.
- [bcpack-rs](https://github.com/Ahmet-Dedeler/bcpack-rs) by Ahmet Dedeler (MIT OR Apache-2.0): the reader of the
  game's picture store behind Vehicle Pictures (`src/ttpf.cpp` is a C++ port), with Microsoft's
  [silicon-rans](https://github.com/microsoft/silicon-rans) (MIT) rANS tables.
- [GTA VI Landmarks Data](https://map.gtadb.org) (CC BY 4.0) by gtadb.org and contributors: the positions in
  `locations.txt` (reformatted, with regions and categories added).
- [SafetyHook](https://github.com/cursey/safetyhook) by cursey (BSL-1.0), with
  [Zydis](https://github.com/zyantific/zydis) and [Zycore](https://github.com/zyantific/zycore-c) (MIT): Drivetrain &
  Sound's game callbacks.
- [VIper Manual Transmission](https://github.com/viper-mods/mod-manual-transmission) by viper-community
  (GPL-3.0-or-later): the research Drivetrain & Sound's gearbox, clutch, truck equipment and exhaust build on (none of
  its code is in Kerosene); it credits bobinson for the request, tuning and playtesting.
- Everyone who sent code, research, translations and reports: **[docs/CREDITS.md](docs/CREDITS.md)**. Thank you.

`release\THIRD-PARTY.txt` has the details and licences. Kerosene is not affiliated with Rockstar Games or Take-Two. It
is for story mode only and never touches online play. This repository contains no game archives
or executables. The names and IDs of items, weapons, vehicles, people and clothing were read from the game; the scripts
in `tools/` read your own copy.

## Licence

Kerosene is MIT-licensed (`LICENSE`), copyright (c) 2026 ACDevkit and the Kerosene contributors. The official source is
[github.com/ACDevkit/Kerosene](https://github.com/ACDevkit/Kerosene) (mirrored at
[git.kerosene.gg/ACDevKit/Kerosene](https://git.kerosene.gg/ACDevKit/Kerosene)), and the official site is
[kerosene.gg](https://kerosene.gg). Forks and rebuilds are welcome under the MIT terms: keep the copyright and
permission notice in `LICENSE`, and keep the third-party credits above and in `release\THIRD-PARTY.txt`, which carry
their own terms (the NativeDB and the landmarks data need attribution under CC BY 4.0). Third-party parts keep their own
licences.
