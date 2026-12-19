// tfe_plugins.c: plugins (v54). #included by tfe_main.c after tfe_core.c, before tfe_fixes.c.
//
// A plugin is a DLL in <game>\tfengine\plugins\ exporting TfePluginLoad (tfe_api.h). dxgi.dll is one of the exe's own
// imports, so its DllMain runs under the loader lock, where loading other DLLs isn't safe. So DllMain (PluginsHook) points
// the exe's entry point at a stub that loads the plugins first (PluginsLoadAll: no loader lock any more, every import
// resolved, none of the game's code run yet) and then goes on to the game's start as before. The entry
// (AddressOfEntryPoint, mainCRTStartup in 1.1.7314) is: sub rsp,28h / call <security cookie> / add rsp,28h /
// jmp <__scrt_common_main_seh>; the last jmp (entry + 0x0D) is the one changed. Nothing is changed when the folder has no
// DLL.
// A DLL without the export is never loaded: its export table is read from the file first (LoadLibrary would run its
// DllMain). The interface (g_api) wraps the engine's own functions: during each call t_plugin names the plugin, so the
// engine's lines go to its log and its code changes are recorded as its (tfe_core.c).

static void LogEngine(const char *fmt, ...)   // a line for the engine's own log, whichever plugin's call is running
{
    va_list ap; va_start(ap, fmt); LogV(&g_engLog, NULL, NULL, 0, fmt, ap); va_end(ap);
}

#define PLUGIN_MAX 32
static TfePlugin g_plugin[PLUGIN_MAX];
static int g_plugins;
static volatile long g_menusUp;   // TFE_EV_MENUS has been sent (the consoles exist): commands are added at once
static SRWLOCK g_plugLock = SRWLOCK_INIT;   // the event list and the kept commands

static TfePlugin *PluginOf(TfePlugin *p)   // p when it is one of ours (anything else: the engine)
{
    return (p >= g_plugin && p < g_plugin + g_plugins) ? p : NULL;
}
#define AS_PLUGIN(p) TfePlugin *prev_ = t_plugin; t_plugin = PluginOf(p)
#define END_PLUGIN t_plugin = prev_

static void ApiCaveAbandon(void);   // below

// --- events ------------------------------------------------------------------------------------------------------
#define EV_MAX 64
static struct { int ev; TfeEventFn fn; void *user; TfePlugin *p; } g_ev[EV_MAX];
static int g_evs;
static void PluginFire(int ev, void *data)   // main thread
{
    AcquireSRWLockShared(&g_plugLock);
    int n = g_evs;
    ReleaseSRWLockShared(&g_plugLock);
    for (int i = 0; i < n; i++) {   // entries are only ever added, so the first n stay as they are
        if (g_ev[i].ev != ev) continue;
        TfePlugin *prev = t_plugin;
        t_plugin = g_ev[i].p;
        __try { g_ev[i].fn(ev, data, g_ev[i].user); }
        __except (EXCEPTION_EXECUTE_HANDLER) { Log("ERROR event %d: the plugin's handler faulted", ev); ApiCaveAbandon(); }
        t_plugin = prev;
    }
}
// v59: an event for the plugin of that name only (TFE_EV_SETTING: one of its settings changed). main thread
static void PluginFireOwner(const char *owner, int ev, void *data)
{
    AcquireSRWLockShared(&g_plugLock);
    int n = g_evs;
    ReleaseSRWLockShared(&g_plugLock);
    for (int i = 0; i < n; i++) {
        if (g_ev[i].ev != ev || !g_ev[i].p || _stricmp(g_ev[i].p->name, owner) != 0) continue;
        TfePlugin *prev = t_plugin;
        t_plugin = g_ev[i].p;
        __try { g_ev[i].fn(ev, data, g_ev[i].user); }
        __except (EXCEPTION_EXECUTE_HANDLER) { Log("ERROR event %d: the plugin's handler faulted", ev); ApiCaveAbandon(); }
        t_plugin = prev;
    }
}

