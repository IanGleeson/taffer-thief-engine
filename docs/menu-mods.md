# Menu pages in a mod

The game builds its menus from RmlUi pages (`.rml`, `.rcss` and Lua files under `menu/` in base.kpf). On its own, it never reads menu files from a mod. With Taffer's Engine 1.2.0, a mod that is on in Extras > Mods can change the menus in three ways. No DLL is needed: everything below goes in the mod's kpf.

## 1. Replace a file

Put your copy at the same path in your kpf, e.g. `menu/dialog_quit.rml` or `menu/rcss/options.rcss`. When the menus open a `menu/` file, the engine tries every enabled mod in the order of the mod list in Extras > Mods, and only then the game's own copy (or a campaign's, or one in a folder named by `uber_mod_path` in cam_mod.ini, such as `res\`). The first mod that has the file wins.

- You only need the files you change. A page's links (`rcss/x.rcss`, `lua/x.lua`, `tpl_menu.rml`) are looked up the same way, so the rest comes from the game.
- Replacing a whole page is the least compatible option: two mods can't both replace the same page, and a game update to that page is hidden behind your copy. Use an extension (3) when you only add to a page.
- **Pictures** don't go through this route: the menus' texture loader reads them directly. Give pictures from your kpf an absolute path: `<img src="/mods/<your kpf name>/menu/assets/x.png" />`, `decorator: image(/mods/<your kpf name>/menu/assets/x.png);`. The menu renderer wants PNGs with premultiplied alpha.

## 2. modscript.lua

`menu/lua/modscript.lua` is the game's own hook for mods. base.kpf's copy is empty ("Mods can override this file"), and `main.rml`, `main_extras.rml` and `tpl_dialog.rml` (every dialog) load it. Before, only one copy could run: the first found hid the rest. The engine serves one file that runs the game's (or the active campaign's) copy first, then every enabled mod's copy from the bottom of the mod list up. So the mod listed first runs last, and its changes win, as its files do. Each copy is loaded and run on its own, so an error in one is printed and the rest still run.

The file runs again each time one of those pages loads, so make it safe to run many times: `mymod = mymod or {}`, and wrap a game function only once.

## 3. Add to a page: menu/ext/<page>.lua

`menu/ext/main.lua` in your kpf runs each time `menu/main.rml` loads, after the page's own scripts. Any page directly under `menu/` works, a mod's own new pages too. For every page built on a template at once, use a template extension (6). It also works when another mod or a campaign replaced the page. In it:

```lua
-- menu/ext/main.lua in mymod.kpf
tfe_ext.on("load", function(document)        -- after the page's own onload
    local el = document:QuerySelector("main_campaign div")
    if el ~= nil then el.inner_rml = "Campaign (mymod)" end
end)
tfe_ext.on("show", function(document)        -- after the page's own onshow, every time it is shown
end)
tfe_ext.on("ready", function(document)       -- once the page's data-bound content is made, and each time it changes (1.10.0)
end)
```

- `tfe_ext.on(event, fn)` adds `fn(document, ...)` for one of these events:

| Event | When | Extra arguments |
| --- | --- | --- |
| `"load"`, `"show"` | after the page's own `onload` / `onshow` | |
| `"ready"` | its data-bound content is made, and after changes (1.10.0; below) | |
| `"hide"` | the page is covered by another or put away (1.11.0) | |
| `"close"` | the page is closed (1.11.0) | |
| `"setting"` | a mod's setting changed (1.11.0) | the key, `"<mod>.<key>"` |
| `"language"` | the game read its languages again (a language change in Options, 1.11.0) | |
| `"input"` | a key or gamepad button on the page (1.11.0) | the action (`"left"`, `"right"`, `"up"`, `"down"`, `"confirm"`, `"back"`, `"prev"`, `"next"`, `"prev2"`, `"next2"`, `"x"`, `"y"`, `"start"`, `"select"`, `"delete"`) and the Rml event; return `true` when you handled it (the page's focused element doesn't get it; a key handler on the page's `body`, such as the shop's, may still run first when nothing on the page has focus) |
| `"buy"`, `"sell"` | an item bought or sold in the shop (on the shop page, `pre_shop`, 1.11.0) | the row's `objid` (the shop's ware or the bought item: they differ), then the item's archetype id (negative, the same on both sides; after the last one is sold the `objid` is gone, so use the archetype) |

  These apply to every event. As with modscript.lua, the mods run from the bottom of the mod list up, so the mod listed first runs last. An error in a handler, or in your file itself, is printed and the others still run.
- The page's own Lua tables (`main`, `shop`, `gscript` ...) are already defined when your file runs, so you can also wrap one of their functions. Save the original first, call it from yours, and only wrap once.
- When the page loads again, its handlers start afresh from the extension files, so yours aren't added twice, and a mod switched off in the meantime has none.
- Call `tfe_ext.on` while your file runs, not later from inside a handler.
- **"ready" (1.10.0):** a page's data-bound content (its `data-for` rows and `{{ }}` values: the objectives, the shop's lists, the save lists) is made by the menus' update after `onload` / `onshow`, so `"load"` and `"show"` handlers don't find those rows yet. `"ready"` comes once they exist, and again after each menu update in which any data-bound content changed (the briefing's objectives change once the chosen difficulty's are in; but another page's data changing counts too, also for a page another page covers). So a handler runs several times: make it cheap, and take away what it added before adding it again. Don't add data-bound elements (`{{ }}`, `data-*` attributes) from a `"ready"` handler: they make new data views, which count as a change, and the handler would run on every update (the engine's log says so once). Template handlers get it too, with `tfe_ext.page` set as usual. Without the engine's support (an older engine, or the menus' update not found in this game build: the engine's log says so) it never comes.
- `data-for` keeps its row template in the page as a hidden, empty element of the same tag: count rows by something inside them, not by the tag alone.
- Pages built on a template with its own `onload` / `onshow` (the pause menu's `sim_*` pages, the Options pages) call your handlers too, after the template's (1.8.0; before, `"show"` never came on those pages, nor `"load"` on Options').
- **Styles (1.7.0):** `menu/ext/<page>.rcss` beside it is linked into the page after the page's own stylesheets, in the same order as the scripts, so the mod listed first comes last and its rules win where two mods style the same thing. A page extension can't add a stylesheet from Lua, so this is the way to give a page your look. It works without a `.lua` too. Pictures in it need absolute paths, as everywhere in the menus: write `/mods/@self/menu/assets/x.png` and the engine puts in the name your mod is mounted under (its kpf's name, or a Steam Workshop item's number).

## 4. Asking the engine and plugins: tfe_call

The menus' Lua has one function from the engine, `tfe_call(name, ...)`, with text in and text out. Numbers and booleans arrive as text, and you get `nil` when there is no answer.

- `tfe_call("engine.version")`: Taffer's Engine's version, e.g. `"1.3.0"`.
- `tfe_call("engine.state")`: Lua source returning a table of the engine's version and features (the settings page uses it): `load(tfe_call("engine.state"))()`. Its `feat` table says what is on in this game: `load(tfe_call("engine.state"))().feat.tabs` is true when menu tabs and menu entries work (sections 7 and 8; false when the menu route couldn't be set up after a game update). A page that adds its own way in when they don't can check it.
- `tfe_call("engine.setting", key)`: one setting's value as text, `nil` when it isn't set. A mod's own are `<mod>.<key>` (1.5.0).
- `tfe_call("engine.set", key, value)`: changes a mod's setting, `<mod>.<key>` (1.5.0; the engine itself has none since 1.7.0). It returns `"ok"`, or why not.
- `tfe_call("engine.modsettings")`: Lua source of the settings mods and plugins declare (1.5.0).
- `tfe_call("shop.rows", list)`: Lua source of one of the shop's lists, `"starting"`, `"cart"` or `"wares"` (1.7.0; [shop.md](shop.md)).
- `tfe_call("quest.get", name)`: a quest value (the mission's or the campaign's) as text, `nil` when there is none (1.8.0). The menus' Lua has no other way to see what a mod's script has set.
- `tfe_call("quest.list", prefix)`: every quest value whose name starts with `prefix`, one `name value` per line, the mission's then the campaign's (1.8.0).
- `tfe_call("engine.archetype", objid)`: an object's archetype id (negative; an archetype gives its own), `nil` when there is none (1.11.0). In the shop, a row's object is the shop's ware on one side and the bought item on the other: their archetype is the same.
- `tfe_call("tabs.list")`, `tfe_call("entries.list")`: Lua source of every mod's menu tabs and menu entries, in mod-list order (1.9.0; sections 7 and 8; the interface library uses them).
- `tfe_call("<plugin>.<name>", ...)`: a function a plugin added (docs/plugins.md), e.g. `tfe_call("hello.greet", "Garrett")`.

A mod's settings, and how to put them on the settings page, are in [settings.md](settings.md).

Check `type(tfe_call) == "function"` first: with an older engine, or a game version whose Lua code moved, it isn't there.

## 5. Map pages in any order (1.8.0)

The game's map (in the pause menu and at the briefing) shows the pages from `map_min_page` to `map_max_page`, in number order, so a page could only be added or hidden at either end of that run. With Taffer's Engine 1.8.0 and TFENGINE enabled, a mod's script lists pages anywhere with mission quest values:

- `tfe_map_order_<page> = <key>`: the page is in the list, sorted by key. The pages in the game's range have key page x 100, so key 150 puts a page between pages 1 and 2, and a page outside the game's range shows too.
- `tfe_map_hide_<page> = 1`: the page is left out, even inside the game's range.

```squirrel
// in a script, once the page is unlocked
Quest.Set("tfe_map_order_0", 150, eQuestDataType.kQuestDataMission);   // page 0 between pages 1 and 2
```

Any page number works. Without the engine's map patch (a game version that moved its code: the Engine tab shows "Map pages in any order" off) only the pages in the game's range can be reordered or hidden. The arrows, the gamepad triggers and the counter ("2 / 3") follow the list, and the map opens on the player's page when it is in the list (else on the first). With none of these values set, the map is the game's own. Without the engine they do nothing, so keep the game's way too when your mod has to work without it (for example lower `map_min_page` to 0 to show a page 0 first). The page itself (`intrface/miss<N>/<language>/PAGE00<n>`) is the mod's to supply, as before.

## 6. Every page of a kind: template extensions (1.9.0)

`menu/ext/tpl_<name>.lua` and `.rcss` in your kpf run on every page built on that template, the same way a page extension runs on one page. The game's templates:

| Template | Pages |
| --- | --- |
| `tpl_menu` | the main menu, Extras, the save lists, New Game, credits... (17 pages), and every page of the two below |
| `tpl_options` | the Options pages (8) |
| `tpl_sim` | the pause menu's pages (Objectives, Map, and mods' tabs) |
| `tpl_dialog` | the dialogs (16) |
| `tpl_gamepad` | the gamepad's page |

- `tfe_ext.on("load" | "show", fn)` as in a page extension. While your handler runs, `tfe_ext.page` is the page it is for (`"sim_goals"`).
- Order: a page's templates' handlers run first (outermost first: `tpl_menu`, then `tpl_sim`), then the page's own extensions, so a page extension can change what a template extension did. Within each, the mods run from the bottom of the mod list up.
- Your own template works the same way: `menu/tpl_<name>.rml` in your kpf, with `<template name="<name>">`, built on one of the game's templates (`<body template="menu">`) or on none. Its extensions are `menu/ext/tpl_<name>.lua` and `.rcss` (yours or another mod's), and a page built on it runs the whole chain: `tpl_menu`, then yours, then the page's. The engine finds your template the first time a page names it.
- A template is read once a session: a mod switched on or off in Extras > Mods adds or takes away its template extensions after the game is restarted. Page extensions change at once.
- Taffer's Engine's own pause menu tabs and menu entries are template and page extensions of tfengine.kpf.

## 7. Menu tabs (1.9.0)

The pause menu's Objectives and Map tabs and the Options page's Game, Controls, Video and Audio are painted into their frames. A mod adds a tab beside them with `tfengine/tabs.json` in its kpf, and its page:

```json
{
  "tabs": [
    { "menu": "pause", "key": "stats", "label": "Statistics", "page": "mymod_stats.rml", "frame": "objectives",
      "after": "map", "when": "@self.statsTab" }
  ]
}
```

- `menu`: the menu the tab is for: `"pause"` (the default) or `"options"`.
- `key`: the tab's name (letters, digits, `_ - .`).
- `label`: the plate's text; a localization token (`$stats:missionStats`) works.
- `page`: your page, one of your kpf's `menu/` files, built on that menu's template. For the pause menu: `<link type="text/template" href="tpl_sim.rml" />` in its head and `<body template="sim">`; its contents go in the frame's panel (414-1706 x 120-990dp at 16:10). For Options: `href="tpl_options.rml"` and `<body template="options">`; its contents go in the window's panel (`<options_content>`, 1218 x 801dp, scrolling), and the game's option rows (`options_header`, `options_link`, the sliders and switches of `rcss/options.rcss`) are yours to use. Name it after your mod: two mods can't have the same page.
- `frame`: pause menu only: `"objectives"` or `"map"`, the frame your page shows (default objectives).
- `after`: the tab yours follows: pause `goals` (Objectives) or `map`; Options `game`, `controls`, `video` or `audio`; or another mod's `<mod>.<key>`. Without it, at the end. Tabs after the same one keep the mod list's order.
- `when`: `"@self.<key>"` shows the tab while that setting of your mod is on; `"@self.<key>=<value>"` while it has that value. Without it, always.

With a mod's tab to show, the painted plates are covered by a tab bar (the interface library's, [ui.md](ui.md)): the game's tabs first, then the mods', as plates cut from the game's own frame art. With more than fit, an arrow plate at each end scrolls the row. A click opens a tab's page; PgUp / PgDn and the gamepad's bumpers step through every tab. With no mod's tab to show, the menu is the game's own.

- Pause menu: at 16:10 the bar also covers the plain rail beside the bumper plates; up to 6 plates fit, at 4:3 up to 4. On your page, the Objectives page's and the map's own actions at the bottom are hidden.
- Options: up to 6 plates fit on the strip. Your page counts as one of Options' own pages: a tab picked on it, or on a page you open from it, comes back to the top of Options as the game's tabs do, and Back saves the game's settings as it does from theirs. The game's Revert (Backspace, the gamepad's Y) isn't on your page: it reverts the game tab shown last. Save your own settings as they change (`tfe_call("engine.set", key, value)` for declared ones).

Your page fills itself in from a page extension (`menu/ext/mymod_stats.lua`, `tfe_ext.on("show", fn)`): the template's own `onshow` wins over a page's.

A plugin lists tabs too, with `api->MenuDeclare` ([plugins.md](plugins.md)); its pages come from a mod, its own kpf or any enabled one.

## 8. Menu entries (1.9.0)

`tfengine/menu_entries.json` adds buttons to the game's menus, as the game's own buttons of that menu (they look, sound and move with keyboard and gamepad like the rest):

```json
{
  "entries": [
    { "menu": "main", "key": "coop", "label": "Co-op", "page": "coop.rml", "after": "loadGame" },
    { "menu": "pause", "key": "notes", "label": "Notes", "lua": "mymod.notes()", "when": "@self.notes" },
    { "menu": "main", "hide": "intro" }
  ]
}
```

- `menu`: `main` (the main menu), `extras` (Extras) or `pause` (the pause menu's left column).
- One action: `page` (opened on top, `kex.push_menu`), `dialog` (`kex.open_dialog`) or `lua` (run as the button's `onclick`: a call into your mod's own menu Lua).
- Or `hide`: one of the game's buttons of that menu taken away (names below). It needs no `key` or `label`, takes a `when`, and leaves room for one more entry.
- `after`: the button yours follows. The game's buttons: main `continue`, `newGame`, `loadGame`, `options`, `intro`, `extras`, `quit`; extras `vault`, `mods`, `achievements`, `credits`, `back`; pause `continue`, `saveGame`, `loadGame`, `options`, `restart`, `endGame`. Or another mod's `<mod>.<key>`. Without it, before the menu's last button.
- `when`: as for tabs.
- Room: as many as you like. Page 1 is the game's column as it was (8 tiles on the main menu and in Extras, the pause menu's 6 painted slots), with the entries that fit there in their `after` places; one game button hidden makes room for one more. The rest go on more pages of the column, in mod-list order, and an arrow appears at each side of the column (a click, Left / Right, and the bumpers in the main menu and Extras turn the pages; the page number shows under it). The game's own buttons never leave page 1.
- `place`: `"first"` asks for page 1: those entries take its room before the others (Taffer's Co-op's button has it). Without it, an entry goes on page 1 while there is room.
- Fields are text in quotes; a row with a field of another kind is left out, with a log line.

Taffer's Engine's own "Taffer's Engine" link in Extras and Taffer's Co-op's "Co-op" button are menu entries. A plugin adds entries with `api->MenuDeclare` ([plugins.md](plugins.md)).

## 9. Your own text in every language (1.9.0)

The game's text is in `localization/loc_<language>.txt` (base.kpf): `[rmlui/<section>]` headings and `$key = "text"` lines, used in pages as `$<section>:<key>`. It only reads its own folder, so a mod's text comes in through the engine: put a file per language in your kpf's `localization/` folder, with only your sections, and the engine adds it to that language.

```
[!meta]
id = "en"

