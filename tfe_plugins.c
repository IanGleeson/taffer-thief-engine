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

// --- 1.10.0: SHA-256 (FIPS 180-4), for the plugin list: a downloaded plugin runs only while its file is the one the player
// accepted, and Taffer's Co-op compares plugins by it. Written out here so the engine needs no other DLL at start-up.
typedef struct { unsigned s[8]; unsigned long long n; unsigned char b[64]; unsigned bl; } Sha256;
static const unsigned SHA_K[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
    0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
    0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
    0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
    0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
    0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2 };
#define SHA_ROR(x, k) (((x) >> (k)) | ((x) << (32 - (k))))
static void ShaBlock(Sha256 *c, const unsigned char *p)
{
    unsigned w[64], a, b, d, e, f, g, h, cc;
    for (int i = 0; i < 16; i++) w[i] = (unsigned)p[4 * i] << 24 | (unsigned)p[4 * i + 1] << 16 | (unsigned)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        unsigned s0 = SHA_ROR(w[i - 15], 7) ^ SHA_ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        unsigned s1 = SHA_ROR(w[i - 2], 17) ^ SHA_ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    a = c->s[0]; b = c->s[1]; cc = c->s[2]; d = c->s[3]; e = c->s[4]; f = c->s[5]; g = c->s[6]; h = c->s[7];
    for (int i = 0; i < 64; i++) {
        unsigned t1 = h + (SHA_ROR(e, 6) ^ SHA_ROR(e, 11) ^ SHA_ROR(e, 25)) + ((e & f) ^ (~e & g)) + SHA_K[i] + w[i];
        unsigned t2 = (SHA_ROR(a, 2) ^ SHA_ROR(a, 13) ^ SHA_ROR(a, 22)) + ((a & b) ^ (a & cc) ^ (b & cc));
        h = g; g = f; f = e; e = d + t1; d = cc; cc = b; b = a; a = t1 + t2;
    }
    c->s[0] += a; c->s[1] += b; c->s[2] += cc; c->s[3] += d; c->s[4] += e; c->s[5] += f; c->s[6] += g; c->s[7] += h;
}
static void ShaInit(Sha256 *c)
{
    static const unsigned iv[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    memcpy(c->s, iv, sizeof iv); c->n = 0; c->bl = 0;
}
static void ShaAdd(Sha256 *c, const unsigned char *p, size_t n)
{
    c->n += n;
    while (n) {
        if (c->bl == 0 && n >= 64) { ShaBlock(c, p); p += 64; n -= 64; continue; }
        size_t k = 64 - c->bl; if (k > n) k = n;
        memcpy(c->b + c->bl, p, k); c->bl += (unsigned)k; p += k; n -= k;
        if (c->bl == 64) { ShaBlock(c, c->b); c->bl = 0; }
    }
}
static void ShaEnd(Sha256 *c, char hex[65])
{
    unsigned long long bits = c->n * 8;
    unsigned char pad = 0x80, z = 0, len[8];
    ShaAdd(c, &pad, 1);
    while (c->bl != 56) ShaAdd(c, &z, 1);
    for (int i = 0; i < 8; i++) len[i] = (unsigned char)(bits >> (56 - 8 * i));
    ShaAdd(c, len, 8);
    for (int i = 0; i < 8; i++) _snprintf_s(hex + 8 * i, 9, _TRUNCATE, "%08x", c->s[i]);
    hex[64] = 0;
}
// a file's SHA-256 (lower-case hex) and size; 0 = it couldn't be read
static int ShaFile(const char *path, char hex[65], unsigned long long *bytes)
{
    hex[0] = 0;
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE) return 0;
    static unsigned char buf[65536];   // (the main thread at start-up, or a caller of PluginAdd under g_shaCs)
    Sha256 c; ShaInit(&c);
    unsigned long long total = 0; DWORD got = 0; int ok = 1;
    for (;;) {
        if (!ReadFile(f, buf, sizeof buf, &got, NULL)) { ok = 0; break; }
        if (!got) break;
        ShaAdd(&c, buf, got); total += got;
    }
    CloseHandle(f);
    if (!ok) return 0;
    ShaEnd(&c, hex);
    if (bytes) *bytes = total;
    return 1;
}
static CRITICAL_SECTION g_shaCs;   // ShaFile's buffer (PluginAdd may come from any thread)
static int ShaHexOk(const char *s)   // 64 hex digits
{
    if (!s || strlen(s) != 64) return 0;
    for (int i = 0; i < 64; i++) if (!isxdigit((unsigned char)s[i])) return 0;
    return 1;
}