// --- commands kept until the consoles exist ----------------------------------------------------------------------
#define CMDQ_MAX 64
static struct { int dark; void *cmds; int n; TfePlugin *p; } g_cmdq[CMDQ_MAX];
static int g_cmdqs;
static void CmdAdd(int dark, void *cmds, int n, TfePlugin *p)   // main thread, the consoles up
{
    TfePlugin *prev = t_plugin;
    t_plugin = p;
    if (dark) {
        int set = CoreAddDarkCmds((DarkCmd *)cmds, n);
        if (set >= 0) Log("commands: %d Dark console commands added (set %d)", n, set);
    } else if (CoreAddKexCmds((KexCmd *)cmds, n)) Log("commands: %d Kex console commands added", n);
    else Log("ERROR commands: the Kex console isn't reachable - %d commands not added", n);
    t_plugin = prev;
}
// The menus' first file (game thread; tfe_fixes.c EmOpenWrap): the kept commands go in, then TFE_EV_MENUS.
static void PluginsMenus(void)
{
    AcquireSRWLockExclusive(&g_plugLock);
    g_menusUp = 1;
    int n = g_cmdqs;
    ReleaseSRWLockExclusive(&g_plugLock);
    for (int i = 0; i < n; i++) CmdAdd(g_cmdq[i].dark, g_cmdq[i].cmds, g_cmdq[i].n, g_cmdq[i].p);
    PluginFire(TFE_EV_MENUS, NULL);
}
static int CmdKeep(int dark, void *cmds, int n, TfePlugin *p)   // 1 = kept for PluginsMenus, 0 = the consoles are up
{
    int kept = 0;
    AcquireSRWLockExclusive(&g_plugLock);
    if (!g_menusUp && g_cmdqs < CMDQ_MAX) {
        g_cmdq[g_cmdqs].dark = dark; g_cmdq[g_cmdqs].cmds = cmds; g_cmdq[g_cmdqs].n = n; g_cmdq[g_cmdqs].p = p;
        g_cmdqs++; kept = 1;
    } else if (!g_menusUp) kept = -1;
    ReleaseSRWLockExclusive(&g_plugLock);
    return kept;
}

