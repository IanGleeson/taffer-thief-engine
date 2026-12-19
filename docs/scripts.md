# Notes for script mods

Things about the game's Squirrel scripting that a mod's scripts (`sq_scripts/*.nut`) run into, and what Taffer's Engine changes. A mod should still work on a game without the engine, so each note says what to do in both cases.

## Asking the engine: TfEngine

Without the engine, a script can't reach it at all. It can send a Dark console command with `Debug.Command` (one way, no answer) and read files with `file()`, but it can't change a setting, write outside an `sq_cache` folder or write to the engine's log. With Taffer's Engine 1.8.0 (v72), scripts get a global table `TfEngine`, like the game's own `Quest` or `Debug`:

| Function | What it gives |
| --- | --- |
| `TfEngine.Version()` | The engine's version, such as `"1.8.0"`. |
| `TfEngine.Setting(key)` | A setting's value as text, such as `TfEngine.Setting("mymod.speed")`. A setting your mod declares in `tfengine/settings.json` gives its default until the player changes it ([settings.md](settings.md)). `null` when there is no such setting. |
| `TfEngine.Set(key, value)` | Changes a setting and saves it to `tfengine.txt`, as the settings page does: `true`. A declared setting's value is checked first (in range, one of its choices); a value it refuses, or a key that isn't `<mod>.<key>` of a mod that is on, is an error that says why. The value can be text, a number or `true` / `false`. |
| `TfEngine.SaveDir()` | The game's Saved Games folder, where `tfengine.txt` and the logs are. |
| `TfEngine.Log(text)` | A line `script: <text>` in the engine's log (`tfengine_<number>.log` in Saved Games). After the first minute, at most 20 lines per 10 seconds get through. |
| `TfEngine.Call(name, ...)` | Whatever the menus' `tfe_call(name, ...)` gives: `"engine.version"`, `"engine.setting"`, `"engine.set"`, `"quest.get"`, `"quest.list"`, `"shop.rows"`, and a plugin's `"<plugin>.<name>"` ([plugins.md](plugins.md)). The arguments go as text (numbers and `true` / `false` written out, `null` as nil); the answer is text, or `null` when there is none. |

Numbers come back as text: `TfEngine.Setting("mymod.speed").tointeger()`. A wrong argument (a table where a key belongs, a missing value) is a normal Squirrel error, the same as with the game's own functions: it stops the function unless you catch it.

The table is made again with each mission's scripts (every mission load and save load), before any script starts. A script run without the engine (or with an engine older than 1.8.0) finds no `TfEngine`, so check first and fall back:

```squirrel
function MySpeed()
{
    if ("TfEngine" in getroottable()) {
        local v = TfEngine.Setting("mymod.speed");
        return v == null ? 5 : v.tointeger();
    }
    return 5;   // or read user:tfengine.txt yourself (settings.md, "Reading a setting in a game script")
}
```

The functions answer at once. After `Set`, the settings page and the mod's menu pages read the new value, and a plugin that owns the setting is told (`TFE_EV_SETTING`). Each `Set` writes `tfengine.txt` and a line in the engine's log, so call it when a value changes, not every frame. Setting an undeclared key to `""` takes it out of the file.

## Messages from the engine (1.11.0)

With Taffer's Engine 1.11.0 the player (Garrett) gets these messages, as it gets `TfAction` for a mod's keys. Put the handler on Garrett (a metaproperty of your own, as for keys). Each comes only during a mission.

