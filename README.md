# Taffer's Engine

Fixes and additions for Thief: The Dark Project Remastered that work at the engine level, and the base for Taffer's Co-op. It is a `dxgi.dll` that the game loads from its own folder, plus a small mod (`tfengine.kpf`) with its menu pages.

## What it does

- **Extras > Mods shows each mod's picture.** The game shows its default picture for every mod in the mods folder.
- **Script overlays stay right.** Removing one script overlay item, such as a mod's HUD icon, no longer blanks the picture of another or gives it a third item's picture. Mods' scripts can have 256 overlay items at once instead of the game's 64, and every one of them gets its picture, however many are made at the same moment (the game drew only the first 15 of a frame), and can load 1024 different pictures for them instead of 128. An item a script leaves out for a frame, or that was on screen when the pause menu opened, keeps its picture and size (the game showed it blank once drawn again). Items made from a picture with soft edges or shadows keep them: the game kept little more than the fully opaque pixels, and could show such an item not at all. A mod's script can take one of its overlay handlers away while the handlers are running (when a feature is switched off, for example); the game crashed or skipped other handlers for a frame.
- **Textures.** Uncompressed 32-bit `.dds` textures (used by some texture packs and Thief II material) load with their own colours; the game swapped red and blue in them and could crash.
- **Shop pictures after a scroll.** Shop rows scrolled into view with the mouse wheel get their item pictures.
- **A shop mods can arrange and mark.** A mod can have the shop's lists sorted by type and price (Taffer's Tweaks does), place its own items, add types and Black Market stand-ins, and tag rows that its own stylesheet styles (Taffer's Economy's boxes and ribbon), all in `tfengine/shop.json` ([docs/shop.md](docs/shop.md)). The engine itself changes nothing in the shop.
- **A Lua bridge for the menus.** Menu pages call `tfe_call(name, ...)` to ask the engine or a plugin for something, quest values among them; the settings page works this way.
- **Scripts can ask the engine.** Mods' scripts get a `TfEngine` table: the engine's version, settings (read and changed), a line in its log, and what plugins offer the menus ([docs/scripts.md](docs/scripts.md)). The game's scripts had no way to reach it.
- **Events for scripts.** Garrett gets messages when a mission starts, is loaded from a saved game or ends (won, died, restarted), when an objective changes and when a mod's setting changes, and at a mission's start, what was bought in the shop ([docs/scripts.md](docs/scripts.md)). The game's scripts couldn't tell a new mission from a loaded one.
- **Keys for mods' actions.** A mod lists actions in `tfengine/actions.json`; they appear in Options > Controls > Keyboard Bindings, players bind keys to them like the game's own (saved in `user.bnd`), and a key press reaches the mod's scripts ([docs/keys.md](docs/keys.md)). Mods had to use fixed keys.
- **Settings for mods.** A mod lists its settings in `tfengine/settings.json` and they appear on the settings page's Mods tab; the engine saves them, and the mod's scripts and pages read them ([docs/settings.md](docs/settings.md)). Plugins declare theirs the same way.
- **Map pages in any order.** A mod's script can list a map page anywhere among the mission's pages and hide others (mission quest values; [docs/menu-mods.md](docs/menu-mods.md)): the game showed only its first-to-last run, so new pages could only go at either end.
- **Menu pages from every mod.** The game never reads menu pages from mods. With the engine, any mod that is on in Extras > Mods can replace a menu file, every mod's `modscript.lua` runs (the game's hook for mods had room for one), and a mod can add to a page with `menu/ext/<page>.lua` instead of replacing it, including to the rows a page builds from the game's data once they exist (`"ready"`), and hears when the page is hidden or closed, a setting or the language changes, a key or gamepad button is pressed, or something is bought in the shop. See [docs/menu-mods.md](docs/menu-mods.md).
- **Tabs and buttons for mods.** A mod adds tabs beside the pause menu's Objectives and Map and beside Options' Game, Controls, Video and Audio (`tfengine/tabs.json`), drawn with plates cut from the game's own frame art, and buttons to the main menu, Extras and the pause menu (`tfengine/menu_entries.json`), or takes one of the game's away. When more buttons than fit, arrows beside the column turn its pages ([docs/menu-mods.md](docs/menu-mods.md)). The game's tabs were painted into its frames.
- **Pages that look like the game's.** Every menu page gets the interface library: tab bars, framed boxes, plate buttons and popup frames in the game's own look, and the game's frame art by name, cut from the player's own files ([docs/ui.md](docs/ui.md)). A mod can also extend every page built on a template at once, its own templates included.
- **Mods' text in every language.** A mod's `localization/<language>.txt` adds its `$` text to the game's languages ([docs/menu-mods.md](docs/menu-mods.md), section 9). The game read only its own language files.
- **Plugins.** Other native mods load as plugins (DLLs in `tfengine\plugins` in the game folder) instead of each needing its own `dxgi.dll`, and can hook the same game functions without breaking each other. Taffer's Co-op is one. See [Plugins](#plugins).
- **With Taffer's Engine enabled in Extras > Mods:** Extras > Taffer's Engine has a settings page for the settings mods and plugins declare, mods can add to menu pages (scripts and stylesheets) and mark the shop's rows, and the shop's description box follows a buy or sell.