// --- the interface ---------------------------------------------------------------------------------------------------
static void ApiSetInfo(TfePlugin *self, const char *title, const char *version)
{
    TfePlugin *p = PluginOf(self);
    if (!p) return;
    strncpy_s(p->title, sizeof p->title, title ? title : "", _TRUNCATE);
    strncpy_s(p->version, sizeof p->version, version ? version : "", _TRUNCATE);
}
static void ApiLog(TfePlugin *self, const char *file, int line, const char *fmt, ...)
{
    TfePlugin *p = PluginOf(self);
    va_list ap; va_start(ap, fmt);
    if (p && p->log) LogV(p->log, NULL, file, line, fmt, ap);
    else LogV(&g_engLog, p ? p->name : NULL, file, line, fmt, ap);
    va_end(ap);
}
static int ApiLogFile(TfePlugin *self, const char *name, int verbose)
{
    TfePlugin *p = PluginOf(self);
    if (!p || !name) return 0;
    if (p->log) { p->log->verbose = verbose; return 1; }
    size_t n = strlen(name);
    int ok = n > 0 && n <= 32 && _stricmp(name, "tfengine") != 0 && _stricmp(name, "kexengine") != 0;
    for (size_t i = 0; ok && i < n; i++) ok = isalnum((unsigned char)name[i]) || name[i] == '_' || name[i] == '-';
    if (!ok) { ApiLog(p, NULL, 0, "ERROR log: \"%s\" can't be a log's name (letters, digits, _ and -, at most 32)", name); return 0; }
    TfeLog *lg = (TfeLog *)calloc(1, sizeof *lg);
    if (!lg) return 0;
    InitializeSRWLock(&lg->lock);
    lg->verbose = verbose;
    if (!OpenLogFile(lg, name)) { free(lg); ApiLog(p, NULL, 0, "ERROR log: %s_%lu.log can't be opened", name, GetCurrentProcessId()); return 0; }
    p->log = lg;
    LogEngine("plugins: %s logs to %s_%lu.log from here on", p->name, name, GetCurrentProcessId());
    return 1;
}
static int ApiSigResolve(TfePlugin *self, const TfeSigTable *t, unsigned char *base, int mod)
{
    AS_PLUGIN(self);
    int missing;
    __try { missing = SigResolveTable(t, base, mod); }
    __except (EXCEPTION_EXECUTE_HANDLER) { missing = t->count; Log("sigs: %s: the code isn't readable", t->what); }
    END_PLUGIN;
    return missing;
}
static unsigned ApiEngineAddr(const char *name)
{
    for (int i = 0; name && i < TFE_SIG_COUNT; i++) if (strcmp(g_tfeSigDefs[i].name, name) == 0) return g_tfeSigRva[i];
    return 0;
}
static int ApiWriteCode(TfePlugin *self, unsigned char *at, const void *bytes, size_t n, const char *what)
{
    AS_PLUGIN(self); int r = WriteCode(at, bytes, n, what); END_PLUGIN; return r;
}
static int ApiWriteJump(TfePlugin *self, unsigned char *at, unsigned char *to, size_t n, const char *what)
{
    AS_PLUGIN(self); int r = WriteJump(at, to, n, what); END_PLUGIN; return r;
}
// (review) A plugin's CaveOpen takes the writers' lock first and keeps it until CaveClose: one lock order everywhere
// (g_codeCs, then the cave's), and WriteCode / WriteJump work in between (the critical section is re-entrant). A cave left
// open by a plugin that faulted is closed by the loader / event code (ApiCaveAbandon).
static DWORD g_apiCaveThread;   // the thread holding a plugin's open cave (0: none)
static unsigned char *ApiCaveOpen(TfePlugin *self, unsigned char *nearby, size_t max)
{
    if (max > CAVE_SIZE / 4) return NULL;
    AS_PLUGIN(self);
    EnterCriticalSection(&g_codeCs);
    unsigned char *r = NULL;
    if (g_apiCaveThread == GetCurrentThreadId()) Log("ERROR patch: CaveOpen while this plugin's cave is still open - refused");
    else r = CaveOpen(nearby, max);
    if (r) g_apiCaveThread = GetCurrentThreadId();
    else LeaveCriticalSection(&g_codeCs);
    END_PLUGIN; return r;
}
static void ApiCaveClose(TfePlugin *self, unsigned char *start, unsigned char *end)
{
    AS_PLUGIN(self);
    if (g_apiCaveThread != GetCurrentThreadId() || g_caveCur < 0) Log("ERROR patch: CaveClose without a CaveOpen on this thread - ignored");
    else {
        unsigned char *base = g_cave[g_caveCur].base;
        if (!start || end < start || start < base || end > base + CAVE_SIZE) { start = end = base + g_cave[g_caveCur].used; Log("ERROR patch: CaveClose outside the cave - nothing kept"); }
        g_apiCaveThread = 0;
        CaveClose(start, end);
        LeaveCriticalSection(&g_codeCs);
    }
    END_PLUGIN;
}
static void ApiCaveAbandon(void)   // after a plugin faulted on this thread
{
    if (g_apiCaveThread != GetCurrentThreadId() || g_caveCur < 0) return;
    unsigned char *p = g_cave[g_caveCur].base + g_cave[g_caveCur].used;
    g_apiCaveThread = 0;
    CaveClose(p, p);
    LeaveCriticalSection(&g_codeCs);
    Log("ERROR patch: a plugin faulted with a code cave open - closed");
}
static void *ApiDataNear(TfePlugin *self, unsigned char *nearby, size_t n)
{
    AS_PLUGIN(self); void *r = DataNear(nearby, n); END_PLUGIN; return r;
}
static int ApiDetour(TfePlugin *self, unsigned char *at, const unsigned char *orig, int len, void *fn, int argReg, int useResult, const char *what)
{
    AS_PLUGIN(self); int r = HookDetour(at, orig, len, fn, argReg, useResult, what); END_PLUGIN; return r;
}
static unsigned char *ApiDetourBuild(TfePlugin *self, unsigned char *at, const unsigned char *orig, int len, void *fn, int argReg, int useResult, const char *what)
{
    AS_PLUGIN(self); unsigned char *r = DetourBuild(at, orig, len, fn, argReg, useResult, what); END_PLUGIN; return r;
}
static void *ApiWrap(TfePlugin *self, unsigned char *at, const unsigned char *orig, int len, void *fn, void *volatile *next, const char *what)
{
    AS_PLUGIN(self); void *r = HookWrap(at, orig, len, fn, next, what); END_PLUGIN; return r;
}
static int ApiHookSlot(TfePlugin *self, void **slot, void *fn, void *volatile *next, const char *what)
{
    AS_PLUGIN(self); int r = HookSlot(slot, fn, next, what); END_PLUGIN; return r;
}
static void **ApiService(const void *iid)
{
    if (!RVA_SERVICE_MGR || !iid) return NULL;
    void **i = NULL;
    __try {
        void **mgr = *(void ** volatile *)(g_exe + RVA_SERVICE_MGR);
        typedef int (*QIFn)(void *, const void *, void ***);
        if (!mgr || (*(QIFn **)mgr)[0](mgr, iid, &i) != 0) i = NULL;
    } __except (EXCEPTION_EXECUTE_HANDLER) { i = NULL; }
    return i;
}
static void **ApiQuest(void)
{
    void **q = NULL;
    __try { q = QuestIface(); } __except (EXCEPTION_EXECUTE_HANDLER) { q = NULL; }
    return q;
}
static int ApiAddDarkCmds(TfePlugin *self, TfeDarkCmd *set, int n)
{
    TfePlugin *p = PluginOf(self);
    if (!set || n <= 0) return -1;
    int k = CmdKeep(1, set, n, p);
    if (k > 0) return 0x1000;
    if (k < 0) { ApiLog(p, NULL, 0, "ERROR commands: too many command lists waiting for the console - not added"); return -1; }
    AS_PLUGIN(self); int r = CoreAddDarkCmds((DarkCmd *)set, n); END_PLUGIN; return r;
}
static TfeDarkCmd *ApiFindDarkCmd(const char *name) { return name ? (TfeDarkCmd *)CoreDarkCmdFind(name) : NULL; }
static int ApiAddKexCmds(TfePlugin *self, TfeKexCmd *cmds, int n)
{
    TfePlugin *p = PluginOf(self);
    if (!cmds || n <= 0) return 0;
    int k = CmdKeep(0, cmds, n, p);
    if (k > 0) return 2;
    if (k < 0) { ApiLog(p, NULL, 0, "ERROR commands: too many command lists waiting for the console - not added"); return 0; }
    AS_PLUGIN(self); int r = CoreAddKexCmds((KexCmd *)cmds, n); END_PLUGIN; return r;
}
static void ApiKexArgs(char *out, size_t n) { if (out && n) KexArgs(out, n); }
// a plugin's setting is <plugin>.<key> in tfengine.txt; the key: letters, digits, _ - . (at most 48)
static int PlugKey(TfePlugin *p, const char *key, char *full, size_t n)
{
    size_t kl = key ? strlen(key) : 0;
    if (!p || !kl || kl > 48) return 0;
    for (size_t i = 0; i < kl; i++) if (!isalnum((unsigned char)key[i]) && key[i] != '_' && key[i] != '-' && key[i] != '.') return 0;
    _snprintf_s(full, n, _TRUNCATE, "%s.%s", p->name, key);
    return 1;
}
static int ApiSetting(TfePlugin *self, const char *key, char *out, size_t n, const char *def)
{
    char full[128];
    if (!out || !n) return 0;
    if (!PlugKey(PluginOf(self), key, full, sizeof full)) { strcpy_s(out, n, def ? def : ""); return 0; }
    return EngineSetting(full, out, n, def);
}
static int ApiSettingInt(TfePlugin *self, const char *key, int def)
{
    char full[128];
    return PlugKey(PluginOf(self), key, full, sizeof full) ? EngineSettingInt(full, def) : def;
}
static int ApiSettingPut(TfePlugin *self, const char *key, const char *value)
{
    char full[128];
    if (!value || strpbrk(value, "\r\n") || strlen(value) > 512 || !PlugKey(PluginOf(self), key, full, sizeof full)) return 0;
    return EngineSettingPut(full, value);
}
static int ApiOn(TfePlugin *self, int event, TfeEventFn fn, void *user)
{
    TfePlugin *p = PluginOf(self);
    if (!fn || (event != TFE_EV_MENUS && event != TFE_EV_SHOP_LIST && event != TFE_EV_LOADED && event != TFE_EV_SETTING)) return 0;
    int ok = 0;
    AcquireSRWLockExclusive(&g_plugLock);
    if (g_evs < EV_MAX) { g_ev[g_evs].ev = event; g_ev[g_evs].fn = fn; g_ev[g_evs].user = user; g_ev[g_evs].p = p; g_evs++; ok = 1; }
    ReleaseSRWLockExclusive(&g_plugLock);
    if (!ok) ApiLog(p, NULL, 0, "ERROR events: too many handlers - not added");
    return ok;
}

