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

`menu/ext/main.lua` in your kpf runs each time `menu/main.rml` loads, after the page's own scripts. Any page directly under `menu/` works, except templates (`tpl_*.rml`). It also works when another mod or a campaign replaced the page. In it:

```lua
-- menu/ext/main.lua in mymod.kpf
tfe_ext.on("load", function(document)        -- after the page's own onload
    local el = document:QuerySelector("main_campaign div")
    if el ~= nil then el.inner_rml = "Campaign (mymod)" end
end)
tfe_ext.on("show", function(document)        -- after the page's own onshow, every time it is shown
end)
```

- `tfe_ext.on(event, fn)` adds `fn(document)` for `"load"` or `"show"`. As with modscript.lua, the mods run from the bottom of the mod list up, so the mod listed first runs last. An error in a handler, or in your file itself, is printed and the others still run.
- The page's own Lua tables (`main`, `shop`, `gscript` ...) are already defined when your file runs, so you can also wrap one of their functions. Save the original first, call it from yours, and only wrap once.
- When the page loads again, its handlers start afresh from the extension files, so yours aren't added twice, and a mod switched off in the meantime has none.
- Call `tfe_ext.on` while your file runs, not later from inside a handler.
- Pages built on a template with its own `onload` / `onshow` (the pause menu's `sim_*` pages, the Options pages) call your handlers too, after the template's (1.8.0; before, `"show"` never came on those pages, nor `"load"` on Options').
- **Styles (1.7.0):** `menu/ext/<page>.rcss` beside it is linked into the page after the page's own stylesheets, in the same order as the scripts, so the mod listed first comes last and its rules win where two mods style the same thing. A page extension can't add a stylesheet from Lua, so this is the way to give a page your look. It works without a `.lua` too. Pictures in it need absolute paths, as everywhere in the menus: write `/mods/@self/menu/assets/x.png` and the engine puts in the name your mod is mounted under (its kpf's name, or a Steam Workshop item's number).

## 4. Asking the engine and plugins: tfe_call

The menus' Lua has one function from the engine, `tfe_call(name, ...)`, with text in and text out. Numbers and booleans arrive as text, and you get `nil` when there is no answer.

- `tfe_call("engine.version")`: Taffer's Engine's version, e.g. `"1.3.0"`.
- `tfe_call("engine.state")`: Lua source returning a table of the engine's version and features (the settings page uses it): `load(tfe_call("engine.state"))()`.
- `tfe_call("engine.setting", key)`: one setting's value as text, `nil` when it isn't set. A mod's own are `<mod>.<key>` (1.5.0).
- `tfe_call("engine.set", key, value)`: changes a mod's setting, `<mod>.<key>` (1.5.0; the engine itself has none since 1.7.0). It returns `"ok"`, or why not.
- `tfe_call("engine.modsettings")`: Lua source of the settings mods and plugins declare (1.5.0).
- `tfe_call("shop.rows", list)`: Lua source of one of the shop's lists, `"starting"`, `"cart"` or `"wares"` (1.7.0; [shop.md](shop.md)).
- `tfe_call("quest.get", name)`: a quest value (the mission's or the campaign's) as text, `nil` when there is none (1.8.0). The menus' Lua has no other way to see what a mod's script has set.
- `tfe_call("quest.list", prefix)`: every quest value whose name starts with `prefix`, one `name value` per line, the mission's then the campaign's (1.8.0).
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

## Checking it

The engine's log (`tfengine_<number>.log` in `Saved Games\Nightdive Studios\Thief Remastered`) lists the mod order it uses, which mod each replaced file came from, which mods extended each page, and how many copies of modscript.lua it put together. The settings page's Engine tab (Extras > Taffer's Engine) shows whether "Menu pages from mods", "Page extensions" and "Settings page" (the Lua bridge) are on in this game version.

- When CreateElement makes an element, it gives back a holder with no methods. Insert it first (`parent:InsertBefore(document:CreateElement("x"), sibling)` returns the element), then set its attributes and contents.

Not confirmed yet: a mod subscribed through the Steam Workshop is looked up under its item number (`mods/<id>/`). Kpf files in the mods folder are tested.
