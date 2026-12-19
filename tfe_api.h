// tfe_api.h: the plugin interface of Taffer's Engine (dxgi.dll), version 5.
//
// A plugin is a 64-bit DLL in <game>\tfengine\plugins\ that exports
//
//     TFE_PLUGIN_EXPORT int TfePluginLoad(const TfeApi *api, TfePlugin *self);
//
// The engine calls it once on the game's main thread, after every DLL the game imports has loaded and before any of
// the game's own code has run: the game's entry point waits until every plugin has returned. That is the place for
// patches that must be in before the game starts. Plugins load in file name order. A DLL in that folder without the
// export is skipped without being loaded (its export table is read from the file first).
//
// Rules
//  - Versions: the interface only grows. A plugin built with this header works with any engine whose api->version is
//    at least TFE_API_VERSION; check it first and return 0 when it is older, having changed nothing. Read a field
//    added later only when api->size reaches it (TFE_API_HAS(api, field)).
//  - self: pass it back to every function that takes it. Log lines, code changes, commands and settings are kept
//    under the plugin's name (its DLL's file name without .dll).
//  - Return 1 from TfePluginLoad when the plugin is in, 0 when it chose to stay out. The DLL stays loaded either way.
//  - Threads: TfePluginLoad and events run on the game's main thread. Start threads of your own on TFE_EV_LOADED. The code functions may be called from any thread
//    (each write pauses the game's other threads first, except during TfePluginLoad, when none runs game code).
//    Game functions and data (services, quest values, commands) are for the main thread, and not before
//    TFE_EV_MENUS: during TfePluginLoad the game hasn't set itself up yet.
//  - Code changes: two plugins changing the same bytes would break each other, so the engine keeps a record of what
//    each one changed and refuses a write into bytes another plugin (or the engine) changed, with a log line naming
//    it. Detour, Wrap and HookSlot are the shared ways in: any number of plugins can hook the same function or
//    pointer, each calling the next.
//  - A plugin is native code with every right the game has. Taffer's Co-op sends one from a host only to a player who
//    turned that on, in a game with a Steam friend, and who said yes to that file (version 5; see PluginAdd).
//
// Example (examples/hello/hello.c in the engine's repository is a complete one):
//     static const TfeApi *api; static TfePlugin *me;
//     TFE_PLUGIN_EXPORT int TfePluginLoad(const TfeApi *a, TfePlugin *self)
//     {
//         if (a->version < TFE_API_VERSION) return 0;
//         api = a; me = self;
//         api->SetInfo(me, "Hello", "1.0.0");
//         api->Log(me, __FILE__, __LINE__, "hello from %s", api->gameDir);
//         return 1;
//     }
#ifndef TFE_API_H
#define TFE_API_H

#include <stddef.h>

#define TFE_API_VERSION 5   // 2: LuaFunction; 3: SettingsDeclare, TFE_EV_SETTING; 4: MenuDeclare; 5: SetCoop, the plugin list,
                            // downloaded plugins, the next start's plugins, Provide / Find