static int LuaFunctionAdd(TfePlugin *p, const char *name, TfeLuaFn fn, void *user);   // tfe_fixes.c (the Lua bridge)
static int ApiLuaFunction(TfePlugin *self, const char *name, TfeLuaFn fn, void *user)
{
    TfePlugin *p = PluginOf(self);
    int ok = LuaFunctionAdd(p, name, fn, user);
    if (!ok) ApiLog(p, NULL, 0, "ERROR Lua: \"%s\" can't be added (letters, digits, _ and -, no dot; at most %d functions)", name ? name : "(null)", 128);
    return ok;
}
static int MsDeclarePlugin(TfePlugin *p, const char *json);   // tfe_fixes.c (the settings page's Mods tab)
static int ApiSettingsDeclare(TfePlugin *self, const char *json)
{
    TfePlugin *p = PluginOf(self);
    if (!p || !json) return 0;
    AS_PLUGIN(self); int r = MsDeclarePlugin(p, json); END_PLUGIN;
    return r;
}
static int MenuDeclarePlugin(TfePlugin *p, const char *json);   // tfe_fixes.c (menu tabs and menu entries)
static int ApiMenuDeclare(TfePlugin *self, const char *json)
{
    TfePlugin *p = PluginOf(self);
    if (!p || !json) return 0;
    AS_PLUGIN(self); int r = MenuDeclarePlugin(p, json); END_PLUGIN;
    return r;
}

