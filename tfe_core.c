// tfe_core.c: the engine layer of Taffer's Engine (#included by tfe_main.c, the dxgi.dll).
//
// What any feature that changes the game's code needs, the engine's own (tfe_fixes.c) and the plugins' (tfe_plugins.c,
// the interface in tfe_api.h):
//  - dxgi.dll's exports, forwarded to the system's dxgi.dll (FWD);
//  - the logs (Log: tfengine_<pid>.log in Saved Games; a plugin's lines go there, or to a log of its own), the Saved
//    Games folder (SaveDir), flag files there (FlagFile), the game folder (g_gameDir) and image (g_exe);
//  - game addresses by byte pattern (tfe_sigs.c: the resolver, the engine's table, EngineSigsExe): each user checks the
//    entries it needs itself;
//  - code changes: WriteCode / WriteJump (every other thread paused; v54: each change recorded under its owner, and a
//    write into bytes another owner changed refused), shared code caves, hooks any number of owners can share
//    (HookDetour: a call at a function's entry; HookWrap: the whole function, the original still callable; HookSlot: a
//    function pointer), DetourBuild (a call-out alone, for code that comes and goes);
//  - the game's services (ServiceIface; QuestIface and the Quest* calls) and console commands for scripts and the
//    menu (CoreAddDarkCmds / CoreDarkCmdFind: Dark's commands, Debug.Command; CoreAddKexCmds / KexArgs: the Kex
//    console, kex.execute in the menu's Lua);
//  - the engine's settings file (tfengine.txt).
// v46 (16 December 2026): split out of Taffer's Co-op's dxgi_proxy.c. v54: Taffer's Co-op is a plugin (tfcoop.dll).

#include "tfe_api.h"

#pragma comment(lib, "advapi32.lib")   // v53: SaveDir reads the Saved Games folder from the registry (the engine-only build links it too)
// dxgi.dll's exports (v63): each is a jump the engine aims at start-up (FwdInit, before any of the game's code), at another
// dxgi.dll's function when one is set up (ReShade, Luma, a mouse fix: mods that also have to be dxgi.dll, renamed - the
// setting dxgiChain, else dxgi_chain.dll, else dxgi_reshade.dll in the game folder) and at Windows' own otherwise, or for a
// function the other one doesn't have. Until v62 they were linker forwarders to C:\Windows\System32\dxgi.dll.
#define FWD_LIST(X) X(ApplyCompatResolutionQuirking) X(CompatString) X(CompatValue) X(CreateDXGIFactory) X(CreateDXGIFactory1) \
    X(CreateDXGIFactory2) X(DXGID3D10CreateDevice) X(DXGID3D10CreateLayeredDevice) X(DXGID3D10GetLayeredDeviceSize) \
    X(DXGID3D10RegisterLayers) X(DXGIDeclareAdapterRemovalSupport) X(DXGIDisableVBlankVirtualization) X(DXGIDumpJournal) \
    X(DXGIGetDebugInterface1) X(DXGIReportAdapterConfiguration) X(PIXBeginCapture) X(PIXEndCapture) X(PIXGetCaptureState) \
    X(SetAppCompatStringPointer) X(UpdateHMDEmulationStatus)