// --- 1.10.0: the plugin list -----------------------------------------------------------------------------------------------
// Every copy of every plugin the engine knows: the player's own (tfengine\plugins\<name>.dll) and downloaded ones
// (tfengine\plugins_downloaded\<first 16 hex digits of the SHA-256>\<name>.dll, listed in plugins_downloaded\downloaded.txt).
// One copy of a name runs at most. What runs:
//  - the player's settings (the settings page's Plugins tab): an installed plugin runs unless it is in tfengine.txt's
//    pluginsOff (names, commas between); a downloaded one only when its line in downloaded.txt says "on". A downloaded copy
//    marked "remove" is deleted at the next start.
//  - for one start only, what a co-op game asked (api->PluginNextStart, tfengine\plugins_once.txt, deleted when read and
//    ignored when older than 30 minutes): that copy of the name, or none of it; the player's settings stay as they were.
// downloaded.txt lines: <sha256> TAB <name> TAB on|off|remove TAB <bytes> TAB <from>.
#define PLUGREC_MAX 64
typedef struct {
    char name[64], path[MAX_PATH], sha[65], from[64], why[96];
    unsigned long long bytes;
    int src;      // TFE_PLUG_INSTALLED / TFE_PLUG_DOWNLOADED
    int on;       // the player's setting
    int remove;   // downloaded: deleted at the next start
    int load;     // chosen for this start
    int once;     // chosen (or left out) for this start by plugins_once.txt
    int damaged;  // downloaded: its file isn't the one accepted (PluginsLoadAll), so it never runs until replaced
    TfePlugin *p; // loaded
} PlugRec;
static PlugRec g_rec[PLUGREC_MAX];
static int g_recs;
static SRWLOCK g_recLock = SRWLOCK_INIT;   // the list (the settings page and PluginAdd change it; plugins read it from any thread)
static char g_plugDir[MAX_PATH];   // <game>\tfengine\plugins
static char g_dlDir[MAX_PATH];     // <game>\tfengine\plugins_downloaded
static char g_oncePath[MAX_PATH];  // <game>\tfengine\plugins_once.txt

static int PlugNameOk(const char *n)   // a plugin's name: letters, digits, _ - . (no dot first), at most 60
{
    size_t k = n ? strlen(n) : 0;
    if (!k || k > 60 || n[0] == '.') return 0;
    for (size_t i = 0; i < k; i++) if (!isalnum((unsigned char)n[i]) && n[i] != '_' && n[i] != '-' && n[i] != '.') return 0;
    return 1;
}
static int PlugListHas(const char *list, const char *name)   // name in a "a,b,c" list (case ignored)
{
    size_t k = strlen(name);
    for (const char *p = list; p && *p; ) {
        while (*p == ' ' || *p == ',') p++;
        const char *e = p; while (*e && *e != ',') e++;
        const char *z = e; while (z > p && z[-1] == ' ') z--;
        if ((size_t)(z - p) == k && _strnicmp(p, name, k) == 0) return 1;
        p = e;
    }
    return 0;
}
static void RecDlPath(const char *sha, const char *name, char *out, size_t n)
{
    _snprintf_s(out, n, _TRUNCATE, "%s\\%.16s\\%s.dll", g_dlDir, sha, name);
}
static void RecDlFolder(const char *sha, char *out, size_t n) { _snprintf_s(out, n, _TRUNCATE, "%s\\%.16s", g_dlDir, sha); }
static void CleanName(char *s)   // a player's name for downloaded.txt: no tabs or line breaks
{
    for (; *s; s++) if (*s == '\t' || *s == '\r' || *s == '\n') *s = ' ';
}

// downloaded.txt again from the list (lock held by the caller, or no other thread yet). 1 = written.
static int DlWrite(void)
{
    static char body[PLUGREC_MAX * 420];
    size_t o = 0;
    body[0] = 0;
    for (int i = 0; i < g_recs; i++) {
        PlugRec *r = &g_rec[i];
        if (r->src != TFE_PLUG_DOWNLOADED) continue;
        int k = _snprintf_s(body + o, sizeof body - o, _TRUNCATE, "%s\t%s\t%s\t%llu\t%s\r\n", r->sha, r->name,
                            r->remove ? "remove" : (r->on ? "on" : "off"), r->bytes, r->from);
        if (k < 0) break;
        o += (size_t)k;
    }
    CreateDirectoryA(g_dlDir, NULL);
    char path[MAX_PATH], tmp[MAX_PATH];
    _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\downloaded.txt", g_dlDir);
    _snprintf_s(tmp, sizeof tmp, _TRUNCATE, "%s\\downloaded.txt.new", g_dlDir);
    HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { Log("ERROR plugins: %s can't be written (error %lu)", tmp, GetLastError()); return 0; }
    DWORD w = 0; BOOL ok = WriteFile(h, body, (DWORD)o, &w, NULL) && w == (DWORD)o;
    CloseHandle(h);
    if (!ok || !MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) { DeleteFileA(tmp); Log("ERROR plugins: %s can't be written", path); return 0; }
    return 1;
}
// the installed plugins the player switched off, into tfengine.txt (pluginsOff). Game thread.
static int OffWrite(void)
{
    char list[PLUGREC_MAX * 64] = "";
    for (int i = 0; i < g_recs; i++) {
        if (g_rec[i].src != TFE_PLUG_INSTALLED || g_rec[i].on) continue;
        if (list[0]) strcat_s(list, sizeof list, ",");
        strcat_s(list, sizeof list, g_rec[i].name);
    }
    return EngineSettingPut("pluginsOff", list[0] ? list : NULL);
}