static TfeApi g_api;
static void ApiFill(void)
{
    TfeApi *a = &g_api;
    a->size = sizeof *a; a->version = TFE_API_VERSION; a->engineVersion = TFE_VERSION;
    a->exe = g_exe; a->gameDir = g_gameDir; a->saveDir = SaveDir(); a->flags = g_pathLossy ? TFE_PATH_LOSSY : 0;
    a->SetInfo = ApiSetInfo; a->Log = ApiLog; a->LogFile = ApiLogFile;
    a->SigResolve = ApiSigResolve; a->EngineAddr = ApiEngineAddr;
    a->WriteCode = ApiWriteCode; a->WriteJump = ApiWriteJump; a->CaveOpen = ApiCaveOpen; a->CaveClose = ApiCaveClose;
    a->DataNear = ApiDataNear; a->Detour = ApiDetour; a->DetourBuild = ApiDetourBuild; a->Wrap = ApiWrap; a->HookSlot = ApiHookSlot;
    a->Service = ApiService; a->Quest = ApiQuest;
    a->AddDarkCmds = ApiAddDarkCmds; a->FindDarkCmd = ApiFindDarkCmd; a->AddKexCmds = ApiAddKexCmds; a->KexArgs = ApiKexArgs;
    a->Setting = ApiSetting; a->SettingInt = ApiSettingInt; a->SettingPut = ApiSettingPut;
    a->On = ApiOn;
    a->LuaFunction = ApiLuaFunction;   // v56 (interface 2)
    a->SettingsDeclare = ApiSettingsDeclare;   // v59 (interface 3)
    a->MenuDeclare = ApiMenuDeclare;   // v74 (interface 4)
}

// --- loading --------------------------------------------------------------------------------------------------------
static size_t PeOff(const IMAGE_SECTION_HEADER *sec, int ns, DWORD rva, size_t size)   // file offset of an RVA, 0 = none
{
    for (int i = 0; i < ns; i++) {
        DWORD va = sec[i].VirtualAddress, len = sec[i].SizeOfRawData;   // (review) only bytes the file has: a virtual tail isn't in it
        if (rva >= va && rva < va + len) {
            size_t o = (size_t)sec[i].PointerToRawData + (rva - va);
            return o < size ? o : 0;
        }
    }
    return 0;
}

