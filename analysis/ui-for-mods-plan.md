# Plan: an interface for mods (Taffer's Engine 1.9.0)

Status: plan, 19 December 2026. Branch `pause-tabs` (worktree `engine-pausetabs`) holds a first pause-menu tab bar,
built but not run in the game; it is reworked onto this plan (section 5).

## 1. Goal

Mods change the game's menus without replacing pages and without painting art: add to every page of a kind at once, add
buttons to the game's menus, build pages from pieces that look like the game's own, and find those pieces by name.

Rules, as for the rest of the engine:

- Nothing changes until a mod asks for it. A mod's mistake is logged (`tfengine_<n>.log`) and the game's page is
  served as it is.
- Mods work together: lists are merged in the order of Extras > Mods, never "last one wins".
- Art is cut from the game's own files at run time (stylesheet sprites), never copied into our kpfs.
- No compatibility code for older versions of our own formats (nobody else uses them yet).

## 2. What mods can already do (1.2.0 to 1.8.0)

Replace a menu file; run every mod's `modscript.lua`; add Lua and styles to one page (`menu/ext/<page>.lua` / `.rcss`);
add new pages; map pages in any order; shop tags, sort and boxes; settings rows on the Mods tab; key bindings in
Controls. What's missing is in sections 3.1 to 3.4.

