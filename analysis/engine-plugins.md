# Taffer's Engine as a base for other mods: research (16 December 2026)

Goal (user): our mods moddable and compatible, both ways - other modders can write native plugins on our engine
instead of shipping their own dxgi.dll (only one can be in the game folder), and kpf mods (ours and others') can
change menu pages without replacing each other's files. Static research only (headless Ghidra, old build 6B10AA78;
every RVA below needs a sigs.txt entry and make_sigs.py for the current build). Scratch decompiles in that day's
scratchpad (menu/*.c).

## Status (18 December 2026)

- Built: the plugin loader and interface (design 2, engine 1.1.0, tfe_api.h / tfe_plugins.c), with Taffer's Co-op as
  tfcoop.dll (design 3); menu files from every enabled mod, every mod's modscript.lua, and page extensions (design 4,
  engine 1.2.0, without the Lua bridge: the extension helper is plain Lua), with Taffer's Co-op's pages moved into
  tfcoop.kpf (no more <game>\local). Docs: docs/plugins.md, docs/menu-mods.md.
- Still open: the Lua bridge (finding 1, 5: a `tfe` table of C functions; would replace the settings page's state.lua),
  LoadFile for SVG pictures (finding 8), the data-driven shop (design 5), the Workshop mount name (finding 7).

## Findings

### 1. The menu Lua can get functions from the DLL
- The menus' `kex.*` functions are registered in `kexRmlContainer::OnInit` (0x1DDC60) through the RmlUi binder
  `kexRmlImpl` (static instance from 0x1DA870; vtable 0xC6B088): vt+0x20 registers an event name (`ev_menu` ...,
  std::function<void(Rml::Event&)>), vt+0x28 (0x1DA160) registers a Lua function: (binder, table name, function
  name, std::function<int(lua_State*)>).
- 0x1DA160 shows the Lua side: the global `lua_State*` is at 0xF74A358 (one state for all menu pages). It runs the
  Lua 5.4 C API, statically linked: 0xAB5220 (get the global table field), 0xAB54F0 (set field by name on a stack
  slot: auxsetstr), 0xAB4890 lua_settop, 0xAB5610 (set table), 0xAC51C0 (push string), 0xAB4770 lua_checkstack,
  0xAB6100 lua_newuserdatauv, 0xAB2840 luaL_newmetatable, 0xAB59D0 lua_setmetatable.
- 0x1D9200 pushes a C function inline: TValue {function pointer, tag 0x16 = LUA_VLCF light C function} at L->top
  (L+0x10), then top += 0x10, after lua_checkstack. So the DLL can build a global table `tfe` of light C functions
  (`int fn(lua_State *L)`), on the game thread once the state exists (the menu hook's first file is a safe point).
- (Second pass, finding 5: the C API is inlined; the bridge works on the stack layout with a few real functions.)
- What it gives: `tfe.get(key)` / `tfe.set(key, value)` (the settings page without state.lua / tfe_set), quest
  variables in the menus (the game's Lua has none: Taffer's Economy's shop lines had to be fake items), the shop
  page's data straight from the engine (no tagging in row strings), and `tfe.extend` (below).

### 2. The file hook can serve files that aren't on disk
- kexShock2RmlFileInterface vtable 0xC6ED38: +0x00 dtor 0x354C0, +0x08 Open 0x1EE1A0, +0x10 Close 0x333B0,
  +0x18 Read 0x33420, +0x20 Seek 0x33480, +0x28 Tell 0x334E0, +0x30 Length 0x334F0, +0x38 LoadFile 0x1EE7C0.
- A handle is 0x20 bytes from the game's allocator: +0 data pointer, +8 a refcounted owner (the engine file object;
  may be NULL), +0x10 position, +0x18 size. Read copies from data+pos and advances; Seek/Tell/Length use +0x10/+0x18;
  Close releases the owner if any, then frees the handle (0x12C0E0, the game's free).
- So the engine can hand out its own handles (its own memory) if it also takes Close/Read/Seek/Tell/Length and
  recognises its handles (a set of live pointers), passing the rest to the originals. Uses: generated pages and
  scripts (state.lua and the <game>\tfengine folder go away), and adding a script to any game page by serving that
  page with one extra <script> line instead of shipping a copy of it.
- LoadFile (+0x38) reads through the file system directly, not through Open; find out what calls it (RmlUi loads
  documents, templates, rcss and Lua through Open - the v50 log shows .rml/.rcss/.lua served) and hook it the same way.

### 3. When plugins can load
- dxgi.dll is a static import of the exe, so DllMain runs under the loader lock before the exe's CRT start: no
  LoadLibrary of plugins there. The usual loader method: in DllMain, patch the exe's entry point (PE
  AddressOfEntryPoint) to jump to our stub, which loads the plugins (no loader lock, imports resolved, no game code
  run yet - what co-op's early patches need) and then jumps to the real entry.
- A second, late point for plugins that need the game up: the menu hook's first file (the console, the Lua state and
  the menus exist; v52 registers tfe_set there).

### 4. Things in the engine today that a plugin interface replaces
- Two hooks on one site are chained by hand (co-op's RmlOpenWrap, then the engine's EmOpenWrap). EntryDetour and
  CoreWrap allow one taker per site. A plugin interface needs one chain per hooked function, owned by the engine.
- One address table for engine and co-op (tfc_sigs.c / sigs.txt): split so each plugin brings its own patterns
  and the engine resolves them (SigResolve already works per entry).
- Settings: one flat tfengine.txt; give each plugin a section and a way to show settings on the settings page.

### 5. Lua internals (second pass, same day)
- Lua 5.4 is linked in full, without io/os: the base library's table (luaL_Reg) is at 0xDA5F80 (assert 0xACAC60,
  dofile 0xACAAD0, load 0xACA6E0, pcall 0xACAEA0, select 0xACAD00, tostring 0xACB100, type 0xAC9E60 ...; "Lua 5.4",
  "bad argument #", "%s expected, got %s", require, coroutine present). Ghidra's function bounds there are off
  (it merged some), and the C API is INLINED into the library: there is no standalone lua_gettop/lua_tolstring to
  call. What is a real function: 0xAC51C0 luaS_new(L, s) (returns a TString), 0xAB5220 / 0xAB54F0 get/set a field
  by name (as the registrar uses them), 0xAB5610 set table, 0xAB4890 lua_settop, 0xAB4770 lua_checkstack,
  0xAC47F0 luaC_step, 0xAB2590 luaL_argerror, 0xAB2720 luaL_typeerror, 0xABE580 (new table), 0xAB6100 new userdata.
- Layout (matches Lua 5.4.0-5.4.6, seen in the decompiles): L+0x10 top (StackValue = 16 bytes: 8 value, 1 tag),
  L+0x18 global_State (G+0x18 GCdebt: luaC_step when > 0; G+0x50 the nil value index2value returns), L+0x20 ci
  (ci+0 func: the arguments are func+1 .. top-1). Tags: 0x00 nil, 0x01 false, 0x11 true, 0x03 integer, 0x13 float,
  0x04 short string, 0x14 long string, 0x16 light C function; a collectable value's tag has 0x40. TString: +0x0B
  short length (0xFF: long, length at +0x10), the text at +0x18.
- So a bridge is small: one or a few light C functions (int fn(lua_State*)) that read string / integer arguments from
  the stack, and push a string (luaS_new, then {ts, ts->tt | 0x40} at top, top += 16, luaC_step if GCdebt > 0) or
  an integer / boolean / nil. Strings in, strings out; the Lua side turns returned text into tables with load()
  (base library). Registration as 0x1DA160 does it: get the global table field "tfe" (create it if missing), push the
  name, push the light function, set table, settop. On the game thread; the menu Lua state lives for the session
  (written only by the RmlUi Lua plugin's start-up and shut-down: 0xAE3080, 0xAE9E80, 0xAEA210), so once is enough.
- The other direction (Lua to the engine) already works: kex.execute("command args") (v52's tfe_set).

### 6. Menu files from every mod, and page extensions (no new RE needed)
- A mod that is off isn't mounted (run m2), so the route can simply try `mods/<name>/menu/<path>` for each mod in the
  mods folder: an off mod answers "not found". Precedence when two mods have the same file: mod_path order (read from
  cam_mod.ini; read again when its time stamp changes - Extras > Mods writes it). Cache misses per mod and path,
  cleared on a change.
- Page extensions without copies of pages: when RmlUi opens a game page, the engine reads the original (Open + Read)
  and serves a changed copy from memory (finding 2): one `<script src="/mods/<mod>/menu/ext/<page>.lua">` per enabled
  mod that has one, in mod order, plus a call in the body's onload / onshow to `tfe.fire(page, event, document)`.
  Paths starting with mods/ go straight to the engine's file system (only menu/ paths are ours), so no copy is needed.
  An injected helper (tfe_ext.lua, served from memory) gives `tfe.on(page, event, fn)`.
- This would let Taffer's Co-op drop <game>\local and its replacement modscript.lua (which hides every fan mission's
  and other mod's modscript.lua): its main-menu button and shop hooks become menu/ext/main.lua and ext/pre_shop.lua.
  Taffer's Engine's own pages would become extensions too (the shop boxes and ribbon on top of the game's page,
  instead of a copy of pre_shop.rml; the Extras link likewise), so a game update to those pages isn't hidden.

### 7. Third pass: entry point, mod names, other menu mods, Squirrel
- Exe entry (PE AddressOfEntryPoint, current build) 0xB60A04: `sub rsp,28h; call <security cookie init>; add rsp,28h;
  jmp <__scrt_common_main_seh>` (48 83 EC 28 E8 .. 48 83 C4 28 E9 ..). The plugin loader rewrites that last jmp (5
  bytes, entry+0x0D) to its stub, which loads <game>\plugins\*.dll (each plugin's early hook: no game code has run)
  and then jumps to the original target. Done from DllMain, before the exe's entry runs.
- Mods are mounted as `kpf:/mods/<file>` (exe strings `kpf:/mods/%s`, `mod_add "kpf:/mods/..."`; a leading `*` in
  mod_add/remove strings); the engine's file system drops `kpf:/` (run m1: mods/tfengine/... found). Campaigns are
  `kpf:/fms/...` / `campaign://kpf:/fms/`, Workshop campaigns `workshop:<id>`. How a SUBSCRIBED Workshop MOD is named
  in mod_path / the file system is still open (needs one subscribed mod in a test run).
- No installed kpf except base.kpf and tfengine.kpf has menu/ files (scanned 2026-12-16): today nothing else
  competes for menu pages; fan missions can (their root, see the campaign check notes), and co-op's local\.
- Squirrel: the script API's constants are static tables in .data (name, value pairs: KEY_*, kListenProp*,
  ePlayerMode ...); the function bindings are template-built (no flat name/function table found). Adding Squirrel
  functions from a plugin is a separate, larger RE job, and not needed at first: scripts already reach the DLL through
  Debug.Command -> Dark console commands (CoreAddDarkCmds), and the DLL reaches scripts through quest variables.
  Corrected (v72, 18 December 2026): there is a flat table. The services are {name, methods} entries in .data, each methods
  table {name, SQFUNCTION}; only the wrappers are template-made, and one function registers a service. The engine adds
  TfEngine that way (docs/devlog.md, "The Squirrel bridge").

## Design sketch (to agree with the user)

1. The engine in its own repo (taffer-thief-engine), engine-only dxgi.dll (no network code), engine sigs only, own
   log name and version (1.0.0).
2. Plugin loader: `<game>\plugins\*.dll`, entry-point hook for early load; each plugin exports
   `TfePluginLoad(const TfeApi *api, unsigned apiVersion)`. TfeApi: a C struct with size + version, only ever added to.
   Contents: log; addresses by name + registering own patterns; WriteCode / detour / wrap with per-site chains;
   services (quest, object); Dark and Kex console commands; settings per plugin; events (per frame, mission
   start/end, menu file opened, shop list built); the Lua table (register `tfe.<plugin>.*` functions).
3. Co-op becomes tfcoop.dll on that interface (the proof the interface is complete).
4. Menu pages for every kpf mod: the route serves `mods/<name>/menu/...` for each enabled mod in mod_path order
   (read cam_mod.ini's mod_path at start-up, or find the engine's mounted list). Whole-file copies collide, so also
   `tfe.extend(page, fn)`: a mod ships `menu/ext/<page>.lua`; the engine adds those scripts to the page it serves
   (finding 2) and calls each mod's function on load/show, in mod order.
5. Data-driven shop: mods declare item families/places and info boxes (a json in their kpf, read by the engine)
   instead of the fixed lists (SS_ITEMS, ST_INFO).
6. Docs for modders: the interface, an example plugin, the extension points; the README's trust note (plugins are
   code; co-op's downloads never carry DLLs).

### 8. The two open points, settled statically
- Who uses which file slot: RmlUi keeps the interfaces in globals set by the binder's init (kexRmlImpl vt+8,
  0x1D9970): 0xF745268 the file interface, 0xF745260 render, 0xF745240 system. Readers of the file interface:
  documents (0x88C880, "Unable to open file %s."), templates (0x8710E0), fonts (0x8FDC20, "Failed to load font face"),
  the Lua plugin's own loader (0xAE4B40, "LoadFile: Unable to open file") and stream helpers (0x88CB80..0x88CC50) all go
  through Open (+0x08) and then Read/Seek/Tell/Length; LoadFile (+0x38) is called only by the SVG plugin (0x8F7A40,
  "Could not load SVG file"). So the Open hook already covers pages, styles, scripts, templates and fonts; +0x38
  needs the same treatment only for SVG pictures. Pictures (PNG/DDS) go through the render interface's LoadTexture,
  which reads the engine file system itself: a mod names its own with /mods/<name>/... (as tfe_ribbon.png does).
- The same init creates the menu Lua state: lua_newstate 0xAB6EB0 (allocator 0xAB4420), luaL_openlibs-like 0xAB6340,
  kept at binder+0x78 as well as the global 0xF74A358; 0xAE3080 (the RmlUi Lua plugin's Initialise) is called with it.
- Workshop mods: the mod list's entries (0x28-byte records at 0x14B3B68, count 0x14B3B74, path at +0x10) are
  `kpf:/mods/<name>` or `workshop:<id>` (the mount loop 0x4A4300). A workshop entry is resolved through the social
  content manager (vt+0x10: item id -> install path) and mounted by 0x4A40A0, which takes the path's last part (the
  item's folder) under a 4-letter prefix + "/" - "mods/" (the campaign twin 0x4A3BE0 builds "fms/"). So a Workshop
  mod's files should be at mods/<workshop id>/...; the route turns `workshop:<id>` into that. One log line in a
  test with a subscribed mod would confirm it.

## Open questions
- Plugins folder name and whether to also look in each enabled mod's folder (a DLL can't load from inside a kpf).
- Whether the menu Lua state survives kex.reload_all_documents / a campaign change (re-register `tfe` after?).
- The game update risk for the Lua API addresses (they're library code: patterns should hold well).