// 1 when the DLL file at path is a 64-bit image that exports TfePluginLoad (read from the file; nothing of it runs).
static int PluginExports(const char *path, const char **why)
{
    *why = "can't be read";
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    LARGE_INTEGER sz; int found = 0;
    HANDLE m = GetFileSizeEx(f, &sz) && sz.QuadPart > 0x400 && sz.QuadPart < (512ll << 20) ? CreateFileMappingA(f, NULL, PAGE_READONLY, 0, 0, NULL) : NULL;
    const unsigned char *b = m ? (const unsigned char *)MapViewOfFile(m, FILE_MAP_READ, 0, 0, 0) : NULL;
    if (b) {
        __try {
            size_t size = (size_t)sz.QuadPart;
            const IMAGE_DOS_HEADER *dos = (const IMAGE_DOS_HEADER *)b;
            const IMAGE_NT_HEADERS64 *nt = (const IMAGE_NT_HEADERS64 *)(b + dos->e_lfanew);
            *why = "isn't a 64-bit DLL";
            if (dos->e_magic == IMAGE_DOS_SIGNATURE && (size_t)dos->e_lfanew + sizeof *nt < size && nt->Signature == IMAGE_NT_SIGNATURE
                && nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 && (nt->FileHeader.Characteristics & IMAGE_FILE_DLL)
                && nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC) {
                *why = "doesn't export TfePluginLoad";
                const IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
                int ns = nt->FileHeader.NumberOfSections;
                #define RVA_FILE(rva) PeOff(sec, ns, (rva), size)
                DWORD erva = nt->OptionalHeader.NumberOfRvaAndSizes > 0 ? nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT].VirtualAddress : 0;
                size_t eo = erva ? RVA_FILE(erva) : 0;
                if (eo && eo + sizeof(IMAGE_EXPORT_DIRECTORY) <= size) {
                    const IMAGE_EXPORT_DIRECTORY *ed = (const IMAGE_EXPORT_DIRECTORY *)(b + eo);
                    size_t no = RVA_FILE(ed->AddressOfNames);
                    for (DWORD i = 0; no && i < ed->NumberOfNames && i < 100000 && no + 4 * (i + 1) <= size; i++) {
                        size_t so = RVA_FILE(((const DWORD *)(b + no))[i]);
                        if (so && so + sizeof "TfePluginLoad" <= size && memcmp(b + so, "TfePluginLoad", sizeof "TfePluginLoad") == 0) { found = 1; break; }
                    }
                }
                #undef RVA_FILE
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { found = 0; *why = "is damaged"; }
        UnmapViewOfFile(b);
    }
    if (m) CloseHandle(m);
    CloseHandle(f);
    return found;
}
static char g_plugDir[MAX_PATH];   // <game>\tfengine\plugins
static int PlugCmp(const void *a, const void *b) { return _stricmp((const char *)a, (const char *)b); }

// The entry stub's call: every plugin, in file name order. Main thread, before the game's own start. Afterwards code
// changes pause the other threads again (g_loaderPhase 0, set under the writers' lock).
static void __cdecl PluginsLoadAll(void)
{
    static char names[PLUGIN_MAX][MAX_PATH];
    int n = 0;
    char pat[MAX_PATH]; WIN32_FIND_DATAA fd;
    _snprintf_s(pat, sizeof pat, _TRUNCATE, "%s\\*.dll", g_plugDir);
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            size_t l = strlen(fd.cFileName);
            if (l < 5 || _stricmp(fd.cFileName + l - 4, ".dll") != 0) continue;   // *.dll also finds *.dllx
            if (n == PLUGIN_MAX) { Log("ERROR plugins: more than %d in %s - the rest aren't loaded", PLUGIN_MAX, g_plugDir); break; }
            strcpy_s(names[n++], MAX_PATH, fd.cFileName);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    qsort(names, (size_t)n, sizeof names[0], PlugCmp);
    Log("plugins: %d DLL(s) in %s", n, g_plugDir);
    for (int i = 0; i < n; i++) {
        char path[MAX_PATH]; const char *why;
        _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\%s", g_plugDir, names[i]);
        if (!PluginExports(path, &why)) { Log("plugins: %s %s - not loaded", names[i], why); continue; }
        HMODULE mod = LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);   // its own imports from its folder first
        TfePluginLoadFn load = mod ? (TfePluginLoadFn)GetProcAddress(mod, "TfePluginLoad") : NULL;
        if (!load) { Log("ERROR plugins: %s can't be loaded (error %lu)", names[i], GetLastError()); if (mod) FreeLibrary(mod); continue; }
        TfePlugin *p = &g_plugin[g_plugins++];
        size_t l = strlen(names[i]) - 4;
        if (l >= sizeof p->name) l = sizeof p->name - 1;
        memcpy(p->name, names[i], l); p->name[l] = 0;
        p->mod = mod;
        int r = 0; DWORD exc = 0;
        t_plugin = p;
        __try { r = load(&g_api, p); }
        __except (exc = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) { r = -1; }
        if (r < 0) ApiCaveAbandon();
        t_plugin = NULL;
        p->in = r == 1;
        if (r < 0) Log("ERROR plugins: %s faulted while loading (exception %08lX) - what it changed before that stays", names[i], exc);
        else Log("plugins: %s %s%s%s%s%s", names[i], p->in ? "loaded" : "loaded, stayed out", p->title[0] ? " - " : "", p->title,
                 p->version[0] ? " " : "", p->version);
    }
    EnterCriticalSection(&g_codeCs);
    g_loaderPhase = 0;
    LeaveCriticalSection(&g_codeCs);
    // (review) threads start here, not in TfePluginLoad: a plugin's thread running while later plugins patch without
    // pausing it could meet a half-written instruction. Still before the game's own code.
    PluginFire(TFE_EV_LOADED, NULL);
}

