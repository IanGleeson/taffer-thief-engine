# Taffer's Engine: development log

The engine started inside Taffer's Co-op (its dxgi.dll proxy, v46-v52: the split from the co-op code, the overlay
destroy fix, the shop icon fix, the shop sort, the menu-file route, the shop page and the settings page). That history,
with how each part was found and tested, is in taffer-thief-coop's docs/devlog.md.

### Its own repository (v53; 16 December 2026)

**Built, checked offline, and run in the game (19 December 2026, runs ui1-ui3; below).**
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

### 1.2.0: menu files from every mod, every modscript.lua, page extensions (v55; 18 December 2026)

The game reads menu pages only from base.kpf, <game>\local (with -local) and a campaign's root; mod kpfs are mounted
(mods/<name>/...) but never asked. tfe_fixes.c's menu-file route (v50: tfengine.kpf only) now covers every enabled mod.
- Mod order from cam_mod.ini's mod_path (re-read when its time changes; kpf:/mods/<name> -> mods/<name>/, workshop:<id> ->
  mods/<id>/, unconfirmed). A menu/ path is tried in each mod in that order, then the game's; misses cached per list.
- menu/lua/modscript.lua (main, main_extras, tpl_dialog load it; one copy used to hide the rest): served as one file, the
  game's or campaign's copy first, then every mod's in mod order, each `load` + `pcall` on its own.
- Page extensions: <page>.rml (a page directly under menu/, not tpl_*) is served with `<script src="tfe_ext/_tfe.lua">`
  and one `tfe_ext/<mod>/<page>.lua` per mod with menu/ext/<page>.lua, before </head>, and `tfe_ext.fire(page, ev,
  document)` after the body's own onload / onshow (an attribute of its own when there is none). The mod's file is served
  wrapped in tfe_ext.begin / finish, so `tfe_ext.on("load" | "show", fn)` knows its mod and page and a reloaded page
  replaces its handlers. Plain Lua: no Lua bridge needed.
- Files the engine makes: handles with the game's layout (data, owner NULL, pos, size; the game's Read / Seek / Tell /
  Length use only those, disassembled), and only Close hooked (shared slot) to free ours. FEAT_EXT; Engine tab rows
  "Menu pages from mods", "Page extensions". docs/menu-mods.md.
- Offline: the injection run on the game's main, main_extras and pre_shop pages (scratchpad mx/inject_test.c), the merged
  modscript and the helper run in a Lua 5.4 built from source (parts isolated, `]]` in a mod's text, handlers not
  doubled on reload, errors printed).
- In the game (run q1, D:\ThiefTest, co-op out, test kpfs tfmenutest + tfmenutest2 first in mod_path): the main menu's
  Campaign button "Ext load 1, modscript +2, show 1" (merged modscript, both mods' extensions in order, load then show),
  "show 2/3" on each return, "Vault (ext)" on tfengine.kpf's own Extras page, tfmenutest2's dialog_quit.rml over the
  game's; no errors. Run v55a (co-op 0.17.0, pages from tfcoop.kpf): see taffer-thief-coop's devlog.
- Review (subagent, read-only) and fixes: the body tag's attributes are walked (name, value skipped whole): "onload" text
  inside another attribute's value had made a negative length and an out-of-bounds copy (a crash on such a page); an
  unquoted onload/onshow serves the page unextended. An extension file runs in a function under pcall between begin and
  finish (a file ending in `return` loads; an error is printed and leaves no page set). The helper is served per page
  (tfe_ext/_tfe/<page>.lua) and clears that page's handlers, so a mod switched off mid-session loses its. strcat_s
  (aborts the game on a full buffer) replaced; cam_mod.ini's time kept only after a read; names can't start with '.';
  load(..., "t"); a page that can't be read is opened again plainly, a modscript.lua that can't be put together falls
  back to the game's. Order (design point the review raised: tfcoop is first in the list, so other mods' modscript.lua
  ran after co-op's and could undo its hooks): the game's / campaign's first, then the mods from the bottom of the list
  up, so the first listed runs last and its changes win, as its files do; page extensions the same.
- Offline again (scratchpad mx/route_test.c: a fake file interface over in-memory files, EmOpenWrap end to end, fake
  cam_mod.ini): the review's crash case extended right, an unquoted handler left alone, scripts bottom-up, no handle left
  open; in Lua 5.4: modscript order game, second, first with second's error printed; second's extension error printed
  with its own line number; a file ending in `return true` loads; second switched off -> its handler gone.

### 1.3.0: the Lua bridge, the Extras link as an extension (v56; 18 December 2026)

- The menus' Lua (one lua_State, RVA_LUA_STATE_PTR) gets `tfe_call(name, ...)`: a light C function (TValue {fn, 0x16}) set
  into the globals table (registry.array[1], checked: G+0x40 a table, array size >= 2, array[1] a table) with the game's
  auxsetstr (0xAB54F0 old / RVA_LUA_SETSTR), lua_checkstack first; answers pushed as TStrings from luaS_new (RVA_LUA_STRNEW).
  Text in and out. engine.version / engine.state (the settings page's state table as Lua source) / engine.set (key, value
  -> "ok" or why); "<plugin>.<name>" via api->LuaFunction (plugin interface 2). Registered at the menus' first file and
  again when the state pointer changes. The dispatch has its own __try (Lua's own errors pass through tfe_call untouched).
  Found by decompiling the registrar 0x1DA160 and 0x1D9200 (old build); four new sigs, all found in the current build.
- The settings page asks through it: state.lua and the Kex command tfe_set are gone (FEAT_CMDS -> FEAT_LUA).
- tfengine.kpf no longer replaces main_extras.rml: menu/ext/main_extras.lua adds the link before Back on whichever Extras
  page is loaded. (RmlUi Lua: CreateElement returns a holder with no methods; insert it first, then set its attributes.
  The first try failed on that, and tfe_ext printed the mod, page and line.)
- Offline: tfe_call against a real Lua 5.4.9 state (scratchpad mx/lua_test.c): the struct offsets the game's code uses
  (top 0x10, l_G 0x18, ci 0x20, l_registry 0x40) are 5.4.9's too; engine and plugin answers, numbers / booleans / nil,
  long strings both ways, unknown names nil, 20000 calls with GC.
- In the game (tools/etest.ps1, the fast test: one call, tg loaded once, steps with window pictures; run r3, 15 s from
  launch to cleanup, co-op out, hello.dll, the test kpfs): the main menu's button "v1.3.0, Hello, Garrett, modscript"
  (engine and plugin answers through tfe_call), the Extras link from the extension, the settings page's values, the
  ribbon off and on (tfengine.txt 1 -> 0 -> 1), the Plugins tab; 0 ERROR.

### 1.4.0: the shop from the mods' tfengine/shop.json (v57; 18 December 2026)

- What the shop sort and the shop page used were lists in tfe_fixes.c, our own mods' items among them (SS_TEST, SS_ITEMS,
  the TP_BMSlot stand-ins, " (Black Market", ST_INFO). The engine now has the game's own six families and sixteen items
  (SD_GAME_*); every enabled mod adds families (new, or archetypes for existing ones), item places (after / before),
  stand-ins (an archetype and the quest value naming what it stands in for), markers and info boxes in tfengine/shop.json,
  read through the menu-file route (SdLoad: the bottom of the mod list up, again when cam_mod.ini changes; a small JSON
  reader; a broken file left out with the mod and line in the log). docs/shop.md.
- A row's family is now the most specific family archetype it inherits from (was the first in a fixed test order).
- Info boxes: rows tagged tfe:b1 .. tfe:b8 (row strings can only be shortened in place, so captions can't travel in them);
  the captions are written into tfengine.kpf's pre_shop.rml as it is served (EmShopPage, the marker <!-- tfe:captions -->).
  The settings page gets the families (name, label) in engine.state.
- Our packs carry theirs (taffer-thief-mods: tptools 1.7.2 items, tpeconomy 1.6.3 stand-ins / marker / boxes, tpmapsnotes
  1.4.1 items; build.py packs a bundle's tfengine/ folder). They have to ship with this engine.
- Offline (scratchpad mx/sd_test.c, the fake file interface): the three files give exactly the old built-in order (37
  items), 10 stand-ins, the marker, 3 boxes, the page's captions; a broken file reported and left out.
- In the game (etest -Tag s1, 21 s: the three new kpfs swapped into the test copy, -Debug): each file read, Bafford's wares
  in campaign order by type, the Black Market deals (stand-ins) sorted as their items, ribbons from tfecon's marker; 0 ERROR.
  The boxes weren't on screen (a new game has no saved gold or fence's cut).
- etest.ps1: swaps a test mod in for the test copy's own (put back afterwards), -Debug, the shop step.

### Shop by price; the settings page scrolls (18 December 2026, still 1.4.0)

- User: the default within a family is price, cheapest first (+0x4C, the data model's price; the debug log now prints it,
  and run p1 matched it with the screen: 25, 40, 50, 110, 155, 240, 150, 250). The item order breaks ties; a marked offer
  keeps the plain row's price key, so it stays next to it. shopSortBy=campaign is v49's order. Settings page row "Within a
  type" (Price / Campaign order).
- User: the settings page's tabs scroll (more settings to come): tfe_setrows overflow-y auto (the game's menu.rcss styles
  the scrollbar), rows 12dp narrower for it, position relative (offset_top from it); the focused row is kept in view
  (moved just enough, a heading right above a row coming with it: run p1 showed the first heading hidden after scrolling
  back, fixed, run p2).

### Tighter shop rows, as a setting (18 December 2026, still 1.4.0)

- The game's shop rows are 76dp, 10dp apart (shop.rcss): about 8 per list. Two variants were tried in the game (runs rowA,
  rowB: 60dp / 6dp, 50dp / 4dp with 18pt text); user: make it a setting. shopRows = normal | compact (the default) | dense;
  tfengine.kpf's tfe_shop.rcss has the sizes under .tfe_rows_compact / .tfe_rows_dense, and menu/ext/pre_shop.lua (an
  extension of the engine's own page) sets the class on load and show from tfe_call("engine.setting", "shopRows") (new: any
  engine setting by key). The ribbon scales down with the row. Both lists full stay under the shop's 30 item-picture slots
  (about 26 rows on screen at most). Settings page row "Shop rows".
- Runs rc1 (no setting: compact) and rc2 (the settings page: compact -> dense in tfengine.txt, then the shop dense); 0 ERROR.

### 1.5.0: settings for mods and plugins (v59; 18 December 2026)

Two gaps closed: mods and plugins couldn't add rows to the settings page (it draws its rows from the engine's list), and a
kpf mod couldn't save a setting (engine.set took the engine's keys only). docs/settings.md.
- A mod's tfengine/settings.json, or a plugin's `api->SettingsDeclare(self, json)` (interface 3), in one form: a title and
  a list of rows (onoff, choice with choices, number with min / max / step, heading), each with a key, label, default and
  help line. Read through the menu-file route as shop.json is (mods that are on; again when cam_mod.ini changes), the
  plugins' texts kept and read again with them (MsLoad). Mistakes logged with the mod and the line; a row with one left out.
- Values are `<owner>.<key>` in tfengine.txt (owner: the kpf's name or Workshop id, or the plugin's name; tfcoop.kpf and
  tfcoop.dll are one owner). engine.set takes a declared one when it fits (on / off words, a choice in any case, a number
  in range, snapped to the step), and any other `<mod>.<key>` of a mod that is on or a plugin as one line of text (a mod's
  own pages keep settings that way). engine.setting gives a declared one's value or default, fixing a value that doesn't
  fit. engine.modsettings is the Lua source of every declared row with its value. The owner plugin gets TFE_EV_SETTING
  (data: the key), only it. tfengine.txt may be 32 KB now; tfe_call's answer 256 KB.