static int RecAdd(void) { if (g_recs >= PLUGREC_MAX) return -1; memset(&g_rec[g_recs], 0, sizeof g_rec[0]); return g_recs++; }
static int RecCmp(const void *a, const void *b)   // by name, the installed copy first
{
    const PlugRec *x = (const PlugRec *)a, *y = (const PlugRec *)b;
    int c = _stricmp(x->name, y->name);
    return c ? c : x->src - y->src;
}

// DllMain (no other thread yet): the list from the folders and files; downloaded copies marked "remove" are deleted now.
// Nothing is read beyond file sizes here (the SHA-256s come in PluginsLoadAll, without the loader lock).
static void RecScan(void)
{
    g_recs = 0;
    static char off[PLUGREC_MAX * 64 + 64]; EngineSetting("pluginsOff", off, sizeof off, "");   // (review) as long as OffWrite's
    char pat[MAX_PATH]; WIN32_FIND_DATAA fd;
    _snprintf_s(pat, sizeof pat, _TRUNCATE, "%s\\*.dll", g_plugDir);
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            size_t l = strlen(fd.cFileName);
            if (l < 5 || _stricmp(fd.cFileName + l - 4, ".dll") != 0) continue;   // *.dll also finds *.dllx
            char name[64]; if (l - 4 >= sizeof name) { Log("plugins: %s - the name is too long, not loaded", fd.cFileName); continue; }
            memcpy(name, fd.cFileName, l - 4); name[l - 4] = 0;
            if (!PlugNameOk(name)) { Log("plugins: %s - a plugin's name is letters, digits, _ - . (no space): not loaded", fd.cFileName); continue; }   // (review: co-op compares by name)
            int i = RecAdd();
            if (i < 0) { Log("ERROR plugins: more than %d plugins - the rest aren't listed", PLUGREC_MAX); break; }
            PlugRec *r = &g_rec[i];
            strcpy_s(r->name, sizeof r->name, name);
            _snprintf_s(r->path, sizeof r->path, _TRUNCATE, "%s\\%s", g_plugDir, fd.cFileName);
            r->bytes = ((unsigned long long)fd.nFileSizeHigh << 32) | fd.nFileSizeLow;
            r->src = TFE_PLUG_INSTALLED;
            r->on = !PlugListHas(off, name);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    char list[MAX_PATH], *t = NULL; _snprintf_s(list, sizeof list, _TRUNCATE, "%s\\downloaded.txt", g_dlDir);
    HANDLE f = CreateFileA(list, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    int changed = 0;
    if (f != INVALID_HANDLE_VALUE) {
        LARGE_INTEGER sz;
        if (GetFileSizeEx(f, &sz) && sz.QuadPart > 0 && sz.QuadPart < (1 << 20) && (t = (char *)malloc((size_t)sz.QuadPart + 1)) != NULL) {
            DWORD got = 0;
            if (!ReadFile(f, t, (DWORD)sz.QuadPart, &got, NULL)) got = 0;
            t[got] = 0;
        }
        CloseHandle(f);
    }
    for (char *ctx = NULL, *ln = t ? strtok_s(t, "\r\n", &ctx) : NULL; ln; ln = strtok_s(NULL, "\r\n", &ctx)) {
        char *fld[5] = { 0 }; int nf = 0;
        for (char *c = ln; nf < 5; ) { fld[nf++] = c; char *tab = strchr(c, '\t'); if (!tab) break; *tab = 0; c = tab + 1; }
        if (nf < 4 || !ShaHexOk(fld[0]) || !PlugNameOk(fld[1])) { Log("plugins: downloaded.txt - a line that isn't one of the engine's, left out"); changed = 1; continue; }
        for (char *c = fld[0]; *c; c++) *c = (char)tolower((unsigned char)*c);
        char path[MAX_PATH]; RecDlPath(fld[0], fld[1], path, sizeof path);
        if (!_stricmp(fld[2], "remove")) {   // the player took it away: deleted now, before anything could load it
            if (DeleteFileA(path) || GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
                char dir[MAX_PATH]; RecDlFolder(fld[0], dir, sizeof dir); RemoveDirectoryA(dir);
                Log("plugins: the downloaded %s (%.12s) removed, as the Plugins tab asked", fld[1], fld[0]);
                changed = 1; continue;
            }
            Log("ERROR plugins: the downloaded %s.dll couldn't be removed (error %lu) - left switched off", fld[1], GetLastError());
        }
        WIN32_FILE_ATTRIBUTE_DATA fa;
        if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fa)) { Log("plugins: the downloaded %s (%.12s) isn't in %s any more - left out", fld[1], fld[0], g_dlDir); changed = 1; continue; }
        int i = RecAdd();
        if (i < 0) { Log("ERROR plugins: more than %d plugins - the rest aren't listed", PLUGREC_MAX); break; }
        PlugRec *r = &g_rec[i];
        strcpy_s(r->sha, sizeof r->sha, fld[0]); strcpy_s(r->name, sizeof r->name, fld[1]); strcpy_s(r->path, sizeof r->path, path);
        r->bytes = ((unsigned long long)fa.nFileSizeHigh << 32) | fa.nFileSizeLow;
        r->src = TFE_PLUG_DOWNLOADED;
        r->on = !_stricmp(fld[2], "on");
        r->remove = !_stricmp(fld[2], "remove");
        if (nf >= 5) { strncpy_s(r->from, sizeof r->from, fld[4], _TRUNCATE); CleanName(r->from); }
    }
    free(t);
    qsort(g_rec, (size_t)g_recs, sizeof g_rec[0], RecCmp);
    if (changed) DlWrite();
}