// DllMain: when <game>\tfengine\plugins has a DLL, the exe's entry is pointed at the loader stub. 1 = in (g_loaderPhase
// then stays 1 until PluginsLoadAll has run).
static const unsigned char ENTRY_HEAD[5] = { 0x48, 0x83, 0xEC, 0x28, 0xE8 };   // sub rsp,28h / call
static const unsigned char ENTRY_TAIL[5] = { 0x48, 0x83, 0xC4, 0x28, 0xE9 };   // add rsp,28h / jmp
static int PluginsHook(void)
{
    ApiFill();
    if (!g_gameDir[0]) return 0;
    _snprintf_s(g_plugDir, sizeof g_plugDir, _TRUNCATE, "%s\\tfengine\\plugins", g_gameDir);
    char pat[MAX_PATH]; WIN32_FIND_DATAA fd;
    _snprintf_s(pat, sizeof pat, _TRUNCATE, "%s\\*.dll", g_plugDir);
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) { Log("plugins: none (no DLL in %s)", g_plugDir); return 0; }
    FindClose(h);
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(g_exe + ((IMAGE_DOS_HEADER *)g_exe)->e_lfanew);
    unsigned char *e = g_exe + nt->OptionalHeader.AddressOfEntryPoint;
    if (memcmp(e, ENTRY_HEAD, sizeof ENTRY_HEAD) != 0 || memcmp(e + 9, ENTRY_TAIL, sizeof ENTRY_TAIL) != 0) {
        Log("ERROR plugins: the game's entry point isn't the expected code - plugins aren't loaded");
        return 0;
    }
    unsigned char *start = e + 0x12 + *(int *)(e + 0x0E);   // where the entry's last jmp goes
    unsigned char *t = CaveOpen(e, 48);
    if (!t) return 0;
    unsigned char *p = t;
    *p++ = 0x48; *p++ = 0x83; *p++ = 0xEC; *p++ = 0x28;                                     // sub rsp,28h (aligned again)
    *p++ = 0x48; *p++ = 0xB8; *(unsigned long long *)p = (unsigned long long)(ULONG_PTR)PluginsLoadAll; p += 8;
    *p++ = 0xFF; *p++ = 0xD0;                                                               // call rax
    *p++ = 0x48; *p++ = 0x83; *p++ = 0xC4; *p++ = 0x28;                                     // add rsp,28h
    p = EmitJmp(p, start);                                                                  // the game's start, as before
    CaveClose(t, p);
    if (!WriteJump(e + 0x0D, t, 5, "plugins (entry point)")) return 0;
    Log("plugins: loaded from %s before the game starts", g_plugDir);
    return 1;
}
