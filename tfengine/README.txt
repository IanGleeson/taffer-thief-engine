TAFFER'S ENGINE  1.0.0
======================

WHAT IT DOES
  The menu pages for the engine fixes in Taffer's Engine's dxgi.dll (in the
  Taffer's Engine download, and in Taffer's Co-op's). The game only reads
  menu pages from its own files, so dxgi.dll reads this mod's pages first
  while it is enabled in Extras > Mods.

  The shop:
    - Taffer's Economy's saved gold, the fence's cut of your loot and the
      fence's cut of your gear sit in boxes beside Cash, instead of as lines
      in your starting gear. Each box shows only when its line exists.
    - Black Market offers carry a purple ribbon, in the wares and in what
      you have bought.

  Extras > Taffer's Engine, the settings page:
    Shop    - the boxes and the ribbon on or off; sorting the shop's lists
              on or off, and the order of the six types (arrows, bombs and
              thrown tools, potions, tools, maps and notes, everything
              else). Left and Right change a setting; the shop shows the
              change the next time it opens.
    Engine  - what dxgi.dll does in this game: each of its fixes, on or
              off, and where the settings file is.

  dxgi.dll's other fixes work without this mod: Extras > Mods shows each
  mod's picture, a mod's HUD icon no longer blanks another's picture when it
  is removed, shop rows scrolled in with the mouse wheel get their pictures,
  and the shop's lists are sorted by type, then in the order the campaign
  first offers each item.

KNOWN LIMITATIONS
  - Needs the dxgi.dll from Taffer's Engine 1.0.0 or later in the game
    folder (Taffer's Co-op's download includes it). Without it the shop and
    the Extras page are the game's own.
  - This mod's shop and Extras pages replace the game's. A fan mission's
    own versions of those two pages don't show while it is enabled.

SETTINGS
  The settings page writes them to
    %USERPROFILE%\Saved Games\Nightdive Studios\Thief Remastered\tfengine.txt
  one per line, as key=value. The file can also be edited by hand while the
  game isn't running:
    shopSort=1        sort the shop's lists (0 = the game's own order)
    shopOrder=arrows,throwables,potions,tools,maps,other
                      the order of the types
    shopItems=        archetype names that come first in their type, in
                      that order, e.g. shopItems=GasArrow,FireArr
    shopBoxes=1       the boxes beside Cash (0 = lines in the starting gear)
    shopRibbon=1      the Black Market ribbon

  dxgi.dll also keeps a copy of the settings for the settings page in the
  game folder, in tfengine\state.lua; it writes it again at every start.

INSTALLING
  Put tfengine.kpf in the game's "mods" folder, open Extras > Mods, select
  TFENGINE under Available Mods, click Add, then Apply.

Problems? dxgi.dll's log is in
  %USERPROFILE%\Saved Games\Nightdive Studios\Thief Remastered\
  (one per game start): tfengine_<number>.log from the Taffer's Engine
  download, tfcoop_<number>.log from Taffer's Co-op's (which writes it with
  co-op off only when a file called tfcoop_debug.txt is in that folder).
  Its lines start with "menu files", "shop" and "settings page".

by Taffer - version 1.0.0
