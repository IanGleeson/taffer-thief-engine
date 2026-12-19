# The interface library (Taffer's Engine 1.9.0)

Pieces for mods' menu pages that look like the game's own, without painting anything. Taffer's Engine links three files of tfengine.kpf into every menu template, so every menu page has them:

- `menu/rcss/tfe_art.rcss`: the game's art by name, pieces of its frame art cut from the player's own game files when the menus load ([art-names.md](art-names.md)). Nothing of the art is in Taffer's Engine.
- `menu/rcss/tfe_ui.rcss`: the widgets' styles.
- `menu/lua/tfe_ui.lua`: the `tfe_ui` table.

With TFENGINE switched off in Extras > Mods, none of this is there.

## Widgets

### Tab bar

A row of tab plates; each stretches to an equal share of the bar's width, and with more tabs than fit, an arrow plate at each end scrolls the row.

```lua
tfe_ui.tabs(document, parent, {
    id = "mymod_tabs",                -- one bar per id; its scroll is kept while the page comes and goes
    look = "pause",                   -- the plates' look: "pause", "options" or your own
    width = 773,                      -- the bar's width in dp (place the bar with your stylesheet: tfe_tabbar#mymod_tabs)
    tabs = { { label = "Notes" }, { label = "Lore" } },   -- anything else in a tab is yours
    current = 1,                      -- the tab shown pressed (kept in view), or nil
    current_live = false,             -- true: the pressed plate can still be clicked (a page opened from that tab)
    pick = function(i, tab) ... end,  -- a plate clicked; the click sound is played already
})
tfe_ui.tabs_step("mymod_tabs", 1)     -- the next tab (-1: the one before), as a pick: for PgUp / PgDn and the bumpers
```

Looks:

- `pause`: the pause menu's plates (118dp high; the text sits in a window 30dp from the top).
- `options`: the Options page's strip (84dp high; the text in the 56dp between its borders).

The pause menu's and Options' own tabs ([menu-mods.md](menu-mods.md), "Menu tabs") are tab bars.

Your own look: plates of your own pictures, or of other pieces of the game's art. Style them in your stylesheet under `tfe_tabbar.tfe_look_<name>` (each `tfe_tab` and `tfe_tabarrow` a plate, `tfe_tabicon` the arrow inside an arrow plate, `tfe_tabend` the piece after the last plate), then tell the library its sizes:

```lua
tfe_ui.look_add("mylook", {
    finish = 12,         -- tfe_tabend's width (dp)
    arrow = 60,          -- an arrow plate's width
    min = 140,           -- the narrowest plate before the row scrolls
    min_scroll = 120,    -- the narrowest plate while it scrolls
    fonts = { { 180, nil }, { 150, "mylook_small" } },   -- from the widest: a class put on the bar while the plates are at least that wide
})
```

The classes in `fonts` are yours to style (`tfe_tabbar.mylook_small tfe_tab { font-size: 16pt; }`), or use the library's text sizes `tfe_f19`, `tfe_f17`, `tfe_f15`, `tfe_f13`, which win over your look's own size. Call it from your page's script or extension before `tfe_ui.tabs`.

### Framed box, plate button, popup frame

Elements styled by tfe_ui.rcss:

- `<tfe_box>`: the shop's Cash frame stretched to the box. Give it a width and height.
- `<tfe_platebutton onclick="...">Text</tfe_platebutton>`: one of the main menu's button tiles, 376 x 112dp, with the game's button colours and keyboard and gamepad focus.
- `<tfe_popup><tfe_popup_title>Title</tfe_popup_title>...</tfe_popup>`: a dialog's frame at any size, its title band at the top and the panel below, the contents inside the panel.

## Helpers

- `tfe_ui.esc(text)`: text made safe for RML (`& < > "`).
- `tfe_ui.setting(key)`: a setting's value as text (`tfe_call("engine.setting", key)`).
- `tfe_ui.when(mod, when)`: true when a list entry's `"when"` (`"@self.<key>"`, `"@self.<key>=<value>"`) holds for that mod.
- `tfe_ui.call_table(name, ...)`: `tfe_call(name, ...)`'s Lua source run into a table, or nil.
- `tfe_ui.place(list, add)`: entries put after the entry their `after` names (an `id`), as menu tabs and entries are placed.
- `tfe_ui.add(document, parent, tag, id)`: a new element in parent (made and inserted, ready to use).
- `tfe_ui.entries_put(document, menu)`: the mods' menu entries put into this page (the engine's own pages call it) and the column split into pages when they don't all fit; `tfe_ui.page_step(menu, dir)` turns them, `tfe_ui.entries_show(menu)` shows the current page again.
- `tfe_ui.look_add(name, sizes)`: a tab bar look of your own (above).
- Is it there? `load(tfe_call("engine.state"))().feat.tabs` is true when the engine serves menu tabs and entries; `tfe_ui ~= nil` when the library is linked in (tfengine.kpf enabled).

## The game's art by name

`tools/art_pieces.py` in the engine's repository lists the pieces, checks each against the game's art by a fingerprint (a few average colours) and writes `tfe_art.rcss` and [art-names.md](art-names.md). After a game update it names the pieces whose art moved. `--pictures <folder>` writes a picture of each piece for looking at; they stay on your PC (the art is the game's, not ours to publish).
