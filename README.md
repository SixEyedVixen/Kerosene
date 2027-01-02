# Kerosene v0.15.7-alpha

<p align="center">
  <img src="https://github.com/user-attachments/assets/eb4a60bf-39e7-4843-a749-6da4acd803c0" alt="Kerosene.gg" width="55%">
</p>

<p align="center">
  <img src="https://github.com/user-attachments/assets/f621d164-2937-499f-af61-2add7eb7fcc9" alt="Kerosene menu: Main Menu, Search All, Favorites, Vehicle and Wardrobe" width="100%">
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

## Download

Kerosene runs on GTA VI 1.0.2.1 (the Xbox Series build). Pick the zip for your emulator:

| You play on | Download |
|---|---|
| **CNF 2.0**, **larp** and its forks (Nerr, larp-more-better, larp-amd, MiniXS, LarpCity, bandaid), **Vodka**, **Vodka Continued**, **Tequila**, **vodka-rdna**, **SHADDER** | [`larp.zip`](https://kerosene.gg/download/) |
| **VIctory**, **foxhound**, **Ocean Drive**, **darner** | [`victory-darner.zip`](https://kerosene.gg/download/victory-darner) |
| **Coroq**, **Suspect**, **Leila**, **EngineHook**, **DarlingLucia**, **VIctory Bogdy**, **clancy-larp**, **Mandy**, **vcrr**, **Kestrel Next**, **ReVIve** | Either one |

## Install

1. Extract the zip anywhere and double-click **`install.bat`**. It finds your game, and tells you if it's the wrong zip.
2. Start the game. The message at the start shows your menu key (**F4** on most emulators), or press **RB + d-pad left** on a pad.

**To update:** close the game and run **`update.bat`** in your `Kerosene` folder. Your settings and saves are kept.

**On Linux:** run `bash install.sh`, and later `bash update.sh`.

Prefer an app? Get the [Kerosene Installer](https://github.com/ACDevkit/Kerosene-Installer/releases/latest). Every menu key, installing by hand and help: the [install docs](https://kerosene.gg/docs/#install).

## New in 0.15.7

- **Extra protection for your mods folder:** Block Known Bad Files keeps files known to be bad out. Nothing is deleted, and nothing about you is sent
- **Two more launchers:** **EngineHook** (either zip, menu on **F4**) and **CNF 2.0** (`larp` zip, menu on **F7**; [#685](https://github.com/ACDevkit/Kerosene/issues/685))
- **Add All to Wardrobe** reminds you to save first ([#667](https://github.com/ACDevkit/Kerosene/issues/667), [#655](https://github.com/ACDevkit/Kerosene/issues/655))

**Fixed:**

- **Noclip** stops when you let go, and Noclip, Freecam and Spooner Mode go where you look ([#658](https://github.com/ACDevkit/Kerosene/pull/658) by A6uh, [#432](https://github.com/ACDevkit/Kerosene/issues/432))
- **Auto Drive** no longer crawls after it brakes hard ([#686](https://github.com/ACDevkit/Kerosene/issues/686), [#572](https://github.com/ACDevkit/Kerosene/issues/572))
- **Full Upgrade** picks only tire grips made for your vehicle ([#665](https://github.com/ACDevkit/Kerosene/issues/665), [#666](https://github.com/ACDevkit/Kerosene/pull/666) by 3150214587)
- **Body Shape** keeps working after a plugin reload ([#180](https://github.com/ACDevkit/Kerosene/pull/180) by RageMC, [#457](https://github.com/ACDevkit/Kerosene/pull/457) by Infiexe)
- **Pause Mission Timers** works with VISE ([#663](https://github.com/ACDevkit/Kerosene/pull/663) by krsy, [#661](https://github.com/ACDevkit/Kerosene/issues/661))
- **Smaller ones:** the new folders of ReVIve, vcrr, Coroq and Tequila, saved outfits, Reveal Map, cleaner plugin reloads ([#491](https://github.com/ACDevkit/Kerosene/pull/491) by maqrashi) and the log with VISE ([#681](https://github.com/ACDevkit/Kerosene/pull/681) by 3150214587, [#639](https://github.com/ACDevkit/Kerosene/issues/639))

**About Block Known Bad Files:** it gets a signed list from kerosene.gg at the start and every 3 hours, and compares it on your PC. It isn't a virus scanner: it knows only files that are on the list, and one that was there before you started the game may have run once. See what was moved, or switch it off, in **Settings > Advanced**. [More about it](docs/WORKSHOP.md#known-bad-files).

Older versions: the [changelog](CHANGELOG.md), or [kerosene.gg/changelog](https://kerosene.gg/changelog/).

## Features

- **Player:** God Mode, Never Hungry, wanted level, Super Jump, Run Speed, Noclip, First Person, cash
- **Model Changer:** become any of 2,540 peds and animals
- **Wardrobe:** all 6,311 pieces plus 10,001 NPC pieces, saved outfits, and the game's own shops anywhere (EXP)
- **Weapons:** all 130 weapons and their variants, every part and finish, saved loadouts, infinite ammo, Aim Assist
- **Vehicles:** all 327 models with pictures, a full Mod Shop, saved vehicles, Handling Tuner, Drivetrain & Sound, Auto Drive, KERO Radio
- **Spawner:** vehicles, peds, bodyguards and 1,627 items
- **Teleport:** your waypoint, 1,414 named places and your own spots
- **World and missions:** time, weather, traffic, Reveal Map, Skip Cutscenes, Auto-Skip When You Fail
- **Spooner and Sandbox:** build scenes with about 4,800 objects, and 24 toys such as Tornado and Black Hole
- **Director tools:** freecam, screenshots, slow motion, 1,424 animations
- **Menu:** Search All, Favorites, hotkeys, 11 languages, themes, addons and the [Workshop](https://kerosene.gg/workshop/)

**EXP** means not confirmed in game yet. The full list, with each feature's status: [docs/FEATURES.md](docs/FEATURES.md).

## Controls

| | Keyboard | Pad (Xbox / PlayStation) |
|---|---|---|
| Open / close | your emulator's key | RB + d-pad left (R1 + left) |
| Move / change a value | Arrows | d-pad |
| Select / back | Enter / Backspace | A / B (cross / circle) |
| Search All / add to Favorites | / and = | in the Main Menu |

Change them in **Settings > Hotkeys**. All of them: the [hotkey docs](https://kerosene.gg/docs/#hotkeys).

## Make something

- **Addons:** the [addons guide](https://kerosene.gg/docs/addons/) and [Street Race](examples/street-race/README.md), a whole example game
- **Themes:** the [themes guide](https://kerosene.gg/docs/themes/)
- **Translations:** [docs/TRANSLATING.md](docs/TRANSLATING.md)
- **Kerosene itself:** install Visual Studio 2022 or newer with **Desktop development with C++** and run `build.bat`. More: [docs/DEVELOPING.md](docs/DEVELOPING.md)

## Security

Found a security problem? Report it privately: [SECURITY.md](SECURITY.md). It also says how to check your download, what Kerosene connects to, and what to do if you ran something bad.

## Credits

Thank you to everyone who sent code, translations and reports: [docs/CREDITS.md](docs/CREDITS.md).

Kerosene runs on [ViceHook](https://github.com/0x000NULL/vicehook) (MIT). It also uses:

- ScriptHook VI's GTA VI NativeDB ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)): native names
- [GTA VI Landmarks Data](https://map.gtadb.org) by gtadb.org and contributors ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)): places, reformatted with regions and categories added
- [SafetyHook](https://github.com/cursey/safetyhook), [Zydis](https://github.com/zyantific/zydis), [bcpack-rs](https://github.com/Ahmet-Dedeler/bcpack-rs), [silicon-rans](https://github.com/microsoft/silicon-rans), [vicerpf](https://github.com/0x000NULL/vicerpf), the ViceViewerVI / OpenVI-CE name list, and research from [VIper Manual Transmission](https://github.com/viper-mods/mod-manual-transmission)

Details and licences: [release/THIRD-PARTY.txt](release/THIRD-PARTY.txt).

## Licence

[MIT](LICENSE), copyright (c) 2026 ACDevkit and the Kerosene contributors. Forks are welcome: keep the licence and the third-party credits.

Kerosene is for story mode only, has no game files in it, and is not affiliated with Rockstar Games or Take-Two.
