# Taffer's Engine

Fixes and additions for Thief: The Dark Project Remastered that work at the engine level, and the base for Taffer's Co-op. It is a `dxgi.dll` that the game loads from its own folder, plus a small mod (`tfengine.kpf`) with its menu pages.

## What it does

- **Extras > Mods shows each mod's picture.** The game shows its default picture for every mod in the mods folder.
- **Script overlays stay right.** Removing one script overlay item, such as a mod's HUD icon, no longer blanks the picture of another or gives it a third item's picture.
- **Shop pictures after a scroll.** Shop rows scrolled into view with the mouse wheel get their item pictures.
- **A sorted shop.** The shop's lists are sorted by type (arrows, bombs and thrown tools, potions, tools, maps and notes, everything else), then in the order the campaign first offers each item. Black Market offers come right after the regular item.
- **With Taffer's Engine enabled in Extras > Mods:** Taffer's Economy's saved gold and the fence's cuts sit in boxes beside Cash instead of in your starting gear, Black Market offers carry a ribbon, and Extras > Taffer's Engine has a settings page.

The settings are in `tfengine.txt` in the game's Saved Games folder; [tfengine/README.txt](tfengine/README.txt) lists them.

## Installing

1. Download `tfengine-<version>.zip` from the releases.
2. Unpack it into the game folder, e.g. `...\steamapps\common\Thief The Dark Project Remastered\`. It adds `dxgi.dll` next to `Thief1Remastered.exe` and `tfengine.kpf` to the `mods` folder.
3. Start the game, open Extras > Mods, select TFENGINE under Available Mods, click Add, then Apply.

To remove it, delete `dxgi.dll` and `mods\tfengine.kpf`. [Taffer's Co-op](https://github.com/IanGleeson/taffer-thief-coop) includes the engine: with co-op installed, its `dxgi.dll` is the one to keep.

## About dxgi.dll

Windows loads a `dxgi.dll` from the game folder into the game in place of its own. It's worth knowing what this one does before you install it.

- It passes everything Windows expects from `dxgi.dll` on to the system's own copy, so the game's graphics work as before.
- It changes the game only in memory while the game runs, never the game's files. It finds the places it changes by byte pattern and checks the bytes before it changes them; with a game version where one isn't found, that one fix stays off and the rest work. The settings page's Engine tab shows which are on.
- It has no network code and uses only Windows' basic libraries (kernel32, advapi32). It writes its own files only: its log (`tfengine_<number>.log`) and settings (`tfengine.txt`) in the game's Saved Games folder, and the settings page's state in the game folder's `tfengine` folder.
- All of its source is in this repository, and you can build it yourself.

## Building

- In a Visual Studio 2022 x64 prompt (`vcvars64.bat`): `cl /nologo /O2 /W3 /LD tfe_main.c /Fe:dxgi.dll /link /NOLOGO`
- The download: `python -I package.py` writes `dist/tfengine-<version>.zip`.
- After a game update: `python -I sigs/make_sigs.py <old build dir> <new build dir> --write` makes the patterns again from `sigs/tfe_sigs.txt` (the addresses in the build they were first found in) and reports any it can't find; `sigs/test_sigs.c` checks a build offline.

## Files

- `tfe_main.c`: the engine-only `dxgi.dll` (start-up).
- `tfe_core.c`: the exports, log, settings, the address resolver's use, code patching, the game's services and console commands.
- `tfe_fixes.c`: the fixes and features above, and the menu-file route that reads `tfengine.kpf`'s pages.
- `tfe_sigs.c`, `tfe_sigs.h`, `sigs/`: the game addresses by byte pattern.
- `tfengine/`: the mod's files (menu pages, the ribbon picture and the Mods-page picture with their sources in `art_src/`).
- [analysis/engine-plugins.md](analysis/engine-plugins.md): research for the planned plugin interface, so other native mods can build on the engine instead of shipping their own `dxgi.dll`.
- [docs/devlog.md](docs/devlog.md): the development log. The engine's history before this repository (proxy v46-v52) is in Taffer's Co-op's log.