- The settings page: a Mods tab (the Options frame's fourth slot: Shop, Mods, Engine, Plugins), a heading per owner in
  the mod list's order then the plugins', the declared headings smaller under it. Arrows change a row; a click on a number
  goes round from its top to its bottom, the arrows stop at the ends. The headings right above a row scroll into view
  with it.
- Game scripts read the file as user:tfengine.txt: docs/settings.md has a Squirrel reader (checked with sq.exe 3.1).
- examples/hello declares a choice and a switch and reads them again on TFE_EV_SETTING.
- Offline: scratchpad mx/ms_test.c (the fake file interface, two plugins, four test mods: a good file with bad rows, a
  plugin-named mod, a broken file, one without a list): every check passes (defaults, tfengine.txt values fixed, the
  sets refused with their reasons, each plugin hearing only its own, a mod turned off losing its rows, a small buffer
  leaving owners out and counting them). mx/page_sim.lua runs tfe_settings.lua under Lua 5.4.9 against the engine's
  output: the rows, help, each kind of change and the tab order.
- Review (subagent, 18 December 2026), fixed: the JSON arena was twice the text, so a 2.6 KB settings.json (25 rows)
  was "too big" (shop.json had the same limit): now 24 times (JP_ARENA), 400 rows read; engine.set said "ok" when
  tfengine.txt was full and nothing changed: now says so (EngineSettingPutK: kept in memory or not), and an empty value
  takes a mod's free-text key out; Workshop mods' owner is the item number (docs); a number whose max isn't on a step
  wrote a no-op at the top; plugins' texts parsed from copies outside the lock; an owner with no usable rows had an empty
  heading; reads of the settings text are locked against the page's writes (plugins read from their own threads).
- In the game (etest -Tag ms1: this dxgi.dll, tfengine.kpf, hello.dll, a test mod tfsettest.kpf with every row kind and a
  main-menu extension; etest's new mods step, tabs now counted): the Mods tab in the fourth slot with both owners, Glow
  On -> Off and Count 2 -> 2.5 written as tfsettest.glow=0 / tfsettest.count=2.5, the test mod's page saving its own
  free-text counter (tfsettest.shows 1 -> 2) and reading the values back on the main menu; 0 ERROR.

### 256 overlay items (v60; 18 December 2026, still 1.5.0)

Scripts' overlay items (DarkOverlay.CreateTOverlayItem*) live in a static table of 64 slots of 0x48 bytes (count 0xF7243D8,
slots 0xF7243E0 in 6B1C7F6F); create refuses past it ("too many created"). The renderer behind it has no cap, and every
loop over the table runs to the count. The table can't grow in place (other variables follow it), so it moves:
InstallOverlayItems finds create by one new pattern (RVA_OVL_CREATE: mov ebx,[count] .. cmp ebx,40h / jge), reads the
table's address out of create's first slot store, scans .text for every instruction that addresses the old slots (RIP-
relative with the operand's immediate length from the opcode; [r15 + rbp*8 + disp32] / [r15 + disp32], r15 = the image
base) and needs exactly the 25 this build has (an instruction it can't read refuses it; the log names it); then a
256-slot table near the exe (every new displacement checked to fit), the 25 displacements and the free-slot search's end
address re-pointed, and the cap through a cave (cmp ebx, 256). A failed write undoes the others. Engine tab row "256
overlay items" (FEAT_OVL_ITEMS).
- Offline (scratchpad mx/ovl_test.c: the exe mapped with LoadLibraryEx, no code run): 25 references before, 0 to the old
  table after, each pointing at the same field of the new one; the cave's compare and both jumps; the end address.
- In the game (a test mod making 150 items, ovmany.ps1): without the engine 64 made, 86 refused (handle 63 the highest);
  with it 150 made (handles 0-149), destroy and create again fine (a freed handle is reused only once the table is full,
  as before).
- Found on the way: the game turns at most about 15 new pictures into textures a frame. Items made in one frame past that
  never get theirs and stay invisible (150 made at once: one row of 15 showed, with or without the engine); made 10 a
  frame, all 150 show. That is the "about 12-15 layers render" seen in 2026-12 tests. Fixed in v61 (next entry).
- Review (subagent; its own disassembly of every function, byte scans of both code sections, relocations): no reference
  missed, nothing else sized by the handle (the bitmap table's 128 cap is per bitmap). Fixed: bytes that only look like
  an operand of an unknown opcode turned the fix off (two such spots in the old build 6B10AA78); they are skipped now and
  the exact count stays the check (both builds pass offline); a failed undo is logged as such; the missing-pattern line
  names the feature.
- Final pass (etest -Tag fin, the engine step: the Engine tab's "256 overlay items" row on; ovmany om3: 150 items); 0 ERROR.

### Both merged into main (19 December 2026, 1.8.0)

The branches squirrel-bridge (v72) and mod-keybinds (v73) merged into main as part of 1.8.0 (user). They meet in four
places: the feature flags (FEAT_SQUIRREL 131072, FEAT_KEYS 262144 / FEAT_KEYS_ADDRS 524288), engine.state's feat (scripts,
keys), the menus' first file (the menus' thread noted, then +tfa / -tfa added) and EngineFeatures (the bridge, then the keys);
tfe_sigs.h made again from the merged list (49 entries). Scripts' TfEngine.Call refuses keys.defaults (the menus' work).
- Combined smoke test in the game (etest cb, the merged dxgi.dll with tfsqtest.kpf and tfkeys.kpf together; user OK'd;
  user.bnd backed up and put back byte for byte): the Engine tab's "Engine calls from scripts" and "Keys for mods' actions"
  both On; default keys h and j bound, w left; File 6: tfsqtest 25/25 (with TfEngine.Call("keys.defaults") refused: "for the
  menus only"), H and J pressed / released in the key test's script, scripts and menus on one thread; 0 ERROR.

### Keys for mods' actions: review fixes (19 December 2026, still 1.8.0; branch mod-keybinds)

Code review of the branch (code-review skill, high). Fixed in ActDefaults / ActBind:
- With no user.bnd (a new install, Controls never saved) every key looked free, so a mod's default could take a key from
  one of the game's actions (binding a used key moves it). The keys in use now come from the game's defaults/dark.bnd
  (through the game's file system) when there is no user.bnd; with neither readable nothing is bound.
- An action was marked offered before its bind was tried, so a refused or failed bind lost its default for good. Now it is
  marked only once bound, or found bound by the player, or its key found in use; the rest are tried at the next start or
  mod list change (not on every page: a key the game keeps refusing would fill the log).
- The offered actions were one list in a 600-byte value, cut short past about 30 actions, so cleared keys came back. Now one
  line per action: tfengine.keyOffered.<mod>.<key>=1.
- /W3 and /W4 clean. In the game (etest kr, kn; user OK'd; user.bnd backed up and put back byte for byte): with user.bnd,
  h and j bound, w left ("in use (user.bnd)"), tfengine.txt got tfengine.keyOffered.tfkeys.busy / hold / other, user.bnd
  the old one plus the two binds; File 6: both keys pressed / released in the script; after a restart nothing bound again.
  Without user.bnd: "w is in use (defaults/dark.bnd)", h and j bound, and the user.bnd the game wrote keeps `bind w
  +walkfast`. 0 ERROR in the three engine logs.

### Keys for mods' actions (v73; 18 December 2026, still 1.8.0; branch mod-keybinds)

User idea: mods can't add actions to Options > Controls, so our tools use fixed keys (the weapon wheel catches letters in
HandleKey and reads user.bnd for the game's wheel keys). Now a mod lists actions in tfengine/actions.json (docs/keys.md).
- RE (current build): Controls > Keyboard Bindings is base.kpf menu/options_kbmbinds.rml, one `<shock2_bind filter="kbm"
  label=".." command=".." />` per row (kexShock2RmlElementBind); binds are `bind <key> <command>` in user.bnd (defaults
  base.kpf defaults/dark.bnd). "Bind: `{}` is not a valid bind." is only ResetAllBindsToDefault's warning when the bind
  service refuses a key. "bind" is a Kex console command (0x61180). SqRootScript.PostMessage (0x2C93B0) calls the script
  manager's PostMessage2 (vt+0xD8: from, to, name, three cMultiParm*, flags 8); cMultiParm {value, type at +8}: 1 int, 2
  float, 3 string (from the game's allocator, vt+0x18 / vt+0x28), 4 vector, 5 object.
- Probe (scratchpad plugin tfkeyprobe.dll and a test mod with three extra rows, user OK'd the run): the rows show with
  literal labels and bind like the game's; user.bnd got `bind h +tfkp_act`, `bind j tfkp_tap`, `bind k "tfkp_str hello"`;
  after a restart they still work (user.bnd is read before the engine adds its commands, and commands are looked up when a
  key is pressed); a "+x" bind runs the command "+x" on press and "-x" on release (the game's alias table pairs
  "+walkfast" with "+forward 4", "-walkfast" with "-forward 4") - a type-2 "x" isn't called; PostMessage2 to the player
  reached a script on Garrett with the string and ints. Rebinding a key the game uses moves it off its old action.
- Built: tfengine/actions.json read per mod list (ActLoad, through the menu route like settings.json: title, actions with
  key, label, default); the keyboard page served with a heading per mod and one row per action before </body>, command
  "+tfa <mod>.<key>"; Dark commands +tfa / -tfa (type 5, the action's name) added at the menus' first file, each posting
  TfAction to the player: data "<mod>.<key>", data2 1 / 0. Default keys: tfe_call("keys.defaults") (tfengine.kpf's
  modscript.lua, on the menus' pages; work only when the mod list has changed) binds an action's default when the action is
  unbound in user.bnd, its key is free and it was never offered before (tfengine.txt tfengine.keyOffered.<mod>.<key>), as a
  Controls row binds: the bind service (RVA_BINDSVC_PTR) switched to the rows' set 1 (vt+0xE0 get, vt+0xD8 set; the row
  element's constructor sets +0x1CC = 1, only a "context" attribute changes it), Bind(key, "\"+tfa <mod>.<key>\"")
  (vt+0x40, as ResetAllBindsToDefault calls it), the set put back, then SaveConfig (RVA_FN_SAVECONFIG, void, what leaving
  Options calls: kexengine.cfg, cam_user.cfg, user.bnd).
- Sigs RVA_SCRIPTMAN_PTR, RVA_PLAYER_OBJ, RVA_GAME_ALLOC, RVA_BINDSVC_PTR, RVA_FN_SAVECONFIG (old-build addresses by running make_sigs.py from the current build
  to the old one; RVA_PLAYER_OBJ agrees with co-op's); FEAT_KEYS (262144: 131072 is the Squirrel bridge's on its branch),
  engine.state feat.keys, the Engine tab's row "Keys for mods' actions". Docs: keys.md (new), scripts.md, README.
- Checks: /W3 and /W4 clean; test_sigs: the current build all at their hints, the old build 0 wrong.
- In the game (etest kb, kb2; D:\ThiefTest; user OK'd; user.bnd backed up and put back byte for byte after): run 1 - the
  rows and the heading at the end of Keyboard Bindings (a label with & < > " shown as written); the defaults were first
  run through the Kex console's "bind" (kex.execute from modscript.lua): the engine picked h and j and left w (in use), but
  nothing was bound - the menus' own bind set is current there, so the service calls above replaced it. Keys bound on the
  page saved as `bind h "+tfa tfkeys.hold"`; holding H in File 6 gave pressed then released, J the same: "+tfa x" releases
  as "-tfa x", the argument kept, so two commands serve every action. Run 2 (the service calls): "2 of 2 default keys
  bound, user.bnd saved" at the main menu, user.bnd = the old one plus `bind h "+tfa tfkeys.hold"` and `bind j "+tfa
  tfkeys.other"` (nothing else changed), the page shows H and J on their rows, busy and the no-default row empty; File 6:
  H and J pressed / released in the script; after a restart nothing bound again (offered) and the keys still worked.
  0 ERROR in both engine logs.
- Not checked: the weapon wheel's HandleKey taking a key bound here first (it catches only its own wheel keys), pad rows
  (options_padbinds.rml, not added), Workshop mods' names.

### Squirrel bridge review fixes (19 December 2026, still 1.8.0; branch squirrel-bridge)

Code review of the branch (code-review skill, high). Fixed:
- Which thread scripts call from was never checked, and the dispatch's menu-side work (the mod list, the mods' files through
  the menu route, the settings tables) has no locks of its own. Checked in the game (etest thr, File 6 with tfsqtest.kpf):
  "scripts call on thread 6880, the menus run on 6880 - the same thread". The engine notes the menus' thread at their first
  file (g_menuTid), logs the comparison at the scripts' first call, and refuses the scripts' calls (logged as an ERROR
  once) should a game build ever run the two apart.
- Every TfEngine function answered through one static buffer, which a nested call (a plugin's function reached from a
  script, making another script ask TfEngine) would overwrite under the outer one: each call has its own buffer now
  (malloc'd, freed once the answer is pushed).
- TfEngine.Call refuses "keys.defaults" (branch mod-keybinds): binding keys and saving the game's config is the menus' work,
  not a mission's.
- In the game with the fixes (before the thread guard was added; the guard changes nothing when the threads agree):
  tfsqtest 24/24, 0 ERROR.

### The Squirrel bridge: TfEngine for mods' scripts (v72; 18 December 2026, still 1.8.0; branch squirrel-bridge)

Mods' scripts couldn't call the engine: they read settings by parsing tfengine.txt and reached the DLL only one way, with
Debug.Command. The older note (analysis/engine-plugins.md, section 7) had the script API as template-built with no flat
table, so adding functions looked like a large RE job. It isn't: the templates only make the wrappers.
- RE (current build): the API is a null-terminated table of services {name, methods} in .data (0xF35E00: Version, Engine,
  Object ... Debug ... DarkOverlay ... Listener, 42), each methods table {name, SQFUNCTION}. RegisterService(vm, &entry)
  (0x3294E0) makes root[name] a table of native closures (sq_newtable 0x9F91F0, sq_newclosure 0x9F9930,
  sq_setnativeclosurename 0x9F9A60, sq_newslot 0x9FA7A0); the API's set-up (0x2DB3E0) registers the classes and then each
  service; the VM's set-up (0x32C8C0: sq_open, the VM into 0x157B7C0, sqstd blob/io/math/string, error handler) tail-calls
  it. Squirrel 3.1 is stock but built without _SQ64 (32-bit SQInteger and reference counts, float SQFloat), so the VM's
  layout follows: stack v+0x30, top v+0x40, stack base v+0x44, root table v+0x50, last error v+0x60, shared state v+0xF0
  (string table +0x28); a string's text +0x38, length +0x28. The game's own Squirrel debugger (sqdbg) registers its
  functions the same way, a second example (its cvars: squirrel_debug, squirrel_debug_port, squirrel_debug_match_path).
- Also found: the game's file() refuses exe/dll/so/osm/pif and opens for writing only under an sq_cache folder (the FM's,
  else the working folder; 0x2C70A0). Not tested.
- Probe first (scratchpad plugin tfsqprobe.dll and a test mod, user OK'd the run): every type in and out, errors caught by
  the script, settings round trip, 2000 calls, two loads. The VM is made anew on every load (a new address), and the
  table is registered each time; nothing is registered at the main menu (no VM there).
- Built in: the set-up wrapped (HookWrap RVA_SQ_API_INIT, entry bytes checked), then RegisterService with {"TfEngine",
  methods} after a layout check (shared state, string table, stack, the root table's type; the stack balanced after;
  faults caught; any failure logged once and TfEngine left out). Functions: Version, SaveDir, Setting (engine.setting),
  Set (engine.set: true, or the reason as a Squirrel error), Log ("script: <text>", one call site so the usual limit),
  Call(name, ...) = tfe_call's dispatch with the arguments as text, so plugins' LuaFunctions reach scripts too. The menus'
  Lua and the scripts share the dispatch behind a critical section (reentrant), and the scripts answer from their own
  buffer: which thread scripts run on wasn't checked, so neither assumes the other's.
- Sigs RVA_SQ_API_INIT, RVA_SQ_REGSERVICE, RVA_SQ_STRCREATE, RVA_SQ_VM_PTR (old-build addresses found by running
  make_sigs.py from the current build to the old one); feature FEAT_SQUIRREL, engine.state feat.scripts, the Engine tab's
  row "Engine calls from scripts". Docs: scripts.md ("Asking the engine: TfEngine"), settings.md, plugins.md, README,
  tfe_api.h.
- Checks: /W3 and /W4 clean; test_sigs: the current build all at their hints, the old build 0 wrong.
- In the game (etest -Tag sqb, D:\ThiefTest, user OK'd): the Engine tab's "Engine calls from scripts" On with its help
  line; File 6 loaded with a test mod (tfsqtest.kpf: settings.json speed 1-10 default 5 and loud; a script on Garrett):
  24/24 passed - the six members; Version() == Call("engine.version"); SaveDir; Setting's declared default "5", Set 7 then
  "7", Set 99 refused ("is not a number from 1 to 10") and still "7"; loud true -> "1"; a free key set and read; an unset
  one null; no-dot key, a missing value and a table key refused with their messages; Call("quest.get") agrees with
  Quest.Get (DrSPocketCnt 3), missing null, an unknown name null, a table argument refused, Call() refused; Log; 2000
  Call("engine.setting") in a row. The engine log: "TfEngine is in the scripts' VM" at the load, the three settings lines,
  the script's line; 0 ERROR.
- Not checked: which thread the scripts run on compared with the menus' Lua (the lock and the separate buffer cover
  either). etest's settings steps still count four tabs (Shop went in 1.7.0), so its "engine" step lands on Plugins; the
  Engine tab was checked by hand (PgDn once from Mods).
### 1.8.0 review fixes (18 December 2026)

Subagent review of v70 / v71 (the clamp cave, quest.get, EmTemplate and the EmBodyAttrs refactor confirmed). Fixed:
- Every page on the menu or dialog template runs gscript.lua again (gscript = {}), so the map's cycle_map wrapper was lost
  after Save, Load, Options or a dialog over the map. tfe_map.wrap() (once per gscript table, its mark) now runs when the
  file loads, on each show (load and show on the briefing's), and from tfengine.kpf's new menu/lua/modscript.lua (dialogs
  load it after gscript.lua).
- With the clamp patch off (a moved game), a listed page outside the range was set, clamped back and stuck paging forward:
  the Lua asks engine.state once for feat.mappages and then lists only the game's range (reordered, hidden).
- v71: a page that had extensions earlier this session but none now (their mods switched off) still gets the helper
  (EmExtSeen), so its old handlers are reset and fire_tpl can't run them.
- The page scan stopped at 31: tfe_call("quest.list", prefix) returns every tfe_map_ value in one call (the quest
  service's Iter(type) / Done / Name / Value / Next, as quest_data_list 0x46C2E0 uses them), so any page number works.
- Offline (scratchpad maplua_test.lua with the Lua 5.4 interpreter and a stand-in game): nothing set, orders, hidden,
  page 40, re-wrap on show and from modscript, idempotent wrap, the unpatched case; 11/11.

### Page extensions on template pages (v71; 18 December 2026, still 1.8.0)

A page built on a template whose body has its own onload / onshow (tpl_sim: onshow, the pause menu's sim_goals and
sim_map; tpl_options: onload and onshow, the 8 Options pages) keeps the template's handler, and the one the engine added to
the page's body never ran: extensions got no "show" on the sim pages and neither event on Options' (found with the map
pages, v70; Mission Stats worked because it uses "load"). Now a template served through the menu route
(menu/tpl_*.rml, from the game or a mod) gets "; if tfe_ext ~= nil and tfe_ext.fire_tpl ~= nil then tfe_ext.fire_tpl(event,
document) end" appended to each body handler it has; a template without one gets none (an added one would win over the
pages' own). tfe_ext.fire_tpl finds the page: "load" from a mark the page's helper (tfe_ext.reset) sets while the page
loads, used once (fire clears it), "show" from kex.get_document_path(). The body-tag parser is shared with EmInject
(EmBodyAttrs). sim_map.lua uses tfe_ext.on("show") again (the sim.on_show wrapper of v70 removed); menu-mods.md's known gap
replaced by a line on template pages.
- In the game: m1 (map test through "show": same list, turns and counter as before), o1 (main menu > Options: tfovm's
  options_game extension logged load and show; the page drew and worked; "tpl_options.rml calls the extensions' load and
  show" and "tpl_sim.rml calls the extensions' show" in the logs); 0 ERROR.

### 1.8.0: map pages in any order, quest values for the menus (v70; 18 December 2026; not released)

User idea: the map shows one run of pages, so a page not yet found could only be hidden at either end of it; make it
moddable to put pages anywhere. RE (old build): the pause map (sim_map.rml) and the briefing's (pre_map.rml) turn pages in
Lua (gscript.cycle_map: thief.map_get_page_range, wraps), thief.map_set_page (lambda 5 of kexThiefRmlModuleMap, 0x2B5DB0)
takes any page, but the map's redraw (0x2B57B0, every thief.map_refresh) reads MAP_MIN_PAGE / MAP_MAX_PAGE and clamps the
current page (global 0x14AD548, range 0x14AD540 / +4) before loading its picture.
- tfe_call("quest.get", name): a quest value as text, nil when there is none (the menus' Lua had no way to read one).
- tfengine.kpf menu/ext/sim_map.lua and pre_map.lua (the same apart from the end): pages listed by mission quest values
  tfe_map_order_<page> = key (in-range pages key page x 100) and left out by tfe_map_hide_<page>; gscript.cycle_map wrapped
  (once per gscript table, a mark on it), the counter's text set from the list, the opening page settled to one in the list.
  With none of the values set, nothing changes.
- The redraw's clamp (RVA_MAP_CLAMP) goes through a cave: a page a mod listed and didn't hide is kept, the rest clamped as
  before. Engine tab row "Map pages in any order" (FEAT_MAP_PAGES).
- Found on the way: an extension's "show" handler isn't called on the pause menu's pages: their onshow comes from the sim
  template and wins over the one the engine adds to the page's body. Fixed in v71 (above).
- Offline (scratchpad ov/map_test.c, both builds): installed, the page global read from the code, cave and way back, the
  clamp without quest values. In the game (test mod tfovm, Bafford, File 6): m1 page 0 at key 150 -> list 1 0 2, the
  turns go 1 -> 0 -> 2 -> 1 with the counter 1/3 .. 3/3, page 0 (Maps and Notes' cellars) drawn as "2 / 3" without
  lowering map_min_page; m2 page 0 at 50 and page 2 hidden -> 0 1; m3 nothing set -> the game's own map and counter.

### Script metaprops changed inside OnBeginScript: researched, left alone (18 December 2026, still 1.7.0)

From the Thief-Research wiki ("never call Object.AddMetaProperty inside OnBeginScript", a crash at +0x966DE0; heap
corruption from setting Scripts on several archetypes at start-up). RE (old build): 0x966A50 is cScriptMan's
SetObjScripts (vt+0x88). The per-instance message send (0x965810) keeps the object it delivers to on a busy list
(this+28h, count +30h); SetObjScripts of a busy object is queued (0x969A50) and replayed by 0x969C10 once nothing is busy
(the end of SetObjScripts, every message send, ...). The passes that send BeginScript to every script not started yet
(0x9C08E0, 0x9C0B80, through 0x9C0520) set a script's started flag only after its BeginScript returns. Test mod tfovs
(game alone): s1 AddMetaProperty to the script's own object in OnBeginScript and s3 the same chained: no crash, queued
as designed; s2 AddMetaProperty to the Marker archetype in OnBeginScript: no crash, but the script got BeginScript
twice (a nested pass re-sent it), and the nested SetObjScripts changes the script table the outer pass is walking.
A fix (queue any SetObjScripts while a pass runs) would change when scripts start in every mission and FM, for a case
with a known way round it (make the change from OnSim); not built. docs/scripts.md tells modders. Kit kept: tfovs, a
minidump reader (scratchpad dmp.py).

### Soft edges in overlay items (v69; 18 December 2026, still 1.7.0)

From the same wiki page (CreateTOverlayItemFromBitmap with an RGBA PNG "renders invisible") and our own notes (DrawBitmap
into an item drops semi-transparent pixels). Measured first (test mod tfova, run a0: orange at alpha 0-255 in 8 columns
over grey 128): an item from the picture showed 128,112,96 at alpha 128 where DrawHUD's DrawBitmap showed the right
192,128,64; over an opaque fill the item turned see-through. RE: the item's picture is drawn on the GPU by the 2D layer
(darkHW2DLocal DrawBitmap 0x341B50: the picture as a texture, format 1 = RGBA, a quad), and the overlay renderer draws
the item on the screen (0x3397F0); both with state +1A40h bits 4-19 = 5544h, which Vulkan's pipeline builder (0xE6600,
codes mapped at 0xE58F0 / 0xE5970: 0 zero, 1 one, 4 source alpha, 5 one minus it) reads as colour and alpha both
SRC_ALPHA / INV_SRC_ALPHA. So an item kept colour x a and alpha a x a, and the screen draw multiplied by a again.
Fix: items hold premultiplied colour. Drawing into an item uses ONE for the source alpha (the call of the batch draw for
item textures inside vt+0x118, RVA_HW2D_ITEM_CALL, sets a flag; the immediate quads' draw RVA_2D_QUADS changes the state
for the draw when it is 5544h); fills (vt+0x108, found from the 2D layer's vtable) are multiplied by their alpha; the
screen draw (RVA_OVL_COMPOSITE) uses ONE for the source colour, each item's colour multiplied by its alpha for the draw
and put back after. Only the script overlay service makes entries in that renderer (other users only switch it or
release), so nothing else changes. v61's check of vt+0x118's first bytes is untouched (the call inside it is replaced).
Engine tab row "Soft edges in overlay items" (FEAT_OVL_ALPHA).
- Offline (scratchpad ov/ova_test.c, both builds): installed, the hooks in place, the states for each draw, colours
  premultiplied and put back, fills; 0 failed.
- In the game: a1 without the engine as a0; a2 (Vulkan) and a3 (Direct3D 11) with it: every column of the items made from
  the picture (opaque fill off), redrawn into an item, and the non-power-of-two one equals DrawHUD's DrawBitmap, the item
  over its opaque fill equals the picture over black; text drawn into an item keeps its soft shadow. FillTOverlay with
  palette colour 4 looked the same with and without (barely visible either way: not a check of fills).
- Review: state fields, the quads' draw restore, the composite's entries, the fill (a real clear, only for GPU canvases),
  v61/v64 interplay confirmed. Changed: the install order, so that a step failing leaves items no worse than the game's
  (quads' draw, item call, screen draw, fill last). Noted: lines and outlines (0x1199D0) aren't covered; DrawLine can't
  draw translucent colours today.

### Overlay handlers taken away while they run (v68; 18 December 2026, still 1.7.0)

From the Thief-Research wiki's HUD page ("do not call DarkOverlay.RemoveHandler inside DrawHUD", a null `_class` at
0x9F7554). RE (old build): AddHandler / RemoveHandler (0x2E20F0 / 0x2E2360) keep the handlers in one list (node +30h the
next, head 0x14AD768 = the list object 0x14AD760 + 8); the overlay service (0xF720220, vt+28h its one handler) calls the
list object, whose ten methods walk the list. DrawHUD (0x2D6C90) reads the whole chain first and calls the handlers from
the last to the first; the other nine (DrawTOverlay, OnUIEnterMode, CanEnableElement, IsMouseOver, MouseClick,
MouseDblClick, HandleImpulse, HandleKey, one more) call a handler and read its next pointer after the call. A node belongs
to its Squirrel instance; the instance's release hook (0x2D75B0) unlinks and frees it. Reproduced without the engine
(test mod tfovh, run h0): RemoveHandler of the running handler in DrawTOverlay ended that walk (the next handler missed
the frame), and a handler removed and let go of in DrawHUD crashed the game at once.
Fix: the ten methods are wrapped (their vtable slots) and count the walks running. During one, RemoveHandler of a listed
handler is held, and so is a release (the node stays listed and allocated, its object made null so the method lookup
0x2D5990 skips it). When the outermost walk returns the held changes are made in order: a removal unlinks as the game
does (and takes the list object off the service when the list empties), a release runs the game's hook. AddHandler of a
handler with a removal held cancels it. ShockOverlay has a twin of each function (byte-identical apart from addresses)
with its own list; the DarkOverlay ones are told apart by their use of its service at a fixed place (OvhFind, one new
sig RVA_OVLSRV_PTR), and the list object's vtable is checked (10 code pointers between two RTTI pointers, each reading
the head). Engine tab row "Overlay handlers taken away safely" (FEAT_OVL_HANDLERS).
- Offline (scratchpad ov/ovh_test.c, both builds): installed, the hooks in place, then with fake game functions: held
  during a walk and unlinked after, the head, an emptied list off the service once, a release held and its node made
  null, removed and added back, removed then released, a node not listed, nested walks, a repeated removal, the fifth
  argument passed on; 0 failed.
- In the game: h0 without the engine (crash at the step above), h1 / h2 with it: every step passed, the removed and
  released handlers never called again, the others called on the frame of the change, alive at the end; 0 ERROR.
- Review (subagent, against both builds' code): walks, wrappers, node and VM layout, flush and the empty-list call
  confirmed. Fixed: a held removal left the node's object live, so a forward walk still reached and called a handler
  another one had just removed (the game's unlink would have skipped it): its object is now made null while held and
  put back when the removal is made or cancelled. ovh_test extended (skipped during the walk, object back after, and
  after a cancel). In the game, h3 (tfovh with two more steps: Q removes R, later in the same DrawTOverlay walk -> R not
  called on that frame or after; Q removes R2 and adds it back -> R2 called on) and every earlier step passed; 0 ERROR.

### 1.7.0: the shop opened up to mods, page stylesheets (v67; 18 December 2026)

User (after the playthrough): split taste settings out of the engine into Taffer's Tweaks, "the cleanest, most moddable way". The engine now provides the means and the mods the features: it keeps no shop settings and changes the shop only on a mod's word.
- Page extension stylesheets: a mod's `menu/ext/<page>.rcss` is linked into the page (EmInject) after its own, as `menu/tfe_ext/<mod>/<page>.rcss` (EmExtFile serves the mod's file as it is), from the bottom of the mod list up, so the first listed wins. A page is served with extensions when it has scripts or stylesheets.
- Tags: shop.json `"tags"` rules (`tag`, `objects` / `archetypes` / `nameContains`, `when` = `@<owner>.<key>`, `group`, `nameAfter`), a mod's rules before those of mods below it. ShopTag writes each row's tags into its desc (+0x28) and the page binds them as classes (`data-attr-class="it.desc"`, replacing v51's fixed `tfe:bm` / `tfe:b1`..`b8` and the `data-class` tests). Every row's desc is set, empty when no rule matches. Strings stay in place: the game has its own allocator (the exe imports neither HeapAlloc nor a CRT malloc), so the engine never gives a string more room; tags that don't fit the desc's capacity (15 at least, usually the description's) are dropped with a log line. `<tfe_deco />` in every row, hidden, for mods' stylesheets. The info boxes and their captions (EmShopPage, shop.json `"boxes"`), the row moves and the ribbon went to Taffer's Economy (its own page extension, stylesheet, picture and tags).
- Sorting: only with a shop.json `"sort"` block (the first in the mod list), values literal or `@<owner>.<key>` (SdValue: a declared setting's value or default, else the file, else the default): `on`, `by` (price / campaign), `order`, `first`. SdSortPolicy runs before each sort. Taffer's Tweaks has the block and the settings; without it the lists stay in the game's order.
- Settings: type `order` (items or `"itemsFrom": "shop.families"`, value the values joined by commas, normalized: known names in order, the rest after; strict for engine.set) and `enabledBy` (an onoff of the same owner; the page greys the row and says what to turn on). The engine's settings (shopSort, shopSortBy, shopOrder, shopItems, shopRows, shopBoxes, shopRibbon) and the Shop tab are gone; engine.state has only version, file, chain, plugins and features.
- `tfe_call("shop.rows", list)`: a list's rows as Lua source (objid, item with stand-ins resolved, name, price, count, family, tags).
- Refactor: stand-ins (SsStandIns / SsItemOf) and families (SsFamilies / SsFamilyOf) shared by the sort, the tags and shop.rows.
- Subagent review fixes: `"@self.<key>"` for a setting of the mod the shop.json comes from (a Workshop mod is mounted under its item number, so a kpf name in the file would never match; SdValue takes the rule's / sort block's mod); MsValue copies a default with truncation (an order default up to 599 characters met a 520-byte buffer: strcpy_s would have aborted the game); order items: no commas or spaces, duplicates checked by name (the normalized text is the whole list, too long for the old check), the joined values kept under 500 characters; the families' order buffer 512 (16 families); too-long nameContains / nameAfter logged. A stylesheet's `/mods/@self/` becomes the mod's mount folder as EmExtFile serves it (pictures are read by path by the texture loader, so the Workshop number has to be in the text). Mods: page extensions use `tfe_ext.cur_mod` for their settings; Taffer's Economy's boxes find their rows by object (shop.rows) instead of `it.desc == 'ec-b1'`, which another mod's tag on the row would break; boxes and Mission Stats are made again on each show (a setting changed meanwhile); Mission Stats' mission total left out what Garrett holds and Economy's saved-gold purse (both counted twice before).
- Offline test (scratchpad et/t.c, the engine's sources included): tag rules (order across mods, bad ones left out, when / nameAfter / group), the sort block, order settings from the shop's families and from items (defaults completed, loose and strict normalizing, unknown names refused; items with a comma, a space or twice left out), enabledBy, the Mods tab's Lua text: 16 of 16.

### The shop's description box after a buy or sell (18 December 2026, still 1.6.0)

A bug of the game's page: the help box follows the row with focus only on onfocus; buying the last of an item empties its row and the next item lands in the focused row with no focus event. ext/pre_shop.lua wraps shop.buy / shop.sell and, after a 0.05 s animation on a hidden element (the game's own timer trick, dialog_saving.rml), re-selects the row or focuses the nearest shown one of the same kind. Rows are found again by a mark attribute (no element handle kept across frames: a removed cart row's element is gone). Tested: buy-outs in Bafford and Bedfellows (two in a row), selling the last cart item.

### Overlay items keep their pictures through the pause menu (v66; 18 December 2026, still 1.6.0)

Opening the pause menu (any mode pushed over the game view) runs the game view's teardown (0x433970, from the game
mode's handler: message 2000h suspend -> teardown(1), 8000h exit -> teardown(0); 1000h enter / 4000h resume -> the
setup 0x4336B0(resume)), which releases every overlay item's renderer entry: the texture, the item's only copy of its
picture (a GPU render target with no CPU copy), goes, and the item comes back empty, in the plain game too (q runs above).
Investigation (subagent, static, both builds; key points re-checked): nothing else between suspend and resume touches
the texture table, the overlay renderer or its entries; the rest of the teardown is HUD pictures, cursor and input; no
device rebuild on a resolution change or alt-tab (only the swap chain); an exit while suspended (load, restart, quit from
the pause menu) skips the teardown.
Fix: the teardown's item loop (RVA_OVL_TEARDOWN) on a suspend (esi = 1) keeps each item's entry, marked hidden as v64
does, and notes the items; the exit stays the game's. The setup (RVA_GAME_SETUP, HookDetour over its first 8 bytes) on a
resume forgets the list; on a fresh enter it releases the noted items still hidden (the game view was left from the
menu), as the teardown would have. Needs v64 (and so v47). Engine tab row "Overlay items through menus" (FEAT_OVL_MENU).
- Offline (scratchpad mx/mk_test.c, both builds): the cave decoded (suspend: OvlKeepAll and on; exit: the game's loop),
  the count and the moved slot table read from the loop's own instructions, the setup hooked.
- In the game (test mod tfovqn: the quirks items without a redraw of their own; ovqk.ps1): mk1/mk2 (Vulkan) and mk4
  (D3D11): hidden during the menu, all seven back after it (with F, made inside DrawHUD, and C at its once-set 60x60),
  five more pauses the same; Tg qload (load from the pause menu): mk2 with our packs (their sweep had destroyed the kept
  items: nothing to release), mk3 without them ("7 item(s) kept through a menu released"); 0 ERROR, no crash.
- Video changes while paused (vidrun.ps1, vd2: a page extension on sim_goals runs one step per pause through kex.execute:
  windowed, then borderless at 1920x1080, then 3840x2160, each with v_displayrestart; the renderer logged a framebuffer
  rebuild for the last two): after each resume all seven items as they were, C at full size; no crash; kexengine.cfg
  put back afterwards.
- Mission end from play (winrun.ps1, wm1: the test mod runs Debug.Command("win_mission") after a pause): the game mode's
  exit (the game's own loop), the debrief shown, no crash, 0 ERROR.
- Co-op (coop_run v66c, menu, two copies, this dxgi.dll in place of co-op's for the run): both on 1.6.0 with v64 and v66,
  in the mission together, 0 ERROR.
- A pause during co-op (scratchpad coop_pause.ps1 = coop_run with a pausetest step and the test script staged in res\
  for both copies; cp1): the client's pause menu, then the host's: on the pausing copy the items hidden during its menu
  and all seven back after it; the other copy kept showing them throughout; both engine logs "7 item(s) kept through a
  menu", 0 ERROR in both co-op and engine logs.
- Not tested: a script destroying an item while the menu is up (Destroy releases a kept entry like any live one).
- Review (subagent; both builds, the cave's registers and stack, the setup hook's callout, every user of the renderer, the
  game-mode handler's suspend/resume logic): correct, no nested suspend possible, notes can't overflow. Fixed: the
  renderer's release clears only +0x30/+0x31 and its create reuses a freed entry as it is, and an item a script makes
  gets its entry at create (outside the pass, so OvlFresh doesn't cover it): after a load from the menu a remade item
  in the same slot, entry and picture address could pass the setup's checks and be released. The renderer's release
  (vtable slot +0x20) is now wrapped (HookSlot, OvlRelease): a release also clears the mark, so no entry is ever reused
  marked; v66 installs only with the wrapper in. Re-run: kp_test (the wrapper over the game's own release on a fake
  renderer: released, mark cleared), mk_test, bm/hw/dd tests, both builds 0 failed; q5, mk6 (load from the menu without
  our packs: the 7 kept items released, the reloaded mod's new items drawn with their pictures), mk7 (with them), ovmany
  kp6, etest mk8; 0 ERROR.

### Uncompressed 32-bit .dds textures (v65; 18 December 2026, still 1.6.0)

From the Thief-Research wiki (its engine-bugs page): the texture loader's uncompressed 32-bit branch (ResDdsReadImage, no
FourCC, 32 bits a pixel) sets up mip n's picture (0x50 bytes), moves rbx on to mip n+1's (add rbx, 50h at 0x9CDA99),
reads mip n's pixels and then swaps red and blue in the picture at rbx (call swapRB at 0x9CDAE4): mip n+1's, not set up
yet. The 24-bit branch swaps first and moves on after. Fix: the call goes through a cave that passes rbx - 50h, the picture
just read (RVA_DDS32_SWAP, its test/je/mov/call bytes and the add 75 bytes earlier checked). Engine tab row "32-bit .dds
textures" (FEAT_DDS32).
- None of the game's packages (base, thief, thiefee, t1vault, the shipped mods, the TTM campaign: about 6,700 .dds) nor
  ours use that format, so nothing of the game's changes; only textures that do (texture packs, Thief II material).
- Offline (scratchpad mx/dd_test.c, both builds): the cave decoded, the je over the call still lands after the patch.
- In the game (test mod tfovd: the same orange as a PNG and as uncompressed 32-bit .dds with 5 mips and with 1, as overlay
  items): d0 without the engine both .dds showed (0,128,255), red and blue swapped (no crash with these); d1 with it
  (255,128,0) like the PNG; etest dd2 (row on); 0 ERROR.
- Also checked: the weapon wheel across the pause menu (wheelrun.ps1, wh3: weapons wheel open, pause menu, open again)
  looks the same before and after; the HUD status icons (kept overlay items, like test item B) would come back blank
  after a pause if made before it - not seen live (needs a potion effect running).

### Overlay items keep their pictures when a frame skips them (v64; 18 December 2026, still 1.6.0)

Two overlay problems from the notes on scripting the HUD were looked at with a test mod (tfovq: five items of 16x16 shown at
60x60; A made in DrawHUD; C sized once and D sized every frame, both left out of the drawing for a while; B and E drawn
every frame):
- "Items made in DrawHUD never show" doesn't happen in this game version: A shows, with and without the engine (q0, q1).
  Probably the 15 pictures a frame (v61) back then. Nothing changed.
- An item left out of one frame or more never showed again, with or without a size set every frame (q0, q1). After the
  DrawTOverlay handlers the item pass (RVA_OVL_PASS, in 0x452CC0) releases the renderer entry of every item not drawn
  (vt+0x20, 0x33A910), which frees the item's texture (0x3653A0) - the only copy of what was drawn into it - and makes a
  new entry when it is drawn again, sized from the picture (the item's descriptor never gets the size flag 0x10).
Fix: an item left out keeps its renderer entry, marked hidden in a byte of the entry nothing else uses (+0x34; the
renderer's create zeroes a new entry's +0x30..+0x37 but not a reused one's, see the review), and the renderer's draw loop (RVA_OVL_RPASS, 0x33AD3B) skips marked entries;
drawn again, the mark goes. The pass's drawn branch does the alive check itself (the renderer's vt+0x60, whose bytes are
checked at first use) and clears the mark; the not-drawn branch marks instead of releasing. Begin/End, Destroy and the
setters see an ordinary item (Destroy releases the entry and frees the texture as before). With the renderer's code not
the one read, both fall back to the game's calls. The drawn side is written first. Engine tab row "Overlay items keep
pictures" (FEAT_OVL_KEEP).
- Offline (scratchpad mx/kp_test.c, both builds): the three detours decoded, OvlShow/OvlHide on a fake renderer whose
  vt+0x60 is the real bytes (kept, shown again, entries not in use, the fallback when it isn't recognised); 0 failed.
- In the game: q2 (skipped 1 s: C and D back, C at 60x60 with its size set once), q3 (skipped 9 s: both hidden in the
  first picture, back in the next two); ovmany kp1 (150 in one frame, a destroy and remake), ovbmp kp2, etest kp3; 0 ERROR.
- Review (subagent; every user of the renderer, .text scanned for RIP references, vector growth, both builds): +0x34 is
  used by nothing else, the caves are right. Fixed: (1) the renderer reuses a freed entry without zeroing it, so a mark
  could carry over to a new item for a frame: before the pass makes a new entry (OvlFresh, on the pass's new-entry path
  itself, which items take after the game releases all entries) free entries lose their marks; (2) it needs the destroy
  fix (v47; without it a destroyed slot keeps handle 0 and would keep entry 0 hidden): installed only with it; (3) the
  renderer is static data with its vtable set at load, so its check runs at install and the fix stays out when it isn't
  recognised (no fallback at first use). Noted: an item never drawn again keeps its texture until destroyed.
- Found on the way (not changed): opening the pause menu runs the game view's teardown (0x433970, from a game-mode
  handler at 0x4426CB), which releases every item's entry along with much other graphics state; every item, drawn each
  frame or not, comes back empty, with or without the engine (runs qm0, qm1, qm2). That is why some HUD mods remake their
  items after every menu. Keeping items through it would mean keeping textures through that teardown: not attempted.
- Re-run after the fixes: kp_test, bm_test, hw_test both builds 0 failed; q4 (hidden during the skip, back at full size),
  qm2, ovmany kp4, etest kp5; 0 ERROR.

### Another mod's dxgi.dll after this one; Smart App Control (v63; 18 December 2026, still 1.6.0)

ReShade, Luma and Malya03's mouse fix also have to be dxgi.dll (community scan, 18 December 2026), and the engine's exports
were linker forwarders to C:\Windows\System32\dxgi, fixed at build time: a player could have one or the other. Now each
export is a 16-byte jump (jmp [rip+0] and its target, in a section .tfefwd, exported under the dxgi name) that FwdInit
aims in DllMain, after the settings and the log and before any of the game's code: at the next dxgi.dll's function when
one is set up (dxgiChain=<file> in tfengine.txt, else dxgi_chain.dll, else dxgi_reshade.dll, the name the mouse fix
passes on to; only a file name in the game folder), at Windows' own for a function it doesn't have or when there is none.
A copy of the engine as the next one is refused (it exports TfeEngine, the engine's mark). The engine still loads first,
so its patches still run before the game's code. Engine tab row "Graphics calls go to" (the file, or Windows); state
chain = "...". READMEs: other dxgi.dll mods, and Smart App Control (it blocks unsigned DLLs: dxgi.dll and tfcoop.dll
aren't signed; Nightdive's 1.1.2 notes say the same of some game files); co-op's READMEs point to them.
- Offline (scratchpad chtest: host.exe imports our dxgi.dll as the game does and makes a real factory and adapter
  through it; a fake next dxgi.dll counts and passes on): no next one, dxgi_chain.dll, dxgi_reshade.dll (each 1 call
  through the fake, the real adapter named), a copy of the engine (refused, logged); the log lines.
- In the game: ch0 without a next one (plays as before), ch1 with a fake dxgi_chain.dll that writes each call to a file:
  the game's own calls went through it (CreateDXGIFactory x2, CreateDXGIFactory1 x6, CreateDXGIFactory2 x1), the game
  played normally; etest dx2 (the Engine tab's last rows: "Graphics calls go to Windows"); 0 ERROR.
- With the real mods (test copy, rsrun.ps1; the renderer set in kexengine.cfg for the run and put back):
  - ReShade 6.9.0 (ReShade64.dll from its signed setup, not installed) as dxgi_chain.dll: without a ReShade.ini it
    refuses to load (DllMain FALSE, error 1114: under a name that isn't a graphics DLL's it starts only with one, see
    its source/dll_main.cpp); with an empty one (its installer always makes it) it hooks Windows' own d3d11/dxgi and
    draws its banner, on Direct3D 11 (rs3) and on Vulkan (rs4); 0 ERROR.
  - thief_mousefix 3.7 (Malya03, GitHub) as dxgi_chain.dll with ReShade as dxgi_reshade.dll (mf1): the chain of three
    works (its log: "chained to dxgi_reshade.dll"), but the mod patches nothing ("game code differs"): it hooks the
    RmlUi file interface's Open and Close slots (as the engine's menu route does, v50/v55) and only when they still
    hold the game's own functions; it also matches Open's first 33 bytes, so hooking the function instead wouldn't
    help. Alone (mf0) it is active. Not worked around (user, 18 December 2026: no special case); the READMEs say so.
  - Luma not tried.

### 1.6.0: 1024 overlay bitmaps (v62; 18 December 2026)

DarkOverlay.GetBitmap keeps the pictures it loads in a static table of 128 slots of 0x10 bytes (resource +0, picture +8;
count 0xF723BB4, slots 0xF723BC0 in 6B1C7F6F, just before the item table; in 6B10AA78 after it, 0xF721C70); the same name
gives the same handle, FlushBitmap frees one, past 128 a new name gets -1 for the session. Every loop over it runs to the
count; the only 128 is GetBitmap's cap (cmp edi, 80h, an imm32). Moved like the items: InstallOverlayBitmaps reads the
table from GetBitmap (RVA_OVL_GETBITMAP: lea r15,[slots]; mov edi,[count]; the known-name search; the cap), needs exactly
12 references to the slots (11 in .pdata functions plus lea rcx,[slots+8] at 0x451502 in code outside .pdata's ranges,
found by the byte scan), and moves them, GetBitmap's free-slot search end and the cap (1024). The table move is now one
helper (TblMove / TblUndo) for both tables; the items use it too. OvlScan's image-relative form now needs a REX prefix with
B set before the opcode (the base is r15): the old build had bytes inside a movsx at 0x5E1154 that looked like one.
Engine tab row "1024 overlay bitmaps" (FEAT_OVL_BITMAPS).
- Offline (scratchpad mx/bm_test.c, both builds): items 25 and bitmaps 12 references before, none to either old table
  after, each at the same field of its new table; GetBitmap's cap 1024 and search end; the items' cap cave; hw_test still
  0 failed.
- In the game (test mod tfovbmp, ovbmp.ps1: 200 pictures of 16x16 in different colours loaded in one frame, then the last
  10 shown as items): bm0 without the engine 127 loaded, 73 refused (handle 0 is the game's); bm1 with it all 200 (handles
  up to 200), the 10 late ones drawn in their own colours; etest bm2 (Engine tab row on); 0 ERROR.
- Review (subagent; its own raw scan of every 4-byte window decoded by capstone, both builds, other sections, data
  pointers, the Squirrel wrappers, save/load): exactly 12 and 25 references, nothing else sized for 128 (every handle check
  compares with the count; 4A7860, the mission reset, flushes all and zeroes it). No bugs. Taken: the new table is freed
  when a move is undone, the log counts the references as the constants do, a guard on the extra writes, the comment on
  running out of slots (flushed slots are reused). Not checked: a limit behind DrawBitmap with far more than 128 pictures
  alive. Re-run: bm_test and hw_test both builds 0 failed, bm3 in the game 200 loaded, 0 ERROR.

### Overlay pictures past 15 a frame (v61; 18 December 2026, still 1.5.0)

Each overlay item has its own texture, drawn into on the GPU through darkHW2DLocal (vtable 0xC8DED8 in 6B1C7F6F). The layer
keeps one batch per texture drawn this frame, 16 in all, the first for the screen: vt+0x130 (0x347170, RVA_HW2D_TARGET)
picks a texture's batch, and with the 16 taken it gives none (current -1, batch pointer NULL), so the drawing is dropped.
The frame function (0x160080) draws the batches into their textures with vt+0x118 (0x3471F0, called at 0x160115 with the
render context [0x19C82D0]; RVA_HW2D_FLUSH_CALL) and empties all 16 at its end (vt+0x120), so a 16th texture drawn in one
frame stays empty for good. A batch is 9 vectors of 0x18 bytes (data, capacity, count +0xC, growth step +0x10 = 40h); ids
at +0x18, count +0xE24.
- First try (run of1): draw the batches at once when the 16 fill up. The early draw raised an access violation (the render
  context isn't usable from script time) and the game then crashed in the Vulkan driver. Not kept.
- Fix: when the 16 fill up, batches 1-15 move to one of 64 engine pages (their vector headers swapped with empty ones, so
  nothing is copied or allocated) and the layer goes on with batch 1. The frame's call of vt+0x118 goes through a cave:
  each page is put into the layer in turn and drawn, its counts emptied and its vectors kept for later frames, then the
  layer's own batches are put back and drawn as before. Pages are drawn only where the game draws. 975 textures a frame;
  past that the log says so once and the rest are dropped as before. Engine tab row "Overlay pictures past 15"
  (FEAT_OVL_FRAME). Both builds have the same code (sigs: 28 of 28).
- Offline (scratchpad mx/hw_test.c: the exe mapped, the patched vt+0x130 run on a fake layer whose vt+0x118 / vt+0x120 are
  the real first bytes followed by a jump to fakes): pages fill in order, the screen's batch untouched, the draw replays
  the pages first then the layer's own, pages emptied with their storage reused next frame, the fallbacks (pages used up,
  a layer not as expected) drop as before; both builds, 0 failed.
- In the game (ovmany of2: 150 items made in one frame): all 150 show, world and HUD fine, the destroyed-and-remade item
  shows its new picture; etest of4 (Engine tab row on); 0 ERROR.
- Review (subagent; own disassembly of both builds): the cap cave, the draw cave, the vector swap and the single caller of
  vt+0x118 check out; nothing holds a batch across a select (canvas push/pop work by texture id). Fixed: (1) a page filled
  in a frame the game resets without drawing (window minimized or its swapchain rebuilt: 0x1600CA; the display reopened:
  0x3415B1) waited for a later frame, but a batch's text is an offset into the layer's string buffer and its bitmaps are
  pointers to cached textures freed after the reset (vt+0x128): drawn later, stale data or a use-after-free in the driver.
  The reset's entry is hooked now (RVA_HW2D_RESET, HookDetour over its first 6 bytes) and empties the pages with the
  layer's batches. (2) The draw cave is reached by a call written over the game's call, so the return address stays in
  the frame function (unwind data for crash reports). (3) A layer not the checked one empties the pages too. Offline test
  now runs the game's own hooked reset on the fake layer (a reset with no draw drops the pages); both builds 0 failed; in
  the game ovmany of5 (150 shown, no crash) and etest of6 (all steps), 0 ERROR.

### 1.9.0: an interface for mods (v74; 19 December 2026)

**Built, checked offline, and run in the game (19 December 2026, runs ui1-ui3; below).** Plan: analysis/ui-for-mods-plan.md (one release, decided by the
user; the art's pictures stay local).
- Template extensions: a mod's `menu/ext/tpl_<name>.lua` / `.rcss` on every page of that template. The game's five
  templates are known to the engine (`TPL_GAME`: tpl_options and tpl_sim are built on tpl_menu). `EmTemplate` puts a
  template's extensions (and the interface library) before its `</head>`; every page on a template with extensions is
  served with `tfe_ext.tpls[page]` (its chain, outermost first) and `tfe_ext.fire` runs the chain's handlers before the
  page's own, whichever body handler calls it (tpl_sim's own `onshow`, or the page's `onload`). `tfe_ext.reset_tpl`
  clears a template's handlers as its scripts run again with each page.
- Menu tabs: `tfengine/tabs.json` (`menu`, `key`, `label`, `page` checked in the mod, `frame`, `after`, `when`) read
  per mod-list change, `tfe_call("tabs.list")`; tfengine.kpf's `ext/tpl_sim.lua` lays them out with the tab bar: the
  game's two first, the mods' by "after". The plates are the Map plate cut from the pause frame (1x and 2x measured: the
  2x art isn't exactly twice the 1x), the bar 773dp at 16:10 over the plain rail beside the bumper plates (x 682-1455),
  538dp at 4:3 (642-1180, the same strip 145 left); 6 plates fit at 16:10, 4 at 4:3, then arrow plates scroll the row.
- Menu entries: `tfengine/menu_entries.json` (`menu` main / extras / pause, one of `page` / `dialog` / `lua`, `after`,
  `when`), `tfe_call("entries.list")`; put in by tfengine.kpf's `ext/main.lua`, `ext/main_extras.lua` and
  `ext/tpl_sim.lua` as the game's own buttons, placed by what the game's buttons open. The engine's Extras link and
  Taffer's Co-op's Co-op button moved onto it.
- The interface library: `menu/lua/tfe_ui.lua` (tab bars with looks, menu entries, helpers), `menu/rcss/tfe_ui.rcss`
  (tab bar, framed box, plate button, popup frame) and `menu/rcss/tfe_art.rcss` (the game's art by name), linked into
  every template. `tools/art_pieces.py` writes tfe_art.rcss and docs/art-names.md from its table and checks every piece
  by a fingerprint (4 x 4 average colours) in tools/art_pieces.json.
- `FEAT_TABS` (the menu route): the Engine tab's "Mods' tabs and buttons" row.
- Added before the first test (user: "we want all of these"; plan section 8):
  - PgUp / PgDn step through the pause menu's tabs, as in Options.
  - `"hide"` entries take one of the game's buttons away (main, extras, pause); each leaves room for one more entry. The
    button gets the class `tfe_hidden` (display none), so entries placed after it still find it.
  - `tfe_ui.look_add(name, sizes)`: mods' own tab bar looks. The library's text-size classes are written `body tfe_tabbar.
    tfe_fNN tfe_tab`, so they win over a look's own size in a mod's stylesheet. The unused `pad` field is gone.
  - The feature check `load(tfe_call("engine.state"))().feat.tabs` in menu-mods.md and ui.md.
  - Options as a second tab host: `"menu": "options"`; tfengine.kpf's `ext/tpl_options.lua` / `.rcss`; the "options"
    look from menu_fg_options (left edge, post, border, right slice, end: 84dp high). The frame picture is drawn centred
    in its 1392 x 1020dp window (RmlUi's image decorator centres a scale-none picture, if I have its default right: the
    picture is 1384 x 1016, 2x 2776 x 2032), so the bar is at 202, 38dp and the 2x rects are 4px right of twice the 1x;
    to check on the first screenshot. A mod's tab page counts as top level for `options.menu` (wrapped
    `options.is_top_level`), so switching tabs from it swaps instead of backing out of Options; the game's Revert (its
    button, Backspace, the gamepad's Y) is off on it (it reverts the game's tab shown last).
  - Translated text: the game's `kexTranslationEx::ReloadLanguages` (0x29560 old build) lists every `.txt` in
    `localization/` and hands each to its one-file loader (0x2A150), which adds a file whose `[!meta] id` is already
    loaded into that language (the provider's `Add`, +0x28; `Load`, +0x20, clears first). The first game run showed a
    mod's file never gets there: a mod's kpf is under `mods/<mod>/` in the file system (the listing only sees the root),
    and the languages are read at start-up before the mods are mounted (kexengine.log: base.kpf 0.1 s, mods 1.5 s). So the
    engine hands the loader each enabled mod's `localization/<language>.txt` itself (`LangAddMods`): at the menus' first
    file, and after every `ReloadLanguages` (wrapped: the menus reloading their documents, a language change). New sigs
    RVA_FN_LANG_GET (the kexTranslationEx static), RVA_FN_LANG_RELOAD, RVA_FN_LANG_FILE; FEAT_LANG, `feat.lang`, the
    Engine tab's "Mods' translated text" row. menu-mods.md section 9.
  - Mods' own templates: the fixed `TPL_GAME` table became rows (`TplRow`): the game's five, then a mod's
    `menu/tpl_<name>.rml` found the first time a page or the menus name it (`TplFind`: its file read from the mods, its
    own `<body template>` naming what it is built on, up to 4 deep), its extensions probed as the game's.
  - Plugins: `api->MenuDeclare(self, json)` (interface 4) with `tabs` and/or `entries`. Tab and entry rows now keep
    their owner's name (a mod or a plugin) instead of a mod-list index; mods' files and plugins' declarations go through
    one reader (`MenuParse`); a declaration marks the lists to be read again. A plugin's tab page is looked for in its
    own mod, then any enabled one.

In the game (test copy, etest + tg; the kit with tfuitest.kpf, a test mod: an Options tab, four more pause tabs, Intro
hidden, an Extras button to a page on its own template):
- Run ui1: the main menu's Co-op entry after Load Game and Intro gone; Extras' "Template test" after Mods and the engine
  link before Back; the test mod's template page ran its template extension (tfe_ext.page tfuitest_tpl) in a popup frame
  (the ninepatch's first time on screen: right); Options' tab bar with Test Tab, PgUp wrapping to it (its page, no Revert)
  and PgDn back. Two faults: the plates were squashed, and Tweaks' tab showed `$tftweaks:statsTab`.
- The plates: the game's rml.rcss sets `* { box-sizing: border-box }`, so a plate's height included its padding (56dp
  for 84, 74 for 118) and the tiled decorator scales its pieces to the box's height. Heights and arrow widths now count
  the padding. Measured against the art at 4K (2 px per dp, the window at x 528): the Options picture is drawn centred
  ((2, 2) dp in, both bumper boxes and the panel agree), so the bar at 202, 38 and the 2x rects were right; after the
  fix (ui2) the strip matches the painted one row for row at both ends.
- The label: see "Translated text" above; ui3 showed "Stats" (log: 9 files from tftweaks).
- ui3: the pause bar full height with its arrow plates; PgDn through Objectives, Map, Stats (the Mission Stats page),
  Test 1, Test 2 (the row scrolled, the left arrow lit), Test 4 (the right arrow greyed), then round to Objectives (the
  row back at the start). 0 ERROR in the engine's log. kexengine.log: 9 "Replacing localization string [!meta]id"
  warnings (each file sets its language's id again, to the same value).
- Not tried: clicking a plate (tg clicks only the window's centre), the gamepad's bumpers, 4:3, a plugin's
  MenuDeclare in the game (offline only).

Subagent review (three reviewers: the engine's C, the menus' Lua and stylesheets, Tweaks' gem builder and co-op). Fixed:
- C: the page's chain line is written in parts (a long key and chain could cut `</script>` off); the chain is followed
  up to 8 templates (4 mods' on two of the game's is 6; it stopped at 5); a plain page the engine can't serve (no handle
  slot) goes back to the game's own; a mod switched off mid-session has its template extensions served empty (RmlUi keeps
  the template's links for the session: no error on every page); tabs' and entries' fields have to be text (`"page": 5`
  counted as no page); `MenuDeclare("{}")` clears a plugin's lists; the old page blocks after v74's, which could no
  longer run, and EmExtended removed (their log line of whose extensions moved into the v74 block).
- Lua: the room for entries is counted from the columns (main_items 956dp of 112dp tiles = 8, sim_left 7) less the game's
  buttons on the page and plus those hidden: 1 on the main menu, 3 in Extras, 1 in the pause menu (was 3 / 4 / 1: more
  squashed every tile); Extras' first / last tile classes set again after entries (main.lua does it on show itself, Extras
  has nothing); `U.place` keeps a chain together (an entry after another mod's entry stayed behind a third one placed
  after the same game button, by mod order; checked in plain Lua for three orders); on a page opened from a mod's Options
  tab, no Revert either; there, and on key bindings / video mode, the tab they came from can still be clicked
  (`current_live`, `tfe_tab.tfe_cur.tfe_live`); a bar's id kept to letters, digits and `_` (it goes into onclick); entry
  element ids encode other characters (my-mod and my_mod were one).
- Offline test 29/29 (new: a field not text, `{}` clearing, a long page key's chain line).
- Left: indices from the mod list can name another mod for one call if cam_mod.ini is rewritten mid-call (harmless);
  a game page whose body the engine can't read gets no template handlers (logged).

Pages of buttons (user: "we want to allow a large number of buttons for all screens", then "arrows at the left/right so
they can scroll that way"): entries no longer get dropped. Page 1 is the game's column (main menu / Extras 8 tiles, the
pause menu its 6 painted slots, checked on a screenshot: a 7th button had no plate), filled by `"place": "first"`
entries, then the others, placed by `after`; the rest go on more pages in mod-list order (an entry after another of
them stays with it). `.tfe_offpage` hides the other pages' buttons; `tfe_pagearrow` left / right beside the column (the
game's arrow sprites, greyed at the ends) and `tfe_pagenum` under it, placed from the columns' own measurements; keys
through a document keydown listener (Left / Right; the bumpers too in the main menu and Extras, where they do nothing
else); the end tiles (first / last) set on each page and again on show, after the game's own on_show. C: the entries'
`place` field ("first" or nothing) in entries.list. Checked in plain Lua against a fake RmlUi document: main menu with
Co-op (place first) and 11 more, Intro hidden: page 1 Continue .. Quit with Co-op and one more (8), page 2 eight, page 3
two; Right / bumper / Left turn them, focus moves to each page's first button, the arrows grey at the ends. Not seen
in the game yet. Co-op's entry has `"place": "first"`.

In the game (runs pg1, pg2; the test mod with 10 main, 6 Extras and 3 pause entries, Intro hidden): main menu page 1
Continue .. Quit with Co-op and Main 1, "1 / 3", Right to Main 2-9, Main 10, Left back; Extras Vault .. Back, page 2;
pause menu the game's six, page 2 Pause 1-3 in the painted slots. Fixed from pg1: Right also moved the focus to the
Campaign button (the menu's own spatial nav): handled keys now stop the event; Esc on a later page did nothing (the
button it presses, Back / Continue, is on page 1, hidden): Esc (or the gamepad's B) there goes back to page 1, a
second Esc works as before; the engine's own Extras link has `"place": "first"` (the test mod, listed first, had
pushed it to page 2). pg2: all three right; Esc twice on the pause menu's page 2 = page 1, then back in the game. 0
ERROR. Not tried: the gamepad (bumpers, B), clicking the arrows.

### 1.10.0: "ready" for page extensions (v75; 19 December 2026; branch page-ready)

A page extension couldn't reach a page's data-bound rows: the objectives (Taffer's Tweaks' Difficulty Notes needs them)
are `data-for` rows made by Rml::Context::Update after the page's onload / onshow, and on the briefing made again once
the chosen difficulty's objectives are in. A timer from the page side (an RCSS animation's end) was rejected as a hack
(user: "add a proper 'the page has built its data' event for page extensions").
- `tfe_ext.on("ready", fn)`: the helper, on a load / show of a page that has "ready" handlers (its own or its
  templates'), adds one listener for the custom event `tfe_ready` to the document and asks with
  `tfe_call("engine.ready")`. Each `tfe_ready` runs the page's "ready" handlers (templates first, as for load / show).
- C: a wrap of Rml::Context::Update (0x828AB0 old / 0x829F20) sends `tfe_ready` to every open document (the context's
  root element's DOM children) after the first update that began after an ask, and after every update in which a data
  view changed (a wrap of Rml::DataViews::Update, 0x9025C0, which returns that; its other caller, outside an update,
  counts at the next one's end). The send is Rml::EventDispatcher::DispatchEvent (0x88D040; found through the
  kex-joystick event's sender 0x1E2D40) with an empty Dictionary (three null pointers) and the spec the listener made
  (Rml's event table 0x19D4168: 0x30-byte specs, u16 id, String type +8, interruptible +28h, bubbles +29h, default
  action +2Ch; custom types are added by name when a listener asks for one). Offsets read from the game's code:
  Context root +E0h, Element children +18h, non-DOM children +30h. Under __try: an exception turns it off (logged).
- Sigs 52 -> 59 (RVA_RML_CTX_UPDATE, RVA_RML_VIEWS_UPDATE, RVA_RML_DISPATCH, RVA_RML_EVSPECS, OFF_CTX_ROOT, OFF_ELEM_KIDS,
  OFF_ELEM_NONDOM). FEAT_READY. The log says "page extensions: "ready" on" and, once, the first send.
- In the game (19 December 2026, Taffer's Tweaks' Difficulty Notes): New Game at Expert, Bafford's briefing: "ready"
  came at the load (3 rows: the Normal set-up's) and again when the Expert objectives were in (5 rows + the data-for
  template element, empty), and the notes landed: "(Expert)" on the loot and no-kill objectives, "(Hard, Expert)" on the
  way out. File 6 pause menu at Normal: no notes (none gated), Stats tab fine, no Lua errors.
- Found on the way: a `$token` in text set from a script is translated only when it's a text node of its own
  (`<span>$expert</span>` works, `($expert)` doesn't); `data-for` leaves its template as a hidden empty element of the
  row's tag (count rows by their content).
- Subagent review (read the code, disassembled the game; confirmed the DispatchEvent arguments against the game's own call
  0x1E369B, the spec layout, the empty Dictionary 0x82A5C5, and that DataViews::Update's other caller is
  Context::LoadDocument 0x82A500, which updates a new page's views). Fixed: Context::Update has 14 callers and frees
  unloaded documents at its end, so a handler opening a page could run a nested update mid-send: nested updates (inside
  another, or inside a send) never send, their changes wait for the context's outer update, and each document is checked
  still open before its send; several contexts update per frame (0x8EEFD4 updates two): an ask is a count and each
  context (table of 8) serves each ask and each LoadDocument data pass once, a view change counts for the context whose
  update it was in; docs said "the page's data" where any data model's change counts (corrected, with "don't add
  data-bound elements from a ready handler"), and the engine logs once after 300 updates in a row with changes; FEAT_READY
  on the settings page's Engine tab ("Page extensions: rows ready"); the type copy 8-byte aligned; an emptied handler list
  doesn't count. Left: a template page's listener keeps the page name from its first show (fire_tpl picks the top page;
  older code, unchanged).

### 1.10.0: plugins in co-op, the plugin list (19 December 2026; branch plugin-sharing, merged into 1.10.0 with "ready")

Plan: Taffer's Co-op's analysis/plugin-sharing.md (the user chose it: plugins may come from a host in a game with a Steam
friend; downloaded copies stay and are switched on and off like mods). The engine's side:

- The plugin list (tfe_plugins.c): every copy of every plugin, installed (`tfengine\plugins`) and downloaded
  (`tfengine\plugins_downloaded\<first 16 hex digits of the SHA-256>\<name>.dll`, listed in `downloaded.txt` as
  sha / name / on|off|remove / bytes / from). One copy of a name runs at most: the installed one before a downloaded one
  when both are on. The player's switches: `pluginsOff=<names>` in tfengine.txt for installed ones, downloaded.txt for
  the others; "remove" deletes the copy at the next start, before anything could load it.
- For one start only (`tfengine\plugins_once.txt`, `api->PluginNextStart`): "on <name> installed|<sha256>" or
  "off <name>"; read and deleted at start-up, ignored when older than 30 minutes. That is how co-op runs a host's set for
  the restart without touching the player's own settings, so nothing needs putting back after a leave, a quit or a crash.
- SHA-256 written out in C (FIPS 180-4; no CryptoAPI provider DLL to load at start-up). Every copy is hashed in
  PluginsLoadAll (no loader lock there); a downloaded copy loads only while its hash is the accepted one.
- Interface 5: SetCoop (TFE_COOP_MATCH default / TFE_COOP_LOCAL), PluginCount / PluginGet (TfePluginInfo), PluginAdd
  (checks the SHA-256, moves the file in, switched off), PluginNextStart, Provide / Find (interfaces between plugins).
- The settings page's Plugins tab: one row per copy, On / Off (and Remove for a downloaded copy), from the next start
  (`tfe_call("engine.plugin", "set", row, value)`); the help line says whether it runs now and why not, where a
  downloaded copy came from and its SHA-256's start. engine.state's plugins list has src, setting, from, why, once,
  coop, sha.
- Test only: `TFE_TEST_SKIP=<names>` leaves plugins out of a start (two copies of the game share one plugins folder in
  co-op tests); a next-start choice still counts.
- Offline test (scratchpad, not in the repository): a host exe importing this dxgi.dll in a fake game folder, a probe
  plugin under three names, `USERPROFILE` pointed at a fake Saved Games: 18 of 18 checks (pluginsOff, PluginAdd moves
  the file and refuses a wrong hash, next-start choices load once then expire, a changed downloaded copy is refused,
  Remove deletes at start, a stale once file is ignored, Provide / Find, TFE_TEST_SKIP). The SHA-256 matched Python's
  hashlib on 7 files (0, 3, 56, 64 bytes and three DLLs). Not run in the game yet.
- Review fixes: PluginGet says when a downloaded copy is marked Remove or damaged (`removing`, `damaged`); PluginAdd
  replaces a damaged copy's file (1) and takes a Remove back (2); an installed DLL whose name isn't a plugin name
  (letters, digits, _ - .) isn't loaded (co-op compares by name); pluginsOff is read as long as it is written; the
  Plugins tab's "Not changed" line clears when the focus moves. Offline run now 20 of 20 (the repaired copy loads).
- In the game (19 December 2026, test copy): co-op's plugin runs passed (co-op devlog 0.23.0): a downloaded copy and an
  installed one each ran "for this start only". The Plugins tab (etest + keys, a seeded downloaded copy from "Player Two"):
  first drawn with the "Downloaded" heading above every row after the first downloaded one in name order (Taffer's Co-op
  landed under it); now the installed ones, then the heading and the downloaded ones. Off -> Remove -> On wrote
  downloaded.txt; On switched the installed copy of the same name off (pluginsOff=coop_ping); the help line names the
  player, the SHA-256's start and why it isn't running.
- tools/etest.ps1: `-Kpf` deleted the test copy's own tfengine.kpf for good (cleanup removed the copy and had no original
  to put back); it is now kept and restored like a test mod.

### 1.11.0: more events (v77; 19 December 2026; branch more-events)

User: "add all of the events you listed" (after 1.10.0's "ready"): page hide / close, settings changed for pages,
mission start / end / load for scripts, the shop's buys and sells, objective changes, language changed, keys and gamepad
buttons for pages.
- Page events (the helper, rewritten as one Lua file round-tripped into EM_HELPER): `hide` / `close` are Rml's own hide
  and unload events on the document; `input` a capture-phase keydown listener mapping Rml key identifiers (looked up in
  rmlui.key_identifier, a missing name left out) to actions, a handler's `true` stops the event; `buy` / `sell` a wrap of
  thief.loadout_move_merchandise (shop.buy / shop.sell call it with +1 / -1 and it returns success), on the shop page's
  handlers; `setting` / `language` custom events tfe_setting / tfe_language sent by RmlUpdateWrap like tfe_ready (each
  context once per change; the keys from tfe_call("engine.changed", seq), a ring of 32). Handlers get extra arguments;
  listeners are added at a page's load for the events it has handlers for.
- Script messages to the player: ScriptMsg (PostMessage2 vt+0xD8 as TfAction, or SendMessage2 vt+0xD0 with a reply
  cMultiParm, as Squirrel's SendMessage thunk 0x2C7870 calls it). TfMission start / load from MissionTick (after
  each sim frame since test 1, below: player object set, sim time > 0; "load" when RVA_FN_LOADSAVE returned success since,
  "start" when the player object was unset or sim time went back); TfMission end from the loop manager's ChangeMode slot
  (vt+0x40, kind 2 with EndMission's mode description), sent so the handlers run before the mission stops; reason 1 won
  (MISSION_COMPLETE), 2 died (player mode 7), 3 restart / load (end action 0x12), 0 other. Co-op patches EndMission's
  entry for its death gate, so the engine stays off it. TfObjective from the quest data's local Set / Create (vt+0xA8 /
  +0xA0; co-op swaps the forwarders at +0x20 / +0x18 and checks they point into the exe, so those stay untouched), only
  while a mission runs. TfSetting from MsSet. TfShop at "start": the helper's shop record (engine.shop_move; reset at a
  briefing's load).
- Sigs 59 -> 66 (67 after test 1) (loop IID, EndMission's mode description, the end action, LoadSave, sim time, player mode + offset;
  all found in 6B1C7F6F). FEAT_MISSION, FEAT_OBJECTIVES, Engine tab rows.
- Test 1 in the game (New Game, Bafford): every page event came (load / show / hide / close, input with action names,
  buy x2 / sell, language) and TfMission end 0 reached the script. Two faults: TfMission start (and TfShop) came only when
  the pause menu opened, because Context::Update doesn't run in play; posted then, they were still queued when the
  mission ended. Fixed: MissionTick runs after the sim-time loop client's frame message (0x1AC9C0, msg 0x40: each sim
  frame, only while a mission runs; sig 67, RVA_FN_SIMTIME_MSG), Context::Update only installs the late slots. And the
  sale was recorded as object 1411 (the bought item) against the purchase's 754 (the shop's ware): the helper now asks
  tfe_call("engine.archetype", objid) before the game's call (selling the last one removes the item) and records the
  archetype; buy / sell handlers get it after the objid. "language" also comes once at the start (the game's own reload).
- Test 2 (New Game with a buy x2 / sell x1 and a scripted death; File 6 load and Restart): start, TfShop -127 (Broadhead)
  x1, TfObjective 1 / 0, TfSetting, end 2; load, end 3, start after the restart; the page "setting" on the main menu (set
  from "ready": a change in the page's own "load" handler comes before its listener). One fault: a saved game loaded from
  the main menu passed the end hook (player object made, kind 2 with the same description) and sent "end 0" before its
  "load". Fixed: "end" only while a mission was told "start" / "load" (g_misPlayer set).
- Review (subagent, after test 2) and fixes:
  - "end" could come back into itself: a handler that ends the mission again reached LoopModeWrap with g_misPlayer still
    set. MissionEnd clears it before sending.
  - TfObjective was posted at once: a goal done in the moment the mission ends was still queued at "end" and lost.
    Changes now wait in a queue of 32 (a full queue posts at once), posted after the sim frame, or sent before "end".
  - A load that doesn't pass EndMission (quick load, co-op's own LoadSave call) left the mission "running", so the
    saved game's restored goal values came as TfObjective. LoadSaveWrap ends a running mission first ("end" 3).
  - The shop record was reset at the briefing's load, but the helper only reaches pages a mod extends, and Taffer's
    Engine doesn't extend pre_goals: with no other mod, two New Games added up. Reset at the main menu's load (tfengine
    extends main); a mission's start empties it anyway.
  - The shop wrap counted a 0 result as success (Lua) and returned only the first value: now nil / false / 0 are a
    failure and every value is passed back. tfe_ext.docs[page] is cleared at the page's unload (buy / sell handlers
    never get a closed shop page).
  - A context first seen after a setting or language change got "setting" / "language" for it: a new context now
    starts at the current counts (this may also have been the "language" seen at the start in test 1).
  - The quest slots are hooked only with the mission events on (else "TfObjective on" was shown and nothing came).
    ScriptMsg checks its addresses. engine.archetype gives nil when there is none. EngineSigFeature names the v74-v77
    sigs. Docs: the input limit on pages with a body key handler, buy / sell after the last one sold, TfSetting's
    sources, TfShop after a restart / load, comments.
  - Checked, not a fault: reason 3 can't be stale. RVA_END_NEXT is the metagame's state (0x436DB0): its case 0x12
    sets 3 at once, so a later quit doesn't read 0x12.
  - Open: a quick load during a mission (F9 loads the player's own quick save, so the tests don't use it; it goes
    through LoadSave like the pause menu's Load), and co-op's client, whose shop run starts a mission for a moment
    before loading the host's save (that run gets "start" and the TfShop record; the real mission then gets "load").
- Tests 3 and 4 after the review fixes. Test 3 passed: a failed buy (910 gold, 300 in hand) sent no "buy" and wasn't
  recorded; a buy, End Game, New Game and a buy gave TfShop Broadhead x1 (reset at the main menu); a script setting
  every goal done gave the 7 TfObjective at once, then "end" 1. Test 4 failed: File 6 loaded again from the pause menu
  gave "end" 3, then the saved game's restored goals as 15 TfObjective, a second "end" 0, and "start" for the loaded
  mission. Two guarded patches on the old checks (ended until sim time went back or a load; then until the database
  reset) left it the same: the mission's start, load and end were guessed from the player object, sim time going back,
  LoadSave's return and an "ended" flag, and LoadSave only starts a load (the ended mission's frames came after it).
- Rewritten as one state (user: "is that a clean root fix? looks like a patch"), driven by the game's own steps:
  idle -> running at the first sim frame with a player ("start", or "load" when LoadSave was asked since); running ->
  ended at EndMission's ChangeMode, or when LoadSave is asked during the mission ("end" 3); any -> idle at the database
  reset (the sim-time client's message 0x80000, data low byte 0). The ended mission's last frames, its ChangeMode and the
  saved game's restored goals count for nothing until the reset. The sim time and player object only gate the first
  frame. A log line per state change (12) and per database message (16).
- Test 5 passed: File 6 from the main menu (load, steps), from the pause menu ("end" 3 from LoadSave: the pause menu's
  Load never passes EndMission, then the reset, then "load", no TfObjective in between), Restart ("end" 3 from
  EndMission, reset, "start"), End Game ("end" 0) and New Game ("start"). Database messages seen: 0 (reset, twice per
  load), 3 at the first menu, then for a load 00040201 / 00040204, 00020001 / 00020004, 00011901 / 00011904, 4.
