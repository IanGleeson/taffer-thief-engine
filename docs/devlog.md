# Taffer's Engine: development log

The engine started inside Taffer's Co-op (its dxgi.dll proxy, v46-v52: the split from the co-op code, the overlay
destroy fix, the shop icon fix, the shop sort, the menu-file route, the shop page and the settings page). That history,
with how each part was found and tested, is in taffer-thief-coop's docs/devlog.md.

### Its own repository (v53; 16 December 2026)

**Built and checked offline; not run in the game yet.**
- The address table split from co-op's: sigs/tfe_sigs.txt (21 entries) -> tfe_sigs.h (`TFE_SIG_*`, `g_tfeSigDefs`,
  `g_tfeSigRva`); make_sigs.py takes `--list`, `--out`, `--prefix`, so a plugin keeps a table of its own (co-op:
  174 entries in tfc_sigs.h).
- tfe_sigs.c: the resolver works on any table (`SigTable`: entries, results, how a missing one is logged and counted;
  `SigResolveTable`); `EngineSigsExe` resolves the engine's, each missing entry switching off only its feature.
- tfe_main.c: the engine-only dxgi.dll (195 KB; imports kernel32 and advapi32 only; the 20 dxgi exports forwarded).
  Log `tfengine_<pid>.log` every start (`TFE_LOG_NAME`), detailed lines with `tfengine_debug.txt`.
- Checks: both builds of the co-op branch compile without warnings; test_sigs: the current build 0 missing, all at
  their hints; the old build (6B10AA78) after a full scan 0 wrong. package.py writes dist/tfengine-0.2.0.zip.

### 1.0.0 (18 December 2026)

The version is Taffer's Engine's own from here on (user: 1.0.0): `TFE_VERSION` is the text "1.0.0" (the log line, the
settings page's Engine tab, state.lua's `version`); tfengine.kpf is 1.0.0 too. Taffer's Co-op's dxgi.dll keeps its own
proxy number (v53) and names the engine version beside it, and its download now carries tfengine.kpf.

### 1.1.0: plugins (v54; 18 December 2026)

Other native mods load as plugins of the engine instead of each needing its own dxgi.dll, and Taffer's Co-op is the first
(tfcoop.dll). The design and the research behind it are in analysis/engine-plugins.md (sections 3 and 4).
- tfe_api.h (interface version 1): `TfeApi`, a table of functions that only grows (`size`, `version`,
  `TFE_API_HAS`). Log and a log file of the plugin's own, addresses (`SigResolve` for the plugin's own table, `EngineAddr`
  for the engine's by name), code (`WriteCode`, `WriteJump`, `CaveOpen`/`CaveClose`, `DataNear`, `Detour`, `DetourBuild`,
  `Wrap`, `HookSlot`), services and quest values, Dark and Kex console commands (kept until the menus' first file),
  settings as `<plugin>.<key>` in tfengine.txt, events (`TFE_EV_LOADED`, `TFE_EV_MENUS`, `TFE_EV_SHOP_LIST`).
- tfe_plugins.c: the loader. dxgi.dll is one of the exe's imports (DllMain under the loader lock), so DllMain points the
  exe's entry (mainCRTStartup's last jmp, entry + 0x0D) at a stub that loads `<game>\tfengine\plugins\*.dll` in name order
  and goes on. Nothing changes without a DLL there. A DLL's export table is read from the file first: one without
  `TfePluginLoad` is never loaded. Code changes skip pausing threads until loading ends (`g_loaderPhase`); plugins start
  their threads on `TFE_EV_LOADED`.
- tfe_core.c: one shared hook per function (`HookDetour`, `HookWrap`, `HookSlot`): the first hook moves the entry's
  instructions into a trampoline; every later one goes on to what the entry led to before, so the last one in runs first.
  The engine's own features use them, and a plugin hooking the same place chains on (Co-op's RmlUi Open hook on the
  engine's menu-file hook; the example's wrap on the shop sort's list builder). Every write is recorded under its owner;
  a raw write into bytes another owner changed is refused and logged. Logs are `TfeLog`s; during a plugin's call
  (`t_plugin`, thread-local) the engine's lines go to that plugin's log.
- Settings page: a Plugins tab (state.lua `plugins`). examples/hello/hello.c; docs/plugins.md for modders.
- Review (subagent, read-only): machine code, alignment, lock order, chained gates and the PE checks found right. Fixed:
  a plugin's threads running while later plugins patch unpaused (now `TFE_EV_LOADED`); a fault with a cave open left the
  cave lock held (the plugin CaveOpen takes the writers' lock first, the loader closes an abandoned cave); no menus event
  without the menu-file hook (commands go in at once then); state.lua cut off with many plugins; the same hook twice
  (refused); PE section bounds by raw size; FreeLibrary on a DLL without the export; first hooks write 5 bytes again (as
  EntryDetour did); `TFE_PLUGIN_EXPORT` for C++.
- Offline test (scratchpad ptest/: a test exe built with MSVC, whose entry is the same mainCRTStartup, importing the
  new dxgi.dll): plugins load before main; two plugins' Wrap + Detour + gate on one function run B wrap, B gate, A wrap,
  A detour, original (2+3 = 5, +100 = 105); both slot hooks run; a raw write into A's bytes and a wrong `orig` refused; a
  second identical wrap refused without cutting the first (that test found the fix's own bug: the refusal cleared
  `*next`); a plugin faulting with a cave open, then the next one's Detour and cave work; a DLL without the export never
  runs.
- In the game (run p1, D:\ThiefTest, co-op out of mod_path, hello.dll): loaded before the game, its commands and the menus
  event at the first menu file, the Plugins tab shows "Hello (example) 1.0.0", the Bafford shop sorted with ribbons and
  each list build passing both wrappers (hello's, then the engine's), buying works; 0 ERROR.