For script modders: [docs/scripts.md](docs/scripts.md) lists game behaviour scripts run into and what the engine changes.

The settings are in `tfengine.txt` in the game's Saved Games folder; [tfengine/README.txt](tfengine/README.txt) lists them.

## Installing

1. Download `tfengine-<version>.zip` from the releases.
2. Unpack it into the game folder, e.g. `...\steamapps\common\Thief The Dark Project Remastered\`. It adds `dxgi.dll` next to `Thief1Remastered.exe` and `tfengine.kpf` to the `mods` folder.
3. Start the game, open Extras > Mods, select TFENGINE under Available Mods, click Add, then Apply.

To remove it, delete `dxgi.dll`, the `tfengine` folder and `mods\tfengine.kpf` (that removes its plugins too). [Taffer's Co-op](https://github.com/IanGleeson/taffer-thief-coop)'s download includes the engine.

## Plugins

A plugin is a 64-bit DLL written for Taffer's Engine, placed in `tfengine\plugins` in the game folder. The engine loads plugins when the game starts, before the game's own code runs. A DLL in that folder that doesn't export `TfePluginLoad` is never loaded. A plugin runs with the same rights as the game, so install only plugins from people you trust.

The settings page's Plugins tab lists every plugin, with an On / Off switch that counts from the next start (1.10.0). Plugins that [Taffer's Co-op](https://github.com/IanGleeson/taffer-thief-coop) downloaded from a friend's game are listed under their own heading, with the player they came from; they sit in `tfengine\plugins_downloaded`, start switched off, and Remove deletes one at the next start. A downloaded copy runs only while its file is the one that was accepted (its SHA-256). To remove an installed plugin, delete its DLL.

For modders: [docs/plugins.md](docs/plugins.md) explains how to write one, [tfe_api.h](tfe_api.h) is the interface (version 5), and [examples/hello](examples/hello/hello.c) is a small working plugin.

## Other dxgi.dll mods

Some other mods also work by being `dxgi.dll` in the game folder: ReShade, Luma, Malya03's mouse fix. Only one file can have that name, so keep this engine's and rename the other mod's to `dxgi_chain.dll`. The engine then passes the game's graphics calls on to it, and both work. A `dxgi_reshade.dll` (the name Malya03's mouse fix passes its own calls on to) is picked up too, and any other file name in the game folder can be set with `dxgiChain=<file name>` in `tfengine.txt`. The settings page's Engine tab shows where the calls go ("Graphics calls go to"), and the engine's log says so at start-up.

The other mod is loaded by the engine, after it, and can't be a copy of the engine itself (the engine refuses one). Tried so far:

- **ReShade 6.9.0** works as `dxgi_chain.dll`, with the game on Direct3D 11 or Vulkan. Keep the `ReShade.ini` its installer puts in the game folder: under any name other than `dxgi.dll`, ReShade starts only when that file is there.
- **thief_mousefix 3.7** loads as `dxgi_chain.dll` and passes calls on to a `dxgi_reshade.dll` itself, but then turns itself off: it hooks the game's menu file loader, which this engine hooks too (for menu pages from mods), and it only patches a game where nobody else has. Its log says "game code differs (game updated?), nothing patched".
- Luma hasn't been tried.

## Smart App Control

Windows 11's Smart App Control blocks programs and DLLs that aren't signed. This `dxgi.dll` isn't signed, and neither are plugins such as `tfcoop.dll`, so on a PC where Smart App Control is on, Windows may refuse to load them: the game then starts without the engine or doesn't start, and no `tfengine_<number>.log` is written. Nightdive's notes for game update 1.1.2 say the same about some of the game's own files. The setting is in Windows Security > App & browser control > Smart App Control. Whether to turn it off is your decision; on many Windows versions it can't be turned back on without resetting Windows.

## About dxgi.dll

Windows loads a `dxgi.dll` from the game folder into the game in place of its own. It's worth knowing what this one does before you install it.

- It passes everything Windows expects from `dxgi.dll` on to the system's own copy (or to another mod's `dxgi.dll`, when you set one up as above), so the game's graphics work as before.
- It changes the game only in memory while the game runs, never the game's files. It finds the places it changes by byte pattern and checks the bytes before it changes them; with a game version where one isn't found, that one fix stays off and the rest work. The settings page's Engine tab shows which are on.
- It has no network code and uses only Windows' basic libraries (kernel32, advapi32). It writes its own files only: its log (`tfengine_<number>.log`) and settings (`tfengine.txt`) in the game's Saved Games folder, and the settings page's state in the game folder's `tfengine` folder.
- It loads the DLLs in `tfengine\plugins`, and the other mod's `dxgi.dll` when you set one up, and nothing else. A plugin is code someone else wrote: what's written here applies to the engine, not to them.
- All of its source is in this repository, and you can build it yourself.

## Building

- In a Visual Studio 2022 x64 prompt (`vcvars64.bat`): `cl /nologo /O2 /W3 /LD tfe_main.c /Fe:dxgi.dll /link /NOLOGO`
- The example plugin: `cl /nologo /O2 /W3 /LD /I. examples\hello\hello.c /Fe:hello.dll /link /NOLOGO`
- The download: `python -I package.py` writes `dist/tfengine-<version>.zip`.
- After a game update: `python -I sigs/make_sigs.py <old build dir> <new build dir> --write` makes the patterns again from `sigs/tfe_sigs.txt` (the addresses in the build they were first found in) and reports any it can't find; `sigs/test_sigs.c` checks a build offline.

## Files

- `tfe_main.c`: the `dxgi.dll` (start-up).
- `tfe_core.c`: the exports, logs, settings, the address resolver's use, code patching and the shared hooks, the game's services and console commands.
- `tfe_api.h`, `tfe_plugins.c`: the plugin interface and the loader; `docs/plugins.md`, `examples/hello/`.
- `docs/menu-mods.md`: menu pages, modscript.lua, page and template extensions, menu tabs, menu entries and translated text in a kpf mod; `docs/ui.md`: the interface library (`tfengine/menu/lua/tfe_ui.lua`, `rcss/tfe_ui.rcss`); `docs/art-names.md`: the game's art by name (`rcss/tfe_art.rcss`, written by `tools/art_pieces.py`, which checks each piece against the game's art; its pictures stay local); `docs/shop.md`: a mod's place in the shop (tfengine/shop.json); `docs/settings.md`: a mod's settings (tfengine/settings.json); `docs/scripts.md`: notes for script mods (changing scripts from OnBeginScript, overlay handlers, soft-edged overlay items).
- `tfe_fixes.c`: the fixes and features above, and the menu-file route that reads `tfengine.kpf`'s pages.
- `tfe_sigs.c`, `tfe_sigs.h`, `sigs/`: the game addresses by byte pattern.
- `tfengine/`: the mod's files (menu pages, and the Mods-page picture with its source in `art_src/`).
- [analysis/ui-for-mods-plan.md](analysis/ui-for-mods-plan.md): the plan for 1.9.0's interface for mods.
- [analysis/engine-plugins.md](analysis/engine-plugins.md): the research behind the plugin interface, menu pages from every mod, page extensions and the Lua bridge (all built since; the devlog has how each turned out).
- [docs/devlog.md](docs/devlog.md): the development log. The engine's history before this repository (proxy v46-v52) is in Taffer's Co-op's log.