The game has 46 menu pages on 5 templates: `tpl_menu` (17 pages: main menu, Extras, load, new game...), `tpl_dialog`
(16), `tpl_options` (8), `tpl_sim` (the pause menu's 2), `tpl_gamepad`.

## 3. The release

### 3.1 Template extensions

`menu/ext/tpl_<name>.lua` and `.rcss` in a mod run on every page built on that template, e.g. `tpl_dialog.lua` on all
16 dialogs, `tpl_sim.lua` on every pause menu page (mods' new pause pages included).

- Same API as page extensions: `tfe_ext.on("load" | "show", fn)`; `tfe_ext.cur_page` says which page.
- Order: the template's extensions run before the page's own, so a page extension can change what a template extension
  did. Mods run from the bottom of the mod list up, as page extensions do.
- How: the engine already serves templates (`EmTemplate` appends `tfe_ext.fire_tpl` to their handlers). It adds the
  mods' template scripts and stylesheets to the template's `<head>`, and `fire_tpl` fires the template's handlers
  (keyed `@tpl_<name>`) before the page's.
- To find out first (test): whether RmlUi re-reads a template for each page or keeps it for the session. If kept, a mod
  switched on or off in Extras > Mods changes template extensions only after a restart; documented, not worked round.

The tab bar (3.3) is tfengine.kpf's own `tpl_sim` extension: the special code that adds it to `tpl_sim.rml` goes.

### 3.2 Menu entries (buttons)

`tfengine/menu_entries.json` in a mod adds buttons to the game's menus:

```json
{ "entries": [ { "menu": "main", "key": "coop", "label": "Co-op", "page": "coop.rml", "after": "loadGame" },
               { "menu": "pause", "key": "notes", "label": "Notes", "lua": "mymod_notes()", "when": "@self.notes" } ] }
```

- Menus: `main` (the main menu's column), `extras` (Extras), `pause` (the pause menu's left column: Continue, Save...).
  More later only if needed (Options' list).
- Each entry is the game's own button element for that menu (`main_button`-style tiles, `sim_button`), so it looks,
  sounds and moves with keyboard and gamepad like the game's.
- `after` names a game button (`continue`, `newGame`, `loadGame`, `options`, `extras`, `quit` ...) or `<mod>.<key>`;
  without it, before the menu's last button (Quit / Back / End Game).
- Action: `page` (pushed), `dialog` (opened), or `lua` (a call into the mod's own menu Lua).
- A limit per menu: the main menu's column has room for about 2 more tiles; past the limit entries are logged and left
  out.
- Moved onto it: the engine's own "Taffer's Engine" link in Extras, and Taffer's Co-op's Co-op button on the main menu
  (today both are hand-written page code).

### 3.3 Widgets: pieces that look like the game's

tfengine.kpf ships `menu/lua/tfe_ui.lua` and `menu/rcss/tfe_ui.rcss`, available on every page (through its own template
extensions). First pieces:

- **Tab bar**: `tfe_ui.tabs(container, { look = "pause", tabs = {...}, current = ..., pick = fn })`. A look is plate
  sprites plus the strip's place at each aspect; the row stretches each plate to its label, scrolls with arrow plates
  when more tabs than fit, and steps with the gamepad's bumpers. First look: `pause` (the pause frame's plates). Mods'
  tabs come from `tfengine/tabs.json` (`"menu": "pause"`); a mod's own page can use the widget with its own tab list.
- **Framed box**: the shop's Cash frame (as Taffer's Economy's boxes use it), any size.
- **Plate button**: the main menu's button tiles, as a button for a mod's page.
- **Popup frame**: the dialogs' frame, for a mod's own popups (Taffer's Co-op draws its own today).

More pieces only when a mod needs them.

### 3.4 The game's art by name

`menu/rcss/tfe_art.rcss`: named sprites cut from the game's frame art (pause plates, shop frames, briefing slots,
options frame pieces...), each measured at 1x and 2x (the 2x art isn't exactly twice the 1x: rectangles are measured,
not scaled). With the game's own 77 named sprites (`sprites.rcss`: arrows, checkboxes, backgrounds...), a mod writes
`decorator: image(tfe_pause_plate_l)` and gets the game's look.

- `tools/art_pieces.py`: reads base.kpf, checks every rectangle against the art (the edges it was measured on), and
  writes `tfe_art.rcss` and a list for the docs (name, size, what it is). After a game update it says which pieces
  moved.
- Pictures of the pieces: made by the tool into a local folder for looking at, not committed (the game's art stays out
  of the public repository). Decision below.

## 4. Order of work

Each phase is tested in the game before the next (the test copy D:\ThiefTest, `tools/etest.ps1`).

1. **Template extensions** (3.1). Test mod: a line on every dialog and every pause page; check whether templates are
   re-read per page.
2. **Widgets core and the tab bar** (3.3) with the `pause` look; the pause menu's tabs on top of it (section 5);
   Taffer's Tweaks' Mission Stats tab. Test: 3 tabs, 6 tabs, 8 scrolling, 16:10 and 4:3, bumpers, both frames.
3. **Art by name** (3.4): the stylesheet and the tool; the framed box and plate button built from it.
4. **Menu entries** (3.2): main, extras, pause; the engine's link and Co-op's button moved onto it.
5. **Docs and release**: `docs/menu-mods.md` (template extensions, menu entries, tabs), a new `docs/ui.md` (widgets,
   art names), devlog, README, Engine tab rows; a code review; version 1.9.0.

## 5. The tab work so far, on this plan

Kept: the plate sprites and their measured rectangles, the strip (16:10 x 682-1455 over the plain rail beside the bumper
plates, 4:3 x 642-1180), scrolling with arrow plates, text sizes by plate width, `tfengine/tabs.json` with its `menu`
field and `when`, the native `tabs.list`, the Mission Stats page and setting. Changed: the bar becomes the tab bar widget
with a `pause` look; tfengine.kpf's `tpl_sim` template extension hosts it instead of the special `EmTemplate` code.

## 6. Risks and unknowns

- Templates kept for the session (3.1).
- RmlUi features of the game's build: `tiled-horizontal` decorators, `@spritesheet` with a `resolution` (Taffer's Economy
  uses this one already), data bindings in markup added from Lua (Mission Stats does this already).
- Keyboard and gamepad movement into added buttons (`nav: auto` on the game's elements; checked per menu).
- A game update that changes frame art moves the sprites' rectangles: the art tool finds it; until fixed, pieces look
  wrong but nothing breaks.

## 7. Decisions (user, 19 December 2026)

- One release, 1.9.0, with all four parts.
- Taffer's Co-op's Co-op button moves onto menu entries in this release (with a co-op update).
- Pictures of the art pieces stay local (made by the tool, never committed).
- The same rule for Taffer's Tweaks' light gem: its frames are built on the player's PC from their own thiefee.kpf, and
  the derived art leaves the repository.

## 8. Added before the first test (user, 19 December 2026: "we want all of these")

Status: phases 1-5 and all eight below built and checked offline (devlog 1.9.0), not run in the game. Item 6 needed no
engine code (the game merges localization files by id); it is to be checked in the game. All in 1.9.0:

1. Pause menu tabs by keyboard: PgUp / PgDn step through the tabs, as in Options (when a mod's tab shows).
2. Hiding game buttons: a menu entry `{ "menu": "main", "hide": "intro" }` takes a game button away (main, extras, pause).
3. Mods' own tab looks: `tfe_ui.look_add(name, { pad, finish, arrow, min, min_scroll, fonts })` plus the mod's own
   `.tfe_look_<name>` styles; documented in docs/ui.md.
4. Feature check documented: `load(tfe_call("engine.state"))().feat.tabs`.
5. Options as a second tab host: `"menu": "options"` in tfengine/tabs.json; an "options" look measured from the Options
   frame art (tpl_options: options_tbutton game/controls/video/audio, PgUp/PgDn and bumpers); host = tfengine.kpf's
   ext/tpl_options.lua (+ .rcss); a mod's page built on tpl_options.
6. Mods' own translated text: the engine merges mods' localization files (their `$tokens`) with the game's, instead of a
   mod replacing a whole language file.
7. Template extensions for mods' own templates (a mod's `menu/tpl_<x>.rml`, and its parent if built on another).
8. Plugins declaring tabs and menu entries from C (plugin API: like SettingsDeclare, JSON in the same form).
