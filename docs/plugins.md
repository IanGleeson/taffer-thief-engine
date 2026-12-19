# Writing a plugin for Taffer's Engine

Only one `dxgi.dll` fits in the game folder. Taffer's Engine is one, so a native mod built on it doesn't ship its own: it's a plugin, a 64-bit DLL that the engine loads. Several plugins work side by side, and they can hook the same game functions as the engine and as each other. [Taffer's Co-op](https://github.com/IanGleeson/taffer-thief-coop) is one (`tfcoop.dll`).

The interface is [tfe_api.h](../tfe_api.h); every function is described there. [examples/hello/hello.c](../examples/hello/hello.c) is a complete plugin: settings on the settings page, a console command for the menus and one for scripts, a function for the menus' Lua, two events, and a hook on a function the engine hooks too.

## The basics

- A plugin goes in `<game>\tfengine\plugins\` and exports `TFE_PLUGIN_EXPORT int TfePluginLoad(const TfeApi *api, TfePlugin *self)` (the macro also covers C++). Build it with `cl /LD /I <engine repo> yourplugin.c`; it needs nothing from the engine at link time.
- The engine calls `TfePluginLoad` once, on the game's main thread, before any of the game's own code runs. Plugins load in file name order. A DLL in the folder without that export is never loaded (the engine reads its export table from the file first).
- Check `api->version >= TFE_API_VERSION` first and return 0 if it's older, before changing anything. The interface only grows: a plugin built against version 1 works with every later engine. A field added later is there when `TFE_API_HAS(api, field)` says so.
- Keep `self` and pass it back. The engine records your log lines, code changes, commands and settings under your plugin's name (the DLL's name without `.dll`).
- Return 1 when your plugin is in and 0 when it chose to stay out (Taffer's Co-op stays out while its mod is off in Extras > Mods). The DLL stays loaded either way.
- `api->SetInfo(self, "Title", "1.0.0")` names your plugin on the settings page's Plugins tab and in the engine's log.

## When to do what

| When | What works |
|---|---|
| In `TfePluginLoad` | Code changes (no other thread runs game code yet, so this is the place for patches that must be in before the game starts), addresses, settings, logging, registering commands and events. The game hasn't set itself up yet: don't call its functions or read its data. |
| `TFE_EV_LOADED` | Every plugin is in, and the game's own code starts next. Start your own threads here, not in `TfePluginLoad`: a thread of yours running while later plugins patch could meet a half-written instruction. |
| `TFE_EV_MENUS` and after (main thread) | Everything: services, quest values, console commands (commands registered earlier are added here). |
| `TFE_EV_SHOP_LIST` | One of the shop's three lists was just built and sorted (`*(int *)data`: 0 starting gear, 1 cart, 2 wares). |

The code functions can be called from any thread. Every write pauses the game's other threads, except during `TfePluginLoad`. Between `CaveOpen` and `CaveClose`, write into the room and call nothing of the engine's but `WriteCode` and `WriteJump`.

## Changing the game's code

- **Addresses:** find them by byte pattern, as the engine does. `sigs/make_sigs.py --list yours.txt --out your_sigs.h --prefix YOUR_SIG` writes a table, and `api->SigResolve(self, &table, api->exe, 0)` fills it at start-up. A game update that moves an entry gives 0 there: switch that feature off and log it. `api->EngineAddr("RVA_...")` gives you one of the engine's own entries (see `sigs/tfe_sigs.txt`).
- **Hooks that share:** `Detour` puts a call at a function's entry, `Wrap` replaces the whole function (calling `*next` runs what was there before), and `HookSlot` replaces a function pointer such as a vtable slot. Any number of plugins can do this to the same function: the last one in runs first, and each reaches the next. Pass the function's first bytes as `orig` (whole instructions, none RIP-relative). The engine checks them before it changes anything.
- **Raw changes:** `WriteCode`, `WriteJump`, and `CaveOpen` / `CaveClose` for code of your own near the game's. The engine refuses a raw write into bytes that another plugin, or the engine, changed, and logs who changed them. Two patches on the same instructions would break each other. If you need to change code that someone else hooks, hook it with the shared functions instead.

## Answering the menus

`api->LuaFunction(self, "greet", fn, user)` (interface 2, Taffer's Engine 1.3.0) adds a function the menus' Lua calls as `tfe_call("<plugin>.greet", ...)`. fn gets the arguments as text (numbers and booleans as text, nil as NULL). It writes its answer into `out` and returns 1, or returns 0 for nil. It runs on the game thread. That is how a plugin can show its state on a menu page, or take a choice from one.

Mods' scripts reach the same functions with `TfEngine.Call("<plugin>.greet", ...)` (Taffer's Engine 1.8.0; [scripts.md](scripts.md)), with the arguments as text in the same way. A script waits for the answer, so keep the function quick.

## Commands, settings, logs

- `AddKexCmds`: commands for the Kex console, the one the menus' Lua reaches with `kex.execute("name args")`. Read the arguments with `KexArgs`. `AddDarkCmds`: commands for Dark's console, which Squirrel scripts reach with `Debug.Command("name", "arg")`. Keep both arrays in memory for the whole session.
- Settings are lines `<plugin>.<key>=<value>` in `tfengine.txt` in the game's Saved Games folder: `Setting`, `SettingInt` and `SettingPut`. `SettingsDeclare` (interface 3, Taffer's Engine 1.5.0) puts them on the settings page's Mods tab, in the JSON a mod's `tfengine/settings.json` uses ([settings.md](settings.md)); `On(self, TFE_EV_SETTING, fn, user)` then tells you when a player changes one (the data is the key, without your plugin's name).
- `MenuDeclare` (interface 4, Taffer's Engine 1.9.0) adds tabs to the pause menu or Options and buttons to the main menu, Extras or the pause menu: JSON with the lists a mod's `tfengine/tabs.json` and `tfengine/menu_entries.json` have, either or both (`{ "tabs": [ ... ], "entries": [ ... ] }`, [menu-mods.md](menu-mods.md) sections 7 and 8). Pages are menu files, so a tab's page comes from a mod: your own kpf of the plugin's name, or any enabled one. `"when": "@self.<key>"` reads your plugin's own settings. Declaring again replaces your lists; `{}` clears them. Check `TFE_API_HAS(api, MenuDeclare)` first.
- `api->Log(self, __FILE__, __LINE__, fmt, ...)` writes to the engine's log (`tfengine_<pid>.log`), each line starting with `[plugin]`. `api->LogFile(self, "name", verbose)` gives you a file of your own instead (`name_<pid>.log`, the newest five kept). Outside test runs one call site writes at most 20 lines per 10 seconds. Pass `NULL, 0` as the site for lines that must never be dropped.

## Co-op, and other plugins (interface 5, Taffer's Engine 1.10.0)

- `SetCoop(self, TFE_COOP_LOCAL)` says your plugin is each player's own: looks, controls, text. Taffer's Co-op then never stops a join over it. The default, `TFE_COOP_MATCH`, is for a plugin that changes the game itself: co-op lets nobody in unless every player runs the same build of it (compared by the DLL's SHA-256). Call it in `TfePluginLoad`.
- `Provide(self, "name", iface)` offers an interface of yours to other plugins; `Find("name")` gets one (after `TFE_EV_LOADED`, when every plugin is in). Taffer's Co-op provides `"tfcoop"`: its `tfcoop_api.h` gives the players in the co-op game and lets your plugin send messages to the other players' copies of itself. Its repository's `examples/coop_ping` uses it.
- `PluginCount` / `PluginGet` list every copy of every plugin the engine knows, loaded or not: installed ones and copies downloaded from co-op games. `PluginAdd` and `PluginNextStart` are what Taffer's Co-op uses to keep a plugin it downloaded and to run a host's set for one start; most plugins never need them.

## Sharing it

- A plugin is native code running with the game's rights. Say so in your mod's description, and publish its source if you can. The engine's README tells players to install only plugins from people they trust.
- Extras > Mods and the Workshop handle kpf files, not DLLs. Ship the DLL in a zip that unpacks into the game folder, next to your kpf if you have one.
- Taffer's Co-op (0.23.0) can send a `TFE_COOP_MATCH` plugin from a host to a player who lacks it, but only when that player turned it on, in a game hosted by one of their Steam friends, and after a list of the files asks them. The copy goes to `tfengine\plugins_downloaded`, switched off, and runs for that one start of the game; the player can switch it on for good on the Plugins tab.
- Taffer's Co-op's source shows a large plugin. `tfc_engine.c` maps its older function names onto the interface.
