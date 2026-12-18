TAFFER'S ENGINE  1.6.0
======================

WHAT IT DOES
  The menu pages for the engine fixes in Taffer's Engine's dxgi.dll (in the
  Taffer's Engine download, and in Taffer's Co-op's). The game only reads
  menu pages from its own files, so dxgi.dll reads this mod's pages first
  while it is enabled in Extras > Mods.

  The shop:
    - Taffer's Economy's saved gold, the fence's cut of your loot and the
      fence's cut of your gear sit in boxes beside Cash, instead of as lines
      in your starting gear. Each box shows only when its line exists. Other
      mods can add boxes of their own (tfengine/shop.json).
    - Black Market offers carry a purple ribbon, in the wares and in what
      you have bought.

  Extras > Taffer's Engine, the settings page:
    Shop    - the boxes and the ribbon on or off, the rows' height; sorting the shop's lists
              on or off, within a type by price or in campaign order, and
              the order of the types (arrows, bombs and thrown tools,
              potions, tools, maps and notes, everything else, and any a
              mod adds). Left and Right change a setting; the shop shows
              the change the next time it opens. A tab longer than the page
              scrolls.
    Mods    - settings other mods and plugins put here, under each mod's
              name, in the order of Extras > Mods. A mod that is off has
              none here. Each one's help line says when a change takes
              effect.
    Engine  - what dxgi.dll does in this game: each of its fixes, on or
              off, and where the settings file is.
    Plugins - the plugins dxgi.dll loaded (see PLUGINS below), with their
              versions.

  dxgi.dll also reads menu pages from every mod that is on in Extras >
  Mods (the game only reads its own), runs every mod's modscript.lua (the
  game ran only the first it found), and lets mods add to a game page
  instead of replacing it. Taffer's Co-op's page comes in this way. For
  modders: docs/menu-mods.md in the engine's repository, and
  docs/settings.md for a mod's settings on the Mods tab.

  dxgi.dll's other fixes work without this mod: Extras > Mods shows each
  mod's picture, a mod's HUD icon no longer blanks another's picture when it
  is removed, mods' scripts can show 256 overlay items (HUD icons and the
  like) instead of 64, all with their pictures even when many are made at
  once, and load 1024 different pictures instead of 128; an item a mod
  stops drawing for a while, or that was showing when the pause menu
  opened, keeps its picture, uncompressed 32-bit .dds
  textures get their own colours (the game swapped red and blue), shop rows scrolled in with the mouse wheel get their pictures,
  and the shop's lists are sorted by type, then in the order the campaign
  first offers each item.

KNOWN LIMITATIONS
  - Needs the dxgi.dll from Taffer's Engine 1.5.0 or later in the game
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
    shopSort=1        sort the shop's lists (0 = the game's own order)
    shopOrder=arrows,throwables,potions,tools,maps,other
                      the order of the types
    shopSortBy=price  within a type: price, cheapest first (the default),
                      or campaign (the order the campaign first offers each
                      item)
    shopItems=        archetype names that come first in their type, in
                      that order, e.g. shopItems=GasArrow,FireArr
    shopBoxes=1       the boxes beside Cash (0 = lines in the starting gear)
    shopRibbon=1      the Black Market ribbon
    shopRows=compact  the shop rows' height: normal (the game's), compact
                      (the default, about 11 rows) or dense (about 13)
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
  DLL. For modders: tfe_api.h and docs/plugins.md in the engine's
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
  "settings", "settings page" and "plugins". A plugin may write a log of its own
  there (Taffer's Co-op: tfcoop_<number>.log).

by Taffer - version 1.6.0
