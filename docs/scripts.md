# Notes for script mods

Things about the game's Squirrel scripting that a mod's scripts (`sq_scripts/*.nut`) run into, and what Taffer's Engine changes. A mod should still work on a game without the engine, so each note says what to do in both cases.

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