[rmlui/mymod]
$statsTab = "Stats"
$notes = "Notes"
```

- File names: `localization/english.txt`, `french.txt`, `german.txt`, `italian.txt`, `spanish.txt`, `portuguese.txt`, `japanese.txt`, `chinese_hans.txt`, `chinese_hant.txt` (each mod's files are its own: the same names in two mods don't meet).
- `id`: the language, as the game's own files have it: `en`, `fr`, `de`, `it`, `es`, `pt`, `ja`, `zh-Hans`, `zh-Hant`. A language you leave out shows the `$` token as it is.
- Use your mod's name for your sections (`[rmlui/mymod]`), so two mods' keys never meet. Then `$mymod:statsTab` works in your pages, a tab's or entry's `label`, and anywhere else the game's own tokens do.
- The engine adds the files when the menus first open and again whenever the game reads its languages again (a language changed in Options). A file the game can't read is named in the engine's log.

## Checking it

The engine's log (`tfengine_<number>.log` in `Saved Games\Nightdive Studios\Thief Remastered`) lists the mod order it uses, which mod each replaced file came from, which mods extended each page, and how many copies of modscript.lua it put together. The settings page's Engine tab (Extras > Taffer's Engine) shows whether "Menu pages from mods", "Page extensions" and "Settings page" (the Lua bridge) are on in this game version.

- When CreateElement makes an element, it gives back a holder with no methods. Insert it first (`parent:InsertBefore(document:CreateElement("x"), sibling)` returns the element), then set its attributes and contents.

Not confirmed yet: a mod subscribed through the Steam Workshop is looked up under its item number (`mods/<id>/`). Kpf files in the mods folder are tested.