// plugins_once.txt: "on <name> installed|<sha256>" or "off <name>" a line. Read (and deleted) once, at start-up.
#define ONCE_MAX 64
static struct { char name[64], sha[65]; int on; } g_once[ONCE_MAX];
static int g_onces;
static void OnceRead(void)
{
    g_onces = 0;
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExA(g_oncePath, GetFileExInfoStandard, &fa)) return;
    FILETIME now; GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER n, w; n.LowPart = now.dwLowDateTime; n.HighPart = now.dwHighDateTime;
    w.LowPart = fa.ftLastWriteTime.dwLowDateTime; w.HighPart = fa.ftLastWriteTime.dwHighDateTime;
    char *t = NULL;
    if (n.QuadPart >= w.QuadPart && n.QuadPart - w.QuadPart < 30ull * 60 * 10000000ull) {
        HANDLE f = CreateFileA(g_oncePath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
        if (f != INVALID_HANDLE_VALUE) {
            DWORD sz = GetFileSize(f, NULL), got = 0;
            if (sz && sz < 65536 && (t = (char *)malloc(sz + 1)) != NULL) { if (!ReadFile(f, t, sz, &got, NULL)) got = 0; t[got] = 0; }
            CloseHandle(f);
        }
    } else Log("plugins: plugins_once.txt is older than 30 minutes - not used");
    DeleteFileA(g_oncePath);   // one start only, whatever happens next
    for (char *ctx = NULL, *ln = t ? strtok_s(t, "\r\n", &ctx) : NULL; ln && g_onces < ONCE_MAX; ln = strtok_s(NULL, "\r\n", &ctx)) {
        char how[8] = "", name[64] = "", copy[72] = "";
        if (sscanf_s(ln, "%7s %63s %71s", how, (unsigned)sizeof how, name, (unsigned)sizeof name, copy, (unsigned)sizeof copy) < 2 || !PlugNameOk(name)) continue;
        int on = !_stricmp(how, "on");
        if (!on && _stricmp(how, "off")) continue;
        if (on && _stricmp(copy, "installed") && !ShaHexOk(copy)) continue;
        strcpy_s(g_once[g_onces].name, sizeof g_once[0].name, name);
        strcpy_s(g_once[g_onces].sha, sizeof g_once[0].sha, (on && ShaHexOk(copy)) ? copy : "");
        for (char *c = g_once[g_onces].sha; *c; c++) *c = (char)tolower((unsigned char)*c);
        g_once[g_onces].on = on;
        g_onces++;
    }
    free(t);
    if (g_onces) Log("plugins: %d choice(s) for this start only (plugins_once.txt, a co-op game)", g_onces);
}

// Test only: TFE_TEST_SKIP=<name>,<name> in the environment leaves those plugins out of this start (two copies of the game
// on one PC share the plugins folder; Taffer's Co-op's tests make one of them lack a plugin). A choice for this start
// (plugins_once.txt) still counts.
static int TestSkip(const char *name)
{
    char v[400];
    return GetEnvironmentVariableA("TFE_TEST_SKIP", v, sizeof v) > 0 && PlugListHas(v, name);
}
// Which copy of each name loads this start: plugins_once.txt first, else the player's settings (the installed copy before a
// downloaded one when both are on).
static void RecChoose(void)
{
    for (int i = 0; i < g_recs; i++) { g_rec[i].load = 0; g_rec[i].once = 0; g_rec[i].why[0] = 0; }
    for (int i = 0; i < g_recs; i++) {
        if (i && !_stricmp(g_rec[i].name, g_rec[i - 1].name)) continue;   // (sorted: the first of its name starts a group)
        int end = i; while (end < g_recs && !_stricmp(g_rec[end].name, g_rec[i].name)) end++;
        int o = -1;
        for (int k = 0; k < g_onces; k++) if (!_stricmp(g_once[k].name, g_rec[i].name)) o = k;   // the last line counts
        int pick = -1;
        if (o >= 0) {
            for (int j = i; j < end; j++) g_rec[j].once = 1;
            if (g_once[o].on) {
                for (int j = i; j < end && pick < 0; j++)
                    if (g_once[o].sha[0] ? (g_rec[j].src == TFE_PLUG_DOWNLOADED && !_stricmp(g_rec[j].sha, g_once[o].sha)) : g_rec[j].src == TFE_PLUG_INSTALLED) pick = j;
                if (pick < 0) {
                    Log("plugins: this start was to run a copy of %s that isn't here - the Plugins tab's settings count for it", g_rec[i].name);
                    for (int j = i; j < end; j++) g_rec[j].once = 0;
                    o = -1;
                }
            }
        }
        if (o < 0) for (int j = i; j < end && pick < 0; j++) if (g_rec[j].on && !g_rec[j].remove) pick = j;
        if (o < 0 && pick >= 0 && TestSkip(g_rec[i].name)) {   // test only: as if this copy of the game hadn't got it
            Log("plugins: %s left out by TFE_TEST_SKIP (a test)", g_rec[i].name);
            pick = -1;
            for (int j = i; j < end; j++) strcpy_s(g_rec[j].why, sizeof g_rec[j].why, "left out by a test");
            continue;
        }
        for (int j = i; j < end; j++) {
            if (j == pick) { g_rec[j].load = 1; continue; }
            if (pick >= 0) _snprintf_s(g_rec[j].why, sizeof g_rec[j].why, _TRUNCATE, "another copy of %s runs", g_rec[j].name);
            else if (g_rec[j].once) strcpy_s(g_rec[j].why, sizeof g_rec[j].why, "left out of this start by a co-op game");
            else if (g_rec[j].remove) strcpy_s(g_rec[j].why, sizeof g_rec[j].why, "removed at the next start");
            else strcpy_s(g_rec[j].why, sizeof g_rec[j].why, "switched off");
        }
    }
}

