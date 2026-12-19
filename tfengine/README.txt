TAFFER'S ENGINE  1.11.0
======================

WHAT IT DOES
  The menu pages for the engine fixes in Taffer's Engine's dxgi.dll (in the
  Taffer's Engine download, and in Taffer's Co-op's). The game only reads
  menu pages from its own files, so dxgi.dll reads this mod's pages first
  while it is enabled in Extras > Mods.

  The shop:
    - Mods can sort the shop's lists and mark rows that their own pages
      style: Taffer's Tweaks sorts them by type and price, Taffer's Economy
      puts its saved gold and the fence's cuts in boxes beside Cash and a
      ribbon on Black Market offers. The engine changes nothing in the shop
      by itself (since 1.7.0: those settings are now the mods' own).
    - After you buy or sell the last of an item, the description at the
      bottom shows the item that takes its place (the game kept showing the
      one that had gone).

  The map:
    - Mods can put map pages anywhere among a mission's pages and hide
      others (the game shows only its first-to-last run of pages). Needs
      the dxgi.dll from Taffer's Engine 1.8.0.

  Controls:
    - Mods can add their own actions to Options > Controls > Keyboard
      Bindings, at the end of the page under each mod's name. Bind keys to
      them like the game's own; they are saved with the rest. A key a mod
      suggests is bound once, the first time, and only if nothing else
      uses it; this mod does that. Needs the dxgi.dll from Taffer's
      Engine 1.8.0.

  Tabs:
    - Mods can add their own tabs beside the pause menu's Objectives and
      Map (Taffer's Tweaks' Mission Stats is one), and beside Options'
      Game, Controls, Video and Audio. The tabs are drawn with the frame's
      own plates; with more than fit, arrows at the ends scroll the row,
      and PgUp / PgDn and the gamepad's bumpers go through every tab. With
      no mod's tab, the menu is the game's own. Needs the dxgi.dll from
      Taffer's Engine 1.9.0.

  Buttons:
    - Mods can add buttons to the main menu, Extras and the pause menu
      (Taffer's Co-op's Co-op button, and this mod's own link in Extras),
      or take one of the game's away. When there are more than fit,
      arrows beside the column turn its pages (Left / Right, or the
      gamepad's bumpers in the main menu and Extras). Needs the dxgi.dll
      from Taffer's Engine 1.9.0.

  Extras > Taffer's Engine, the settings page:
    Mods    - the settings mods and plugins put here, under each mod's
              name, in the order of Extras > Mods (Taffer's Tweaks' shop
              sorting and rows, Taffer's Economy's boxes and ribbon among
              them). A mod that is off has none here. Left and Right change
              a setting; each one's help line says when a change takes
              effect. A tab longer than the page scrolls.
    Engine  - what dxgi.dll does in this game: each of its fixes, on or
              off, and where the settings file is.
    Plugins - every plugin (see PLUGINS below), on or off. A change counts
              from the next start of the game.

  dxgi.dll also reads menu pages from every mod that is on in Extras >
  Mods (the game only reads its own), runs every mod's modscript.lua (the
  game ran only the first it found), and lets mods add to a game page
  instead of replacing it, with scripts and stylesheets (since 1.9.0 also
  to every page built on one of the game's templates, or a mod's own, at once),
  and adds each mod's own text to the game's languages. Taffer's
  Co-op's page comes in this way. For modders: docs/menu-mods.md in the
  engine's repository, docs/ui.md for pieces that look like the game's own
  (tab bars, frames, buttons, the game's art by name), docs/settings.md for
  a mod's settings on the Mods tab, and docs/shop.md for the shop.

  dxgi.dll's other fixes work without this mod: Extras > Mods shows each
  mod's picture, a mod's HUD icon no longer blanks another's picture when it
  is removed, mods' scripts can show 256 overlay items (HUD icons and the
  like) instead of 64, all with their pictures even when many are made at
  once, and load 1024 different pictures instead of 128; an item a mod
  stops drawing for a while, or that was showing when the pause menu
  opened, keeps its picture; items made from pictures with soft edges or
  shadows keep them; a mod can take one of its overlay handlers away at any
  time (the game could crash); uncompressed 32-bit .dds textures get their
  own colours (the game swapped red and blue), and shop rows scrolled in
  with the mouse wheel get their pictures. Since 1.8.0, mods' actions
  appear in Options > Controls (see Controls above) and mods' scripts can
  ask the engine for its version and settings and change their own.
  Since 1.11.0, mods' additions to a page hear when it is hidden or
  closed, when a setting or the language changes, a key press, and a buy
  or sale in the shop; mods' scripts hear when a mission starts, is loaded
  from a saved game or ends (and why), when an objective changes, when a
  setting changes, and what was bought in the shop.

KNOWN LIMITATIONS
  - Needs the dxgi.dll from Taffer's Engine 1.7.0 or later in the game
    folder (Taffer's Co-op's download includes it). Without it the shop and
    the Extras page are the game's own.
  - Windows 11's Smart App Control blocks DLLs that aren't signed, and
    dxgi.dll isn't. With it on, Windows may refuse to load dxgi.dll: the
    game then starts without it or doesn't start. The setting is in Windows
    Security > App & browser control > Smart App Control; on many Windows
    versions it can't be turned back on once it is off.
  - This mod's shop page replaces the game's: a fan mission's or another
    mod's own shop page doesn't show while it is enabled (a mod listed
    above it in Extras > Mods wins). Its Extras link is added to whichever
    Extras page is there.

SETTINGS
  The settings page writes them to
    %USERPROFILE%\Saved Games\Nightdive Studios\Thief Remastered\tfengine.txt
  one per line, as key=value. The file can also be edited by hand while the
  game isn't running:
    dxgiChain=        another mod's dxgi.dll, renamed, that the game's
                      graphics calls go on to (a file name in the game
                      folder); without it dxgi_chain.dll, then
                      dxgi_reshade.dll, are used when there
  Other mods' and plugins' settings are in the same file as
  <mod>.<key>=<value> lines, e.g. hello.loud=1.


PLUGINS
  dxgi.dll loads plugins: DLLs written for Taffer's Engine, in the folder
  tfengine\plugins in the game folder (Taffer's Co-op is one,
  tfcoop.dll). They load when the game starts, before the game's own code
  runs, in file name order. A DLL in that folder that isn't a plugin is
  left alone. A plugin is a program with the same rights as the game:
  install only plugins from people you trust. To remove one, delete its
  DLL, or switch it off on the Plugins tab.
  Taffer's Co-op can download a plugin from a Steam friend's game when
  you allow it (Accept plugins in its Settings). Those are kept in
  tfengine\plugins_downloaded, start switched off, and are listed on the
  Plugins tab with the player they came from; Remove there deletes one at
  the next start. For modders: tfe_api.h and docs/plugins.md in the engine's
  repository (taffer-thief-engine on GitHub) describe the interface, and
  examples/hello is a small working plugin.

OTHER DXGI.DLL MODS
  ReShade, Luma, Malya03's mouse fix and others also have to be dxgi.dll in
  the game folder, and only one file can have that name. Keep Taffer's
  Engine's and rename the other mod's to dxgi_chain.dll: the engine passes
  the game's graphics calls on to it and both work. The Engine tab of the
  settings page shows where they go ("Graphics calls go to").
  - ReShade 6.9.0 works this way (Direct3D 11 or Vulkan). Keep the
    ReShade.ini its installer makes: renamed, ReShade starts only with it.
  - thief_mousefix 3.7 loads but turns itself off ("nothing patched" in
    its log): it and this engine both hook the game's menu file loader.
  - Luma hasn't been tried.

INSTALLING
  Put tfengine.kpf in the game's "mods" folder, open Extras > Mods, select
  TFENGINE under Available Mods, click Add, then Apply.

Problems? dxgi.dll's log is tfengine_<number>.log in
  %USERPROFILE%\Saved Games\Nightdive Studios\Thief Remastered\
  (one per game start). Its lines start with "menu files", "shop",
  "shop lists", "shop tags", "settings" and "plugins". A plugin may write a log of its own
  there (Taffer's Co-op: tfcoop_<number>.log).

by Taffer - version 1.11.0