#ifdef __cplusplus
extern "C" {
#endif

typedef struct TfePlugin TfePlugin;   // the engine's record of one plugin; only ever passed back

// --- game addresses by byte pattern -----------------------------------------------------------------------------------
// make_sigs.py (sigs/ in the engine's repository) turns a list of patterns into a header of SigDef entries, checked
// against one game build. kind 0: code, address = match + off. kind 1: data, address = match + end + disp32 at
// match + dispOff (+ addend). kind 2: an image-base-relative read, address = disp32 at match + dispOff (+ addend).
// kind 3: a structure offset, the signed disp8 / disp32 / imm32 at match + dispOff (end = its size, 1 or 4). pat2: a
// second reference that has to agree. at / at2 / hint: where the patterns start and the result, in the checked build.
#ifndef SIGDEF_DEFINED
#define SIGDEF_DEFINED
typedef struct { const char *name; unsigned char mod, kind; int off; const char *pat;
                 int dispOff, end, addend; const char *pat2; int dispOff2, end2; unsigned at, at2, hint; } SigDef;
#endif
// One table for SigResolve: its entries, where the results go (rva[i], 0 when not found), and how a missing entry is
// logged: missPre / missPost frame the line (NULL: nothing), counts says whether it goes into SigResolve's result
// (NULL: every one counts).
typedef struct TfeSigTable {
    const char *what;   // the table's name in the log
    const SigDef *defs; int count; unsigned *rva;
    const char *(*missPre)(const char *name); const char *(*missPost)(const char *name); int (*counts)(const char *name);
} TfeSigTable;

// --- console commands ---------------------------------------------------------------------------------------------------
// Dark's console (scripts reach it with Debug.Command): name, type (0 = no argument, 5 = one string argument),
// function (void fn(void) or void fn(const char *arg)), help text, flags (use 0xFFFFFFFF: the game ANDs them with a mask).
typedef struct { const char *name; int type; int pad; void *fn; const char *help; unsigned long long flags; } TfeDarkCmd;
// The Kex console (the ~ console, kex.execute("name args") in the menus' Lua): set name and fn; the engine links next.
// fn reads its arguments with api->KexArgs.
typedef struct TfeKexCmd { const char *name; struct TfeKexCmd *next; void (*fn)(void); void *extra; } TfeKexCmd;

// --- events -------------------------------------------------------------------------------------------------------------
enum {
    TFE_EV_LOADED = 3,      // every plugin's TfePluginLoad has run; the game's own code starts next. Start threads here, not
                            // in TfePluginLoad (a thread of yours running while later plugins patch could meet a
                            // half-written instruction). data: NULL
    TFE_EV_MENUS = 1,       // the menus are loading their first file: the game is set up, its consoles exist. data: NULL
                            // (a game build where the engine's menu-file hook can't go in has no such event)
    TFE_EV_SHOP_LIST = 2,   // one of the shop's lists was just built (and sorted). data: int * (0 starting gear, 1 cart, 2 wares)
    TFE_EV_SETTING = 4,     // (version 3) one of the plugin's settings was changed from the menus (the settings page, or a
                            // page's tfe_call("engine.set", "<plugin>.<key>", value)); already saved. data: const char *, the
                            // key without the plugin's name. Only the plugin of that name gets it (and a mod of the same name
                            // shares its settings: tfcoop.kpf's pages change tfcoop.dll's).
};
typedef void (*TfeEventFn)(int event, void *data, void *user);
// A function the menus' Lua calls (version 2): the arguments as text (numbers and booleans as text, nil as NULL). Put the
// answer into out (0-terminated, outSize bytes) and return 1, or return 0 for nil. On the game thread.
typedef int (*TfeLuaFn)(int argc, const char *const *argv, char *out, size_t outSize, void *user);

enum { TFE_PATH_LOSSY = 1 };   // api->flags: a folder path has characters outside this PC's code page ('?')

// --- the plugin list (version 5) ----------------------------------------------------------------------------------------
// How a co-op game treats a plugin (SetCoop): MATCH, the default, needs every player to run the same build of it; LOCAL is
// each player's own (looks, controls, text) and never stops anyone joining.
enum { TFE_COOP_MATCH = 0, TFE_COOP_LOCAL = 1 };
// Where a copy of a plugin is: installed by the player (tfengine\plugins), or downloaded from another player's game
// (tfengine\plugins_downloaded, by Taffer's Co-op, with the player's consent).
enum { TFE_PLUG_INSTALLED = 0, TFE_PLUG_DOWNLOADED = 1 };
typedef struct TfePluginInfo {
    unsigned size;              // set it to sizeof(TfePluginInfo) before the call
    char name[64];              // the plugin's name: its DLL's file name without .dll
    char title[80], version[32];   // what it gave SetInfo (empty when it isn't loaded)
    char sha256[65];            // the DLL's SHA-256, lower-case hex ("" when the file couldn't be read)
    char from[64];              // a downloaded copy: the name of the player whose game it came from
    char path[260];             // the DLL's full path
    unsigned long long bytes;   // the DLL's size
    int source;                 // TFE_PLUG_INSTALLED or TFE_PLUG_DOWNLOADED
    int loaded;                 // loaded in this run of the game
    int in;                     // loaded, and its TfePluginLoad returned 1
    int enabled;                // the player's setting: loaded from the next start on (the Plugins tab)
    int coop;                   // TFE_COOP_MATCH or TFE_COOP_LOCAL (what it said in this run; MATCH when not loaded)
    int removing;               // a downloaded copy the player chose to remove: deleted at the next start
    int damaged;                // a downloaded copy whose file isn't the one accepted any more: it never runs
} TfePluginInfo;

typedef struct TfeApi {
    unsigned size;               // sizeof(TfeApi) in this engine
    unsigned version;            // the engine's TFE_API_VERSION
    const char *engineVersion;   // Taffer's Engine's version, "1.1.0"
    unsigned char *exe;          // Thief1Remastered.exe's image base
    const char *gameDir;         // the game folder, no backslash at the end
    const char *saveDir;         // ...\Saved Games\Nightdive Studios\Thief Remastered ("" when not found)
    unsigned flags;              // TFE_PATH_LOSSY

    // --- the plugin ---
    // A title and version for the settings page's Plugins tab and the engine's log.
    void (*SetInfo)(TfePlugin *self, const char *title, const char *version);

    // --- log ---
    // One line (no newline needed). file / line name the call site: outside test runs one site writes at most 20 lines
    // per 10 seconds; NULL / 0 is never limited. Lines go to the engine's log (tfengine_<process id>.log in saveDir),
    // starting with [plugin], until the plugin has a log of its own.
    void (*Log)(TfePlugin *self, const char *file, int line, const char *fmt, ...);
    // A log of the plugin's own from here on: <name>_<process id>.log in saveDir (the newest 5 kept). verbose: no limit
    // per call site. The engine's lines about this plugin's calls (a patch refused, an address not found) go there too.
    // 1 = open.
    int (*LogFile)(TfePlugin *self, const char *name, int verbose);

    // --- addresses ---
    // Every entry of t in the module loaded at base (mod: the SigDef mod number the entries are for). Returns how many
    // counted entries weren't found.
    int (*SigResolve)(TfePlugin *self, const TfeSigTable *t, unsigned char *base, int mod);
    // One of the engine's own addresses (an RVA in the exe) by its name in the engine's sigs/tfe_sigs.txt, such as
    // "RVA_FN_LOADOUT_LIST"; 0 when this game build doesn't have it where expected.
    unsigned (*EngineAddr)(const char *name);

    // --- code ---
    // n bytes written at at (code or data; the protection is put back). 1 = written.
    int (*WriteCode)(TfePlugin *self, unsigned char *at, const void *bytes, size_t n, const char *what);
    // a 5-byte jmp at at to to, then nops up to n bytes
    int (*WriteJump)(TfePlugin *self, unsigned char *at, unsigned char *to, size_t n, const char *what);
    // Room for code of up to max bytes within a rel32 jump of nearby, writable until CaveClose (one at a time: the
    // engine's locks are held in between). NULL when there is none. Between the two, write into the room, and call
    // nothing of the engine's but WriteCode / WriteJump (Detour, Wrap, CaveOpen there would wait for themselves).
    unsigned char *(*CaveOpen)(TfePlugin *self, unsigned char *nearby, size_t max);
    void (*CaveClose)(TfePlugin *self, unsigned char *start, unsigned char *end);
    // n bytes of read-write memory within a rel32 reach of nearby (data a trampoline addresses RIP-relative)
    void *(*DataNear)(TfePlugin *self, unsigned char *nearby, size_t n);
    // A call at a function's entry. The first len bytes there (5..15, whole instructions, none RIP-relative) must be
    // orig. fn is called with the function's arguments: rcx = its rcx (argReg 0) or its r8 (argReg 2), rdx, r8, r9 as
    // they were. useResult: 0 = the function then runs as it was; 1 = fn's result replaces rcx; 2 = it replaces rdx;
    // 3 = a gate: when fn returns nonzero, the function returns fn's result minus 1 at once. | 0x10: xmm0-3 (float
    // arguments) are kept across fn. Several on one function: the last one in runs first. 1 = in.
    int (*Detour)(TfePlugin *self, unsigned char *at, const unsigned char *orig, int len, void *fn, int argReg, int useResult, const char *what);
    // The same call-out on its own, without the jump to it: for code that is unloaded and loaded again (a mission DLL),
    // where the plugin writes the jump (WriteJump) each time the code is fresh. Not shared with other plugins.
    unsigned char *(*DetourBuild)(TfePlugin *self, unsigned char *at, const unsigned char *orig, int len, void *fn, int argReg, int useResult, const char *what);
    // The whole function replaced by fn, which can call *next (what ran before: another plugin's fn, or the original) to
    // run it. orig / len as for Detour. *next is set before the function can reach fn. Returns *next; NULL when not in
    // (*next is then left as it was).
    void *(*Wrap)(TfePlugin *self, unsigned char *at, const unsigned char *orig, int len, void *fn, void *volatile *next, const char *what);
    // A function pointer (a vtable slot, a handler) replaced by fn; *next gets what was there (set before the swap).
    // Several plugins can take one slot: each calls its *next. 1 = in.
    int (*HookSlot)(TfePlugin *self, void **slot, void *fn, void *volatile *next, const char *what);

    // --- the game's services (main thread, from TFE_EV_MENUS) ---
    // The service manager's QueryInterface: an interface by the address of its IID in the exe, NULL when there is none.
    // Release it (vtable +0x10) when done.
    void **(*Service)(const void *iid);
    // IQuestData (quest values; see TfeQuestGet below), NULL before the game has it. Release it when done.
    void **(*Quest)(void);

    // --- commands ---
    // A set of Dark console commands (scripts: Debug.Command). Before TFE_EV_MENUS it is kept and added then. The set
    // must stay in memory. Returns the set's number, 0x1000 when kept for later, -1 when it can't be added.
    int (*AddDarkCmds)(TfePlugin *self, TfeDarkCmd *set, int n);
    // A command of any set (the game's own too) by name, NULL when there is none. Main thread.
    TfeDarkCmd *(*FindDarkCmd)(const char *name);
    // Kex console commands (the menus' kex.execute). Before TFE_EV_MENUS they are kept and added then. 1 = added, 2 =
    // kept for TFE_EV_MENUS, 0 = not added.
    int (*AddKexCmds)(TfePlugin *self, TfeKexCmd *cmds, int n);
    // The argument text of the Kex command being run, inside its fn.
    void (*KexArgs)(char *out, size_t n);

    // --- settings ---
    // The plugin's settings, kept in Saved Games\...\tfengine.txt as <plugin>.<key>=<value> lines (read at start-up).
    // Setting: the value (trimmed) into out, 0 when the key isn't there (out = def). SettingInt: a number, or
    // on/off/yes/no/true/false. SettingPut: written (main thread), 1 = saved.
    int (*Setting)(TfePlugin *self, const char *key, char *out, size_t n, const char *def);
    int (*SettingInt)(TfePlugin *self, const char *key, int def);
    int (*SettingPut)(TfePlugin *self, const char *key, const char *value);

    // --- events ---
    // fn(event, data, user) for each event of that kind from here on, on the main thread. 1 = in.
    int (*On)(TfePlugin *self, int event, TfeEventFn fn, void *user);

    // --- the menus' Lua (version 2) ---
    // The menus' Lua reaches it as tfe_call("<plugin>.<name>", ...), e.g. tfe_call("hello.greet", "Garrett") from a page
    // script or a menu/ext/<page>.lua. name: letters, digits, _ and - (no dot). Adding a name again replaces it. 1 = in.
    // Mods' scripts call it too, as TfEngine.Call("<plugin>.<name>", ...) (Taffer's Engine 1.8.0), on the scripts' thread.
    // (The engine's own: tfe_call("engine.version"), tfe_call("engine.state"), tfe_call("engine.set", key, value),
    // tfe_call("engine.setting", key), tfe_call("engine.modsettings").)
    int (*LuaFunction)(TfePlugin *self, const char *name, TfeLuaFn fn, void *user);

    // --- the settings page (version 3) ---
    // Rows for the settings page's Mods tab, under a heading of the plugin's: JSON text in the form a mod's
    // tfengine/settings.json has (docs/settings.md), e.g.
    //     { "title": "Hello", "settings": [ { "key": "loud", "label": "Loud greetings", "type": "onoff", "default": false,
    //       "help": "Greets in capitals." } ] }
    // Types: onoff, choice (with "choices"), number (with "min", "max", "step"), and { "heading": "..." } rows. The values are
    // the plugin's own settings (Setting / SettingInt above); TFE_EV_SETTING says when one changes. Declaring again
    // replaces the list. 1 = read; 0 = not (the reason is in the plugin's log).
    int (*SettingsDeclare)(TfePlugin *self, const char *json);

    // --- menu tabs and menu entries (version 4, Taffer's Engine 1.9.0) ---
    // Tabs for the pause menu or Options, and buttons for the main menu, Extras or the pause menu: JSON text with the
    // lists a mod's tfengine/tabs.json and tfengine/menu_entries.json have (docs/menu-mods.md, "Menu tabs" and "Menu
    // entries"), either or both, e.g.
    //     { "tabs": [ { "menu": "pause", "key": "log", "label": "Log", "page": "hello_log.rml", "after": "map" } ],
    //       "entries": [ { "menu": "pause", "key": "greet", "label": "Greet", "lua": "tfe_call('hello.greet')" },
    //                    { "menu": "main", "hide": "intro" } ] }
    // The pages are menu files, so they come from a mod: the plugin's own (a kpf of its name) or any enabled one. "when"
    // reads the plugin's own settings (@self.<key>). Declaring again replaces the lists ({} clears them). 1 = read; 0 = not (the reason is
    // in the plugin's log).
    int (*MenuDeclare)(TfePlugin *self, const char *json);

    // --- co-op and the plugin list (version 5, Taffer's Engine 1.10.0) ---
    // How a co-op game treats this plugin: TFE_COOP_MATCH (the default: every player needs the same build) or
    // TFE_COOP_LOCAL (each player's own; it never stops a join). Call it in TfePluginLoad.
    void (*SetCoop)(TfePlugin *self, int mode);
    // Every copy of every plugin the engine knows, loaded or not: installed ones and downloaded ones, in name order.
    // PluginGet fills out (out->size set first) and returns 1; 0 past the end.
    int (*PluginCount)(void);
    int (*PluginGet)(int i, TfePluginInfo *out);
    // A downloaded plugin: the DLL at file (a temporary file of the caller's) is checked against sha256 (64 hex digits) and
    // moved into tfengine\plugins_downloaded under name, from the player named from. It starts switched off. 1 = added
    // (or it replaced that copy's damaged file), 2 = that copy was there already (file is left as it is; a Remove the
    // player chose for it is taken back), 0 = not (the reason is in the log). Any thread.
    int (*PluginAdd)(TfePlugin *self, const char *file, const char *name, const char *sha256, const char *from);
    // Which copy of a plugin runs at the next start of the game, for that start only (a co-op game that needs a restart):
    // on 1 with sha256 NULL or "" = the installed copy, else the downloaded copy with that SHA-256; on 0 = none of it. The
    // player's own settings stay as they were; the start after that follows them again. name NULL takes back everything
    // asked so far. Kept for 30 minutes: a later start ignores it. 1 = kept.
    int (*PluginNextStart)(TfePlugin *self, const char *name, const char *sha256, int on);
    // An interface of this plugin's for other plugins, under a name (letters, digits, _ - .), e.g. Taffer's Co-op's
    // "tfcoop" (its tfcoop_api.h). Provide again replaces it; NULL takes it away. Find returns it, NULL when none.
    int (*Provide)(TfePlugin *self, const char *name, void *iface);
    void *(*Find)(const char *name);
} TfeApi;

#define TFE_API_HAS(api, field) ((api)->size >= offsetof(TfeApi, field) + sizeof((api)->field))

// IQuestData's calls, on the pointer api->Quest() gives (main thread)
static __inline void TfeQuestRelease(void **q) { if (q) (*(unsigned long (***)(void *))q)[0x10 / 8](q); }
static __inline int TfeQuestGet(void **q, const char *name) { return (*(int (***)(void *, const char *))q)[0x28 / 8](q, name); }
static __inline int TfeQuestExists(void **q, const char *name) { return (*(int (***)(void *, const char *))q)[0x30 / 8](q, name); }
// set it, or create it (type 0: this mission's, 1: the campaign's)
static __inline void TfeQuestPut(void **q, const char *name, int value, int type)
{
    if (TfeQuestExists(q, name)) (*(int (***)(void *, const char *, int))q)[0x20 / 8](q, name, value);
    else (*(int (***)(void *, const char *, int, int))q)[0x18 / 8](q, name, value, type);
}

typedef int (*TfePluginLoadFn)(const TfeApi *api, TfePlugin *self);
// Put in front of your TfePluginLoad (C or C++): TFE_PLUGIN_EXPORT int TfePluginLoad(const TfeApi *api, TfePlugin *self)
#ifdef __cplusplus
#define TFE_PLUGIN_EXPORT extern "C" __declspec(dllexport)
#else
#define TFE_PLUGIN_EXPORT __declspec(dllexport)
#endif

#ifdef __cplusplus
}
#endif
#endif