// --- the interface, version 5 -------------------------------------------------------------------------------------------
static void ApiSetCoop(TfePlugin *self, int mode)
{
    TfePlugin *p = PluginOf(self);
    if (p && (mode == TFE_COOP_MATCH || mode == TFE_COOP_LOCAL)) p->coop = mode;
}
static int ApiPluginCount(void) { AcquireSRWLockShared(&g_recLock); int n = g_recs; ReleaseSRWLockShared(&g_recLock); return n; }
static int ApiPluginGet(int i, TfePluginInfo *out)
{
    if (!out || out->size < sizeof(unsigned)) return 0;
    TfePluginInfo x; memset(&x, 0, sizeof x);
    AcquireSRWLockShared(&g_recLock);
    int ok = i >= 0 && i < g_recs;
    if (ok) {
        const PlugRec *r = &g_rec[i];
        strcpy_s(x.name, sizeof x.name, r->name); strcpy_s(x.sha256, sizeof x.sha256, r->sha); strcpy_s(x.from, sizeof x.from, r->from);
        strncpy_s(x.path, sizeof x.path, r->path, _TRUNCATE);
        x.bytes = r->bytes; x.source = r->src; x.enabled = r->on && !r->remove;
        x.removing = r->remove; x.damaged = r->damaged;
        if (r->p) {
            strcpy_s(x.title, sizeof x.title, r->p->title); strcpy_s(x.version, sizeof x.version, r->p->version);
            x.loaded = 1; x.in = r->p->in; x.coop = r->p->coop;
        }
    }
    ReleaseSRWLockShared(&g_recLock);
    if (!ok) return 0;
    unsigned n = out->size < sizeof x ? out->size : (unsigned)sizeof x;
    x.size = n;
    memcpy(out, &x, n);
    return 1;
}
static int ApiPluginAdd(TfePlugin *self, const char *file, const char *name, const char *sha256, const char *from)
{
    TfePlugin *p = PluginOf(self);
    if (!file || !PlugNameOk(name) || !ShaHexOk(sha256)) { ApiLog(p, NULL, 0, "ERROR plugins: PluginAdd - the file, name (letters, digits, _ - .) or SHA-256 (64 hex digits) isn't usable"); return 0; }
    char want[65]; strcpy_s(want, sizeof want, sha256);
    for (char *c = want; *c; c++) *c = (char)tolower((unsigned char)*c);
    char got[65]; unsigned long long bytes = 0;
    EnterCriticalSection(&g_shaCs);
    int read = ShaFile(file, got, &bytes);
    LeaveCriticalSection(&g_shaCs);
    if (!read) { ApiLog(p, NULL, 0, "ERROR plugins: PluginAdd - %s can't be read (error %lu)", file, GetLastError()); return 0; }
    if (strcmp(got, want)) { ApiLog(p, NULL, 0, "ERROR plugins: PluginAdd - %s isn't the file named (its SHA-256 is %.16s..., not %.16s...)", file, got, want); return 0; }
    int r = 0;
    AcquireSRWLockExclusive(&g_recLock);
    for (int i = 0; i < g_recs && !r; i++)
        if (g_rec[i].src == TFE_PLUG_DOWNLOADED && !_stricmp(g_rec[i].name, name) && !strcmp(g_rec[i].sha, want)) {
            if (g_rec[i].remove) { g_rec[i].remove = 0; DlWrite(); }   // asked for again before the start that would delete it
            r = 2;
            if (g_rec[i].damaged) {   // (review) its file changed: the good one takes its place (it isn't loaded, so not in use)
                if (MoveFileExA(file, g_rec[i].path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) {
                    g_rec[i].damaged = 0; g_rec[i].bytes = bytes; strcpy_s(g_rec[i].why, sizeof g_rec[i].why, "its file was replaced during this run");
                    r = 1;
                } else { ApiLog(p, NULL, 0, "ERROR plugins: PluginAdd - the damaged %s couldn't be replaced (error %lu)", g_rec[i].path, GetLastError()); r = -1; }
            }
        }
    if (r < 0) { ReleaseSRWLockExclusive(&g_recLock); return 0; }
    if (!r) {
        char dir[MAX_PATH], dest[MAX_PATH];
        CreateDirectoryA(g_dlDir, NULL);
        RecDlFolder(want, dir, sizeof dir); CreateDirectoryA(dir, NULL);
        RecDlPath(want, name, dest, sizeof dest);
        int i = g_recs < PLUGREC_MAX ? g_recs : -1;
        if (i < 0) ApiLog(p, NULL, 0, "ERROR plugins: PluginAdd - the list is full (%d plugins)", PLUGREC_MAX);
        else if (!MoveFileExA(file, dest, MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED)) ApiLog(p, NULL, 0, "ERROR plugins: PluginAdd - %s can't be put in %s (error %lu)", file, dir, GetLastError());
        else {
            PlugRec *rc = &g_rec[i];
            memset(rc, 0, sizeof *rc);
            strcpy_s(rc->name, sizeof rc->name, name); strcpy_s(rc->sha, sizeof rc->sha, want); strcpy_s(rc->path, sizeof rc->path, dest);
            if (from) { strncpy_s(rc->from, sizeof rc->from, from, _TRUNCATE); CleanName(rc->from); }
            rc->bytes = bytes; rc->src = TFE_PLUG_DOWNLOADED; rc->on = 0;
            strcpy_s(rc->why, sizeof rc->why, "downloaded during this run");
            g_recs++;
            DlWrite();
            r = 1;
        }
    }
    ReleaseSRWLockExclusive(&g_recLock);
    if (r == 1) LogEngine("plugins: %s (%.12s, %llu bytes) downloaded from %s's game - switched off until a start asks for it", name, want, bytes, from && from[0] ? from : "another player");
    return r;
}
static int ApiPluginNextStart(TfePlugin *self, const char *name, const char *sha256, int on)
{
    TfePlugin *p = PluginOf(self);
    if (!name) {
        DeleteFileA(g_oncePath);
        LogEngine("plugins: %s took back its choices for the next start", p ? p->name : "the engine");
        return 1;
    }
    if (!PlugNameOk(name) || (on && sha256 && sha256[0] && !ShaHexOk(sha256))) { ApiLog(p, NULL, 0, "ERROR plugins: PluginNextStart - the name or SHA-256 isn't usable"); return 0; }
    char line[160], sha[65] = "installed";
    if (on && sha256 && sha256[0]) { strcpy_s(sha, sizeof sha, sha256); for (char *c = sha; *c; c++) *c = (char)tolower((unsigned char)*c); }
    _snprintf_s(line, sizeof line, _TRUNCATE, on ? "on %s %s\r\n" : "off %s\r\n", name, sha);
    // the lines kept so far, without this name's
    static char body[ONCE_MAX * 100];
    size_t o = 0;
    HANDLE f = CreateFileA(g_oncePath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (f != INVALID_HANDLE_VALUE) {
        char old[ONCE_MAX * 100]; DWORD got = 0;
        if (!ReadFile(f, old, sizeof old - 1, &got, NULL)) got = 0;
        old[got] = 0;
        CloseHandle(f);
        for (char *ctx = NULL, *ln = strtok_s(old, "\r\n", &ctx); ln; ln = strtok_s(NULL, "\r\n", &ctx)) {
            char how[8] = "", nm[64] = "";
            if (sscanf_s(ln, "%7s %63s", how, (unsigned)sizeof how, nm, (unsigned)sizeof nm) == 2 && _stricmp(nm, name) == 0) continue;
            int k = _snprintf_s(body + o, sizeof body - o, _TRUNCATE, "%s\r\n", ln);
            if (k > 0) o += (size_t)k;
        }
    }
    int k = _snprintf_s(body + o, sizeof body - o, _TRUNCATE, "%s", line);
    if (k > 0) o += (size_t)k;
    char tmp[MAX_PATH]; _snprintf_s(tmp, sizeof tmp, _TRUNCATE, "%s.new", g_oncePath);
    HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) { ApiLog(p, NULL, 0, "ERROR plugins: PluginNextStart - %s can't be written (error %lu)", tmp, GetLastError()); return 0; }
    DWORD w = 0; BOOL ok = WriteFile(h, body, (DWORD)o, &w, NULL) && w == (DWORD)o;
    CloseHandle(h);
    if (!ok || !MoveFileExA(tmp, g_oncePath, MOVEFILE_REPLACE_EXISTING)) { DeleteFileA(tmp); ApiLog(p, NULL, 0, "ERROR plugins: PluginNextStart - %s can't be written", g_oncePath); return 0; }
    LogEngine("plugins: next start only (asked by %s): %s", p ? p->name : "the engine", line);
    return 1;
}
#define PROVIDE_MAX 32
static struct { char name[48]; void *iface; TfePlugin *p; } g_prov[PROVIDE_MAX];
static int g_provs;
static SRWLOCK g_provLock = SRWLOCK_INIT;
static int ApiProvide(TfePlugin *self, const char *name, void *iface)
{
    TfePlugin *p = PluginOf(self);
    size_t k = name ? strlen(name) : 0;
    int ok = p && k && k < sizeof g_prov[0].name;
    for (size_t i = 0; ok && i < k; i++) ok = isalnum((unsigned char)name[i]) || name[i] == '_' || name[i] == '-' || name[i] == '.';
    if (!ok) { ApiLog(p, NULL, 0, "ERROR Provide: \"%s\" can't be an interface's name (letters, digits, _ - ., at most 47)", name ? name : "(null)"); return 0; }
    int r = 0;
    AcquireSRWLockExclusive(&g_provLock);
    for (int i = 0; i < g_provs && !r; i++) if (!_stricmp(g_prov[i].name, name)) {
        if (g_prov[i].p != p) { r = -1; break; }   // another plugin's name
        g_prov[i].iface = iface; r = 1;
    }
    if (!r && g_provs < PROVIDE_MAX) { strcpy_s(g_prov[g_provs].name, sizeof g_prov[0].name, name); g_prov[g_provs].iface = iface; g_prov[g_provs].p = p; g_provs++; r = 1; }
    ReleaseSRWLockExclusive(&g_provLock);
    if (r < 0) { ApiLog(p, NULL, 0, "ERROR Provide: \"%s\" is another plugin's interface", name); return 0; }
    if (!r) ApiLog(p, NULL, 0, "ERROR Provide: more than %d interfaces", PROVIDE_MAX);
    else LogEngine("plugins: %s provides the interface \"%s\"%s", p->name, name, iface ? "" : " (taken away)");
    return r == 1;
}
static void *ApiFind(const char *name)
{
    void *r = NULL;
    if (!name) return NULL;
    AcquireSRWLockShared(&g_provLock);
    for (int i = 0; i < g_provs; i++) if (!_stricmp(g_prov[i].name, name)) r = g_prov[i].iface;
    ReleaseSRWLockShared(&g_provLock);
    return r;
}

// The settings page's Plugins tab (tfe_fixes.c LuaDispatch, "engine.plugin"): "set", <row number from 1>, on | off | remove.
// Applies from the next start. Game thread. Writes "ok" or why not into out.
static void PlugSetting(const char *idx, const char *value, char *out, size_t on)
{
    int i = idx ? atoi(idx) - 1 : -1;
    AcquireSRWLockExclusive(&g_recLock);
    if (i < 0 || i >= g_recs || !value) { ReleaseSRWLockExclusive(&g_recLock); strcpy_s(out, on, "no such plugin"); return; }
    PlugRec *r = &g_rec[i];
    int want = !_stricmp(value, "on") ? 1 : !_stricmp(value, "off") ? 0 : !_stricmp(value, "remove") ? 2 : -1;
    if (want < 0 || (want == 2 && r->src != TFE_PLUG_DOWNLOADED)) { ReleaseSRWLockExclusive(&g_recLock); strcpy_s(out, on, "that can't be chosen for this plugin"); return; }
    int was = r->on, wasRemove = r->remove;
    if (want == 2) { r->remove = 1; r->on = 0; }
    else {
        r->remove = 0; r->on = want;
        // one copy of a name: switching a copy on switches the player's other copies off
        if (want) for (int j = 0; j < g_recs; j++) if (j != i && g_rec[j].on && !_stricmp(g_rec[j].name, r->name)) g_rec[j].on = 0;
    }
    int ok = (r->src == TFE_PLUG_DOWNLOADED) ? DlWrite() : 1;
    int any = 0; for (int j = 0; j < g_recs; j++) if (g_rec[j].src == TFE_PLUG_INSTALLED) any = 1;
    if (any) ok &= OffWrite();
    if (want == 1) DlWrite();   // (another copy may have been switched off)
    ReleaseSRWLockExclusive(&g_recLock);
    if (!ok) { strcpy_s(out, on, "the setting couldn't be saved"); return; }
    if (was != r->on || wasRemove != r->remove) LogEngine("plugins: %s (%s) %s from the next start", r->name, r->src == TFE_PLUG_DOWNLOADED ? "downloaded" : "installed",
                                                         r->remove ? "removed" : r->on ? "on" : "off");
    strcpy_s(out, on, "ok");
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
    a->SetCoop = ApiSetCoop; a->PluginCount = ApiPluginCount; a->PluginGet = ApiPluginGet;   // 1.10.0 (interface 5)
    a->PluginAdd = ApiPluginAdd; a->PluginNextStart = ApiPluginNextStart; a->Provide = ApiProvide; a->Find = ApiFind;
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
// The entry stub's call: the chosen copy of every plugin, in name order. Main thread, before the game's own start. A
// downloaded copy runs only when its file still has the SHA-256 it was accepted with. Every copy's SHA-256 is read here
// (the plugin list, Taffer's Co-op's comparison). Afterwards code changes pause the other threads again (g_loaderPhase 0,
// set under the writers' lock).
static void __cdecl PluginsLoadAll(void)
{
    int chosen = 0;
    for (int i = 0; i < g_recs; i++) if (g_rec[i].load) chosen++;
    Log("plugins: %d of %d known (%s, %s) chosen for this start", chosen, g_recs, g_plugDir, g_dlDir);
    for (int i = 0; i < g_recs; i++) {
        PlugRec *r = &g_rec[i];
        char sha[65]; unsigned long long bytes = 0;
        if (!ShaFile(r->path, sha, &bytes)) {
            if (r->load) { r->load = 0; _snprintf_s(r->why, sizeof r->why, _TRUNCATE, "the file can't be read (error %lu)", GetLastError()); Log("plugins: %s - %s, not loaded", r->path, r->why); }
            continue;
        }
        r->bytes = bytes;
        if (r->src == TFE_PLUG_DOWNLOADED && strcmp(sha, r->sha)) {   // changed since the player accepted it
            if (r->load) Log("ERROR plugins: the downloaded %s.dll isn't the file accepted from %s's game (SHA-256 %.16s..., not %.16s...) - not loaded", r->name, r->from[0] ? r->from : "another player", sha, r->sha);
            r->load = 0; r->damaged = 1; strcpy_s(r->why, sizeof r->why, "the file changed after it was accepted");
            continue;
        }
        strcpy_s(r->sha, sizeof r->sha, sha);
    }
    for (int i = 0; i < g_recs; i++) {
        PlugRec *r = &g_rec[i];
        if (!r->load) continue;
        const char *why;
        if (g_plugins == PLUGIN_MAX) { Log("ERROR plugins: more than %d chosen - %s isn't loaded", PLUGIN_MAX, r->name); r->load = 0; strcpy_s(r->why, sizeof r->why, "too many plugins"); continue; }
        if (!PluginExports(r->path, &why)) { Log("plugins: %s %s - not loaded", r->path, why); r->load = 0; _snprintf_s(r->why, sizeof r->why, _TRUNCATE, "it %s", why); continue; }
        HMODULE mod = LoadLibraryExA(r->path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);   // its own imports from its folder first
        TfePluginLoadFn load = mod ? (TfePluginLoadFn)GetProcAddress(mod, "TfePluginLoad") : NULL;
        if (!load) {
            Log("ERROR plugins: %s can't be loaded (error %lu)", r->path, GetLastError());
            if (mod) FreeLibrary(mod);
            r->load = 0; strcpy_s(r->why, sizeof r->why, "Windows couldn't load it");
            continue;
        }
        TfePlugin *p = &g_plugin[g_plugins++];
        strcpy_s(p->name, sizeof p->name, r->name);
        p->mod = mod; p->rec = i; p->coop = TFE_COOP_MATCH;
        r->p = p;
        int res = 0; DWORD exc = 0;
        t_plugin = p;
        __try { res = load(&g_api, p); }
        __except (exc = GetExceptionCode(), EXCEPTION_EXECUTE_HANDLER) { res = -1; }
        if (res < 0) ApiCaveAbandon();
        t_plugin = NULL;
        p->in = res == 1;
        if (res < 0) Log("ERROR plugins: %s faulted while loading (exception %08lX) - what it changed before that stays", r->name, exc);
        else Log("plugins: %s %s%s%s%s%s%s (%s, %.12s)%s", r->name, p->in ? "loaded" : "loaded, stayed out", p->title[0] ? " - " : "", p->title,
                 p->version[0] ? " " : "", p->version, p->coop == TFE_COOP_LOCAL ? ", each player's own in co-op" : "",
                 r->src == TFE_PLUG_DOWNLOADED ? "downloaded" : "installed", r->sha, r->once ? " - for this start only" : "");
    }
    EnterCriticalSection(&g_codeCs);
    g_loaderPhase = 0;
    LeaveCriticalSection(&g_codeCs);
    // (review) threads start here, not in TfePluginLoad: a plugin's thread running while later plugins patch without
    // pausing it could meet a half-written instruction. Still before the game's own code.
    PluginFire(TFE_EV_LOADED, NULL);
}

// DllMain: the plugin list (RecScan, OnceRead, RecChoose); when a plugin is to load, the exe's entry is pointed at the
// loader stub. 1 = in (g_loaderPhase then stays 1 until PluginsLoadAll has run).
static const unsigned char ENTRY_HEAD[5] = { 0x48, 0x83, 0xEC, 0x28, 0xE8 };   // sub rsp,28h / call
static const unsigned char ENTRY_TAIL[5] = { 0x48, 0x83, 0xC4, 0x28, 0xE9 };   // add rsp,28h / jmp
static int PluginsHook(void)
{
    InitializeCriticalSection(&g_shaCs);
    ApiFill();
    if (!g_gameDir[0]) return 0;
    _snprintf_s(g_plugDir, sizeof g_plugDir, _TRUNCATE, "%s\\tfengine\\plugins", g_gameDir);
    _snprintf_s(g_dlDir, sizeof g_dlDir, _TRUNCATE, "%s\\tfengine\\plugins_downloaded", g_gameDir);
    _snprintf_s(g_oncePath, sizeof g_oncePath, _TRUNCATE, "%s\\tfengine\\plugins_once.txt", g_gameDir);
    RecScan();
    OnceRead();
    RecChoose();
    int chosen = 0;
    for (int i = 0; i < g_recs; i++) if (g_rec[i].load) chosen++;
    if (!chosen) { Log("plugins: none to load (%d known; DLLs go in %s)", g_recs, g_plugDir); return 0; }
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
    Log("plugins: %d to load before the game starts", chosen);
    return 1;
}