| Message | When | `data` | `data2` | `data3` |
| --- | --- | --- | --- | --- |
| `TfMission` | the mission has started, been loaded from a saved game, or is ending (after its `"start"` or `"load"`; the handlers run before it stops) | `"start"`, `"load"` or `"end"` | for `"end"`: `1` won (MISSION_COMPLETE), `2` died, `3` restart or load, `0` any other end (quit, the menu) | |
| `TfObjective` | a goal's state or visibility changed (its quest values `goal_state_N` / `goal_visible_N`) | the goal's number | its state (0 open, 1 done, 2 not needed, 3 failed) | `1` shown, `0` hidden |
| `TfSetting` | a mod's setting was set on the settings page, by `TfEngine.Set` or by a page's `engine.set` (also when the value stays the same; a plugin's own `SettingPut` doesn't send it) | `"<mod>.<key>"` | | |
| `TfShop` | at the mission's start, once per item bought or sold back in the shop before it (after a restart, the briefing's shop again; none after a load) | the item (an archetype's object id: `Object.GetName(m.data)`) | how many bought (negative: sold back) | |

```squirrel
class MyMissionWatch extends SqRootScript
{
    function OnTfMission()
    {
        local m = message();
        if (m.data == "start") { /* a new mission: not a saved game */ }
        else if (m.data == "load") { /* a saved game */ }
        else if (m.data == "end" && m.data2 == 1) { /* won: the handler runs before the mission stops */ }
    }
}
```

- `"start"` and `"load"` come once the mission has run its first moment, so every script has had `BeginScript`. A restart is a `"start"`. The game's own scripts can't tell a new mission from a loaded one (`BeginScript` and `Sim` come for both).
- `"end"` is sent, not posted: the handlers run at once, before the mission stops (a posted message would never arrive). Keep them short. A mission end Taffer's Co-op holds back (the client waiting for the host) isn't an end.
- `TfObjective` comes for changes while the mission runs, not for the values a mission or saved game starts with. It is posted after the moment of play it changed in; a change in the moment the mission ends (the last goal done) comes before `"end"`.
- A saved game loaded during a mission (the menu, a quick load) ends it first: `"end"` with `3`, then `"load"`.

## Keys for your mod's actions

Without the engine, a mod can't add actions to Options > Controls: it uses fixed keys, catches them in `DarkOverlay`'s `HandleKey` (letters and digits only), or asks players to edit `user.bnd`. With Taffer's Engine 1.8.0, a mod lists actions in `tfengine/actions.json`; they appear in Controls, are saved like the game's own, and a key press sends `TfAction` to the player with the action's name: see [keys.md](keys.md). A mod that also wants to work without the engine can keep its old way as a fallback, for example when no `TfAction` has come.

## Changing scripts from OnBeginScript

When a script adds a metaproperty that carries scripts (`Object.AddMetaProperty`), or sets the `Scripts` property, the game starts the new scripts at once.

- On the script's own object, inside its `OnBeginScript`, this is safe: the game queues the change and makes it right after.
- On another object or an archetype, inside `OnBeginScript`, it isn't. The game's pass that starts every script not yet started runs again while the first one is still going, and reaches the script that is still in its `OnBeginScript`: that script gets `BeginScript` a second time, so its timers and setup run twice. The same pass is also changed while it walks the game's table of scripts, which can corrupt memory when many objects change at once (an archetype with many objects under it, several archetypes in a row).

Make such changes from `OnSim` instead, once per object (for example when `message().starting` is true, with a flag kept in `SetData` so a saved game doesn't do it again). The engine doesn't change this behaviour: see the engine's development log (18 December 2026) for the research and why it was left alone.

## Overlay handlers (DarkOverlay.AddHandler / RemoveHandler)

The game calls the handlers' `DrawHUD`, `DrawTOverlay`, `HandleKey` and the rest by walking one list of them. Without the engine, removing a handler while that walk runs, from inside any handler's call, or letting the last reference to a handler go there, crashes the game or makes it skip other handlers for that frame.

- Without the engine: call `DarkOverlay.RemoveHandler` only at the top level of the script (when it loads), and switch a handler off with a flag it checks instead. Keep a reference to every handler you add, in a global or a table, for as long as it is added.
- With Taffer's Engine 1.7.0 (v68) or later: removing or letting go of a handler at any time is safe. A change made during a walk is held until the walk ends; the removed handler isn't called again, not even later in the same walk, and one removed and added back in the same call stays.

## Map pages

Without the engine, the map shows the pages from `map_min_page` to `map_max_page` only, so a new page goes before the first or after the last (lowering or raising one of them when it unlocks). With Taffer's Engine 1.8.0, `tfe_map_order_<page>` and `tfe_map_hide_<page>` (mission quest values) put a page anywhere in the list and hide others: see [menu-mods.md](menu-mods.md), "Map pages in any order". Do it both ways (the game's range and the engine's value), so the page shows with and without the engine.

## Overlay items with soft edges

Without the engine, an overlay item made from a picture with partly transparent pixels (`CreateTOverlayItemFromBitmap`, or `DrawBitmap` and `DrawString` between `BeginTOverlayUpdate` and `EndTOverlayUpdate`) loses them: pixels at half alpha come out faint and darkened, the faintest vanish, and an item made with an opaque background turns see-through there. `DrawBitmap` in `DrawHUD` draws such pictures right.

- Without the engine: use pictures with only fully opaque and fully transparent pixels for overlay items, or draw soft-edged ones with `DrawBitmap` in `DrawHUD`.
- With Taffer's Engine 1.7.0 (v69) or later: overlay items keep soft edges, shadows and see-through parts exactly as drawn, on both renderers. Pictures without transparency look as before.