#pragma section(".tfefwd", read, execute)
// jmp [rip + 0] / the target (8 bytes) / 2 bytes of padding
#define FWD_THUNK(name) __declspec(allocate(".tfefwd")) unsigned char tfe_fwd_##name[16] = { 0xFF, 0x25, 0, 0, 0, 0 }; \
    __pragma(comment(linker, "/export:" #name "=tfe_fwd_" #name))
FWD_LIST(FWD_THUNK)
#define FWD_NAME(name) #name,
#define FWD_ADDR(name) tfe_fwd_##name,
static const char *const g_fwdName[] = { FWD_LIST(FWD_NAME) };
static unsigned char *const g_fwdThunk[] = { FWD_LIST(FWD_ADDR) };
#define FWD_N ((int)(sizeof g_fwdName / sizeof g_fwdName[0]))
// The engine's mark: a dxgi.dll that has it is a Taffer's Engine (a copy of this one renamed as the next in line would call
// itself for ever).
__declspec(dllexport) const char *TfeEngine(void);

// The plugin's record (tfe_api.h: TfePlugin). The engine has one of its own, the owner of its code changes.
typedef struct TfeLog TfeLog;
struct TfePlugin {
    char name[64];              // the DLL's file name without .dll ("tfcoop"); "engine" for the engine
    char title[80], version[32];   // SetInfo
    HMODULE mod;
    TfeLog *log;                // its own log (LogFile), NULL: the engine's
    int in;                     // TfePluginLoad returned 1
    int coop;                   // 1.10.0: SetCoop (TFE_COOP_MATCH 0, the default; TFE_COOP_LOCAL 1)
    int rec;                    // 1.10.0: its entry in the plugin list (tfe_plugins.c g_rec)
};
static TfePlugin g_engineSelf = { "engine" };
// v54: the plugin whose call into the engine is running on this thread (NULL: the engine's own work). The engine's lines
// during the call go to that plugin's log, and code it changes is recorded as its.
static __declspec(thread) TfePlugin *t_plugin;

static int g_verbose;   // v9: diagnostics in the engine's log (tfengine_debug.txt)

// v19: one write per line under a lock (lines from several threads no longer interleave), the file stops at
// 32 MB, and outside test runs one call site logs at most 20 lines per 10 s (per-frame callers can't
// flood it). Test runs keep every line: the harness reads them.
// v40: the budget is per call site (file + line), not per format string. Lines without a site (file NULL) are never
// limited. v54: one TfeLog per file (the engine's, and each plugin's own).
#define LOG_CAP_BYTES (32ull << 20)
#define LOG_SITES 512
struct TfeLog {
    FILE *f;
    int verbose;                // no limit per call site
    unsigned long long bytes;
    int full;
    ULONGLONG start;            // the first minute (start-up: many hook lines) is never limited
    SRWLOCK lock;
    struct { const char *file; int line; ULONGLONG since; unsigned n, dropped; } rate[LOG_SITES];
};
static TfeLog g_engLog = { NULL, 0, 0, 0, 0, SRWLOCK_INIT };
static void LogV(TfeLog *lg, const char *prefix, const char *file, int lineNo, const char *fmt, va_list ap)
{
    if (!lg || !lg->f) return;
    char line[4096]; SYSTEMTIME t; GetLocalTime(&t);
    int o = _snprintf_s(line, sizeof line, _TRUNCATE, "%02d:%02d:%02d.%03d ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
    if (o < 0) o = 0;
    AcquireSRWLockExclusive(&lg->lock);
    if (file && !lg->verbose && GetTickCount64() - lg->start > 60000) {
        ULONGLONG now = GetTickCount64();
        unsigned h = (unsigned)((((ULONG_PTR)file >> 3) * 31u + (unsigned)lineNo) % LOG_SITES);
        for (int i = 0; i < 8; i++, h = (h + 1) % LOG_SITES) {
            if (lg->rate[h].file && (lg->rate[h].file != file || lg->rate[h].line != lineNo)) continue;
            if (!lg->rate[h].file) { lg->rate[h].file = file; lg->rate[h].line = lineNo; lg->rate[h].since = now; }
            if (now - lg->rate[h].since > 10000) {
                if (lg->rate[h].dropped) {
                    int k = _snprintf_s(line + o, sizeof line - o, _TRUNCATE, "(%u more lines like the next were skipped) ", lg->rate[h].dropped);
                    if (k > 0) o += k;
                }
                lg->rate[h].since = now; lg->rate[h].n = 0; lg->rate[h].dropped = 0;
            }
            if (++lg->rate[h].n > 20) { lg->rate[h].dropped++; ReleaseSRWLockExclusive(&lg->lock); return; }
            break;
        }
    }
    if (prefix) { int k = _snprintf_s(line + o, sizeof line - o, _TRUNCATE, "[%s] ", prefix); if (k > 0) o += k; }
    _vsnprintf_s(line + o, sizeof line - o - 1, _TRUNCATE, fmt, ap);
    size_t len = strlen(line);
    line[len++] = '\n'; line[len] = 0;
    if (lg->bytes + len > LOG_CAP_BYTES) {
        if (!lg->full) { lg->full = 1; fputs("log full (32 MB) - nothing more is written\n", lg->f); fflush(lg->f); }
    } else {
        fwrite(line, 1, len, lg->f); fflush(lg->f);
        lg->bytes += len;
    }
    ReleaseSRWLockExclusive(&lg->lock);
}
// the engine's lines: to the log of the plugin whose call is running (t_plugin), else the engine's
#define Log(...) LogAt(__FILE__, __LINE__, __VA_ARGS__)
#define LogNet(...) LogAt(NULL, 0, __VA_ARGS__)
static void LogAt(const char *file, int lineNo, const char *fmt, ...)
{
    TfePlugin *p = t_plugin;
    va_list ap; va_start(ap, fmt);
    if (p && p->log) LogV(p->log, NULL, file, lineNo, fmt, ap);
    else LogV(&g_engLog, p ? p->name : NULL, file, lineNo, fmt, ap);
    va_end(ap);
}

// v21: the game's Saved Games folder. Windows lets the user move Saved Games (another drive, OneDrive), and the
// game follows the move, so %USERPROFILE%\Saved Games could be the wrong folder: cam_mod.ini wasn't found there
// and co-op stayed off without a word. The folder comes from the shell's own setting (User Shell Folders,
// expanded); registry only, because this runs inside DllMain.
static char g_saveDir[MAX_PATH];   // ...\Nightdive Studios\Thief Remastered
// v40: the paths come from ANSI APIs; a character outside the system code page (a user name in another script) comes
// back as '?', which no Windows file name can hold. Noted here, said in the log (plugins: api->flags).
static int g_pathLossy;
static void PathCheck(const char *p) { if (strchr(p, '?')) g_pathLossy = 1; }
static const char *SaveDir(void)
{
    if (g_saveDir[0]) return g_saveDir;
    char sg[MAX_PATH] = ""; DWORD n = sizeof sg;
    if (RegGetValueA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\User Shell Folders",
                     "{4C5C32FF-BB9D-43b0-B5B4-2D72E54EAAA4}", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, NULL, sg, &n) != ERROR_SUCCESS || !sg[0]) {
        char up[MAX_PATH];
        if (!GetEnvironmentVariableA("USERPROFILE", up, sizeof up)) return "";
        _snprintf_s(sg, sizeof sg, _TRUNCATE, "%s\\Saved Games", up);
    }
    _snprintf_s(g_saveDir, sizeof g_saveDir, _TRUNCATE, "%s\\Nightdive Studios\\Thief Remastered", sg);
    PathCheck(g_saveDir);
    return g_saveDir;
}

// Opens Saved Games\...\<name>_<process id>.log for lg (a new file each start) and removes that name's logs older than
// three days, keeping the newest few (v9, v23). v54: any name (the engine's tfengine, a plugin's own). 1 = open.
#define LOG_KEEP 5
static int OpenLogFile(TfeLog *lg, const char *name)
{
    const char *dir = SaveDir();
    char path[MAX_PATH];
    if (!dir[0] || lg->f) return lg->f != NULL;
    _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\%s_%lu.log", dir, name, GetCurrentProcessId());
    lg->f = _fsopen(path, "w", _SH_DENYNO);   // readable while the game runs
    lg->start = GetTickCount64();
    char pat[MAX_PATH]; WIN32_FIND_DATAA fd;
    char mine[96]; _snprintf_s(mine, sizeof mine, _TRUNCATE, "%s_%lu.log", name, GetCurrentProcessId());
    struct { ULONGLONG t; char name[MAX_PATH]; } keep[LOG_KEEP - 1];   // the newest others, newest first
    int kept = 0;
    _snprintf_s(pat, sizeof pat, _TRUNCATE, "%s\\%s_*.log", dir, name);
    HANDLE h = FindFirstFileA(pat, &fd);
    if (h != INVALID_HANDLE_VALUE) {
        FILETIME now; GetSystemTimeAsFileTime(&now);
        ULONGLONG n = ((ULONGLONG)now.dwHighDateTime << 32) | now.dwLowDateTime;
        size_t nl = strlen(name);
        do {
            if (!_stricmp(fd.cFileName, mine)) continue;
            // <name>_<digits>.log only: "tfengine_*" must not take another name that starts the same way
            const char *d = fd.cFileName + nl + 1; while (*d >= '0' && *d <= '9') d++;
            if (d == fd.cFileName + nl + 1 || _stricmp(d, ".log") != 0) continue;
            ULONGLONG t = ((ULONGLONG)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
            char drop[MAX_PATH] = "";
            if (n > t && n - t > 3ull * 24 * 3600 * 10000000) {
                strcpy_s(drop, sizeof drop, fd.cFileName);
            } else {
                int i = kept;                                    // insert by age; whatever falls off the end goes
                while (i > 0 && keep[i - 1].t < t) i--;
                if (i < LOG_KEEP - 1) {
                    if (kept == LOG_KEEP - 1) strcpy_s(drop, sizeof drop, keep[kept - 1].name);
                    else kept++;
                    memmove(&keep[i + 1], &keep[i], (kept - 1 - i) * sizeof keep[0]);
                    keep[i].t = t; strcpy_s(keep[i].name, sizeof keep[i].name, fd.cFileName);
                } else {
                    strcpy_s(drop, sizeof drop, fd.cFileName);
                }
            }
            if (drop[0]) {
                char old[MAX_PATH];
                _snprintf_s(old, sizeof old, _TRUNCATE, "%s\\%s", dir, drop);
                DeleteFileA(old);
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    return lg->f != NULL;
}
static void OpenLog(void) { OpenLogFile(&g_engLog, "tfengine"); }

// the exe's image (EngineInit). Co-op has its own g_img, set only once co-op's addresses checked out: co-op code
// tests it before touching game memory, so the engine layer never sets that one.
static unsigned char *g_exe;
static char g_gameDir[MAX_PATH];   // the folder of Thief1Remastered.exe (EngineInit)

static int FlagFile(const char *name)
{
    char path[MAX_PATH];
    if (!SaveDir()[0]) return 0;
    _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\%s", SaveDir(), name);
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

// v40: the precise clock in microseconds. Was count / (freq / 1000000) in whole numbers: 19% fast on a 3.58 MHz timer.
static ULONGLONG NowUs(void)
{
    static LARGE_INTEGER qpf;
    LARGE_INTEGER qn;
    if (!qpf.QuadPart) QueryPerformanceFrequency(&qpf);
    QueryPerformanceCounter(&qn);
    ULONGLONG q = (ULONGLONG)qn.QuadPart, f = (ULONGLONG)qpf.QuadPart;
    return q / f * 1000000ull + q % f * 1000000ull / f;
}

#include "tfe_sigs.h"   // v53: the engine's game addresses by byte pattern (sigs/make_sigs.py, sigs/tfe_sigs.txt)
#include "tfe_sigs.c"   // the resolver (any table) and the engine's table: EngineSigsExe

// --- code patches (v40) ----------------------------------------------------------------------------------------
// Every trampoline lives in a shared code cave: 64 KB within reach (rel32) of the code it serves, searched below and
// above it, execute-read-write only while one trampoline is written (CaveOpen .. CaveClose, under a lock), execute-read
// otherwise. Before, each trampoline had a 64 KB read-write-execute block of its own for the whole session, searched
// upward only, and the reach was checked after it was written (and the block leaked when it failed). A cave serves
// every site within reach; a site out of reach of all of them (a mission DLL far away) gets another.
#define CAVE_SIZE 0x10000
#define CAVE_MAX 4
static struct { unsigned char *base; size_t used; } g_cave[CAVE_MAX];
static int g_caves, g_caveCur = -1;
static SRWLOCK g_caveLock = SRWLOCK_INIT;
static int Rel32Ok(const unsigned char *from, const unsigned char *to)
{
    long long d = (long long)(to - from);
    return d > -0x7FF00000LL && d < 0x7FF00000LL;   // a margin for the few bytes around a site
}
// free memory within rel32 reach of target, the nearest first, below or above it
static unsigned char *NearFree(unsigned char *target, size_t size, DWORD prot)
{
    SYSTEM_INFO si; GetSystemInfo(&si);
    ULONG_PTR gran = si.dwAllocationGranularity, t = (ULONG_PTR)target;
    for (ULONG_PTR off = gran; off < 0x7FE00000; off += gran)
        for (int up = 0; up < 2; up++) {
            if (!up && t < off + gran) continue;
            ULONG_PTR a = (up ? t + off : t - off) & ~(gran - 1);
            unsigned char *p = (unsigned char *)VirtualAlloc((void *)a, size, MEM_RESERVE | MEM_COMMIT, prot);
            if (!p) continue;
            if (Rel32Ok(target, p) && Rel32Ok(target, p + size)) return p;
            VirtualFree(p, 0, MEM_RELEASE);
        }
    return NULL;
}
// room for a trampoline of up to max bytes within reach of at: the cave is writable and locked until CaveClose
static unsigned char *CaveOpen(unsigned char *at, size_t max)
{
    AcquireSRWLockExclusive(&g_caveLock);
    int k = -1;
    for (int i = 0; i < g_caves && k < 0; i++) {
        unsigned char *p = g_cave[i].base + g_cave[i].used;
        if (g_cave[i].used + max <= CAVE_SIZE && Rel32Ok(at, p) && Rel32Ok(at, p + max)) k = i;
    }
    if (k < 0 && g_caves < CAVE_MAX) {
        unsigned char *b = NearFree(at, CAVE_SIZE, PAGE_EXECUTE_READ);
        if (b) { k = g_caves++; g_cave[k].base = b; g_cave[k].used = 0; }
    }
    DWORD old;
    if (k < 0 || !VirtualProtect(g_cave[k].base, CAVE_SIZE, PAGE_EXECUTE_READWRITE, &old)) {
        DWORD e = GetLastError();
        ReleaseSRWLockExclusive(&g_caveLock);
        Log("ERROR patch: no code cave within reach of %p (%d caves, error %lu)", at, g_caves, k < 0 ? 0 : e);
        return NULL;
    }
    g_caveCur = k;
    return g_cave[k].base + g_cave[k].used;
}
// the trampoline from t up to end is written: the cave goes back to execute-read and the lock is released
static void CaveClose(unsigned char *t, unsigned char *end)
{
    int k = g_caveCur;
    g_cave[k].used = ((size_t)(end - g_cave[k].base) + 15) & ~(size_t)15;
    DWORD old;
    int ok = VirtualProtect(g_cave[k].base, CAVE_SIZE, PAGE_EXECUTE_READ, &old);
    FlushInstructionCache(GetCurrentProcess(), t, (SIZE_T)(end - t));
    g_caveCur = -1;
    ReleaseSRWLockExclusive(&g_caveLock);
    if (!ok) Log("ERROR patch: the code cave stays writable (error %lu)", GetLastError());
}
static unsigned char *DataNear(unsigned char *at, size_t n)   // read-write data within rel32 reach (the resend timer)
{
    unsigned char *d = NearFree(at, n, PAGE_READWRITE);
    if (!d) Log("ERROR patch: no memory within reach of %p for data", at);
    return d;
}

// Suspend every other thread of the game, making sure none is executing inside the bytes we patch. v40: a thread of
// this process that can't be opened or paused fails it (it was counted as safe); one that ended since the snapshot is
// fine. Nothing here may log or allocate while threads are paused (one of them may hold the lock).
// v41 (review): on failure *why / *tid / *err say what failed (the caller logs it once the threads run again).
static int SuspendOthers(HANDLE *hs, int max, unsigned char *lo, unsigned char *hi, const char **why, DWORD *tid, DWORD *err)
{
    *why = "?"; *tid = 0; *err = 0;
    for (int attempt = 0; attempt < 50; attempt++) {
        int n = 0, bad = 0, fail = 0;
        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE) { *why = "CreateToolhelp32Snapshot"; *err = GetLastError(); return -1; }
        THREADENTRY32 te; te.dwSize = sizeof te;
        DWORD me = GetCurrentThreadId(), pid = GetCurrentProcessId();
        if (Thread32First(snap, &te)) do {
            if (te.th32OwnerProcessID != pid || te.th32ThreadID == me) continue;
            if (n >= max) { fail = 1; *why = "too many threads"; *tid = te.th32ThreadID; *err = (DWORD)max; break; }
            HANDLE h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | SYNCHRONIZE, FALSE, te.th32ThreadID);
            if (!h) {
                DWORD e = GetLastError();
                if (e != ERROR_INVALID_PARAMETER) { fail = 1; *why = "OpenThread"; *tid = te.th32ThreadID; *err = e; break; }
                continue;   // invalid: it ended
            }
            if (SuspendThread(h) == (DWORD)-1) {
                DWORD e = GetLastError();
                int ended = WaitForSingleObject(h, 0) == WAIT_OBJECT_0;
                CloseHandle(h);
                if (!ended) { fail = 1; *why = "SuspendThread"; *tid = te.th32ThreadID; *err = e; break; }
                continue;
            }
            CONTEXT c; c.ContextFlags = CONTEXT_CONTROL;
            if (GetThreadContext(h, &c) && (unsigned char *)c.Rip >= lo && (unsigned char *)c.Rip < hi) bad = 1;
            hs[n++] = h;
        } while (Thread32Next(snap, &te));
        CloseHandle(snap);
        if (!bad && !fail) return n;
        for (int i = 0; i < n; i++) { ResumeThread(hs[i]); CloseHandle(hs[i]); }
        if (fail) return -1;
        Sleep(1);
    }
    *why = "a thread stayed inside the patched bytes (50 tries)";
    return -1;
}

// v40: the one way code (or a vtable) is changed: every other thread paused (none inside the bytes), the protection
// checked and put back, the threads resumed whatever happened. 1 = written. Was copied about nine times, and none
// checked VirtualProtect (a failure faulted with every other thread suspended).
// v41: set while the exe hasn't reached its own code (DllMain's attach; v54: until the plugins have loaded, see
// tfe_plugins.c): no other thread can be inside game code, so the pause is skipped (each thread snapshot cost ~45 ms).
static volatile LONG g_loaderPhase;
// v41 (review): one writer at a time: two threads pausing each other at once would leave both suspended. Initialised
// first thing in DllMain. v54: it also guards the owner records and the hook sites below (it is re-entrant).
static CRITICAL_SECTION g_codeCs;

// v54: who changed which bytes. Every write is recorded under its owner (the plugin whose call is running, else the
// engine); a write into bytes another owner changed is refused, unless it comes from the shared hooks (HookDetour,
// HookWrap, HookSlot), which chain the owners instead. Two plugins patching the same instructions would otherwise break
// each other in ways no log would explain.
#define OWN_MAX 1024
static struct { unsigned char *lo, *hi; TfePlugin *owner; } g_own[OWN_MAX];
static int g_owns;
static int g_ownWarned;
static __declspec(thread) int t_shared;   // the write comes from a shared hook (no owner check)
static TfePlugin *CodeOwner(void) { return t_plugin ? t_plugin : &g_engineSelf; }
static TfePlugin *OwnClash(unsigned char *lo, unsigned char *hi, TfePlugin *me)   // under g_codeCs
{
    for (int i = 0; i < g_owns; i++) if (g_own[i].owner != me && lo < g_own[i].hi && g_own[i].lo < hi) return g_own[i].owner;
    return NULL;
}
static void OwnAdd(unsigned char *lo, unsigned char *hi, TfePlugin *me)   // under g_codeCs
{
    for (int i = 0; i < g_owns; i++)
        if (g_own[i].owner == me && lo <= g_own[i].hi && g_own[i].lo <= hi) {   // touching one of its own: one record
            if (lo < g_own[i].lo) g_own[i].lo = lo;
            if (hi > g_own[i].hi) g_own[i].hi = hi;
            return;
        }
    if (g_owns < OWN_MAX) { g_own[g_owns].lo = lo; g_own[g_owns].hi = hi; g_own[g_owns].owner = me; g_owns++; }
    else if (!g_ownWarned) { g_ownWarned = 1; Log("patch: more than %d separate changes - the ones after aren't checked against other plugins'", OWN_MAX); }
}

static int WriteCode(unsigned char *at, const void *bytes, size_t n, const char *what)
{
    static HANDLE hs[1024];   // under g_codeCs
    const char *why = ""; DWORD ftid = 0, ferr = 0;
    EnterCriticalSection(&g_codeCs);
    TfePlugin *me = CodeOwner(), *other = t_shared ? NULL : OwnClash(at, at + n, me);
    if (other) {
        LeaveCriticalSection(&g_codeCs);
        Log("ERROR %s: those bytes (%p) were changed by %s already - not patched", what, at, other->name);
        return 0;
    }
    int cnt = g_loaderPhase ? 0 : SuspendOthers(hs, 1024, at, at + n, &why, &ftid, &ferr);
    if (cnt < 0) {
        LeaveCriticalSection(&g_codeCs);
        Log("ERROR %s: could not pause the other threads (%s, thread %lu, error %lu) - not patched", what, why, ftid, ferr);
        return 0;
    }
    DWORD old, err = 0;
    int ok = VirtualProtect(at, n, PAGE_EXECUTE_READWRITE, &old);
    if (ok) {
        memcpy(at, bytes, n);
        DWORD tmp; VirtualProtect(at, n, old, &tmp);
        FlushInstructionCache(GetCurrentProcess(), at, n);
    } else err = GetLastError();
    for (int i = 0; i < cnt; i++) { ResumeThread(hs[i]); CloseHandle(hs[i]); }
    if (ok) OwnAdd(at, at + n, me);
    LeaveCriticalSection(&g_codeCs);
    if (!ok) Log("ERROR %s: VirtualProtect failed (%lu) - not patched", what, err);
    return ok;
}
// a 5-byte jmp at at to t, then nops up to n bytes (the rest of the instructions it replaces)
static int WriteJump(unsigned char *at, unsigned char *t, size_t n, const char *what)
{
    unsigned char patch[16];
    if (n < 5 || n > sizeof patch) return 0;
    memset(patch, 0x90, sizeof patch);
    patch[0] = 0xE9; *(int *)(patch + 1) = (int)(t - (at + 5));
    return WriteCode(at, patch, n, what);
}

static int PatchVerified(unsigned char *at, const unsigned char *expect, const unsigned char *repl, size_t n, const char *what)
{
    if (memcmp(at, expect, n) != 0) { Log("ERROR %s: original bytes differ - not patching", what); return 0; }
    if (!WriteCode(at, repl, n, what)) return 0;
    Log("%s: patched at %p", what, at);
    return 1;
}

// --- call-outs ---------------------------------------------------------------------------------------------------
// The call-out (v40 EntryDetour's trampoline): fn is called with rcx = the original rcx (argReg 0) or r8 (argReg 2),
// the other argument registers as they were. useResult: 1 = rax replaces rcx before the code after it runs, 2 = rax
// replaces rdx, 3 = gate: when fn returns nonzero the function returns fn's result minus 1 at once. | 0x10: xmm0-3
// (float arguments) are kept across fn. Emitted at p; returns the end.
static unsigned char *EmitCallout(unsigned char *p, void *fn, int argReg, int useResult)
{
    int keepXmm = (useResult & 0x10) != 0;
    useResult &= 0xF;
    unsigned char frame = keepXmm ? 0x68 : 0x28;
    *p++ = 0x51; *p++ = 0x52; *p++ = 0x41; *p++ = 0x50; *p++ = 0x41; *p++ = 0x51;   // push rcx, rdx, r8, r9
    *p++ = 0x48; *p++ = 0x83; *p++ = 0xEC; *p++ = frame;                            // sub rsp,28h/68h (aligned)
    if (keepXmm) for (int x = 0; x < 4; x++) {                                      // movdqu [rsp+28h+16x],xmmx
        *p++ = 0xF3; *p++ = 0x0F; *p++ = 0x7F; *p++ = (unsigned char)(0x44 | (x << 3)); *p++ = 0x24; *p++ = (unsigned char)(0x28 + 16 * x);
    }
    if (argReg == 2) { *p++ = 0x4C; *p++ = 0x89; *p++ = 0xC1; }                     // mov rcx,r8
    *p++ = 0x48; *p++ = 0xB8; *(unsigned long long *)p = (unsigned long long)(ULONG_PTR)fn; p += 8;
    *p++ = 0xFF; *p++ = 0xD0;                                                       // call rax
    if (keepXmm) for (int x = 0; x < 4; x++) {                                      // movdqu xmmx,[rsp+28h+16x]
        *p++ = 0xF3; *p++ = 0x0F; *p++ = 0x6F; *p++ = (unsigned char)(0x44 | (x << 3)); *p++ = 0x24; *p++ = (unsigned char)(0x28 + 16 * x);
    }
    *p++ = 0x48; *p++ = 0x83; *p++ = 0xC4; *p++ = frame;                            // add rsp,28h/68h
    *p++ = 0x41; *p++ = 0x59; *p++ = 0x41; *p++ = 0x58; *p++ = 0x5A; *p++ = 0x59;   // pop r9, r8, rdx, rcx
    if (useResult == 1) { *p++ = 0x48; *p++ = 0x89; *p++ = 0xC1; }                  // mov rcx,rax
    if (useResult == 2) { *p++ = 0x48; *p++ = 0x89; *p++ = 0xC2; }                  // mov rdx,rax
    if (useResult == 3) {                                                           // test eax,eax / jz +4
        *p++ = 0x85; *p++ = 0xC0; *p++ = 0x74; *p++ = 0x04;
        *p++ = 0x8D; *p++ = 0x40; *p++ = 0xFF; *p++ = 0xC3;                         // lea eax,[rax-1] / ret
    }
    return p;
}
static unsigned char *EmitJmp(unsigned char *p, unsigned char *to)   // jmp to (rel32 when in reach, else through [rip])
{
    if (Rel32Ok(p + 5, to)) { *p++ = 0xE9; *(int *)p = (int)(to - (p + 4)); return p + 4; }
    *p++ = 0xFF; *p++ = 0x25; *(int *)p = 0; p += 4;
    *(unsigned long long *)p = (unsigned long long)(ULONG_PTR)to; return p + 8;
}
static int CodeSame(const unsigned char *at, const unsigned char *orig, int len, const char *what)   // 1 = at starts with orig
{
    __try { if (memcmp(at, orig, len) != 0) { Log("ERROR %s: original bytes differ - not installed", what); return 0; } }
    __except (EXCEPTION_EXECUTE_HANDLER) { Log("ERROR %s: the code isn't readable - not installed", what); return 0; }
    return 1;
}
// The call-out on its own, ending in the original first instruction(s) and a jump back: the caller writes the jump to it
// (for code that is unloaded and loaded again, such as a mission DLL: no shared site). len 5..15 bytes of whole
// instructions, none RIP-relative.
static unsigned char *DetourBuild(unsigned char *at, const unsigned char *orig, int len, void *fn, int argReg, int useResult, const char *what)
{
    if (len < 5 || len > 15 || !CodeSame(at, orig, len, what)) return NULL;
    unsigned char *t = CaveOpen(at, 192);
    if (!t) return NULL;
    unsigned char *p = EmitCallout(t, fn, argReg, useResult);
    memcpy(p, orig, len); p += len;                                                 // the original first instruction(s)
    p = EmitJmp(p, at + len);                                                       // and back
    CaveClose(t, p);
    return t;
}

// --- shared hooks (v54) ------------------------------------------------------------------------------------------
// A hook site is a function entry that one or more owners hook. The first hook moves the entry's first len bytes into
// a trampoline (the original: those instructions, then a jump back) and puts a jump at the entry; each hook's code goes
// on to what the entry led to before it (site.target), and the entry then leads to the new hook. So the last hook in
// runs first, and every hook reaches the original unless a gate returns early. Before v54: EntryDetour / CoreWrap, one
// owner per entry (a second one failed on the changed bytes).
#define SITE_MAX 128
#define SITE_FNS 16
static struct { unsigned char *at; int len; unsigned char orig[16]; unsigned char *target; int hooks; void *fn[SITE_FNS]; } g_site[SITE_MAX];
static int g_sites;
// (review) the same fn twice on one site would call itself through its own *next (a wrap) or run twice (a detour)
static int SiteHas(int i, void *fn, const char *what)
{
    for (int k = 0; k < g_site[i].hooks && k < SITE_FNS; k++)
        if (g_site[i].fn[k] == fn) { Log("ERROR %s: that function hooks this place already - not installed again", what); return 1; }
    return 0;
}
// The site at at (made when it is new: bytes checked, original trampoline built; the entry is written by SiteLead).
// Under g_codeCs. -1 when not possible (logged).
static int SiteGet(unsigned char *at, const unsigned char *orig, int len, const char *what)
{
    if (len < 5 || len > 15) { Log("ERROR %s: %d bytes can't be moved (5 to 15) - not installed", what, len); return -1; }
    for (int i = 0; i < g_sites; i++) {
        if (g_site[i].at != at) continue;
        // hooked already: orig is checked against the bytes the first hook moved (and the code after them, if longer)
        int n = len < g_site[i].len ? len : g_site[i].len;
        if (memcmp(g_site[i].orig, orig, n) != 0) { Log("ERROR %s: original bytes differ - not installed", what); return -1; }
        if (len > n && !CodeSame(at + n, orig + n, len - n, what)) return -1;
        return i;
    }
    if (g_sites >= SITE_MAX) { Log("ERROR %s: too many hooked functions (%d) - not installed", what, SITE_MAX); return -1; }
    if (!CodeSame(at, orig, len, what)) return -1;
    TfePlugin *other = OwnClash(at, at + len, CodeOwner());
    if (other) { Log("ERROR %s: those bytes (%p) were changed by %s already - not installed", what, at, other->name); return -1; }
    unsigned char *t = CaveOpen(at, 32);
    if (!t) return -1;
    unsigned char *p = t;
    memcpy(p, orig, len); p += len;
    p = EmitJmp(p, at + len);
    CaveClose(t, p);
    int i = g_sites++;
    g_site[i].at = at; g_site[i].len = len; memcpy(g_site[i].orig, orig, len); g_site[i].target = t; g_site[i].hooks = 0;
    return i;
}
// the entry now leads to stub (which goes on to the old target), for fn. Under g_codeCs. 1 = written. Only the jump's 5
// bytes are written (the rest of the moved instructions is never reached; as EntryDetour did), but the record covers all
// len bytes, so no other owner writes into them.
static int SiteLead(int i, unsigned char *stub, void *fn, const char *what)
{
    t_shared = 1;
    int ok = WriteJump(g_site[i].at, stub, 5, what);
    t_shared = 0;
    if (!ok) return 0;
    if (!g_site[i].hooks) OwnAdd(g_site[i].at, g_site[i].at + g_site[i].len, CodeOwner());
    if (g_site[i].hooks < SITE_FNS) g_site[i].fn[g_site[i].hooks] = fn;
    g_site[i].target = stub;
    g_site[i].hooks++;
    return 1;
}
// A call-out at a function's entry (see EmitCallout for argReg / useResult), shared with any other owner's. 1 = in.
static int HookDetour(unsigned char *at, const unsigned char *orig, int len, void *fn, int argReg, int useResult, const char *what)
{
    EnterCriticalSection(&g_codeCs);
    int i = SiteGet(at, orig, len, what), ok = 0;
    if (i >= 0 && !SiteHas(i, fn, what)) {
        unsigned char *t = CaveOpen(at, 192);
        if (t) {
            unsigned char *p = EmitJmp(EmitCallout(t, fn, argReg, useResult), g_site[i].target);
            CaveClose(t, p);
            ok = SiteLead(i, t, fn, what);
        }
    }
    LeaveCriticalSection(&g_codeCs);
    return ok;
}
// The whole function replaced by fn; *next runs what the entry led to before (another owner's hook, or the original).
// *next is set before the entry leads to fn (a thread entering at once finds it). Returns *next; NULL when not in (logged;
// *next is then left as it was: a refused second wrap must not cut the first one's chain).
static void *HookWrap(unsigned char *at, const unsigned char *orig, int len, void *fn, void *volatile *next, const char *what)
{
    EnterCriticalSection(&g_codeCs);
    int i = SiteGet(at, orig, len, what);
    void *r = NULL;
    if (i >= 0 && !SiteHas(i, fn, what)) {
        unsigned char *t = CaveOpen(at, 16);
        if (t) {
            unsigned char *p = t;
            *p++ = 0xFF; *p++ = 0x25; *(int *)p = 0; p += 4;                        // jmp [rip+0]
            *(unsigned long long *)p = (unsigned long long)(ULONG_PTR)fn; p += 8;   // dq fn
            CaveClose(t, p);
            void *was = *next;
            *next = g_site[i].target;
            if (SiteLead(i, t, fn, what)) r = *next; else *next = was;
        }
    }
    LeaveCriticalSection(&g_codeCs);
    return r;
}
// A function pointer (a vtable slot, a handler) replaced by fn; *next gets what was there, set before the swap. Any
// number of owners can take one slot, each calling its *next. 1 = in.
#define SLOT_MAX 256
static struct { void **slot; void *fn; } g_slotFn[SLOT_MAX];   // (review) fn already on a slot further down its chain
static int g_slotFns;
static int HookSlot(void **slot, void *fn, void *volatile *next, const char *what)
{
    EnterCriticalSection(&g_codeCs);
    void *was = NULL;
    int bad = 0;
    __try { was = *slot; } __except (EXCEPTION_EXECUTE_HANDLER) { bad = 1; }   // (review) a bad pointer must not keep the lock
    if (bad) { LeaveCriticalSection(&g_codeCs); Log("ERROR %s: the slot isn't readable - not installed", what); return 0; }
    for (int k = 0; k < g_slotFns; k++)
        if (g_slotFn[k].slot == slot && g_slotFn[k].fn == fn) {   // in already: again would call itself (*next left alone)
            LeaveCriticalSection(&g_codeCs);
            if (was != fn) Log("ERROR %s: that function hooks this slot already - not installed again", what);
            return was == fn;
        }
    __try { *next = was; } __except (EXCEPTION_EXECUTE_HANDLER) { bad = 1; }
    if (bad) { LeaveCriticalSection(&g_codeCs); Log("ERROR %s: next isn't writable memory - not installed", what); return 0; }
    t_shared = 1;
    int ok = WriteCode((unsigned char *)slot, &fn, sizeof fn, what);
    t_shared = 0;
    if (ok && g_slotFns < SLOT_MAX) { g_slotFn[g_slotFns].slot = slot; g_slotFn[g_slotFns].fn = fn; g_slotFns++; }
    LeaveCriticalSection(&g_codeCs);
    return ok;
}

// --- quest data from the proxy (v11) ---------------------------------------------------------------------
// IQuestData (service manager QueryInterface): +0x10 Release, +0x18 Create(name, value, type 0 mission /
// 1 campaign), +0x20 Set(name, value), +0x28 Get(name), +0x30 Exists(name), +0x40 Iter(type) -> iterator with
// +0x18 Done() (0 = more), +0x20 Next(), +0x28 Name(), +0x30 Value() (quest_data_list 0x46C2E0, shop setup 0x2B0070).
static void **QuestIface(void)
{
    if (!RVA_SERVICE_MGR || !RVA_IID_QUESTDATA) return NULL;   // v46: each user of the engine layer checks its own
    void **mgr = *(void ** volatile *)(g_exe + RVA_SERVICE_MGR), **q = NULL;
    if (!mgr) return NULL;
    typedef int (*QIFn)(void *, const void *, void ***);
    if ((*(QIFn **)mgr)[0](mgr, g_exe + RVA_IID_QUESTDATA, &q) != 0) return NULL;
    return q;
}
static void QuestRelease(void **q) { if (q) (*(unsigned long (***)(void *))q)[0x10 / 8](q); }
static int QuestGet(void **q, const char *n) { return (*(int (***)(void *, const char *))q)[0x28 / 8](q, n); }
static int QuestExists(void **q, const char *n) { return (*(int (***)(void *, const char *))q)[0x30 / 8](q, n); }
static void QuestPut(void **q, const char *n, int v, int type)   // set, or create with that type
{
    if (QuestExists(q, n)) (*(int (***)(void *, const char *, int))q)[0x20 / 8](q, n, v);
    else (*(int (***)(void *, const char *, int, int))q)[0x18 / 8](q, n, v, type);
}
static void **ServiceIface(unsigned rvaIid)
{
    if (!RVA_SERVICE_MGR || !rvaIid) return NULL;   // v46
    void **mgr = *(void ** volatile *)(g_exe + RVA_SERVICE_MGR), **i = NULL;
    if (!mgr) return NULL;
    typedef int (*QIFn)(void *, const void *, void ***);
    if ((*(QIFn **)mgr)[0](mgr, g_exe + rvaIid, &i) != 0) return NULL;
    return i;
}

static int CodeHas(const unsigned char *f, size_t within, const char *bytes, size_t n)
{
    for (size_t i = 0; i + n <= within; i++) if (memcmp(f + i, bytes, n) == 0) return 1;
    return 0;
}

// Dark console command descriptor (0x28 bytes): name, type (0 = no argument, 5 = string argument),
// function, help text, flags (ANDed with a global mask at dispatch: 0 = never runs; the engine uses -1).
typedef TfeDarkCmd DarkCmd;   // v54: tfe_api.h

// The Kex console (kex.execute from the menu's Lua, the ~ console) has its own command list and doesn't
// see Dark's command tables: "Unknown command: tfcoop_ui" (run c1). Its commands are nodes
// { name, next, fn(void), 0 } appended by static initialisers (e.g. 0x11A60 for net_host) to the list at
// console+0x10040 (head) / +0x10048 (tail); console = 0x13E0F0(). A command reads its argument text from
// the args object [0x19C4E40]: +0x10 char*, +0x18 length (net_client's wrapper 0x3366D0 via 0x214E0).
typedef TfeKexCmd KexCmd;
static void KexArgs(char *out, size_t n)
{
    out[0] = 0;
    if (!RVA_KEX_ARGS_PTR) return;   // v46
    __try {
        unsigned char *a = *(unsigned char **)(g_exe + RVA_KEX_ARGS_PTR);
        const char *s = a ? *(const char **)(a + 0x10) : NULL;
        size_t len = a ? *(size_t *)(a + 0x18) : 0;
        if (s && len) { if (len >= n) len = n - 1; memcpy(out, s, len); out[len] = 0; }
    } __except (EXCEPTION_EXECUTE_HANDLER) { out[0] = 0; }
}

// --- console commands (v46: the table work out of co-op's RegisterCommands) -------------------------------------
// Dark's command sets: a count (RVA_CMD_SETS), a table of set pointers (RVA_CMD_TABLE) and each set's size
// (RVA_CMD_COUNTS). A set added here runs like the game's own (scripts: Debug.Command). Game thread only.
// Returns the set's number, -2 when it is in already, -1 when the table is full or unknown.
static int CoreAddDarkCmds(DarkCmd *set, int n)
{
    int *sets = (int *)(g_exe + RVA_CMD_SETS);
    void **table = (void **)(g_exe + RVA_CMD_TABLE);
    int *counts = (int *)(g_exe + RVA_CMD_COUNTS);
    if (!RVA_CMD_SETS || !RVA_CMD_TABLE || !RVA_CMD_COUNTS) { Log("commands: the command table wasn't found - not registering"); return -1; }
    if (*sets < 0 || *sets >= 0x100) { Log("commands: table full or unknown (%d) - not registering", *sets); return -1; }
    for (int i = 0; i < *sets; i++) if (table[i] == (void *)set) return -2;
    table[*sets] = set;
    counts[*sets] = n;
    (*sets)++;
    return *sets - 1;
}
// a command of any set (the game's own too), NULL when there is none. Game thread only.
static DarkCmd *CoreDarkCmdFind(const char *name)
{
    if (!RVA_CMD_SETS || !RVA_CMD_TABLE || !RVA_CMD_COUNTS) return NULL;
    int sets = *(int *)(g_exe + RVA_CMD_SETS);
    void **table = (void **)(g_exe + RVA_CMD_TABLE);
    int *counts = (int *)(g_exe + RVA_CMD_COUNTS);
    for (int i = 0; i < sets && i < 0x100; i++) {
        DarkCmd *c = (DarkCmd *)table[i];
        for (int j = 0; c && j < counts[i]; j++) if (c[j].name && strcmp(c[j].name, name) == 0) return &c[j];
    }
    return NULL;
}
// the Kex console's list: cmds appended (each node's next is ours to set). Game thread only, once per list. 1 = in.
static int CoreAddKexCmds(KexCmd *cmds, int n)
{
    if (!RVA_KEX_CONSOLE_FN || !OFF_KEX_HEAD || !OFF_KEX_TAIL) return 0;
    __try {
        unsigned char *con = ((unsigned char *(*)(void))(g_exe + RVA_KEX_CONSOLE_FN))();
        KexCmd **head = (KexCmd **)(con + OFF_KEX_HEAD), **tail = (KexCmd **)(con + OFF_KEX_TAIL);
        for (int i = 0; i < n; i++) {
            KexCmd *c = &cmds[i];
            c->next = NULL;
            if (!*head) *head = c;
            if (*tail) (*tail)->next = c;
            *tail = c;
        }
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}

// --- the engine's settings (v49) -----------------------------------------------------------------------------------
// Saved Games\...\tfengine.txt: one "key=value" a line ('#' starts a comment). Read once at start-up (EngineInit); a
// missing file or key means the default. v52: the settings page writes it (EngineSettingPut); comments and unknown keys stay.
#define TFE_VERSION "1.11.0"   // Taffer's Engine's version (the start-up log line, the settings page's Engine tab, api->engineVersion)
#define TFE_SETTINGS_MAX 32768   // v59: the mods' settings too
static char g_tfeSettings[TFE_SETTINGS_MAX];
static int g_tfeSettingsCut;   // v52 (review): the file is longer than the buffer - never written back (it would lose the rest)
static SRWLOCK g_tfeSetLock = SRWLOCK_INIT;   // v59 (review): plugins read from their own threads while the page writes
static void EngineSettingsLoad(void)
{
    char path[MAX_PATH];
    g_tfeSettings[0] = 0;
    g_tfeSettingsCut = 0;
    if (!SaveDir()[0]) return;
    _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\tfengine.txt", SaveDir());
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD n = 0;
    if (!ReadFile(h, g_tfeSettings, TFE_SETTINGS_MAX - 1, &n, NULL)) n = 0;
    LARGE_INTEGER size;
    if (GetFileSizeEx(h, &size) && size.QuadPart > (LONGLONG)n) g_tfeSettingsCut = 1;
    CloseHandle(h);
    g_tfeSettings[n] = 0;
    if (n >= 3 && (unsigned char)g_tfeSettings[0] == 0xEF && (unsigned char)g_tfeSettings[1] == 0xBB && (unsigned char)g_tfeSettings[2] == 0xBF)
        memmove(g_tfeSettings, g_tfeSettings + 3, n - 2);   // a UTF-8 BOM (Notepad, PowerShell 5.1) would hide the first key
}
// the value of key (trimmed) into out; 0 when the key isn't there (out = def). A key given twice: the last one counts
// (a settings page can append).
static int EngineSetting(const char *key, char *out, size_t n, const char *def)
{
    size_t kl = strlen(key);
    int found = 0;
    strcpy_s(out, n, def ? def : "");
    AcquireSRWLockShared(&g_tfeSetLock);
    for (const char *l = g_tfeSettings; *l; ) {
        const char *e = l; while (*e && *e != '\n') e++;
        const char *s = l; while (s < e && (*s == ' ' || *s == '\t')) s++;
        if (*s != '#' && (size_t)(e - s) > kl && _strnicmp(s, key, kl) == 0) {
            const char *v = s + kl; while (v < e && (*v == ' ' || *v == '\t')) v++;
            if (v < e && *v == '=') {
                v++; while (v < e && (*v == ' ' || *v == '\t')) v++;
                const char *z = e; while (z > v && (z[-1] == '\r' || z[-1] == ' ' || z[-1] == '\t')) z--;
                size_t len = (size_t)(z - v); if (len >= n) len = n - 1;
                memcpy(out, v, len); out[len] = 0;
                found = 1;
            }
        }
        l = *e ? e + 1 : e;
    }
    ReleaseSRWLockShared(&g_tfeSetLock);
    return found;
}
// v52: key=value into the settings (every earlier line of that key taken out, the new one at the end) and the file
// written again (a temporary file, then moved over it). Game thread (the settings page's command). 1 = written; 0 = not
// (the setting still counts for this session). The file is read once at start-up: edits made to it while the game runs
// are replaced by the next change from the page. v59: value NULL takes the key out. Returns 0 when the change isn't even
// in memory (*kept 0: the file is longer than the buffer, or the buffer would overflow) and 0 with *kept 1 when only the
// file couldn't be written.
static int EngineSettingPutK(const char *key, const char *value, int *kept)
{
    static char buf[TFE_SETTINGS_MAX];   // the game thread (the settings page, the plugins' SettingPut)
    *kept = 0;
    if (g_tfeSettingsCut || !SaveDir()[0]) return 0;
    size_t kl = strlen(key), o = 0;
    for (const char *l = g_tfeSettings; *l; ) {
        const char *e = l; while (*e && *e != '\n') e++;
        const char *s = l; while (s < e && (*s == ' ' || *s == '\t')) s++;
        int mine = 0;
        if (*s != '#' && (size_t)(e - s) >= kl && _strnicmp(s, key, kl) == 0) {
            const char *v = s + kl; while (v < e && (*v == ' ' || *v == '\t')) v++;
            mine = v < e && *v == '=';
        }
        size_t len = (size_t)(e - l) + (*e ? 1 : 0);
        if (!mine) {
            if (o + len >= sizeof buf) return 0;
            memcpy(buf + o, l, len); o += len;
            if (!*e && len && buf[o - 1] != '\n') { if (o + 2 >= sizeof buf) return 0; buf[o++] = '\r'; buf[o++] = '\n'; }
        }
        l = e + (*e ? 1 : 0);
    }
    if (value) {
        int n = _snprintf_s(buf + o, sizeof buf - o, _TRUNCATE, "%s=%s\r\n", key, value);
        if (n < 0) return 0;
        o += (size_t)n;
    }
    AcquireSRWLockExclusive(&g_tfeSetLock);
    memcpy(g_tfeSettings, buf, o); g_tfeSettings[o] = 0;
    ReleaseSRWLockExclusive(&g_tfeSetLock);
    *kept = 1;
    char path[MAX_PATH], tmp[MAX_PATH];
    if (!SaveDir()[0]) return 0;
    _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\tfengine.txt", SaveDir());
    _snprintf_s(tmp, sizeof tmp, _TRUNCATE, "%s\\tfengine.txt.new", SaveDir());
    HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    DWORD w = 0; BOOL ok = WriteFile(h, g_tfeSettings, (DWORD)o, &w, NULL) && w == (DWORD)o;
    CloseHandle(h);
    if (!ok || !MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) { DeleteFileA(tmp); return 0; }
    return 1;
}
static int EngineSettingPut(const char *key, const char *value) { int kept; return EngineSettingPutK(key, value, &kept); }
// a number, or yes / no words (true, on, yes = 1; false, off, no = 0)
static int EngineSettingInt(const char *key, int def)
{
    char v[32];
    if (!EngineSetting(key, v, sizeof v, NULL)) return def;
    if (!_stricmp(v, "true") || !_stricmp(v, "on") || !_stricmp(v, "yes")) return 1;
    if (!_stricmp(v, "false") || !_stricmp(v, "off") || !_stricmp(v, "no")) return 0;
    return atoi(v);
}

// --- the next dxgi.dll (v63) ---------------------------------------------------------------------------------------
// FwdInit aims dxgi.dll's exports (FWD_LIST at the top): DllMain, after the settings and the log, before the game's code.
static char g_fwdChain[MAX_PATH];   // the next dxgi.dll's file name; "" = Windows' own
static int g_fwdFromChain;          // the functions it has (the rest go to Windows' dxgi.dll)
__declspec(dllexport) const char *TfeEngine(void) { return TFE_VERSION; }
static long FwdMissing(void) { return (long)0x887A0004; }   // DXGI_ERROR_UNSUPPORTED: in neither dxgi.dll
static HMODULE FwdNext(const char *file, int named)   // file in the game folder, loaded; NULL: not there or not usable
{
    if (!file[0]) return NULL;
    if (strpbrk(file, "\\/:")) { Log("ERROR dxgi: dxgiChain=%s - only a file name in the game folder can be used", file); return NULL; }
    char path[2 * MAX_PATH];
    _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\%s", g_gameDir, file);
    if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) {
        if (named) Log("ERROR dxgi: dxgiChain=%s isn't in the game folder - the game's graphics calls go to Windows' dxgi.dll", file);
        return NULL;
    }
    HMODULE m = LoadLibraryExA(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (!m) { Log("ERROR dxgi: %s couldn't be loaded (error %lu) - not used", file, GetLastError()); return NULL; }
    if (GetProcAddress(m, "TfeEngine")) { Log("ERROR dxgi: %s is a copy of Taffer's Engine - not used", file); FreeLibrary(m); return NULL; }
    return m;
}
static void FwdInit(void)
{
    WCHAR sysw[MAX_PATH];
    UINT n = GetSystemDirectoryW(sysw, MAX_PATH - 16);
    HMODULE sys = NULL;
    if (n && n < MAX_PATH - 16) { wcscat_s(sysw, MAX_PATH, L"\\dxgi.dll"); sys = LoadLibraryW(sysw); }
    if (!sys) Log("ERROR dxgi: Windows' dxgi.dll couldn't be loaded (error %lu)", GetLastError());
    char want[MAX_PATH];
    EngineSetting("dxgiChain", want, sizeof want, "");
    const char *cand[3] = { want, "dxgi_chain.dll", "dxgi_reshade.dll" };
    HMODULE next = NULL;
    for (int i = 0; i < 3 && !next; i++)
        if ((next = FwdNext(cand[i], i == 0)) != NULL) strcpy_s(g_fwdChain, sizeof g_fwdChain, cand[i]);
    int missing = 0;
    for (int i = 0; i < FWD_N; i++) {
        void *p = next ? (void *)GetProcAddress(next, g_fwdName[i]) : NULL;
        if (p) g_fwdFromChain++;
        else if (sys) p = (void *)GetProcAddress(sys, g_fwdName[i]);
        if (!p) { p = (void *)FwdMissing; missing++; }
        DWORD old, tmp;
        if (VirtualProtect(g_fwdThunk[i], 16, PAGE_EXECUTE_READWRITE, &old)) {
            memcpy(g_fwdThunk[i] + 6, &p, sizeof p);
            VirtualProtect(g_fwdThunk[i], 16, old, &tmp);
        } else Log("ERROR dxgi: %s couldn't be set up (error %lu)", g_fwdName[i], GetLastError());
    }
    FlushInstructionCache(GetCurrentProcess(), NULL, 0);
    if (next) Log("dxgi: the game's graphics calls go on to %s (%d of %d functions; the rest to Windows' dxgi.dll)", g_fwdChain, g_fwdFromChain, FWD_N);
    if (g_verbose && missing) Log("dxgi: %d function(s) in neither dxgi.dll (they answer 'unsupported')", missing);
}

// --- start-up (v46) ----------------------------------------------------------------------------------------------
// DllMain (attach), first: the code writer's lock, the game folder. g_loaderPhase stays 1 until DllMain ends.
static void EngineInit(HINSTANCE inst)
{
    g_loaderPhase = 1;
    g_exe = (unsigned char *)GetModuleHandleW(NULL);
    InitializeCriticalSection(&g_codeCs);   // v41: before any WriteCode
    DisableThreadLibraryCalls(inst);
    DWORD gn = GetModuleFileNameA(NULL, g_gameDir, MAX_PATH);
    char *gs = (gn && gn < MAX_PATH) ? strrchr(g_gameDir, '\\') : NULL;
    if (gs) *gs = 0; else g_gameDir[0] = 0;
    PathCheck(g_gameDir);   // v40
    EngineSettingsLoad();   // v49
}
