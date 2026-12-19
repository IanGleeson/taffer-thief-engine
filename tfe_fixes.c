// tfe_fixes.c: the engine's features on tfe_core.c (#included by tfe_main.c after tfe_core.c and tfe_plugins.c).
// Each one checks the addresses it needs (one not found switches that feature off, logged):
//  - the Mods page's pictures of mods in the mods folder (EngineFeatures: always);
//  - the overlay destroy fix (v47, EngineFeatures: always): destroying one script overlay item no longer blanks another;
//  - 256 overlay items (v60), pictures past 15 a frame (v61), 1024 overlay bitmaps (v62; always): scripts' overlay items;
//  - the shop icon fix (v48, EngineFeatures: always): rows scrolled in with the mouse wheel get their item pictures;
//  - the shop's lists (v49 sort, v67 a mod's "sort" block and "tags" rules, EngineFeatures): sorted and tagged for the mods;
//  - menu files from every mod (v50 tfengine.kpf's, v55 every enabled mod's, EngineFeatures): menu/ files are read from the
//    enabled mods first, every mod's modscript.lua is run, and mods add to game pages with menu/ext/<page>.lua;
//  - the shop page's row tags (v51; v67 the mods' rules): each row's tags become its classes on tfengine.kpf's shop page;
//  - the Squirrel bridge (v72, EngineFeatures): mods' scripts get a TfEngine table (version, settings, log, tfe_call's names);
//  - keys for mods' actions (v73, EngineFeatures): a mod's tfengine/actions.json rows in Controls, TfAction to the player;
//  - LogSplit (test runs): each copy's own engine log.
// v46 (16 December 2026): split out of dxgi_proxy.c, the code moved as it was.

// v52: which features went in (the settings page's Engine tab lists them)
enum { FEAT_PICTURES = 1, FEAT_OVERLAY = 2, FEAT_ICONS = 4, FEAT_LISTS = 8, FEAT_MENU = 16, FEAT_LUA = 32, FEAT_EXT = 64, FEAT_LUA_ADDRS = 128, FEAT_OVL_ITEMS = 256, FEAT_OVL_FRAME = 512, FEAT_OVL_BITMAPS = 1024, FEAT_OVL_KEEP = 2048, FEAT_DDS32 = 4096, FEAT_OVL_MENU = 8192, FEAT_OVL_HANDLERS = 16384, FEAT_OVL_ALPHA = 32768, FEAT_MAP_PAGES = 65536, FEAT_SQUIRREL = 131072, FEAT_KEYS = 262144, FEAT_KEYS_ADDRS = 524288, FEAT_TABS = 1048576, FEAT_LANG = 2097152, FEAT_READY = 4194304, FEAT_MISSION = 8388608, FEAT_OBJECTIVES = 16777216 };   // v77: FEAT_MISSION, FEAT_OBJECTIVES   // v75: FEAT_READY   // v74: FEAT_TABS, FEAT_LANG   // v73: FEAT_KEYS   // v72: FEAT_SQUIRREL   // v70: FEAT_MAP_PAGES   // v69: FEAT_OVL_ALPHA   // v68: FEAT_OVL_HANDLERS   // v66: FEAT_OVL_MENU   // v65: FEAT_DDS32   // v64: FEAT_OVL_KEEP   // v62: FEAT_OVL_BITMAPS   // v61: FEAT_OVL_FRAME   // v60: FEAT_OVL_ITEMS   // v56: FEAT_LUA (was the Kex command)
static volatile LONG g_setSeq, g_langSeq;   // v77: settings changed, languages read again (page events; "more events" below)
static void EvSettingChanged(const char *canon);
static void ShopMove(int obj, int dir);
static volatile long g_tfeFeat;
static volatile DWORD g_menuTid;   // v72 (review): the menus' thread (EmOpenWrap's first file), compared with the scripts' (Squirrel bridge)

// Test runs only (TFCOOP_LOGSPLIT, set by coop_run.ps1): two copies on one PC share Saved Games\...\kexengine.log, and
// the second one's start wiped the first one's. The name is a fixed string in the exe's .rdata; each copy gets its own
// name of the same length, kex_<pid % 100000>.log, before the engine opens it (DllMain runs before the game's code).
static void LogSplit(unsigned char *img)
{
    char v[8];
    if (!GetEnvironmentVariableA("TFCOOP_LOGSPLIT", v, sizeof v)) return;
    static const char want[] = "kexengine.log";
    __try {
        IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(img + ((IMAGE_DOS_HEADER *)img)->e_lfanew);
        IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
        for (int i = 0; i < nt->FileHeader.NumberOfSections; i++) {
            if (memcmp(sec[i].Name, ".rdata", 6) != 0) continue;
            unsigned char *p = img + sec[i].VirtualAddress + 1, *end = img + sec[i].VirtualAddress + sec[i].Misc.VirtualSize - sizeof want;
            for (; p < end; p++) {
                if (p[-1] != 0 || memcmp(p, want, sizeof want) != 0) continue;
                char name[sizeof want]; DWORD old;
                _snprintf_s(name, sizeof name, _TRUNCATE, "kex_%05lu.log", GetCurrentProcessId() % 100000);
                if (VirtualProtect(p, sizeof want, PAGE_READWRITE, &old)) {
                    memcpy(p, name, sizeof want);
                    VirtualProtect(p, sizeof want, old, &old);
                    Log("start-up: test run - this copy's engine log is %s", name);
                }
                return;
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
    Log("start-up: test run - the engine log's name wasn't found: the copies share kexengine.log");
}

// --- Mods menu pictures (v14) -------------------------------------------------------------------------
// Extras > Mods shows a mod's modimage.png through the address mod://<mod name>. For a mod in the game's
// mods folder that name is "kpf:/mods/<file>", and the menu's texture loader (kexShock2RmlContainer::
// LoadTexture) loses it while taking the address apart: its zip reader LoadBinaryFromZip_Internal(zipPath,
// name, &data, &size) is asked for "<game>\.kpf" and "<game>\.zip" (seen in a probe run), so every local mod
// got the default picture. Two detours fix it: LoadTexture's entry notes the mod file name of a
// "mod://kpf:/mods/<file>" address (for that thread), and the zip reader, given "<game>\.kpf" right after,
// is pointed at <game>\mods\<file>.kpf when that file exists. Everything else passes through untouched.
// This is always installed (it only reads, and only for the Mods page), so a mod's picture is there before the mod
// is enabled; every mod in the mods folder with a modimage.png gets its own.
static const unsigned char ZIPLOAD_BYTES[5] = { 0x48, 0x89, 0x4C, 0x24, 0x08 };   // mov [rsp+8],rcx
static const unsigned char LOADTEX_BYTES[5] = { 0x48, 0x89, 0x5C, 0x24, 0x08 };   // mov [rsp+8],rbx
static CRITICAL_SECTION g_zipCs;
static DWORD g_picThread;            // the thread that last asked LoadTexture for a mod:// picture
static char g_picName[64];           // its mod file name ("tfcoop"), "" for any other address
static char g_picPath[MAX_PATH];     // <game>\mods\<name>.kpf for the zip reader

// LoadTexture(this, out, const std::string &url): note which mod a mod://kpf:/mods/<file> address is for
static void __cdecl NoteModPicture(const unsigned long long *url)
{
    char name[64] = "";
    __try {
        const char *s = (url[3] > 15) ? (const char *)url[0] : (const char *)url;   // MSVC std::string
        size_t n = (size_t)url[2];
        if (n > 16 && n < 16 + sizeof name && _strnicmp(s, "mod://kpf:/mods/", 16) == 0) {
            memcpy(name, s + 16, n - 16); name[n - 16] = 0;
            if (strpbrk(name, "\\/:.")) name[0] = 0;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { name[0] = 0; }
    EnterCriticalSection(&g_zipCs);
    g_picThread = GetCurrentThreadId();
    strcpy_s(g_picName, sizeof g_picName, name);
    LeaveCriticalSection(&g_zipCs);
}

static const char *__cdecl ZipPathFix(const char *path)
{
    size_t n = 0;
    __try { n = path ? strlen(path) : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { return path; }
    if (n < 5 || _stricmp(path + n - 5, "\\.kpf") != 0) return path;
    const char *out = path;
    EnterCriticalSection(&g_zipCs);
    if (g_picName[0] && g_picThread == GetCurrentThreadId()) {
        _snprintf_s(g_picPath, sizeof g_picPath, _TRUNCATE, "%s\\mods\\%s.kpf", g_gameDir, g_picName);
        DWORD a = GetFileAttributesA(g_picPath);
        if (a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY)) out = g_picPath;
        Log("mods page: picture of %s %s", g_picName, (out == path) ? "- no such file in mods" : "read from the mods folder");
        g_picName[0] = 0;
    }
    LeaveCriticalSection(&g_zipCs);
    return out;
}

static void InstallModPictures(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_ZIP_LOAD || !RVA_RML_LOADTEX) { Log("mods page: the picture code isn't where expected - the default pictures stay"); return; }   // v40: optional
    // the zip reader first: if only the note got in, nothing would read it
    if (!HookDetour(img + RVA_ZIP_LOAD, ZIPLOAD_BYTES, 5, (void *)ZipPathFix, 0, 1, "mods page (zip reader)")) return;
    if (HookDetour(img + RVA_RML_LOADTEX, LOADTEX_BYTES, 5, (void *)NoteModPicture, 2, 0, "mods page (texture loader)"))
        { Log("mods page: pictures of mods in the mods folder enabled"); InterlockedOr(&g_tfeFeat, FEAT_PICTURES); }
}

// --- overlay items: destroying one blanked another (v47) --------------------------------------------------------
// Script overlay items (DarkOverlay.CreateTOverlayItem*, cDarkOverlayScrSrv) live in a 64-slot table; each slot holds a
// "drawn this frame" flag (+0) and its renderer handle (+4, -1 = none). Destroy (vtable slot 14) releases the item's
// renderer entry and then zeroes the whole slot, so the handle reads 0, not -1. A slot below the top stays in the
// table, and the per-frame pass, seeing an undrawn slot with a handle that isn't -1, releases renderer entry 0: the
// layer that owns it (often another mod's) goes blank for good. Destroying the top slot was safe (the count shrinks).
// Run ov2 (16 December 2026, no proxy): layers A, B1, B2 made in that order, B1 destroyed -> A blank, B2 fine. Mods
// that destroy and remake their items after every menu (TDS HUD, Visual Sound) blank other mods' HUD this way.
// Fix: the slot's last zero store (mov [rdi+rsi+40h],rax; rsi = table, rdi = index * 0x48) jumps to a trampoline that
// does it and then writes -1 to the handle, as Create does for a new slot. Nothing else changes: the next Create still
// takes a slot the same way, and the per-frame pass skips a slot whose handle is -1. Review: it also ends a crash - a
// script that destroyed the item it was filling (Begin, Destroy, End) had End unlock renderer entry 0 through a null
// pointer when that entry was free; End's range check turns -1 away.
static const unsigned char OVL_ZERO_BYTES[5] = { 0x48, 0x89, 0x44, 0x37, 0x40 };   // mov [rdi+rsi+40h], rax
// Destroy's own read of the handle a little before the site (0x45201D, 0x51 bytes before it in this build): with it, +4
// of the same slot (same registers) is still the renderer handle. A game update that kept the zero-fill but moved the
// handle would lose it, and the fix stays out instead of writing -1 into another field (review, 16 December 2026).
static const unsigned char OVL_HANDLE_READ[7] = { 0x8B, 0x54, 0x37, 0x04, 0x83, 0xFA, 0xFF };   // mov edx,[rdi+rsi+4] / cmp edx,-1
static void InstallOverlayDestroyFix(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_OVL_DESTROY_ZERO) { Log("overlay: Destroy's code isn't where expected - destroying an item can still blank another"); return; }
    unsigned char *at = img + RVA_OVL_DESTROY_ZERO;
    if (memcmp(at, OVL_ZERO_BYTES, sizeof OVL_ZERO_BYTES) != 0) { Log("ERROR overlay: Destroy's bytes differ - not fixed"); return; }
    if (!CodeHas(at - 0x80, 0x80, (const char *)OVL_HANDLE_READ, sizeof OVL_HANDLE_READ)) { Log("ERROR overlay: Destroy doesn't read the handle where expected - not fixed"); return; }
    unsigned char *t = CaveOpen(at, 32);
    if (!t) return;
    unsigned char *p = t;
    memcpy(p, OVL_ZERO_BYTES, sizeof OVL_ZERO_BYTES); p += sizeof OVL_ZERO_BYTES;       // the store it replaces
    *p++ = 0xC7; *p++ = 0x44; *p++ = 0x37; *p++ = 0x04; *(int *)p = -1; p += 4;          // mov dword [rdi+rsi+4], -1
    *p++ = 0xE9; *(int *)p = (int)((at + sizeof OVL_ZERO_BYTES) - (p + 4)); p += 4;       // jmp back
    CaveClose(t, p);
    if (WriteJump(at, t, sizeof OVL_ZERO_BYTES, "overlay (destroy)"))
        { Log("overlay: destroying an item no longer blanks another (trampoline %p)", t); InterlockedOr(&g_tfeFeat, FEAT_OVERLAY); }
}

// --- more overlay items: 256 instead of 64 (v60) ---------------------------------------------------------------------
// Scripts' overlay items (DarkOverlay.CreateTOverlayItem / CreateTOverlayItemFromBitmap: HUD icons, the weapon wheel ...)
// live in a static table of 64 slots of 0x48 bytes (handle = index; the count after the last used one), and create says
// "too many created" past it. The renderer behind it keeps a growing list: the table is the only cap (RE 15 December 2026).
// The table can't grow where it is (other data follows it), so it moves: a new one of OVL_ITEMS slots next to the exe, and
// every instruction that addresses it (RIP-relative leas, and [r15 + rbp*8 + table] with r15 = the image base) is pointed at
// it; create's cap (cmp ebx, 40h) goes through a cave with the new one, and the free-slot search's end address moves.
// Loops elsewhere run to the count, not to 64. The references are found by a scan of .text (each confirmed by its ModRM
// form) and have to come to the number this game build has: one more or fewer (a game update that reads the table another
// way) and nothing is changed. All the writes happen in DllMain, before any game code; one that fails undoes the rest.
#define OVL_SLOT 0x48
#define OVL_OLD 64
#define OVL_ITEMS 256
#define OVL_REFS 25            // the current build (6B1C7F6F; the old 6B10AA78 has them too): 12 RIP-relative, 13 image-relative
#define OVL_MAXREFS 64
typedef struct { unsigned char *disp; int rip; int immLen; unsigned target; } OvlRef;   // target: an RVA in the old table
static int OvlImmLen(const unsigned char *modrm)   // bytes of immediate after a RIP-relative operand; -1: not a form we know
{
    unsigned char op = modrm[-1];
    if (modrm[-2] == 0x0F) {   // two-byte opcodes: SSE moves and the like; a few take an imm8
        return (op == 0x70 || op == 0x71 || op == 0x72 || op == 0x73 || op == 0xBA || op == 0xC2 || op == 0xC4 || op == 0xC5 || op == 0xC6) ? 1 : 0;
    }
    switch (op) {
    case 0x8D: case 0x8B: case 0x89: case 0x8A: case 0x88: case 0x3B: case 0x39: case 0x3A: case 0x38: case 0x63: case 0x03: case 0x01:
    case 0x2B: case 0x29: case 0x33: case 0x31: case 0x23: case 0x21: case 0x0B: case 0x09: case 0x85: case 0x84: case 0x87: case 0xFF:
        return 0;
    case 0xC7: case 0x81: case 0x69: return 4;
    case 0x83: case 0x80: case 0xC6: case 0xC1: case 0x6B: return 1;
    }
    return -1;
}
// the byte before an instruction's opcode (and its 0F) is a REX prefix with B set: the base register is r8-r15 (v62: the
// image-relative references all use r15; without the check, bytes inside a movsx in the old build looked like one)
static int OvlRexB(const unsigned char *modrm)
{
    const unsigned char *op = modrm - 1;
    if (op[-1] == 0x0F) op--;
    return (op[-1] & 0xF1) == 0x41;
}
// the references to [lo, hi) in .text (-1: more than max). A reference read in a form not listed here isn't counted, so the
// caller's exact count refuses the change.
static int OvlScan(unsigned char *img, unsigned lo, unsigned hi, OvlRef *out, int max)
{
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(img + ((IMAGE_DOS_HEADER *)img)->e_lfanew);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    unsigned char *t = NULL; size_t tn = 0;
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (!memcmp(sec[i].Name, ".text", 6)) { t = img + sec[i].VirtualAddress; tn = sec[i].Misc.VirtualSize; }
    if (!t || tn < 16) return -1;
    int n = 0;
    for (size_t o = 3; o + 4 <= tn; o++) {
        unsigned char *d = t + o;
        int v = *(int *)d;
        if ((d[-1] & 0xC7) == 0x05) {   // [rip + disp32]
            int k = OvlImmLen(d - 1);
            long long base = (long long)(d - img) + 4;
            // (review) an opcode not in the list is taken for bytes that only look like an operand (the old build has two such
            // spots): a real reference read another way is still caught, by the count coming out wrong
            if (k >= 0 && base + k + v >= lo && base + k + v < hi) {
                if (n >= max) return -1;
                out[n].disp = d; out[n].rip = 1; out[n].immLen = k; out[n].target = (unsigned)(base + k + v); n++;
                continue;
            }
        }
        if ((unsigned)v >= lo && (unsigned)v < hi) {   // [base + disp32] with the base the image (r15)
            if (((d[-2] & 0xC7) == 0x84 && (d[-1] & 7) == 7 && OvlRexB(d - 2)) || ((d[-1] & 0xC7) == 0x87 && OvlRexB(d - 1))) {
                if (n >= max) return -1;
                out[n].disp = d; out[n].rip = 0; out[n].immLen = 0; out[n].target = (unsigned)v; n++;
            }
        }
    }
    return n;
}
// Moving one of the game's static tables (v60 items, v62 bitmaps): every reference in .text to [slots, slots + oldSize) (found
// by OvlScan, exactly want of them) is pointed at a new table of newSize bytes within reach of code, together with the job's extra
// writes (an end address aimed at the new table, a cap). Every new displacement is checked to fit before anything is written;
// a write that fails undoes the others. TblUndo takes a finished job back (a later step of the caller that failed).
#define TBL_EXTRA 4
typedef struct { unsigned char *at; int rip; long long off; int value; } TblExtra;   // rip: disp32 at at (instruction ends at
                                                                                       // at + 4) aimed at table + off; else value
typedef struct { unsigned char *at[OVL_MAXREFS + TBL_EXTRA]; int old[OVL_MAXREFS + TBL_EXTRA], nv[OVL_MAXREFS + TBL_EXTRA], n, refs; unsigned char *tbl; } TblJob;
static int TblUndo(TblJob *j, int upto, const char *what)   // 1 = all put back (the new table is then freed)
{
    int ok = 1;
    for (int i = 0; i < upto; i++) ok &= WriteCode(j->at[i], &j->old[i], 4, what);
    if (ok && j->tbl) { VirtualFree(j->tbl, 0, MEM_RELEASE); j->tbl = NULL; }
    return ok;
}
// 1 = moved (j->tbl the new table); 0 = nothing changed (logged with tag: "overlay items", "overlay bitmaps")
static int TblMove(unsigned char *img, unsigned char *code, unsigned slots, unsigned oldSize, size_t newSize, int want,
                   const TblExtra *ex, int nEx, TblJob *j, const char *tag, const char *kept)
{
    static OvlRef refs[OVL_MAXREFS];
    if (nEx > TBL_EXTRA) return 0;
    int n = OvlScan(img, slots, slots + oldSize, refs, OVL_MAXREFS);
    if (n != want) { Log("ERROR %s: %d references to the table where %d were expected (this game version reads it differently) - %s", tag, n, want, kept); return 0; }
    unsigned char *tbl = DataNear(code, newSize);
    if (!tbl) return 0;
    j->n = 0; j->refs = n; j->tbl = tbl;
    for (int i = 0; i < n + nEx; i++) {
        long long v; unsigned char *at;
        if (i < n) {
            unsigned char *to = tbl + (refs[i].target - slots);
            at = refs[i].disp;
            v = refs[i].rip ? (long long)to - (long long)(at + 4 + refs[i].immLen) : (long long)(to - img);
        } else {
            const TblExtra *e = &ex[i - n];
            at = e->at;
            v = e->rip ? (long long)(tbl + e->off) - (long long)(at + 4) : e->value;
        }
        if (v < -0x7FFFFFFFLL || v > 0x7FFFFFFFLL) { Log("ERROR %s: the new table (%p) is out of reach - %s", tag, tbl, kept); VirtualFree(tbl, 0, MEM_RELEASE); return 0; }
        j->at[i] = at; j->old[i] = *(int *)at; j->nv[i] = (int)v; j->n++;
    }
    int done = 0;
    while (done < j->n && WriteCode(j->at[done], &j->nv[done], 4, tag)) done++;
    if (done < j->n) {
        if (TblUndo(j, done, tag)) Log("ERROR %s: a write failed - undone, %s", tag, kept);
        else Log("ERROR %s: a write failed and putting the others back failed too - this session may misbehave", tag);
        return 0;
    }
    return 1;
}
static void InstallOverlayItems(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_OVL_CREATE) { Log("overlay: create's code isn't where expected - scripts keep 64 overlay items"); return; }
    unsigned char *c = img + RVA_OVL_CREATE;
    static const unsigned char CAP[] = { 0x83, 0xFB, 0x40, 0x0F, 0x8D };   // cmp ebx, 40h / jge <full>
    static const unsigned char STORE[] = { 0x41, 0xC7, 0x84, 0xEF };        // mov dword [r15 + rbp*8 + slots + 4], -1
    if (c[0] != 0x8B || c[1] != 0x1D || memcmp(c + 12, CAP, sizeof CAP)) { Log("ERROR overlay: create's bytes differ - 64 items kept"); return; }
    unsigned slots = 0;
    for (unsigned char *p = c + 20; p < c + 0x80 && !slots; p++)
        if (!memcmp(p, STORE, sizeof STORE) && *(int *)(p + 8) == -1) slots = (unsigned)(*(int *)(p + 4) - 4);
    unsigned end = slots + OVL_OLD * OVL_SLOT;
    unsigned char *endLea = NULL;   // the free-slot search: lea rax, [slots + 10h] / lea rcx, [end + 10h]
    for (unsigned char *p = c + 20; p < c + 0x140 && slots; p++)
        if (p[0] == 0x48 && p[1] == 0x8D && p[2] == 0x05 && p[7] == 0x48 && p[8] == 0x8D && p[9] == 0x0D
            && (p + 7 - img) + *(int *)(p + 3) == (long long)slots + 0x10 && (p + 14 - img) + *(int *)(p + 10) == (long long)end + 0x10) { endLea = p + 7; break; }
    if (!slots || !endLea) { Log("ERROR overlay: the item table isn't where create should show it - 64 items kept"); return; }
    TblExtra ex[1] = { { endLea + 3, 1, 0x10 + (long long)OVL_ITEMS * OVL_SLOT, 0 } };
    static TblJob j;
    if (!TblMove(img, c, slots, OVL_OLD * OVL_SLOT, (size_t)OVL_ITEMS * OVL_SLOT, OVL_REFS, ex, 1, &j, "overlay items", "64 items kept")) return;
    unsigned char *cave = CaveOpen(c + 12, 32), *p = cave, *full = c + 12 + 9 + *(int *)(c + 17);
    if (cave) {
        *p++ = 0x81; *p++ = 0xFB; *(int *)p = OVL_ITEMS; p += 4;                       // cmp ebx, OVL_ITEMS
        *p++ = 0x0F; *p++ = 0x8D; *(int *)p = (int)(full - (p + 4)); p += 4;          // jge <full>
        *p++ = 0xE9; *(int *)p = (int)((c + 21) - (p + 4)); p += 4;                   // jmp back
        CaveClose(cave, p);
    }
    if (!cave || !WriteJump(c + 12, cave, 9, "overlay (more items: the cap)")) {
        if (TblUndo(&j, j.n, "overlay items (undone)")) Log("ERROR overlay items: the cap couldn't be changed - undone, 64 items kept");
        else Log("ERROR overlay items: the cap couldn't be changed and putting the table back failed - overlay items may misbehave this session");
        return;
    }
    Log("overlay: scripts can create %d overlay items (was %d): %d references and the free-slot search moved to the new table %p", OVL_ITEMS, OVL_OLD, j.refs, j.tbl);
    InterlockedOr(&g_tfeFeat, FEAT_OVL_ITEMS);
}

// --- more overlay bitmaps: 1024 instead of 128 (v62) ----------------------------------------------------------------------
// DarkOverlay.GetBitmap(name, folder) loads a picture into a static table of 128 slots of 0x10 bytes (the resource +0, its
// picture +8; handle = index, the count after the last used one); the same name gives the same handle, FlushBitmap frees a
// slot, and past 128 a new name gets -1 unless a flushed slot is free (the count goes back to 0 only when the mission's
// database resets). Every loop over the table runs to the count; the only
// 128 is GetBitmap's cap (cmp edi, 80h, an imm32). Like the items (v60) the table can't grow where it is, so it moves: the
// 12 references to its slots, GetBitmap's free-slot search end and the cap.
#define BM_SLOT 0x10
#define BM_OLD 128
#define BM_ITEMS 1024
#define BM_REFS 12             // both builds (6B1C7F6F, 6B10AA78); one (lea rcx, [slots + 8], 0x451502) in code outside .pdata's function ranges
static const unsigned char BM_SEARCH[] = {   // GetBitmap after lea r15, [slots] / mov edi, [count]: the known-handle search, the cap
    0x85, 0xFF, 0x7E, 0x13, 0x49, 0x8B, 0xC7, 0x90, 0x48, 0x39, 0x30, 0x74, 0x35, 0xFF, 0xC3, 0x48, 0x83, 0xC0, 0x10, 0x3B, 0xDF,
    0x7C, 0xF1, 0x81, 0xFF, 0x80, 0x00, 0x00, 0x00, 0x7C, 0x33, 0x8B, 0xFD, 0x49, 0x8B, 0xC7, 0x48, 0x8D, 0x0D };
static void InstallOverlayBitmaps(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_OVL_GETBITMAP) { Log("overlay: GetBitmap's code isn't where expected - scripts keep 128 overlay bitmaps"); return; }
    unsigned char *g = img + RVA_OVL_GETBITMAP;   // lea r15, [slots]
    if (g[0] != 0x4C || g[1] != 0x8D || g[2] != 0x3D || g[7] != 0x8B || g[8] != 0x3D || memcmp(g + 13, BM_SEARCH, sizeof BM_SEARCH))
        { Log("ERROR overlay: GetBitmap's bytes differ - 128 bitmaps kept"); return; }
    unsigned slots = (unsigned)((g + 7 - img) + *(int *)(g + 3));
    unsigned char *endLea = g + 13 + sizeof BM_SEARCH - 3, *cap = g + 13 + 25;   // lea rcx, [end] / the 80h of cmp edi, 80h
    if ((endLea + 7 - img) + *(int *)(endLea + 3) != (long long)slots + BM_OLD * BM_SLOT || *(int *)cap != BM_OLD)
        { Log("ERROR overlay: GetBitmap's table end isn't where expected - 128 bitmaps kept"); return; }
    TblExtra ex[2] = { { endLea + 3, 1, (long long)BM_ITEMS * BM_SLOT, 0 }, { cap, 0, 0, BM_ITEMS } };
    static TblJob j;
    if (!TblMove(img, g, slots, BM_OLD * BM_SLOT, (size_t)BM_ITEMS * BM_SLOT, BM_REFS, ex, 2, &j, "overlay bitmaps", "128 bitmaps kept")) return;
    Log("overlay: scripts can load %d overlay bitmaps (was %d): %d references and the free-slot search moved to the new table %p", BM_ITEMS, BM_OLD, j.refs, j.tbl);
    InterlockedOr(&g_tfeFeat, FEAT_OVL_BITMAPS);
}

// --- overlay items keep their pictures when a frame skips them (v64) ----------------------------------------------------
// After the scripts' DrawTOverlay handlers, the game's item pass (RVA_OVL_PASS) releases the renderer entry of every item
// that wasn't drawn that frame (renderer vt+0x20) and makes a new one when it is drawn again (vt+0x18). Releasing also frees
// the item's texture, which held all that was drawn into it (the bitmap copied in at create, a script's text), and the new
// entry takes its size from the picture, not from UpdateTOverlaySize: an item left out for a frame came back empty for good
// (RE and runs q0/q1, 18 December 2026: skipped for a second, never seen again, with or without a size set every frame).
// Mods drew every item every frame, hidden ones at alpha 0, to dodge it.
// Fix: an item left out keeps its renderer entry, marked hidden (a byte of the entry nothing else uses, +0x34), and the
// renderer's draw loop (RVA_OVL_RPASS) skips marked entries; drawn again, the mark goes. Its texture, size, place in the
// drawing order and handle stay; Begin/EndTOverlayUpdate and Destroy see an ordinary item (Destroy releases the entry and
// frees the texture). An item never drawn again keeps its texture until it is destroyed. An entry that is gone (the game's
// release of all of them) gets a new one as before. The renderer's create zeroes a new entry but not one it reuses
// (review): before the pass makes one (an item drawn again after the game released all entries, or whose entry is gone),
// free entries lose their marks. Needs the destroy fix (v47): without it a destroyed
// item's slot keeps handle 0 and would keep entry 0, another item's, hidden.
static const unsigned char OVL_PASS_BYTES[] = {   // the item pass's body: mov edx,[rbx+4] / cmp [rbx],ebp / je <not drawn> ...
    0x8B, 0x53, 0x04, 0x39, 0x2B, 0x74, 0x46, 0x89, 0x2B, 0x83, 0xFA, 0xFF, 0x74, 0x15 };
#define OVL_PASS_ALIVE 14        // mov rax,[renderer] / lea rcx,[renderer] / call [rax+60h] / test eax,eax / jns <next>
#define OVL_PASS_NEW 35          // the new entry (vt+0x18): movsxd rax,edi / lea r8,[rsi+4] ...
static const unsigned char OVL_PASS_FRESH[] = { 0x48, 0x63, 0xC7, 0x4C, 0x8D, 0x46, 0x04 };
#define OVL_PASS_GONE 82         // not drawn: mov rax,[renderer] / lea rcx,[renderer] / call [rax+20h]
#define OVL_PASS_UNSET 99        // mov dword [rbx+4], -1
#define OVL_PASS_NEXT 106        // inc edi
static const unsigned char OVL_RPASS_BYTES[] = { 0x80, 0x7C, 0x2E, 0x30, 0x00, 0x0F, 0x84 };   // cmp byte [rsi+rbp+30h],0 / je <next>
// the renderer's vt+0x60 (is this entry in use): the layout read below (entries at +0x10, 0x38 each, count +0x1C, in use +0x30)
static const unsigned char OVL_ALIVE_BYTES[] = {
    0x3B, 0x51, 0x1C, 0x72, 0x06, 0xB8, 0x02, 0x03, 0x04, 0x80, 0xC3, 0x48, 0x8B, 0x49, 0x10, 0x45, 0x33, 0xC0, 0x8B, 0xC2, 0x48,
    0x6B, 0xD0, 0x38, 0xB8, 0x05, 0x40, 0x00, 0x80, 0x44, 0x38, 0x44, 0x0A, 0x30, 0x41, 0x0F, 0x45, 0xC0, 0xC3 };
#define OVL_HIDDEN 0x34
static unsigned char *g_ovlRend;   // the overlay renderer (the object the item pass calls; static data, its vtable set at load)
static unsigned char *OvlEntry(unsigned h)   // the renderer's entry h when it is in use
{
    if (h >= *(unsigned *)(g_ovlRend + 0x1C)) return NULL;
    unsigned char *e = *(unsigned char **)(g_ovlRend + 0x10) + (size_t)h * 0x38;
    return e[0x30] ? e : NULL;
}
static int OvlShow(unsigned h)   // item pass, drawn this frame: 1 = its entry is there (shown again), 0 = make a new one
{
    unsigned char *e = OvlEntry(h);
    if (!e) return 0;
    e[OVL_HIDDEN] = 0;
    return 1;
}
static void OvlFresh(void)   // item pass, a new entry next: a free one the renderer reuses keeps its bytes, so none keeps a mark
{
    unsigned n = *(unsigned *)(g_ovlRend + 0x1C);
    unsigned char *v = *(unsigned char **)(g_ovlRend + 0x10);
    for (unsigned i = 0; i < n; i++) if (!v[(size_t)i * 0x38 + 0x30]) v[(size_t)i * 0x38 + OVL_HIDDEN] = 0;
}
// The renderer's release (vt+0x20) clears the word at +0x30 only, and its create reuses a freed entry as it is: wrapped, a
// release also clears the mark, so a reused entry never starts out hidden whoever makes it (review of v66: an item a
// script makes gets its entry at create, not through the pass).
static int (*volatile g_ovlRelNext)(void *, unsigned);
static int g_ovlRelHooked;
static int OvlRelease(void *r, unsigned h)
{
    unsigned char *e = (r == g_ovlRend) ? OvlEntry(h) : NULL;
    int rc = g_ovlRelNext(r, h);
    if (e) e[OVL_HIDDEN] = 0;
    return rc;
}
static int OvlHide(unsigned h)   // item pass, not drawn: 1 = kept, hidden; 0 = the entry is gone (the handle goes, as the game does)
{
    unsigned char *e = OvlEntry(h);
    if (!e) return 0;
    e[OVL_HIDDEN] = 1;
    return 1;
}
static void InstallOverlayKeep(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_OVL_PASS || !RVA_OVL_RPASS) { Log("overlay: the item pass isn't where expected - items left out of a frame lose their pictures"); return; }
    unsigned char *p0 = img + RVA_OVL_PASS, *rp = img + RVA_OVL_RPASS;
    static const unsigned char MOVRAX[] = { 0x48, 0x8B, 0x05 }, LEARCX[] = { 0x48, 0x8D, 0x0D };
    unsigned char *a = p0 + OVL_PASS_ALIVE, *g = p0 + OVL_PASS_GONE;
    if (memcmp(p0, OVL_PASS_BYTES, sizeof OVL_PASS_BYTES) || memcmp(a, MOVRAX, 3) || memcmp(a + 7, LEARCX, 3) || a[14] != 0xFF || a[15] != 0x50 || a[16] != 0x60
        || a[19] != 0x79 || a + 21 + (signed char)a[20] != p0 + OVL_PASS_NEXT || memcmp(g, MOVRAX, 3) || memcmp(g + 7, LEARCX, 3) || g[14] != 0xFF || g[15] != 0x50
        || g[16] != 0x20 || memcmp(p0 + OVL_PASS_NEW, OVL_PASS_FRESH, sizeof OVL_PASS_FRESH) || p0[OVL_PASS_UNSET] != 0xC7 || p0[OVL_PASS_UNSET + 1] != 0x43 || p0[OVL_PASS_UNSET + 2] != 0x04
        || memcmp(rp, OVL_RPASS_BYTES, sizeof OVL_RPASS_BYTES))
        { Log("ERROR overlay: the item pass's bytes differ - items left out of a frame lose their pictures"); return; }
    unsigned char *rend = a + 14 + *(int *)(a + 10), *rend2 = g + 14 + *(int *)(g + 10);
    if (rend != rend2) { Log("ERROR overlay: the item pass calls two renderers - not changed"); return; }
    void **vt = *(void ***)rend;
    if (!vt || memcmp(vt[0x60 / 8], OVL_ALIVE_BYTES, sizeof OVL_ALIVE_BYTES)) { Log("ERROR overlay: the overlay renderer isn't the one read - items left out of a frame lose their pictures"); return; }
    if (!(g_tfeFeat & FEAT_OVERLAY)) { Log("overlay: the destroy fix is off, so items left out of a frame lose their pictures as before"); return; }
    g_ovlRend = rend;
    g_ovlRelHooked = HookSlot(&vt[0x20 / 8], (void *)OvlRelease, (void *volatile *)&g_ovlRelNext, "overlay (kept items: the renderer's release)");
    unsigned char *next = p0 + OVL_PASS_NEXT, *fresh = p0 + OVL_PASS_NEW, *unset = p0 + OVL_PASS_UNSET;
    unsigned char *skip = rp + 11 + *(int *)(rp + 7), *drawIt = rp + 11;
    // the renderer's draw loop first: a marked entry is skipped (nothing is marked until the item pass is changed)
    unsigned char *t = CaveOpen(rp, 40), *p = t;
    if (!t) return;
    memcpy(p, OVL_RPASS_BYTES, 5); p += 5;                                          // cmp byte [rsi+rbp+30h], 0
    *p++ = 0x0F; *p++ = 0x84; *(int *)p = (int)(skip - (p + 4)); p += 4;           // je <next>
    *p++ = 0x80; *p++ = 0x7C; *p++ = 0x2E; *p++ = OVL_HIDDEN; *p++ = 0x00;         // cmp byte [rsi+rbp+34h], 0
    *p++ = 0x0F; *p++ = 0x85; *(int *)p = (int)(skip - (p + 4)); p += 4;           // jne <next>: hidden
    *p++ = 0xE9; *(int *)p = (int)(drawIt - (p + 4)); p += 4;                       // jmp back
    CaveClose(t, p);
    if (!WriteJump(rp, t, 11, "overlay (kept items: the renderer's loop)")) return;
    // the new entry: free entries' marks cleared first (then the two instructions it replaces)
    unsigned char *t3 = CaveOpen(fresh, 40);
    if (!t3) return;
    p = t3;
    *p++ = 0x48; *p++ = 0xB8; *(void **)p = (void *)OvlFresh; p += 8;              // mov rax, OvlFresh
    *p++ = 0xFF; *p++ = 0xD0;                                                       // call rax
    memcpy(p, OVL_PASS_FRESH, sizeof OVL_PASS_FRESH); p += sizeof OVL_PASS_FRESH;   // movsxd rax,edi / lea r8,[rsi+4]
    *p++ = 0xE9; *(int *)p = (int)((fresh + sizeof OVL_PASS_FRESH) - (p + 4)); p += 4;   // jmp back
    CaveClose(t3, p);
    if (!WriteJump(fresh, t3, sizeof OVL_PASS_FRESH, "overlay (kept items: a new entry)")) return;
    // drawn: the alive check, the mark cleared (edx = the handle)
    unsigned char *t1 = CaveOpen(a, 40);
    if (!t1) return;
    p = t1;
    *p++ = 0x8B; *p++ = 0xCA;                                                       // mov ecx, edx
    *p++ = 0x48; *p++ = 0xB8; *(void **)p = (void *)OvlShow; p += 8;               // mov rax, OvlShow
    *p++ = 0xFF; *p++ = 0xD0;                                                       // call rax (the pass's frame: aligned, home space)
    *p++ = 0x85; *p++ = 0xC0;                                                       // test eax, eax
    *p++ = 0x0F; *p++ = 0x84; *(int *)p = (int)(fresh - (p + 4)); p += 4;          // jz <a new entry>
    *p++ = 0xE9; *(int *)p = (int)(next - (p + 4)); p += 4;                         // jmp <next item>
    CaveClose(t1, p);
    // not drawn: kept and marked, or released the game's way
    unsigned char *t2 = CaveOpen(g, 40);
    if (!t2) return;
    p = t2;
    *p++ = 0x8B; *p++ = 0xCA;                                                       // mov ecx, edx
    *p++ = 0x48; *p++ = 0xB8; *(void **)p = (void *)OvlHide; p += 8;               // mov rax, OvlHide
    *p++ = 0xFF; *p++ = 0xD0;                                                       // call rax
    *p++ = 0x85; *p++ = 0xC0;                                                       // test eax, eax
    *p++ = 0x0F; *p++ = 0x84; *(int *)p = (int)(unset - (p + 4)); p += 4;          // jz <handle -1>
    *p++ = 0xE9; *(int *)p = (int)(next - (p + 4)); p += 4;                         // jmp <next item>
    CaveClose(t2, p);
    // the drawn side first: if the other write fails, nothing gets marked and the clearing does no harm
    if (!WriteJump(a, t1, 14, "overlay (kept items: drawn)") || !WriteJump(g, t2, 14, "overlay (kept items: not drawn)")) {
        Log("ERROR overlay: the item pass couldn't be changed - items left out of a frame lose their pictures");
        return;
    }
    Log("overlay: items left out of a frame keep their pictures (renderer %p)", g_ovlRend);
    InterlockedOr(&g_tfeFeat, FEAT_OVL_KEEP);
}

// --- overlay items keep their pictures through the pause menu (v66) ---------------------------------------------------
// When a mode is pushed over the game view (the pause menu and its pages), the game's teardown (0x433970, from the game
// mode's handler with "suspend" = message 2000h) releases every overlay item's renderer entry along with the HUD's own
// pictures and input state; each item's texture, its only copy of the picture, goes with it, and the item comes back
// empty. Nothing else between the menu opening and closing touches the texture table, the overlay renderer or its
// entries (RE 18 December 2026; no device rebuild either: a resolution change or alt-tab only rebuilds the swap chain).
// Fix: on a suspend, the teardown's item loop (RVA_OVL_TEARDOWN) keeps each item's entry, marked hidden as an item left
// out of a frame is (v64), and the items are noted; drawn again after the menu, they show as they were. The exit (mission
// end, load, quit) stays the game's own. An exit that comes while the game view is suspended (loading or quitting from
// the pause menu) skips the teardown, so the game view's setup (RVA_GAME_SETUP) on a fresh enter releases the noted items
// still hidden there; on a resume it just forgets them.
#define OVL_KEPT_MAX 1024
static const unsigned char OVL_TD_BYTES[] = { 0x8B, 0x05 };                                   // mov eax, [count]
static const unsigned char OVL_TD_TAIL[] = { 0x8B, 0xFD, 0x85, 0xC0, 0x7E };                 // mov edi,ebp / test eax,eax / jle <after>
static const unsigned char OVL_SETUP_BYTES[] = { 0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x50 };   // push rbx / push rsi / push rdi / sub rsp,50h
static unsigned char *g_ovlSlots; static unsigned *g_ovlCount;   // the item table (+4 = handle, +0x10 = picture) and its count
static struct { unsigned char *slot; unsigned h; void *pic; } g_ovlKept[OVL_KEPT_MAX];
static int g_ovlKeptN;
static volatile long g_ovlKeptLogged;
static void OvlKeepAll(void)   // the teardown's item loop on a suspend (the game's thread)
{
    unsigned n = *g_ovlCount; int kept = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned char *s = g_ovlSlots + (size_t)i * 0x48;
        unsigned h = *(unsigned *)(s + 4);
        void *pic = *(void **)(s + 0x10);
        if (!pic || h == 0xFFFFFFFFu) continue;
        if (OvlHide(h)) {
            if (g_ovlKeptN < OVL_KEPT_MAX) { g_ovlKept[g_ovlKeptN].slot = s; g_ovlKept[g_ovlKeptN].h = h; g_ovlKept[g_ovlKeptN].pic = pic; g_ovlKeptN++; }
            kept++;
        } else *(unsigned *)(s + 4) = 0xFFFFFFFFu;   // the entry was gone: as the game does
    }
    if (kept && !InterlockedExchange(&g_ovlKeptLogged, 1)) Log("overlay: %d item(s) kept through a menu (first time this session)", kept);
}
static void OvlGameSetup(int resume)   // the game view's setup: resume = back from a menu; else a fresh enter
{
    if (g_verbose) Log("overlay: the game view's setup (%s), %d item(s) noted", resume ? "back from a menu" : "a fresh enter", g_ovlKeptN);
    if (!resume) {
        int freed = 0;
        for (int i = 0; i < g_ovlKeptN; i++) {
            unsigned char *s = g_ovlKept[i].slot, *e;
            if (*(unsigned *)(s + 4) != g_ovlKept[i].h || *(void **)(s + 0x10) != g_ovlKept[i].pic) continue;   // destroyed or remade since
            if (!(e = OvlEntry(g_ovlKept[i].h)) || !e[OVL_HIDDEN]) continue;                                     // drawn since: its own again
            ((int (*)(void *, unsigned))(*(void ***)g_ovlRend)[0x20 / 8])(g_ovlRend, g_ovlKept[i].h);           // release, as the teardown would have
            *(unsigned *)(s + 4) = 0xFFFFFFFFu;
            freed++;
        }
        if (freed) Log("overlay: %d item(s) kept through a menu released (the game view was left from the menu)", freed);
    }
    g_ovlKeptN = 0;
}
static void InstallOverlayMenuKeep(unsigned char *img)   // DllMain: after the item table move (v60) and v64
{
    if (!(g_tfeFeat & FEAT_OVL_KEEP) || !g_ovlRend || !g_ovlRelHooked) { Log("overlay: items keep their pictures through menus only with the frame fix (v64) and its release wrapper - off"); return; }
    if (!RVA_OVL_TEARDOWN || !RVA_GAME_SETUP) { Log("overlay: the menu teardown isn't where expected - items lose their pictures in menus"); return; }
    unsigned char *td = img + RVA_OVL_TEARDOWN, *st = img + RVA_GAME_SETUP;
    if (memcmp(td, OVL_TD_BYTES, sizeof OVL_TD_BYTES) || memcmp(td + 6, OVL_TD_TAIL, sizeof OVL_TD_TAIL) || td[12] != 0x48 || td[13] != 0x8D || td[14] != 0x1D
        || memcmp(st, OVL_SETUP_BYTES, sizeof OVL_SETUP_BYTES))
        { Log("ERROR overlay: the menu teardown's bytes differ - items lose their pictures in menus"); return; }
    g_ovlCount = (unsigned *)(td + 6 + *(int *)(td + 2));
    g_ovlSlots = td + 19 + *(int *)(td + 15) - 4;   // lea rbx, [slots + 4] (already pointing at the moved table)
    unsigned char *after = td + 12 + (signed char)td[11], *loop = td + 12;
    // the setup first: on its own it only forgets an empty list
    if (!HookDetour(st, OVL_SETUP_BYTES, sizeof OVL_SETUP_BYTES, (void *)OvlGameSetup, 0, 0, "overlay (menus: the game view's setup)")) return;
    unsigned char *t = CaveOpen(td, 48), *p = t;
    if (!t) return;
    *p++ = 0x85; *p++ = 0xF6;                                                       // test esi, esi (1 = suspend)
    *p++ = 0x74; *p++ = 0x11;                                                       // jz <the game's loop> (over the next 17 bytes)
    *p++ = 0x48; *p++ = 0xB8; *(void **)p = (void *)OvlKeepAll; p += 8;            // mov rax, OvlKeepAll
    *p++ = 0xFF; *p++ = 0xD0;                                                       // call rax (the teardown's frame: aligned, home space)
    *p++ = 0xE9; *(int *)p = (int)(after - (p + 4)); p += 4;                        // jmp <after the loop>
    memcpy(p, OVL_TD_TAIL, 4); p += 4;                                              // mov edi,ebp / test eax,eax
    *p++ = 0x0F; *p++ = 0x8E; *(int *)p = (int)(after - (p + 4)); p += 4;          // jle <after the loop>
    *p++ = 0xE9; *(int *)p = (int)(loop - (p + 4)); p += 4;                         // jmp <the loop>
    CaveClose(t, p);
    if (WriteJump(td + 6, t, 6, "overlay (menus: the teardown's item loop)"))
        { Log("overlay: items keep their pictures through the pause menu"); InterlockedOr(&g_tfeFeat, FEAT_OVL_MENU); }
}

// --- overlay handlers removed while the handlers run (v68) -------------------------------------------------------------
// DarkOverlay.AddHandler / RemoveHandler keep the scripts' handlers in one linked list (node +30h = the next; the head is
// the list object's +8), and the overlay service calls the list object, whose ten methods walk it: DrawHUD reads the whole
// chain first (recursion) and calls the handlers from the last to the first; DrawTOverlay, OnUIEnterMode, HandleKey, the
// mouse ones and the rest call each handler and read its next pointer after the call. A node belongs to its Squirrel
// instance: when the instance goes (its last reference dropped), its release hook unlinks the node and frees it. So a
// script that changes the list from inside a handler call breaks the walk: RemoveHandler on the handler being called ends
// that walk (the others miss that frame), and a handler instance let go of during a walk leaves the walk holding a freed
// node - read for its next pointer, or called later by DrawHUD's outer frames: the crash in the Thief-Research wiki ("do
// not call RemoveHandler inside DrawHUD", a null _class at 0x9F7554). Mods work around it by removing handlers only when
// their script loads.
// Fix: while a walk runs (each of the list object's ten methods is wrapped, counting), RemoveHandler of a listed handler is
// held, and so is a release: the node stays in the list with its object made null (a removal's put back when it is made
// or cancelled) (the method lookup, 0x2D5990, then skips
// it: "not initialized", nothing called) and stays allocated. When the outermost walk returns, the held changes are made in
// order: removals unlink as the game does (and take the list object off the service when the list empties), releases run
// the game's own hook. AddHandler of a handler with a removal held cancels the removal (removed and added back in the same
// walk ends added, as it would have). Outside walks everything is the game's. Only the DarkOverlay list: ShockOverlay's
// (the same code, its own list and service) crashes when used at all.
// The three functions are found by their code, which ShockOverlay's twins share byte for byte apart from the addresses
// they use; the DarkOverlay ones are the ones that use its service (RVA_OVLSRV_PTR) at the place each one does.
#define OVH_WALKS 10
#define OVH_PEND 64
#define OVH_NEXT(n) (*(void **)((unsigned char *)(n) + 0x30))
static const char OVH_REL_PAT[] = "40 53 48 83 EC 20 48 8B D9 48 85 C9 74 79 48 8D 05 ?? ?? ?? ?? 48 89 01 48 8B 0D ?? ?? ?? ?? 48 85 C9 74 5B "
    "48 3B D9 75 17 48 8B 41 30 48 89 05 ?? ?? ?? ?? 48 C7 43 30 00 00 00 00 EB 22 66 90 48 8D 51 30 48 8B 0A 48 85 C9 74 33 "
    "48 3B CB 75 EF 48 8B 41 30 48 89 02 48 C7 41 30 00 00 00 00 48 83 3D ?? ?? ?? ?? 00 75 15 48 8B 0D ?? ?? ?? ?? 48 85 C9 "
    "74 09 48 8B 01 33 D2 FF 50 28 90 48 8B CB E8 ?? ?? ?? ?? 33 C0 48 83 C4 20 5B C3";
static const char OVH_ADD_PAT[] = "40 57 48 81 EC A0 00 00 00 8B 51 40 48 8B F9 8B 41 44 2B D0 83 FA 02 74 13 41 B8 02 00 00 00 48 81 C4 A0 00 "
    "00 00 5F E9 ?? ?? ?? ?? 48 8B 15 ?? ?? ?? ?? 8D 48 01 48 8B 47 30 48 03 C9 48 89 9C 24 B8 00 00 00 81 3C C8 00 80 00 0A";
static const char OVH_REM_PAT[] = "40 53 48 81 EC A0 00 00 00 8B 51 40 48 8B D9 8B 41 44 2B D0 83 FA 02 74 13 41 B8 02 00 00 00 48 81 C4 A0 00 "
    "00 00 5B E9 ?? ?? ?? ?? 48 8B 15 ?? ?? ?? ?? 8D 48 01 48 8B 43 30 48 03 C9 81 3C C8 00 80 00 0A 74 09";
// where each one uses the service (and the list's addresses): the release hook mov rcx,[service] at +6Ah and mov rcx,[head]
// at +18h; AddHandler cmp qword [service],0 at +194h and lea rdx,[list object] / mov rax,[rcx] / call [rax+28h] at +242h;
// RemoveHandler mov rcx,[service] at +1EBh
static const unsigned char OVH_MOVRCX[] = { 0x48, 0x8B, 0x0D }, OVH_CMPQ[] = { 0x48, 0x83, 0x3D }, OVH_LEARDX[] = { 0x48, 0x8D, 0x15 };
static const unsigned char OVH_SETH[] = { 0x48, 0x8B, 0x01, 0xFF, 0x50, 0x28 };
static unsigned char *g_ovhSvc;        // the DarkOverlay service pointer's address
static void **g_ovhHead;               // the first handler node
static void *volatile g_ovhRelNext, *volatile g_ovhAddNext, *volatile g_ovhRemNext;
static void *volatile g_ovhWalkNext[OVH_WALKS];
static int g_ovhDepth;                 // walks running (the game thread: walks, scripts and releases all run on it)
static struct { void *node; int release; unsigned type; void *obj; } g_ovhPend[OVH_PEND];   // type/obj: a held removal's object (+20h/+28h)
static int g_ovhPends, g_ovhFullLogged;
static unsigned g_ovhHeld[2];          // removals / releases held (the log at the end of the session... and tests)

// the RIP-relative target of the instruction at ins (its disp32 at dispOff, the instruction len bytes long)
static unsigned char *OvhRip(unsigned char *ins, int dispOff, int len) { return ins + len + *(int *)(ins + dispOff); }
// the DarkOverlay one of a function's two matches: the instruction at +use (op bytes, disp32 after them, len bytes) uses the service
static int OvhUses(unsigned char *f, unsigned use, const unsigned char *op, int len)
{
    return !memcmp(f + use, op, 3) && OvhRip(f + use, 3, len) == g_ovhSvc;
}
// the function matching pat whose instruction at +use reads the DarkOverlay service; hint first (the checked build), then a
// scan of .text (both twins match the pattern: exactly one may use this service). NULL: not exactly one.
static unsigned char *OvhFind(unsigned char *img, const char *pat, unsigned hint, unsigned use, const unsigned char *op, int len, const char *what)
{
    SigPat p; unsigned tva, tsize;
    if (!SigParse(pat, &p) || !SigText(img, &tva, &tsize)) return NULL;
    if (hint >= tva && hint + p.n <= tva + tsize && SigMatch(img + hint, &p) && OvhUses(img + hint, use, op, len)) return img + hint;
    unsigned char *found = NULL; int n = 0, twins = 0;
    for (unsigned x = tva; x + p.n <= tva + tsize && x + use + 8 <= tva + tsize; x++) {
        if (img[x] != p.b[0] || !SigMatch(img + x, &p)) continue;
        twins++;
        if (OvhUses(img + x, use, op, len)) { found = img + x; n++; }
    }
    if (n != 1) { Log("overlay handlers: %s found %d times (%d with its pattern)", what, n, twins); return NULL; }
    return found;
}
static int OvhListed(void *node)
{
    for (void *n = *g_ovhHead; n; n = OVH_NEXT(n)) if (n == node) return 1;
    return 0;
}
// the node of handler argument 1 of a DarkOverlay.Add/RemoveHandler call (vm: top +40h, base +44h, stack +30h, 16 bytes a
// value: an instance 0x0A008000, its user pointer +40h = the node), as their own code reads it; NULL: not that call's shape
static void *OvhArgNode(unsigned char *vm)
{
    __try {
        int top = *(int *)(vm + 0x40), base = *(int *)(vm + 0x44);
        if (top - base != 2) return NULL;
        unsigned char *o = *(unsigned char **)(vm + 0x30) + (size_t)(unsigned)(base + 1) * 16;
        if (*(unsigned *)o != 0x0A008000u) return NULL;
        unsigned char *inst = *(unsigned char **)(o + 8);
        return inst ? *(void **)(inst + 0x40) : NULL;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return NULL; }
}
// a held removal's node is skipped by the rest of the walk as the game's unlink would (its object made null, as a held
// release's); the object goes back when the removal is made or cancelled (review: the forward walks reached it and called it)
static void OvhObjNull(void *node)
{
    *(unsigned *)((unsigned char *)node + 0x20) = 0x01000001u;
    *(void **)((unsigned char *)node + 0x28) = NULL;
}
static void OvhObjBack(int i)
{
    *(unsigned *)((unsigned char *)g_ovhPend[i].node + 0x20) = g_ovhPend[i].type;
    *(void **)((unsigned char *)g_ovhPend[i].node + 0x28) = g_ovhPend[i].obj;
}
static void OvhForget(void *node)   // held removals of node dropped (its object back)
{
    int k = 0;
    for (int i = 0; i < g_ovhPends; i++) {
        if (!g_ovhPend[i].release && g_ovhPend[i].node == node) { OvhObjBack(i); continue; }
        g_ovhPend[k++] = g_ovhPend[i];
    }
    g_ovhPends = k;
}
static int OvhHold(void *node, int release)   // 1 = held (0: the list is full - the caller does it now, as the game would)
{
    for (int i = 0; i < g_ovhPends; i++) if (g_ovhPend[i].node == node && g_ovhPend[i].release == release) return 1;
    if (g_ovhPends >= OVH_PEND) {
        if (!g_ovhFullLogged) { g_ovhFullLogged = 1; Log("overlay handlers: more than %d changes in one walk - the rest made at once, as the game does", OVH_PEND); }
        return 0;
    }
    g_ovhPend[g_ovhPends].node = node; g_ovhPend[g_ovhPends].release = release;
    g_ovhPend[g_ovhPends].type = *(unsigned *)((unsigned char *)node + 0x20);
    g_ovhPend[g_ovhPends].obj = *(void **)((unsigned char *)node + 0x28);
    g_ovhPends++;
    OvhObjNull(node);
    g_ovhHeld[release ? 1 : 0]++;
    return 1;
}
static void OvhUnlink(void *node)   // RemoveHandler's own steps (0x2E24EC)
{
    void *h = *g_ovhHead;
    if (!node || !h) return;
    if (h == node) *g_ovhHead = OVH_NEXT(node);
    else {
        void *p = h;
        while (OVH_NEXT(p) && OVH_NEXT(p) != node) p = OVH_NEXT(p);
        if (!OVH_NEXT(p)) return;   // not listed: the game returns without the check below
        OVH_NEXT(p) = OVH_NEXT(node);
    }
    OVH_NEXT(node) = NULL;
    void **svc = *(void ***)g_ovhSvc;
    if (!*g_ovhHead && svc) ((void (*)(void *, void *))(*(void ***)svc)[0x28 / 8])(svc, NULL);   // the list is empty: off the service
}
typedef LONG_PTR (*OvhRelFn)(void *, LONG_PTR);
static void OvhFlush(void)   // the outermost walk returned: the held changes, in order
{
    static int logged;
    int done[2] = { 0, 0 };
    while (g_ovhPends > 0) {
        void *n = g_ovhPend[0].node; int rel = g_ovhPend[0].release;
        if (!rel) OvhObjBack(0);
        memmove(&g_ovhPend[0], &g_ovhPend[1], (size_t)(g_ovhPends - 1) * sizeof g_ovhPend[0]);
        g_ovhPends--;
        if (rel) ((OvhRelFn)g_ovhRelNext)(n, 0); else OvhUnlink(n);
        done[rel]++;
    }
    if (logged < 20 && ++logged)   // rare (a script changing its handlers from inside one); the first ones only
        Log("overlay handlers: %d removal(s), %d handler(s) let go of during a walk - done after it (%u / %u so far)%s",
            done[0], done[1], g_ovhHeld[0], g_ovhHeld[1], logged == 20 ? " - not logged again" : "");
}
typedef ULONG_PTR (*OvhWalkFn)(void *, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR);
// every walk method takes the list object and up to four integers (HandleKey, the mouse ones; one has a fourth on the
// stack): the wrapper passes five on, the unused ones never read
#define OVH_WALK(i) static ULONG_PTR OvhWalk##i(void *o, ULONG_PTR a, ULONG_PTR b, ULONG_PTR c, ULONG_PTR d, ULONG_PTR e) \
    { g_ovhDepth++; ULONG_PTR r = ((OvhWalkFn)g_ovhWalkNext[i])(o, a, b, c, d, e); if (--g_ovhDepth == 0 && g_ovhPends) OvhFlush(); return r; }
OVH_WALK(0) OVH_WALK(1) OVH_WALK(2) OVH_WALK(3) OVH_WALK(4) OVH_WALK(5) OVH_WALK(6) OVH_WALK(7) OVH_WALK(8) OVH_WALK(9)
static void *const g_ovhWalkFn[OVH_WALKS] = { (void *)OvhWalk0, (void *)OvhWalk1, (void *)OvhWalk2, (void *)OvhWalk3, (void *)OvhWalk4,
    (void *)OvhWalk5, (void *)OvhWalk6, (void *)OvhWalk7, (void *)OvhWalk8, (void *)OvhWalk9 };
static LONG_PTR OvhRelease(void *node, LONG_PTR size)   // a handler instance went
{
    if (node) OvhForget(node);
    if (node && g_ovhDepth > 0 && OvhHold(node, 1)) return 0;   // its object made null: the walk's method lookup skips it
    return ((OvhRelFn)g_ovhRelNext)(node, size);
}
typedef LONG_PTR (*OvhSqFn)(unsigned char *);
static LONG_PTR OvhRemove(unsigned char *vm)   // DarkOverlay.RemoveHandler(handler)
{
    if (g_ovhDepth > 0) {
        void *node = OvhArgNode(vm);
        if (node && OvhListed(node) && OvhHold(node, 0)) return 0;   // a listed node is a handler: the call is right, held
    }
    return ((OvhSqFn)g_ovhRemNext)(vm);
}
static LONG_PTR OvhAdd(unsigned char *vm)   // DarkOverlay.AddHandler(handler)
{
    if (g_ovhPends) { void *node = OvhArgNode(vm); if (node) OvhForget(node); }
    return ((OvhSqFn)g_ovhAddNext)(vm);
}
static int OvhInText(unsigned char *img, void *p)
{
    unsigned tva, tsize;
    return SigText(img, &tva, &tsize) && (unsigned char *)p >= img + tva && (unsigned char *)p < img + tva + tsize;
}
static void InstallOverlayHandlers(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_OVLSRV_PTR) { Log("overlay handlers: the DarkOverlay service isn't where expected - removing a handler while they run stays unsafe"); return; }
    g_ovhSvc = img + RVA_OVLSRV_PTR;
    unsigned char *rel = OvhFind(img, OVH_REL_PAT, 0x2D8890, 0x6A, OVH_MOVRCX, 7, "the release hook");
    unsigned char *add = OvhFind(img, OVH_ADD_PAT, 0x2E33B0, 0x194, OVH_CMPQ, 8, "AddHandler");
    unsigned char *rem = OvhFind(img, OVH_REM_PAT, 0x2E3620, 0x1EB, OVH_MOVRCX, 7, "RemoveHandler");
    if (!rel || !add || !rem) { Log("ERROR overlay handlers: the handler functions aren't where expected - removing a handler while they run stays unsafe"); return; }
    if (memcmp(add + 0x242, OVH_LEARDX, 3) || memcmp(add + 0x249, OVH_SETH, sizeof OVH_SETH))
        { Log("ERROR overlay handlers: AddHandler's bytes differ - not installed"); return; }
    unsigned char *list = OvhRip(add + 0x242, 3, 7);
    g_ovhHead = (void **)OvhRip(rel + 0x18, 3, 7);
    void **vt = NULL;
    __try { vt = *(void ***)list; } __except (EXCEPTION_EXECUTE_HANDLER) { vt = NULL; }
    // the list object: its head is its +8; its vtable has the ten walks (each reads the head, mov rbx,[rcx+8], at its start),
    // with no code pointer before or after them (RTTI)
    int ok = (unsigned char *)g_ovhHead == list + 8 && vt && !OvhInText(img, vt[-1]) && !OvhInText(img, vt[OVH_WALKS]);
    for (int i = 0; ok && i < OVH_WALKS; i++) {
        unsigned char *f = (unsigned char *)vt[i];
        ok = OvhInText(img, f);
        if (ok) { ok = 0; for (int k = 0; k + 4 <= 0x24; k++) if (!memcmp(f + k, "\x48\x8B\x59\x08", 4)) { ok = 1; break; } }
    }
    if (!ok) { Log("ERROR overlay handlers: the handler list isn't what was expected - not installed"); return; }
    // the release first: removals are only held when a release can be held too (a freed node held for removal could come back
    // as another handler's node)
    if (!HookWrap(rel, (const unsigned char *)"\x40\x53\x48\x83\xEC\x20\x48\x8B\xD9", 9, (void *)OvhRelease, &g_ovhRelNext, "overlay handlers (release)")) return;
    if (!HookWrap(rem, (const unsigned char *)"\x40\x53\x48\x81\xEC\xA0\x00\x00\x00", 9, (void *)OvhRemove, &g_ovhRemNext, "overlay handlers (RemoveHandler)")) return;
    if (!HookWrap(add, (const unsigned char *)"\x40\x57\x48\x81\xEC\xA0\x00\x00\x00", 9, (void *)OvhAdd, &g_ovhAddNext, "overlay handlers (AddHandler)")) return;
    int walks = 0;
    for (int i = 0; i < OVH_WALKS; i++) walks += HookSlot(&vt[i], g_ovhWalkFn[i], &g_ovhWalkNext[i], "overlay handlers (a walk)");
    if (walks == OVH_WALKS) { Log("overlay handlers: removing or letting go of a handler while they run waits until they're done"); InterlockedOr(&g_tfeFeat, FEAT_OVL_HANDLERS); }
    else Log("ERROR overlay handlers: %d of %d walks wrapped - changes during the others are made at once, as the game does", walks, OVH_WALKS);
}

// --- soft edges in overlay items (v69) ---------------------------------------------------------------------------------
// An overlay item is a texture the 2D layer draws into (create: cleared, the picture drawn in; Begin/EndTOverlayUpdate: fills,
// pictures, text), and the overlay renderer then draws that texture on the screen. Both draws use the one blend the 2D
// code sets, state +1A40h bits 4-19 = 5544h: colour SRC_ALPHA / INV_SRC_ALPHA and the same for alpha (the field codes:
// 0 zero, 1 one, 4 source alpha, 5 one minus it; Vulkan's builder 0xE6600 reads bits 4-7 source colour, 8-11 source alpha,
// 12-15 destination colour, 16-19 destination alpha). Drawn into a transparent item, a pixel of alpha a kept colour x a and
// alpha a x a, and the screen draw multiplied by a again: measured in game (18 December 2026, orange at alpha 128 over grey
// 128) the screen showed 128,112,96 where 192,128,64 is right; faint pixels vanished, soft edges and shadows came out
// jagged, and an item over an opaque fill turned see-through (alpha a x a + 1 - a). DrawHUD's own DrawBitmap was right.
// Fix: items hold premultiplied colour. Drawing into an item uses ONE for the source alpha (5514h: the alpha that results is
// a + d(1 - a), the colour x a is premultiplied already), a fill's colour (a clear: written as it is) is multiplied by its
// alpha, and the screen draw of the items uses ONE for the source colour (5541h) with each item's colour (its alpha from
// UpdateTOverlayAlpha) multiplied by that alpha for the draw. Opaque pictures look as they did. Only draws with the
// standard blend are changed (another blend some draw sets is left alone), and only these: the batch draw the textures'
// draw calls per item texture (RVA_HW2D_ITEM_CALL, a flag around it) and the overlay renderer's screen draw
// (RVA_OVL_COMPOSITE), both seen at the immediate quads' draw (RVA_2D_QUADS) where the state is used.
#define OVA_ST 0x1A40      // the render context's state word
#define OVA_DIRTY 0x1A68   // set: the state changed
static void *volatile g_ovaQuadsNext, *volatile g_ovaCompNext, *volatile g_ovaFillNext;
static void *g_ovaBatch;            // the batch draw (0x3442B0) the item call calls
static int g_ovaMode;               // 1 drawing into item textures, 2 drawing the items on the screen (the game's thread)
static unsigned g_ovaSaved[4096];   // the items' colours during a screen draw
static void OvaQuads(void *a, unsigned char *ctx)   // the immediate quads' draw
{
    unsigned *st = ctx ? (unsigned *)(ctx + OVA_ST) : NULL, s = st ? *st : 0;
    if (g_ovaMode && st && ((s >> 4) & 0xFFFF) == 0x5544) {
        *st = (s & ~0xFFFF0u) | (g_ovaMode == 1 ? 0x55140u : 0x55410u);
        ctx[OVA_DIRTY] = 1;
        ((void (*)(void *, unsigned char *))g_ovaQuadsNext)(a, ctx);
        *st = s; ctx[OVA_DIRTY] = 1;
        return;
    }
    ((void (*)(void *, unsigned char *))g_ovaQuadsNext)(a, ctx);
}
static void OvaItemBatch(void *dev, void *ctx, void *batch)   // in place of the textures' draw's call of the batch draw
{
    int was = g_ovaMode;
    g_ovaMode = 1;
    ((void (*)(void *, void *, void *))g_ovaBatch)(dev, ctx, batch);
    g_ovaMode = was;
}
static unsigned OvaPremul(unsigned c)   // r g b a bytes: r g b x a
{
    unsigned a = c >> 24;
    if (a == 255) return c;
    unsigned r = ((c & 0xFF) * a + 127) / 255, g = (((c >> 8) & 0xFF) * a + 127) / 255, b = (((c >> 16) & 0xFF) * a + 127) / 255;
    return r | g << 8 | b << 16 | a << 24;
}
static void OvaComposite(unsigned char *r, void *ctx)   // the overlay renderer's screen draw
{
    unsigned char *e = *(unsigned char **)(r + 0x10);
    unsigned n = *(unsigned *)(r + 0x1C);
    if (!e || n > sizeof g_ovaSaved / sizeof g_ovaSaved[0]) { ((void (*)(void *, void *))g_ovaCompNext)(r, ctx); return; }   // (not seen: 256 items)
    for (unsigned i = 0; i < n; i++) {   // entries 38h each: +0Ch colour, +30h in use
        unsigned *c = (unsigned *)(e + i * 0x38 + 0x0C);
        g_ovaSaved[i] = *c;
        if (e[i * 0x38 + 0x30]) *c = OvaPremul(*c);
    }
    g_ovaMode = 2;
    ((void (*)(void *, void *))g_ovaCompNext)(r, ctx);
    g_ovaMode = 0;
    if (*(unsigned char **)(r + 0x10) == e && *(unsigned *)(r + 0x1C) >= n)   // (the draw changes neither)
        for (unsigned i = 0; i < n; i++) *(unsigned *)(e + i * 0x38 + 0x0C) = g_ovaSaved[i];
}
typedef void (*OvaFillFn)(void *, ULONG_PTR, ULONG_PTR, ULONG_PTR, ULONG_PTR, unsigned);
static void OvaFill(void *dev, ULONG_PTR x0, ULONG_PTR y0, ULONG_PTR x1, ULONG_PTR y1, unsigned colour)   // a clear of the texture
{
    ((OvaFillFn)g_ovaFillNext)(dev, x0, y0, x1, y1, OvaPremul(colour));
}
static const unsigned char OVA_QUADS_BYTES[] = { 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x48, 0x83, 0xEC, 0x50 };
static const unsigned char OVA_COMP_BYTES[] = { 0x48, 0x8B, 0xC4, 0x53, 0x41, 0x57, 0x48, 0x81, 0xEC, 0x98, 0x00, 0x00, 0x00 };
static const unsigned char OVA_FILL_BYTES[] = { 0x48, 0x89, 0x5C, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xB9, 0xD8, 0x0D, 0x00, 0x00 };
// in the screen draw, the state it reads per item and its dirty flag (+324h mov r8,[rbx+1A40h], +34Ch cmp byte [rbx+1A68h],0):
// the context's fields as this code knows them
static const unsigned char OVA_COMP_ST[] = { 0x4C, 0x8B, 0x83, 0x40, 0x1A, 0x00, 0x00 }, OVA_COMP_DIRTY[] = { 0x80, 0xBB, 0x68, 0x1A, 0x00, 0x00, 0x00 };
static void InstallOverlayAlpha(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_2D_QUADS || !RVA_HW2D_ITEM_CALL || !RVA_OVL_COMPOSITE || !RVA_HW2D_TARGET || !RVA_HW2D_RESET)
        { Log("overlay: the 2D drawing code isn't where expected - overlay items keep the game's hard edges"); return; }
    unsigned char *quads = img + RVA_2D_QUADS, *call = img + RVA_HW2D_ITEM_CALL, *comp = img + RVA_OVL_COMPOSITE;
    // the 2D layer's vtable: in .rdata, the slot of vt+0x130 (RVA_HW2D_TARGET) with vt+0x120 (RVA_HW2D_RESET) two before it
    void **vt = NULL;
    IMAGE_NT_HEADERS64 *nt = (IMAGE_NT_HEADERS64 *)(img + ((IMAGE_DOS_HEADER *)img)->e_lfanew);
    IMAGE_SECTION_HEADER *sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections && !vt; i++) {
        if (memcmp(sec[i].Name, ".rdata", 6)) continue;
        void **p = (void **)(img + sec[i].VirtualAddress), **end = (void **)(img + sec[i].VirtualAddress + sec[i].Misc.VirtualSize);
        for (p += 0x26; p < end; p++)
            if (*p == img + RVA_HW2D_TARGET && p[-2] == img + RVA_HW2D_RESET) { vt = p - 0x130 / 8; break; }
    }
    unsigned char *fill = vt ? (unsigned char *)vt[0x108 / 8] : NULL;
    int ok = fill && !memcmp(fill, OVA_FILL_BYTES, sizeof OVA_FILL_BYTES) && !memcmp(quads, OVA_QUADS_BYTES, sizeof OVA_QUADS_BYTES)
        && !memcmp(comp, OVA_COMP_BYTES, sizeof OVA_COMP_BYTES) && !memcmp(comp + 0x324, OVA_COMP_ST, sizeof OVA_COMP_ST)
        && !memcmp(comp + 0x34C, OVA_COMP_DIRTY, sizeof OVA_COMP_DIRTY) && call[0] == 0xE8;
    if (ok) {   // the fill queues a clear: mov byte [rax+rcx*8],8 (its entry kind)
        ok = 0;
        for (int k = 0; k + 4 <= 0x100; k++) if (!memcmp(fill + k, "\xC6\x04\xC8\x08", 4)) { ok = 1; break; }
    }
    if (!ok) { Log("ERROR overlay: the 2D drawing code's bytes differ - overlay items keep the game's hard edges"); return; }
    g_ovaBatch = call + 5 + *(int *)(call + 1);
    // order (review): each step alone leaves the items no worse than the game's - the quads' draw (no flag: as it was), the
    // item call (alpha only: ONE for the source alpha), then the screen draw (needs that), the fill last (a partly transparent
    // fill premultiplied before the screen draw is would come out darker)
    if (!HookWrap(quads, OVA_QUADS_BYTES, sizeof OVA_QUADS_BYTES, (void *)OvaQuads, &g_ovaQuadsNext, "overlay (soft edges: the quads' draw)")) return;
    unsigned char *t = CaveOpen(call, 16);
    if (!t) return;
    unsigned char *p = t;
    *p++ = 0x48; *p++ = 0xB8; *(void **)p = (void *)OvaItemBatch; p += 8;           // mov rax, OvaItemBatch
    *p++ = 0xFF; *p++ = 0xE0;                                                       // jmp rax (returns after the call)
    CaveClose(t, p);
    unsigned char cl[5] = { 0xE8, 0, 0, 0, 0 };
    *(int *)(cl + 1) = (int)(t - (call + 5));
    if (!WriteCode(call, cl, sizeof cl, "overlay (soft edges: drawing into items)")) return;
    if (!HookWrap(comp, OVA_COMP_BYTES, sizeof OVA_COMP_BYTES, (void *)OvaComposite, &g_ovaCompNext, "overlay (soft edges: the screen draw)")) return;
    if (HookWrap(fill, OVA_FILL_BYTES, 10, (void *)OvaFill, &g_ovaFillNext, "overlay (soft edges: fills)"))
        { Log("overlay: overlay items keep their pictures' soft edges (premultiplied)"); InterlockedOr(&g_tfeFeat, FEAT_OVL_ALPHA); }
}

// --- map pages in any order (v70, 1.8.0) -------------------------------------------------------------------------------
// The map (pause menu and briefing) shows the pages from MAP_MIN_PAGE to MAP_MAX_PAGE: the menus' Lua turns the pages
// (gscript.cycle_map) and thief.map_set_page takes any number, but the map's redraw (0x2B57B0, every refresh) reads the two
// quest values and clamps the current page into them (RVA_MAP_CLAMP) before it loads the page's picture. So a page could
// only be added or hidden at either end of the run. tfengine.kpf's map pages (menu/ext/sim_map.lua, pre_map.lua) list the
// pages in the order mods give with mission quest values tfe_map_order_<page> (and hide some with tfe_map_hide_<page>);
// here the clamp leaves a page alone that a mod listed and didn't hide, and clamps the rest as before.
static int *g_mapPage;   // the map's current page; its range just before it: [-2] first, [-1] last
static int MapListed(int page)   // a mod listed this page (tfe_map_order_<page>) and didn't hide it (tfe_map_hide_<page>)
{
    void **q = QuestIface();
    if (!q) return 0;
    char n[48];
    _snprintf_s(n, sizeof n, _TRUNCATE, "tfe_map_order_%d", page);
    int r = QuestExists(q, n);
    if (r) { _snprintf_s(n, sizeof n, _TRUNCATE, "tfe_map_hide_%d", page); r = !(QuestExists(q, n) && QuestGet(q, n)); }
    QuestRelease(q);
    return r;
}
static void MapClamp(int *page)   // in place of the redraw's clamp
{
    int lo = page[-2], hi = page[-1], p = *page;
    if (p >= lo && p <= hi) return;
    __try { if (p >= 0 && p < 256 && MapListed(p)) return; } __except (EXCEPTION_EXECUTE_HANDLER) { }
    *page = p < lo ? lo : hi;
}
static const char MAP_CLAMP_PAT[] = "8B 0D ?? ?? ?? ?? 8B 05 ?? ?? ?? ?? 3B C8 7C 0F 39 0D ?? ?? ?? ?? 0F 4C 0D ?? ?? ?? ?? 8B C1 89 05 ?? ?? ?? ?? E8";
static void InstallMapPages(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_MAP_CLAMP || !RVA_SERVICE_MGR || !RVA_IID_QUESTDATA) { Log("map: the map's page code isn't where expected - map pages stay in the game's order"); return; }
    unsigned char *s = img + RVA_MAP_CLAMP;
    SigPat p;
    if (!SigParse(MAP_CLAMP_PAT, &p) || !SigMatch(s, &p)) { Log("ERROR map: the map's page code differs - map pages stay in the game's order"); return; }
    int *cur = (int *)OvhRip(s, 2, 6), *lo = (int *)OvhRip(s + 6, 2, 6), *hi = (int *)OvhRip(s + 0x10, 2, 6);
    if ((int *)OvhRip(s + 0x16, 3, 7) != hi || (int *)OvhRip(s + 0x1F, 2, 6) != cur || lo + 2 != cur || hi + 1 != cur)
        { Log("ERROR map: the map's page and range aren't laid out as expected - map pages stay in the game's order"); return; }
    g_mapPage = cur;
    unsigned char *back = s + 0x25, *t = CaveOpen(s, 40), *q = t;   // back: the redraw's next call
    if (!t) return;
    *q++ = 0x48; *q++ = 0xB9; *(void **)q = (void *)cur; q += 8;                    // mov rcx, &page
    *q++ = 0x48; *q++ = 0xB8; *(void **)q = (void *)MapClamp; q += 8;               // mov rax, MapClamp
    *q++ = 0xFF; *q++ = 0xD0;                                                       // call rax (the body's frame: aligned, home space)
    *q++ = 0xE9; *(int *)q = (int)(back - (q + 4)); q += 4;                         // jmp back
    CaveClose(t, q);
    if (WriteJump(s, t, 6, "map (pages in any order)"))
        { Log("map: pages a mod lists (tfe_map_order_<page>) show outside the game's first-to-last run"); InterlockedOr(&g_tfeFeat, FEAT_MAP_PAGES); }
}

// --- uncompressed 32-bit .dds textures (v65) --------------------------------------------------------------------------
// The texture loader (ResDdsReadImage) reads an uncompressed 32-bit .dds (no FourCC, 32 bits a pixel) mip by mip: it sets up
// mip n's picture (0x50 bytes each), moves rbx on to mip n+1's (add rbx, 50h), reads mip n's pixels, and then, for a
// BGRA layout, swaps red and blue in the picture at rbx - mip n+1's, not yet set up. So the textures came out with red
// and blue swapped, and the swap read a picture with no pixels behind it (crashes reported with such textures, often in
// texture packs and Thief II material). The 24-bit branch swaps first and moves on after (Thief-Research wiki,
// "Uncompressed 32-bit BGRA .dds swapRB pointer bug"; RE 18 December 2026). Fix: that one call swaps rbx - 50h, the
// picture just read.
static const unsigned char DDS_SITE_BYTES[] = { 0x45, 0x84, 0xE4, 0x74, 0x08, 0x48, 0x8B, 0xCB, 0xE8 };   // test r12b,r12b / je / mov rcx,rbx / call swapRB
static const unsigned char DDS_ADD_BYTES[] = { 0x48, 0x83, 0xC3, 0x50 };                                   // add rbx, 50h (75 bytes before the call)
static void InstallDds32Fix(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_DDS32_SWAP) { Log("textures: the .dds loader isn't where expected - uncompressed 32-bit .dds keep their red/blue bug"); return; }
    unsigned char *s = img + RVA_DDS32_SWAP, *at = s + 5;   // mov rcx, rbx / call swapRB (8 bytes)
    if (memcmp(s, DDS_SITE_BYTES, sizeof DDS_SITE_BYTES) || memcmp(at - 75, DDS_ADD_BYTES, sizeof DDS_ADD_BYTES))
        { Log("ERROR textures: the .dds loader's bytes differ - uncompressed 32-bit .dds not fixed"); return; }
    unsigned char *swap = at + 8 + *(int *)(at + 4), *back = at + 8;
    unsigned char *t = CaveOpen(at, 24), *p = t;
    if (!t) return;
    *p++ = 0x48; *p++ = 0x8D; *p++ = 0x4B; *p++ = 0xB0;                             // lea rcx, [rbx - 50h]: the picture just read
    *p++ = 0xE8; *(int *)p = (int)(swap - (p + 4)); p += 4;                          // call swapRB (the body's frame: aligned)
    *p++ = 0xE9; *(int *)p = (int)(back - (p + 4)); p += 4;                          // jmp back
    CaveClose(t, p);
    if (WriteJump(at, t, 8, "textures (32-bit .dds)"))
        { Log("textures: uncompressed 32-bit .dds load with their own colours"); InterlockedOr(&g_tfeFeat, FEAT_DDS32); }
}

// --- overlay pictures past 15 a frame (v61) ---------------------------------------------------------------------------
// Every overlay item has a texture of its own that the game draws into on the GPU: create clears it and copies the bitmap in,
// a script's Begin/EndTOverlayUpdate draws text or bitmaps into it. That drawing goes through darkHW2DLocal (the hardware 2D
// layer), which keeps one batch per texture drawn this frame: 16 batches, the first for the screen (vt+0x130 picks one,
// RVA_HW2D_TARGET). Once all 16 are taken it hands out no batch at all, and whatever else is drawn into a texture in that
// frame is dropped. The frame draws the batches into their textures (vt+0x118, RVA_HW2D_FLUSH_CALL) and empties them all
// (vt+0x120) at its end, so an item made as the 16th or later in one frame keeps an empty texture for good (RE 18 December
// 2026: 150 items made in one frame, 15 showed; 10 a frame, all 150).
// Fix: when the 16 are taken, the 15 texture batches move to a page of the engine's (their vectors swapped with empty ones,
// so nothing is copied or allocated) and the layer goes on with empty batches. Where the frame draws the batches, each page
// is put back in turn and drawn first, in the order they filled, then the layer's own; a page's vectors are emptied and kept
// for the next frame, as the layer keeps its own. The pages are drawn only where the game draws its batches: drawing them
// at the moment the 16 fill up (tried first, run of1) crashed in the Vulkan driver, outside the frame. Wherever the layer
// empties its batches (vt+0x120, RVA_HW2D_RESET: the frame's end, a frame the window can't draw, the display reopened) the
// pages are emptied with them: a batch holds text as offsets into the layer's string buffer and bitmaps as pointers to
// cached textures, both good only until that reset (review, 18 December 2026).
#define HW_BATCH 0xD8            // one batch: 9 vectors of 0x18 bytes (data, capacity, count at +0xC, growth step +0x10 = 40h)
#define HW_VECS 9
#define HW_BATCHES 0x58          // the batches; ids (the texture per batch, -1 = the screen) at +0x18, count at +0xE24
#define HW_PAGES 64              // 15 textures a page: 975 a frame with the layer's own
static const unsigned char HW_TARGET_BYTES[] = {   // vt+0x130 up to the cap: cmp ecx, 10h / jge <none>
    0x4C, 0x8B, 0xC9, 0x45, 0x33, 0xC0, 0x48, 0x63, 0x89, 0x24, 0x0E, 0x00, 0x00, 0x85, 0xC9, 0x7E, 0x14, 0x49, 0x8D, 0x41, 0x18,
    0x39, 0x10, 0x74, 0x2E, 0x41, 0xFF, 0xC0, 0x48, 0x83, 0xC0, 0x04, 0x44, 0x3B, 0xC1, 0x7C, 0xF0, 0x83, 0xF9, 0x10, 0x7D, 0x3D,
    0x41, 0x89, 0x54, 0x89, 0x18 };
#define HW_CAP_AT 37             // cmp ecx, 10h
// vt+0x118, the draw: its start (the count it reads)
static const unsigned char HW_FLUSH_BYTES[] = { 0x48, 0x8B, 0xC4, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x68, 0x83, 0xB9, 0x24, 0x0E, 0x00, 0x00, 0x01 };
// vt+0x120, the reset, over its first batch: the 9 counts it empties (+0xC of each vector) and the +0x10 it zeroes
static const unsigned char HW_RESET_BYTES[] = {
    0x45, 0x33, 0xD2, 0x48, 0x8B, 0xD1, 0x44, 0x89, 0x51, 0x10, 0x45, 0x8B, 0xC2, 0x45, 0x8B, 0xCA, 0x45, 0x39, 0x54, 0x11, 0x64, 0x76,
    0x05, 0x45, 0x89, 0x54, 0x11, 0x64, 0x45, 0x39, 0x54, 0x11, 0x7C, 0x76, 0x05, 0x45, 0x89, 0x54, 0x11, 0x7C, 0x45, 0x39, 0x94, 0x11,
    0xF4, 0x00, 0x00, 0x00, 0x76, 0x08, 0x45, 0x89, 0x94, 0x11, 0xF4, 0x00, 0x00, 0x00, 0x45, 0x39, 0x94, 0x11, 0x0C, 0x01, 0x00, 0x00,
    0x76, 0x08, 0x45, 0x89, 0x94, 0x11, 0x0C, 0x01, 0x00, 0x00, 0x45, 0x39, 0x94, 0x11, 0x94, 0x00, 0x00, 0x00, 0x76, 0x08, 0x45, 0x89,
    0x94, 0x11, 0x94, 0x00, 0x00, 0x00, 0x45, 0x39, 0x94, 0x11, 0xAC, 0x00, 0x00, 0x00, 0x76, 0x08, 0x45, 0x89, 0x94, 0x11, 0xAC, 0x00,
    0x00, 0x00, 0x45, 0x39, 0x94, 0x11, 0xC4, 0x00, 0x00, 0x00, 0x76, 0x08, 0x45, 0x89, 0x94, 0x11, 0xC4, 0x00, 0x00, 0x00, 0x45, 0x39,
    0x94, 0x11, 0xDC, 0x00, 0x00, 0x00, 0x76, 0x08, 0x45, 0x89, 0x94, 0x11, 0xDC, 0x00, 0x00, 0x00, 0x45, 0x39, 0x94, 0x11, 0x24, 0x01,
    0x00, 0x00, 0x76, 0x08, 0x45, 0x89, 0x94, 0x11, 0x24, 0x01, 0x00, 0x00 };
typedef struct { unsigned char b[15][HW_BATCH]; int ids[15], n; } HwPage;
static HwPage *g_hwPage;          // HW_PAGES, made at install (empty vectors, as the layer's constructor makes them)
static int g_hwUsed;              // pages filled since the last draw (the game's thread: the layer has no lock of its own)
static void *g_hwSelect, *g_hwReset, **g_hwVtOk;
static unsigned char *g_hwDev;   // the layer the pages were filled from
static volatile long g_hwStashes, g_hwRefused, g_hwOut;
static void HwEmptyVectors(unsigned char *b, int batches, int fresh)   // fresh: as the constructor (growth step 40h), else counts only
{
    for (int i = 0; i < batches; i++)
        for (int k = 0; k < HW_VECS; k++) {
            unsigned char *v = b + i * HW_BATCH + k * 0x18;
            if (fresh) { memset(v, 0, 0x18); *(int *)(v + 0x10) = 0x40; }
            else *(int *)(v + 0xC) = 0;
        }
}
static int HwLayerOk(unsigned char *dev)   // the layer's methods are the ones read, and its vectors look as expected
{
    void **vt = *(void ***)dev;
    if (vt == g_hwVtOk) return 1;
    int ok = vt[0x130 / 8] == g_hwSelect && vt[0x120 / 8] == g_hwReset && !memcmp(vt[0x118 / 8], HW_FLUSH_BYTES, sizeof HW_FLUSH_BYTES);
    for (int k = 0; ok && k < HW_VECS; k++) ok = *(int *)(dev + HW_BATCHES + HW_BATCH + k * 0x18 + 0x10) == 0x40;
    if (!ok) { if (!InterlockedExchange(&g_hwRefused, 1)) Log("ERROR overlay: the 2D layer isn't laid out as expected - pictures past 15 a frame stay blank"); return 0; }
    g_hwVtOk = vt;
    return 1;
}
static void HwSwap(unsigned char *a, unsigned char *b, size_t n)
{
    unsigned char t[256];
    for (size_t o = 0; o < n; o += sizeof t) {
        size_t k = n - o < sizeof t ? n - o : sizeof t;
        memcpy(t, a + o, k); memcpy(a + o, b + o, k); memcpy(b + o, t, k);
    }
}
static void HwDropPages(void)   // the filled pages emptied (their storage kept) without drawing them
{
    for (int i = 0; i < g_hwUsed; i++) HwEmptyVectors(g_hwPage[i].b[0], 15, 0);
    g_hwUsed = 0;
}
static void HwReset(unsigned char *dev)   // at the entry of vt+0x120: what the layer drops, its pages drop too
{
    if (g_hwUsed && dev == g_hwDev) HwDropPages();
}
static int Hw2dFull(unsigned char *dev)   // from vt+0x130's cave, the 16 taken: 1 = batches 1..15 are free now, 0 = drop as the game does
{
    if (!HwLayerOk(dev)) return 0;
    int n = *(int *)(dev + 0xE24) - 1;
    if (n != 15) return 0;
    if (g_hwUsed >= HW_PAGES) {
        if (!InterlockedExchange(&g_hwOut, 1)) Log("ERROR overlay: more than %d pictures drawn in one frame - the rest stay blank", 15 * (HW_PAGES + 1));
        return 0;
    }
    g_hwDev = dev;
    HwPage *p = &g_hwPage[g_hwUsed++];
    HwSwap(dev + HW_BATCHES + HW_BATCH, p->b[0], sizeof p->b);   // the page takes the filled vectors, the layer its empty ones
    memcpy(p->ids, dev + 0x1C, sizeof p->ids);
    for (int i = 1; i < 16; i++) *(int *)(dev + 0x18 + i * 4) = -1;
    p->n = n;
    *(int *)(dev + 0xE24) = 1;
    if (InterlockedIncrement(&g_hwStashes) == 1) Log("overlay: more than 15 pictures drawn in one frame - the rest kept for the frame's draw (first time this session)");
    return 1;
}
static void __fastcall HwFlush(unsigned char *dev, void *ctx)   // in place of the frame's call of vt+0x118
{
    void (*draw)(void *, void *) = (void (*)(void *, void *))(*(void ***)dev)[0x118 / 8];
    if (g_hwUsed && *(void ***)dev == g_hwVtOk) {
        static unsigned char cur[15 * HW_BATCH];
        int curIds[15], curN = *(int *)(dev + 0xE24);
        unsigned char *b1 = dev + HW_BATCHES + HW_BATCH;
        memcpy(cur, b1, sizeof cur); memcpy(curIds, dev + 0x1C, sizeof curIds);
        for (int i = 0; i < g_hwUsed; i++) {
            HwPage *p = &g_hwPage[i];
            memcpy(b1, p->b[0], sizeof p->b); memcpy(dev + 0x1C, p->ids, sizeof p->ids);
            *(int *)(dev + 0xE24) = 1 + p->n;
            draw(dev, ctx);
            HwEmptyVectors(b1, 15, 0);
            memcpy(p->b[0], b1, sizeof p->b);
        }
        memcpy(b1, cur, sizeof cur); memcpy(dev + 0x1C, curIds, sizeof curIds);
        *(int *)(dev + 0xE24) = curN;
        g_hwUsed = 0;
    }
    HwDropPages();   // (a layer not the checked one: nothing of the pages drawn)
    draw(dev, ctx);
}
static void InstallOverlayFrame(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_HW2D_TARGET || !RVA_HW2D_FLUSH_CALL || !RVA_HW2D_RESET) { Log("overlay: the 2D layer's code isn't where expected - pictures past 15 a frame stay blank"); return; }
    unsigned char *f = img + RVA_HW2D_TARGET, *call = img + RVA_HW2D_FLUSH_CALL, *rst = img + RVA_HW2D_RESET;
    static const unsigned char CALL1[] = { 0x48, 0x8B, 0x01, 0x48, 0x8B, 0x15 }, CALL2[] = { 0xFF, 0x90, 0x18, 0x01, 0x00, 0x00 };
    if (memcmp(f, HW_TARGET_BYTES, sizeof HW_TARGET_BYTES) || memcmp(call, CALL1, sizeof CALL1) || memcmp(call + 10, CALL2, sizeof CALL2)
        || memcmp(rst, HW_RESET_BYTES, sizeof HW_RESET_BYTES))
        { Log("ERROR overlay: the 2D layer's bytes differ - pictures past 15 a frame stay blank"); return; }
    g_hwPage = (HwPage *)VirtualAlloc(NULL, sizeof(HwPage) * HW_PAGES, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!g_hwPage) { Log("ERROR overlay: no memory for the 2D pages - pictures past 15 a frame stay blank"); return; }
    for (int i = 0; i < HW_PAGES; i++) HwEmptyVectors(g_hwPage[i].b[0], 15, 1);
    g_hwSelect = f; g_hwReset = rst;
    // the reset first (its first 6 bytes: xor r10d,r10d / mov rdx,rcx move as they are), then the frame's draw: with no page
    // filled each only does what it did
    if (!HookDetour(rst, HW_RESET_BYTES, 6, (void *)HwReset, 0, 0, "overlay (pictures a frame: the reset)")) return;
    // the draw: call <cave> over the 6-byte call (rcx = the layer, rdx = the context, as it has them); the return address stays
    // in the frame function, which has unwind data (review)
    unsigned char *at = call + 10, *t = CaveOpen(at, 16);
    if (!t) return;
    unsigned char *p = t;
    *p++ = 0x48; *p++ = 0xB8; *(void **)p = (void *)HwFlush; p += 8;              // mov rax, HwFlush
    *p++ = 0xFF; *p++ = 0xE0;                                                       // jmp rax (returns after the call)
    CaveClose(t, p);
    unsigned char cl[6] = { 0xE8, 0, 0, 0, 0, 0x90 };                              // call <cave> / nop
    *(int *)(cl + 1) = (int)(t - (at + 5));
    if (!WriteCode(at, cl, sizeof cl, "overlay (pictures a frame: the draw)")) return;
    // then vt+0x130's cap
    unsigned char *cap = f + HW_CAP_AT, *room = cap + 5, *none = cap + 5 + (signed char)cap[4];
    t = CaveOpen(cap, 64);
    if (!t) return;
    p = t;
    *p++ = 0x83; *p++ = 0xF9; *p++ = 0x10;                                          // cmp ecx, 10h
    *p++ = 0x0F; *p++ = 0x8C; *(int *)p = (int)(room - (p + 4)); p += 4;           // jl <room>: as before
    *p++ = 0x52; *p++ = 0x41; *p++ = 0x51;                                          // push rdx / push r9 (id, the layer)
    *p++ = 0x48; *p++ = 0x83; *p++ = 0xEC; *p++ = 0x28;                             // sub rsp, 28h (aligned: entry 8 + 16 + 28h)
    *p++ = 0x49; *p++ = 0x8B; *p++ = 0xC9;                                          // mov rcx, r9
    *p++ = 0x48; *p++ = 0xB8; *(void **)p = (void *)Hw2dFull; p += 8;              // mov rax, Hw2dFull
    *p++ = 0xFF; *p++ = 0xD0;                                                       // call rax
    *p++ = 0x48; *p++ = 0x83; *p++ = 0xC4; *p++ = 0x28;                             // add rsp, 28h
    *p++ = 0x41; *p++ = 0x59; *p++ = 0x5A;                                          // pop r9 / pop rdx
    *p++ = 0x85; *p++ = 0xC0;                                                       // test eax, eax
    *p++ = 0x0F; *p++ = 0x84; *(int *)p = (int)(none - (p + 4)); p += 4;           // jz <none>: dropped, as the game does
    *p++ = 0xB9; *(int *)p = 1; p += 4;                                             // mov ecx, 1 (the count, batches 1.. free)
    *p++ = 0xE9; *(int *)p = (int)(room - (p + 4)); p += 4;                         // jmp <room>
    CaveClose(t, p);
    if (WriteJump(cap, t, 5, "overlay (pictures a frame)"))
        { Log("overlay: more than 15 overlay pictures can be drawn in one frame (trampolines at the draw and the cap)"); InterlockedOr(&g_tfeFeat, FEAT_OVL_FRAME); }
}

// --- shop icons after a mouse-wheel scroll (v48) --------------------------------------------------------------
// The shop draws each row's item picture into one of 30 icon slots (RVA_SHOP_ICON_SLOTS, 0x38 each, keyed by item +0x2C
// and container +0x30). A row claims its slot every frame it is drawn on screen (RVA_FN_SHOP_ICON_CLAIM: the key search
// runs first, then the screen test, so a row drawn off screen keeps a slot it has but takes no new one). Slots are only
// ever given back all at once: by the shop's tick when the flag RVA_LOADOUT_DIRTY is set (its only reader; set by
// selecting a row, buying, selling, clearing the cart, building the lists, a resize), and directly by a few other paths
// (building the lists, the gamepad-disconnected screen). Every arrow-key press selects, so the keyboard empties the table
// each time. The mouse wheel scrolls without selecting: rows that scrolled away keep their slots, and once 30 are taken
// the newly shown rows have no picture (user's File 1, Undercover shop, 53 rows:
// run wrun 16 December 2026 - 30/30 taken, 19 held by rows off screen, ~1400 claims a second refused, the bottom rows
// blank; one Down press brought them back).
// Fix: in front of the claim, when the row has no slot and all 30 are taken, set the rebuild flag (what a selection does):
// the next tick frees them and the ~20 rows on screen claim again. Every row of the lists calls the claim each frame,
// on screen or not (53 rows -> ~3200 calls a second at 60 fps), but after a reset only the rows on screen take slots and
// the rest find free ones, so it doesn't repeat; only a restyled shop with more than 30 rows on screen at once could, and
// the 250 ms limit keeps that to 4 resets a second (vanilla would leave rows blank there). Review 16 December 2026.
static const unsigned char SHOPICON_BYTES[5] = { 0x48, 0x89, 0x5C, 0x24, 0x18 };   // mov [rsp+18h], rbx
static ULONGLONG g_shopIconReset;
static volatile long g_shopIconResets;
static void __cdecl ShopIconClaim(const unsigned char *info)   // the claim's first argument (the row's info record)
{
    __try {
        const unsigned char *s = g_exe + RVA_SHOP_ICON_SLOTS;
        int item = *(const int *)(info + 0x24), cont = *(const int *)(info + 0x28);
        for (int i = 0; i < 30; i++, s += 0x38) {
            int o = *(const int *)(s + 0x2C);
            if (o == 0 || (o == item && *(const int *)(s + 0x30) == cont)) return;   // it has one, or one is free
        }
        volatile int *dirty = (volatile int *)(g_exe + RVA_LOADOUT_DIRTY);
        ULONGLONG now = GetTickCount64();
        if (*dirty || now - g_shopIconReset < 250) return;
        *dirty = 1;
        g_shopIconReset = now;
        if (InterlockedIncrement(&g_shopIconResets) <= 3) Log("shop icons: all 30 slots taken - the icons are drawn again");
    } __except (EXCEPTION_EXECUTE_HANDLER) { }
}
static void InstallShopIconFix(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_FN_SHOP_ICON_CLAIM || !RVA_SHOP_ICON_SLOTS || !RVA_LOADOUT_DIRTY) { Log("shop icons: the icon code isn't where expected - not fixed"); return; }
    unsigned char *f = img + RVA_FN_SHOP_ICON_CLAIM;
    // the claim's own search must be the one this copies: 30 slots (cmp edi,1Eh), 0x38 apart (add rcx,38h), from the
    // container key of slot 0 (lea rcx,[rip+d] -> slots + 0x30)
    int lea = 0;
    __try {
        for (int i = 0; i + 7 <= 0x100 && !lea; i++)
            if (f[i] == 0x48 && f[i + 1] == 0x8D && f[i + 2] == 0x0D && f + i + 7 + *(int *)(f + i + 3) == img + RVA_SHOP_ICON_SLOTS + 0x30) lea = 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { lea = 0; }
    // and the offsets ShopIconClaim reads: slot key at +0x2C (mov eax,[rcx-4]), the row's item +0x24 (cmp eax,[rsi+24h])
    // and container +0x28 (mov eax,[rsi+28h])
    if (!lea || !CodeHas(f, 0x100, "\x48\x83\xC1\x38", 4) || !CodeHas(f, 0x100, "\x83\xFF\x1E", 3)
        || !CodeHas(f, 0x100, "\x8B\x41\xFC", 3) || !CodeHas(f, 0x100, "\x3B\x46\x24", 3) || !CodeHas(f, 0x100, "\x8B\x46\x28", 3)) {
        Log("ERROR shop icons: the claim's slot search isn't the expected one - not fixed");
        return;
    }
    if (HookDetour(f, SHOPICON_BYTES, 5, (void *)ShopIconClaim, 0, 0, "shop icons (claim)"))
        { Log("shop icons: rows scrolled in with the mouse wheel get their pictures"); InterlockedOr(&g_tfeFeat, FEAT_ICONS); }
}

// --- the shop's lists sorted by type (v49; v57: what sorts where comes from the mods) ---------------------------------
// The shop's three lists (0 starting gear, 1 cart, 2 wares; RVA_LOADOUT_LISTS, a std::vector each) are rebuilt by
// RVA_FN_LOADOUT_LIST(?, kind, container) whenever the shop opens or anything is bought, sold or cleared (co-op's shared
// stock calls it too): it walks the container and appends one 0x58-byte row per item (RVA_FN_LOADOUT_ADD), in the
// container system's order - no order at all to a player. The menu only reads a list on its next update (the append just
// marks "storefront" / "cart" changed), so the builder is wrapped (HookWrap) and each list is sorted right after it.
// Row: +0 list kind, +8 the name (MSVC std::string: text inline under 16 characters, size +0x18, capacity +0x20; not
// self-referential, so rows move byte for byte), +0x28 a second string, +0x48 the item's object id, +0x4C / +0x50 numbers.
// Order: by type - each row's family (the most specific family archetype it inherits from: Object.InheritsFrom through the
// object script service), the families in the sort block's "order" - then (v58, user: the default) by price,
// cheapest first (+0x4C), the item order breaking ties; or ("by": "campaign", v49's) by each item's place in the item
// order (a row takes the place of the most specific entry it inherits from, so an item built on one sorts with it; one
// built on none goes to the end of its family). Then by name, a marked row (a Black Market offer) right after the plain one
// of the same name, whatever it costs; a stand-in row (a Black Market "deal": an object sold in place of another, which a
// quest value names) takes the family and place of the item it stands in for.
// v57: the families, the item order, the stand-ins, the markers and the info boxes (ShopTag) were lists in here, our own
// mods' items among them. The engine now has the game's own families and items (SD_GAME_*), and every enabled mod adds its
// own in tfengine/shop.json (SdLoad, read through the menu-file route whenever the mod list changes; docs/shop.md):
//   { "families": [ { "name": "keys", "label": "Keys", "archetypes": ["Key"] }, { "name": "throwables", "archetypes": ["MyBomb"] } ],
//     "items":    [ { "archetype": "TP_FlareArrow", "after": "Noise" }, { "archetype": "X", "before": "Flashbomb" } ],
//     "standins": [ { "archetype": "TP_BMSlot1", "quest": "tp_bm_s1" } ],
//     "markers":  [ " (Black Market" ],
//     "tags":     [ { "tag": "ec-bm", "nameContains": " (Black Market", "when": "@self.shopRibbon" } ],
//     "sort":     { "on": "@self.shopSort", "by": "price", "order": "@self.shopOrder" } }
// v67 (1.7.0): the engine has no shop settings of its own. It sorts only when an enabled mod's shop.json has a "sort" block
// (Taffer's Tweaks): its values, each a literal or "@<owner>.<key>" (a setting, the declared default when unset), say
// whether to sort ("on"), within a family by price or campaign order ("by"), the families' order ("order") and archetype
// names that come first ("first"). The first mod in the list with a "sort" block counts. Rows are tagged by the mods'
// "tags" rules (ShopTag). docs/shop.md.
#define SS_ROW 0x58
static volatile long g_emShopPage;   // v51: the shop page in use is tfengine.kpf's (InstallMenuFiles) - rows get tagged
#define SS_MAX 256
#define SD_FAMS 16
#define SD_FAM_ARCHS 8
#define SD_ITEMS 192
#define SD_STANDINS 32
#define SD_TAGS 64
#define SD_TAG_ARCHS 24
#define SD_MARKERS 4
#define SD_NAME 48
typedef struct { char name[24], label[48], arch[SD_FAM_ARCHS][SD_NAME]; int narch; } SdFamily;
static SdFamily g_sdFam[SD_FAMS];
static int g_sdFams, g_sdOther;            // g_sdOther: "other", for a row of no family
static char g_sdItem[SD_ITEMS][SD_NAME];   // the item order the mods made (before the sort block's "first")
static int g_sdItems;
static struct { char arch[SD_NAME], quest[32]; } g_sdStand[SD_STANDINS];
static int g_sdStands;
// v67: tag rules (shop.json "tags"): a row that matches gets the rule's tags (classes on the shop page), in the order of the
// mod list; in a group only the most specific match counts. when: a setting ("@<owner>.<key>") that has to be on.
typedef struct { char tag[48], arch[SD_TAG_ARCHS][SD_NAME], obj[4][SD_NAME], contains[SD_NAME], after[16], group[24], when[80], mod[48];
                 int narch, nobj; } SdTag;
static SdTag g_sdTag[SD_TAGS];
static int g_sdTags;
static struct { int have; char mod[48], on[80], by[80], order[512], first[600]; } g_sdSort;   // v67: the "sort" block in use
static char g_sdMarker[SD_MARKERS][SD_NAME];
static int g_sdMarkers;
static int g_sdGenLoaded = -1;             // the mod list (g_emGen) the data was made for
static const struct { const char *name, *label, *arch; } SD_GAME_FAMILIES[] = {
    { "arrows", "Arrows", "Projectile" }, { "throwables", "Bombs and Thrown Tools", "Grenadz" }, { "potions", "Potions", "Potions" },
    { "tools", "Tools", "Tulz" }, { "maps", "Maps and Notes", "Scroll" }, { "other", "Everything Else", NULL },
};
// the game's items in the order the campaign first gives or sells them (the missions' starting points and stores:
// Bafford 2, Cragscleft 3, Bonehoard 4, Assassins 5, Thieves' Guild 6, Haunted Cathedral 8, Mage Towers 9, Lost City 10)
static const char *const SD_GAME_ITEMS[] = {
    "Broadhead", "Water", "EarthArrow", "RopeArrow", "Noise", "FireArr", "GasArrow",   // arrows
    "Flashbomb", "Mine", "GasMine",                                                   // throwables
    "HealingPotion", "SpeedPotion", "HolyH2O", "AirPotion",                           // potions
    "LockPick",                                                                       // tools (both picks and each one)
    "Papyrus",                                                                        // maps
};
#define SS_ITEMS_MAX (SD_ITEMS + 32)
static char g_ssItemBuf[1024];                 // the sort block's "first" (names cut in place)
static const char *g_ssItem[SS_ITEMS_MAX];     // the order in use: "first" first, then the mods' order without those
static int g_ssItems;
#define SS_UNLISTED 10000                      // the place of a row that inherits from no list entry
typedef void (*LoadoutListFn)(void *, int, int);
static LoadoutListFn g_ssOrig;
static int g_ssRank[SD_FAMS];       // family -> place in the order
static char g_ssOrderSetting[512];  // the families' order in use ("order" of the sort block, applied to the families there are)
static volatile long g_ssLogged;
static int g_ssByPrice = 1;         // v58: within a family by price (the default) or by the item order (campaign)
static void SdLoad(void);           // below the menu-file route (it reads the mods' files through it)

typedef int *(*ObjNamedFn)(void *, int *, const char *);
typedef int *(*ObjInheritsFn)(void *, int *, int, int);
typedef int *(*ObjArchetypeFn)(void *, int *, int);   // vt+0xF0 (Object.Archetype's thunk 0x2EEA90 calls it so)
static int SsNamed(void **svc, const char *name) { int out = 0; ((ObjNamedFn)(*(void ***)svc)[0x60 / 8])(svc, &out, name); return out; }
static int SsInherits(void **svc, int obj, int arch) { int out = 0; ((ObjInheritsFn)(*(void ***)svc)[0x80 / 8])(svc, &out, obj, arch); return out != 0; }
static int SsArchetype(void **svc, int obj) { int out = 0; ((ObjArchetypeFn)(*(void ***)svc)[0xF0 / 8])(svc, &out, obj); return out; }

static const char *SsName(const unsigned char *r, size_t *len)
{
    size_t size = *(const size_t *)(r + 0x18), cap = *(const size_t *)(r + 0x20);
    *len = size;
    return cap >= 16 ? *(const char *const *)(r + 8) : (const char *)(r + 8);
}
static size_t SsBaseLen(const char *s, size_t n)   // the name before the first marker (" (Black Market..."); n when none
{
    size_t best = n;
    for (int k = 0; k < g_sdMarkers; k++) {
        size_t ml = strlen(g_sdMarker[k]);
        for (size_t i = 0; ml && i + ml <= n && i < best; i++) if (_strnicmp(s + i, g_sdMarker[k], ml) == 0) { best = i; break; }
    }
    return best;
}
static int SsCmp(const char *a, size_t an, const char *b, size_t bn)   // case-insensitive, then shorter first
{
    size_t m = an < bn ? an : bn;
    int c = _strnicmp(a, b, m);
    return c ? c : (an < bn ? -1 : an > bn ? 1 : 0);
}

// the stand-ins' archetypes and the items they stand in for now (archetype ids, from the mission's quest values)
static int g_ssStandArch[SD_STANDINS], g_ssStandFor[SD_STANDINS];
static void SsStandIns(void **svc)
{
    void **q = NULL;
    __try { q = QuestIface(); } __except (EXCEPTION_EXECUTE_HANDLER) { q = NULL; }
    for (int s = 0; s < g_sdStands; s++) {
        g_ssStandArch[s] = SsNamed(svc, g_sdStand[s].arch); g_ssStandFor[s] = 0;
        __try { if (g_ssStandArch[s] && q && QuestExists(q, g_sdStand[s].quest)) g_ssStandFor[s] = QuestGet(q, g_sdStand[s].quest); } __except (EXCEPTION_EXECUTE_HANDLER) { g_ssStandFor[s] = 0; }
    }
    QuestRelease(q);
}
static int SsItemOf(void **svc, int obj)   // what a row stands for: a stand-in's item (an archetype id, negative), else its object
{
    if (!obj) return 0;
    int a = SsArchetype(svc, obj);
    for (int s = 0; a && s < g_sdStands; s++) if (g_ssStandArch[s] == a && g_ssStandFor[s] < 0) return g_ssStandFor[s];
    return obj;
}
static int g_ssFamArch[SD_FAMS][SD_FAM_ARCHS];
static void SsFamilies(void **svc) { for (int f = 0; f < g_sdFams; f++) for (int a = 0; a < g_sdFam[f].narch; a++) g_ssFamArch[f][a] = SsNamed(svc, g_sdFam[f].arch[a]); }
static int SsFamilyOf(void **svc, int item)   // the most specific family archetype it inherits from (SsFamilies first); "other" when none
{
    int bestF = -1, bestA = 0;
    for (int f = 0; item && f < g_sdFams; f++)
        for (int a = 0; a < g_sdFam[f].narch; a++) {
            int arch = g_ssFamArch[f][a];
            if (!arch || !SsInherits(svc, item, arch)) continue;
            if (bestF < 0 || SsInherits(svc, arch, bestA)) { bestF = f; bestA = arch; }
        }
    return bestF < 0 ? g_sdOther : bestF;
}
static const char *SsFind(const char *s, size_t n, const char *what)   // what in s[0..n), case ignored; NULL when not
{
    size_t w = strlen(what);
    for (size_t i = 0; w && i + w <= n; i++) if (_strnicmp(s + i, what, w) == 0) return s + i;
    return NULL;
}

static void ShopSort(int kind)
{
    if (kind < 0 || kind > 2) return;
    unsigned char **v = (unsigned char **)(g_exe + RVA_LOADOUT_LISTS + kind * 0x18);
    unsigned char *begin = v[0], *end = v[1];
    if (!begin || end <= begin || (size_t)(end - begin) % SS_ROW) return;
    int n = (int)((end - begin) / SS_ROW);
    if (n < 2) return;
    if (n > SS_MAX) { Log("shop sort: %d rows - left as they are", n); return; }
    void **svc = *(void ***)(g_exe + RVA_OBJSRV_PTR);
    if (!svc) return;
    SdLoad();
    SsFamilies(svc);
    SsStandIns(svc);
    static int itemArch[SS_ITEMS_MAX];
    for (int e = 0; e < g_ssItems; e++) itemArch[e] = SsNamed(svc, g_ssItem[e]);   // 0: not in this game (a mod that's off)
    static struct { int fam, bm, idx, place, price; size_t len, base; const char *name; } k[SS_MAX];   // game thread only
    for (int i = 0; i < n; i++) {
        const unsigned char *r = begin + (size_t)i * SS_ROW;
        int obj = SsItemOf(svc, *(const int *)(r + 0x48));   // a stand-in: sorted as the item it stands in for
        k[i].idx = i;
        k[i].price = *(const int *)(r + 0x4C);   // v58: the data model's price
        k[i].name = SsName(r, &k[i].len);
        k[i].base = SsBaseLen(k[i].name, k[i].len);
        k[i].bm = k[i].base < k[i].len;
        k[i].fam = SsFamilyOf(svc, obj);   // its family: the most specific family archetype it inherits from
        // its place: the most specific list entry it inherits from (one that no other matching entry inherits from)
        int best = -1;
        for (int e = 0; obj && e < g_ssItems; e++) {
            if (!itemArch[e] || !SsInherits(svc, obj, itemArch[e])) continue;
            if (best < 0 || SsInherits(svc, itemArch[e], itemArch[best])) best = e;
        }
        k[i].place = best < 0 ? SS_UNLISTED : best;
    }
    for (int i = 0; i < n; i++) {   // a marked row: the family and place of the plain row of the same name, if there is one
        if (!k[i].bm) continue;
        for (int j = 0; j < n; j++)
            if (!k[j].bm && k[j].len == k[i].base && _strnicmp(k[j].name, k[i].name, k[i].base) == 0) { k[i].fam = k[j].fam; k[i].place = k[j].place; k[i].price = k[j].price; break; }
    }
    int perm[SS_MAX];
    for (int i = 0; i < n; i++) perm[i] = i;
    for (int i = 1; i < n; i++) {   // insertion sort (stable): family, price (or place), place, name without the marker, plain first, name
        int x = perm[i], j = i - 1;
        for (; j >= 0; j--) {
            int y = perm[j], c = g_ssRank[k[y].fam] - g_ssRank[k[x].fam];
            if (!c && g_ssByPrice) c = (k[y].price > k[x].price) - (k[y].price < k[x].price);
            if (!c) c = k[y].place - k[x].place;
            if (!c) c = SsCmp(k[y].name, k[y].base, k[x].name, k[x].base);
            if (!c) c = k[y].bm - k[x].bm;
            if (!c) c = SsCmp(k[y].name, k[y].len, k[x].name, k[x].len);
            if (c <= 0) break;
            perm[j + 1] = y;
        }
        perm[j + 1] = x;
    }
    int moved = 0;
    for (int i = 0; i < n; i++) if (perm[i] != i) { moved = 1; break; }
    if (g_verbose && InterlockedIncrement(&g_ssLogged) <= 6) {
        Log("shop sort: list %d, %d rows%s", kind, n, moved ? "" : " (already in order)");
        for (int i = 0; i < n; i++) {
            int p = k[perm[i]].place;
            Log("shop sort:   %-10s %6d %-16s %.*s", g_sdFam[k[perm[i]].fam].name, k[perm[i]].price, p == SS_UNLISTED ? "(not listed)" : g_ssItem[p], (int)k[perm[i]].len, k[perm[i]].name);
        }
    }
    if (!moved) return;
    unsigned char *tmp = (unsigned char *)malloc((size_t)n * SS_ROW);
    if (!tmp) return;
    for (int i = 0; i < n; i++) memcpy(tmp + (size_t)i * SS_ROW, begin + (size_t)perm[i] * SS_ROW, SS_ROW);
    memcpy(begin, tmp, (size_t)n * SS_ROW);   // whole rows moved; nothing points into them (see above)
    free(tmp);
}
// v67: the rows' tags (v51-v66: fixed ones, "tfe:bm" and "tfe:b1".."tfe:b8", for this kpf's boxes and ribbon). A row's
// second string (+0x28) is the data model's "desc", which the game's page never shows (the description below the lists is
// the selected object's own, looked up by id). While tfengine.kpf's shop page is the one served, it holds the row's tags,
// space-separated, and the page binds it to the row's classes: the tags of every "tags" rule the row matches, in the order
// of the mod list (in a group only the most specific match). A rule matches a row by an object name (the row's own object),
// an archetype the row's item inherits from (a stand-in counts as its item), or text in its name; "when" names a setting
// that has to be on. Strings are changed in place and never made longer than they have room for (the game's own allocator
// owns them, so the engine can't give them more): a row's tags share its desc's room, 15 characters at least (a description
// usually leaves far more), and tags that don't fit are left out (logged). "nameAfter" cuts the row's name to the part
// after that text (Taffer's Economy's boxes show "3093g" under the caption "Saved gold").
static void StSet(unsigned char *s, const char *text, size_t n)   // an MSVC std::string at s, given text that fits
{
    size_t cap = *(size_t *)(s + 0x18);
    if (n > cap) return;
    char *d = cap >= 16 ? *(char **)s : (char *)s;
    memmove(d, text, n); d[n] = 0;
    *(size_t *)(s + 0x10) = n;
}
static void MsLoad(void);
static int MsFind(const char *full);
static void MsValue(int ri, char *out, size_t on);
// a value of a shop.json "sort" or "when": a literal, or "@<owner>.<key>" for a setting (a declared one's value or default);
// "@self.<key>" is a setting of the mod the file comes from (mod: its name in the mod list, a Workshop item's number too)
static void SdValue(const char *spec, const char *mod, char *out, size_t n, const char *def)
{
    if (!spec || !spec[0]) { strncpy_s(out, n, def, _TRUNCATE); return; }
    if (spec[0] != '@') { strncpy_s(out, n, spec, _TRUNCATE); return; }
    char full[160];
    if (!_strnicmp(spec + 1, "self.", 5) && mod && mod[0]) _snprintf_s(full, sizeof full, _TRUNCATE, "%s.%s", mod, spec + 6);
    else strncpy_s(full, sizeof full, spec + 1, _TRUNCATE);
    MsLoad();
    int ri = MsFind(full);
    if (ri >= 0) { char v[520]; MsValue(ri, v, sizeof v); strncpy_s(out, n, v, _TRUNCATE); return; }
    if (!EngineSetting(full, out, n, NULL)) strncpy_s(out, n, def, _TRUNCATE);
}
static int SdOn(const char *spec, const char *mod, int def)
{
    char v[16];
    SdValue(spec, mod, v, sizeof v, def ? "1" : "0");
    return !_stricmp(v, "1") || !_stricmp(v, "on") || !_stricmp(v, "yes") || !_stricmp(v, "true");
}
static void ShopTag(int kind)
{
    if (kind < 0 || kind > 2 || !g_ssOrig) return;   // the wrapper's checks passed (lists, rows, object service)
    unsigned char **v = (unsigned char **)(g_exe + RVA_LOADOUT_LISTS + kind * 0x18);
    unsigned char *begin = v[0], *end = v[1];
    if (!begin || end <= begin || (size_t)(end - begin) % SS_ROW) return;
    void **svc = *(void ***)(g_exe + RVA_OBJSRV_PTR);
    if (!svc) return;
    SdLoad();
    SsStandIns(svc);
    int n = (int)((end - begin) / SS_ROW);
    static int active[SD_TAGS], archId[SD_TAGS][SD_TAG_ARCHS], objId[SD_TAGS][4];   // game thread only
    static volatile long dropped;
    for (int t = 0; t < g_sdTags; t++) {
        active[t] = !g_sdTag[t].when[0] || SdOn(g_sdTag[t].when, g_sdTag[t].mod, 0);
        for (int a = 0; a < g_sdTag[t].narch; a++) archId[t][a] = active[t] ? SsNamed(svc, g_sdTag[t].arch[a]) : 0;
        for (int o = 0; o < g_sdTag[t].nobj; o++) objId[t][o] = active[t] ? SsNamed(svc, g_sdTag[t].obj[o]) : 0;
    }
    for (int r = 0; r < n; r++) {
        unsigned char *row = begin + (size_t)r * SS_ROW;
        size_t len; const char *name = SsName(row, &len);
        int obj = *(const int *)(row + 0x48), item = SsItemOf(svc, obj);
        int hit[SD_TAGS], hitArch[SD_TAGS];
        for (int t = 0; t < g_sdTags; t++) {
            const SdTag *g = &g_sdTag[t];
            hit[t] = 0; hitArch[t] = 0;
            if (!active[t]) continue;
            for (int o = 0; obj && o < g->nobj && !hit[t]; o++) if (objId[t][o] && objId[t][o] == obj) hit[t] = 1;
            for (int a = 0; item && a < g->narch; a++) {
                int arch = archId[t][a];
                if (!arch || !SsInherits(svc, item, arch)) continue;
                if (!hitArch[t] || SsInherits(svc, arch, hitArch[t])) hitArch[t] = arch;
                hit[t] = 1;
            }
            if (!hit[t] && g->contains[0] && SsFind(name, len, g->contains)) hit[t] = 1;
        }
        for (int t = 0; t < g_sdTags; t++) {   // a group: the most specific archetype match counts (else the first)
            if (!hit[t] || !g_sdTag[t].group[0]) continue;
            for (int u = t + 1; u < g_sdTags; u++) {
                if (!hit[u] || _stricmp(g_sdTag[u].group, g_sdTag[t].group)) continue;
                if (hitArch[u] && hitArch[t] && hitArch[u] != hitArch[t] && SsInherits(svc, hitArch[u], hitArch[t])) { hit[t] = 0; break; }
                hit[u] = 0;
            }
        }
        char tags[256]; size_t tl = 0, cap = *(size_t *)(row + 0x28 + 0x18); int cut = 0;
        for (int t = 0; t < g_sdTags; t++) {
            if (!hit[t]) continue;
            size_t l = strlen(g_sdTag[t].tag), need = tl + (tl ? 1 : 0) + l;
            if (need > cap || need + 1 > sizeof tags) { cut = 1; continue; }
            if (tl) tags[tl++] = ' ';
            memcpy(tags + tl, g_sdTag[t].tag, l); tl += l;
        }
        tags[tl] = 0;
        StSet(row + 0x28, tags, tl);
        if (cut && InterlockedIncrement(&dropped) <= 5)
            Log("shop tags: \"%.*s\" has room for %d characters of tags - some left out (kept: \"%s\")", (int)(len > 60 ? 60 : len), name, (int)cap, tags);
        for (int t = 0; t < g_sdTags; t++)
            if (hit[t] && g_sdTag[t].after[0]) {
                const char *at = SsFind(name, len, g_sdTag[t].after);
                if (at) { size_t off = (size_t)(at - name) + strlen(g_sdTag[t].after); StSet(row + 8, name + off, len - off); break; }
            }
    }
}
// the sort block's values into the sort's state; 1 = sort now (a mod's "sort" block is there and its "on" is on)
static int g_ssOrderGen = -2;
static void SsSetOrder(const char *list);
static void SdItemOrder(const char *first);
static int SdSortPolicy(void)
{
    SdLoad();
    if (!g_sdSort.have || !SdOn(g_sdSort.on, g_sdSort.mod, 1)) return 0;
    char by[32], order[sizeof g_ssOrderSetting], first[600];
    SdValue(g_sdSort.by, g_sdSort.mod, by, sizeof by, "price");
    g_ssByPrice = _stricmp(by, "campaign") != 0;
    SdValue(g_sdSort.order, g_sdSort.mod, order, sizeof order, "");
    if (strcmp(order, g_ssOrderSetting) || g_ssOrderGen != g_sdGenLoaded) { SsSetOrder(order); g_ssOrderGen = g_sdGenLoaded; }
    SdValue(g_sdSort.first, g_sdSort.mod, first, sizeof first, "");
    SdItemOrder(first);
    return 1;
}
static void __cdecl ShopListWrap(void *a, int kind, int container)
{
    g_ssOrig(a, kind, container);
    __try { if (SdSortPolicy()) ShopSort(kind); } __except (EXCEPTION_EXECUTE_HANDLER) { Log("ERROR shop sort: faulted - list %d left as built", kind); }
    if (g_emShopPage) __try { ShopTag(kind); } __except (EXCEPTION_EXECUTE_HANDLER) { Log("ERROR shop page: tagging faulted - list %d", kind); }
    PluginFire(TFE_EV_SHOP_LIST, &kind);   // v54
}
static int SdFamilyFind(const char *name) { for (int f = 0; f < g_sdFams; f++) if (!_stricmp(g_sdFam[f].name, name)) return f; return -1; }
// the families' order (the sort block's "order"): named families first, in that order; the rest after, in their own order
static void SsSetOrder(const char *list)
{
    char order[sizeof g_ssOrderSetting];
    strncpy_s(order, sizeof order, list ? list : "", _TRUNCATE);
    strcpy_s(g_ssOrderSetting, sizeof g_ssOrderSetting, order);
    int next = 0, placed[SD_FAMS] = { 0 }, rank[SD_FAMS];
    for (char *ctx = NULL, *tok = strtok_s(order, ", ", &ctx); tok; tok = strtok_s(NULL, ", ", &ctx)) {
        int f = SdFamilyFind(tok);
        if (f >= 0 && !placed[f]) { placed[f] = 1; rank[f] = next++; }
    }
    for (int f = 0; f < g_sdFams; f++) if (!placed[f]) rank[f] = next++;
    memcpy(g_ssRank, rank, sizeof rank);
}
// the game's families and items (then the mods' are added by SdLoad)
static void SdGame(void)
{
    g_sdFams = 0;
    for (int i = 0; i < (int)(sizeof SD_GAME_FAMILIES / sizeof SD_GAME_FAMILIES[0]); i++) {
        SdFamily *f = &g_sdFam[g_sdFams++];
        memset(f, 0, sizeof *f);
        strcpy_s(f->name, sizeof f->name, SD_GAME_FAMILIES[i].name); strcpy_s(f->label, sizeof f->label, SD_GAME_FAMILIES[i].label);
        if (SD_GAME_FAMILIES[i].arch) strcpy_s(f->arch[f->narch++], SD_NAME, SD_GAME_FAMILIES[i].arch);
    }
    g_sdOther = SdFamilyFind("other");
    g_sdItems = 0;
    for (int i = 0; i < (int)(sizeof SD_GAME_ITEMS / sizeof SD_GAME_ITEMS[0]); i++) strcpy_s(g_sdItem[g_sdItems++], SD_NAME, SD_GAME_ITEMS[i]);
    g_sdStands = g_sdMarkers = g_sdTags = 0;
    memset(&g_sdSort, 0, sizeof g_sdSort);
}
// the order in use: the sort block's "first" names first, then the item order without those
static void SdItemOrder(const char *first)
{
    strncpy_s(g_ssItemBuf, sizeof g_ssItemBuf, first ? first : "", _TRUNCATE);
    g_ssItems = 0;
    for (char *ctx = NULL, *tok = strtok_s(g_ssItemBuf, ", ", &ctx); tok && g_ssItems < SS_ITEMS_MAX; tok = strtok_s(NULL, ", ", &ctx))
        g_ssItem[g_ssItems++] = tok;
    int own = g_ssItems;
    for (int d = 0; d < g_sdItems && g_ssItems < SS_ITEMS_MAX; d++) {
        int dup = 0;
        for (int u = 0; u < own; u++) if (_stricmp(g_ssItem[u], g_sdItem[d]) == 0) dup = 1;
        if (!dup) g_ssItem[g_ssItems++] = g_sdItem[d];
    }
}
static const unsigned char SS_LIST_BYTES[5] = { 0x48, 0x89, 0x5C, 0x24, 0x18 };   // mov [rsp+18h], rbx
static void InstallShopSort(unsigned char *img)   // DllMain: no game threads yet
{
    SdGame();   // v57: the game's own until the mods' are read (SdLoad)
    SsSetOrder("arrows,throwables,potions,tools,maps,other");
    SdItemOrder("");
    if (!RVA_FN_LOADOUT_LIST || !RVA_FN_LOADOUT_ADD || !RVA_LOADOUT_LISTS || !RVA_OBJSRV_PTR || !RVA_SQ_INHERITS_CALL) {
        Log("shop sort: the shop's list code isn't where expected - left in the game's order");
        return;
    }
    // what the sort relies on, read from the game's own code: rows of 0x58 bytes (add qword [rcx+8],58h), the object id
    // copied at +0x48 (mov eax,[r8+48h] / mov [rdx+48h],eax), the three lists 0x18 apart (lea rcx -> lists, +0x18, +0x30);
    // the InheritsFrom thunk calls the service at RVA_OBJSRV_PTR through vt+0x80
    unsigned char *add = img + RVA_FN_LOADOUT_ADD, *inh = img + RVA_SQ_INHERITS_CALL;
    int leas = 0;
    __try {
        for (int i = 0; i + 7 <= 0x60; i++)
            if (add[i] == 0x48 && add[i + 1] == 0x8D && add[i + 2] == 0x0D) {
                unsigned char *t = add + i + 7 + *(int *)(add + i + 3), *l = img + RVA_LOADOUT_LISTS;
                if (t == l || t == l + 0x18 || t == l + 0x30) leas++;
            }
    } __except (EXCEPTION_EXECUTE_HANDLER) { leas = 0; }
    if (leas != 3 || !CodeHas(add, 0x100, "\x48\x83\x41\x08\x58", 5) || !CodeHas(add, 0x100, "\x41\x8B\x40\x48\x89\x42\x48", 7)
        || inh + 7 + *(int *)(inh + 3) != img + RVA_OBJSRV_PTR || memcmp(inh + 0x12, "\xFF\x90\x80\x00\x00\x00", 6) != 0) {
        Log("ERROR shop sort: the shop's list code isn't the expected one - left in the game's order");
        return;
    }
    if (HookWrap(img + RVA_FN_LOADOUT_LIST, SS_LIST_BYTES, sizeof SS_LIST_BYTES, (void *)ShopListWrap, (void *volatile *)&g_ssOrig, "shop sort (list builder)"))
    {
        Log("shop lists: the list builder is wrapped (sorted when a mod's tfengine/shop.json asks for it, rows tagged by the mods' rules)");
        InterlockedOr(&g_tfeFeat, FEAT_LISTS);
    }
}

// --- Menu files from every mod, and page extensions (v50; v55: every enabled mod) ---------------------------------------------
// Menu pages load through the game's RmlUi file interface (kexShock2RmlFileInterface: vtable +0x08 Open, +0x10 Close, +0x18
// Read, +0x20 Seek, +0x28 Tell, +0x30 Length), which reads the engine's file system: base.kpf, <game>\local with -local
// (co-op's), a campaign's root. Mod kpfs are mounted there too, as mods/<kpf name>/<path>, but the game never asks them for
// menu files, and only while a mod is on in Extras > Mods is it mounted (runs m1, m2). v50 served tfengine.kpf's copies.
// v55: every enabled mod.
//  - A path under menu/ is first opened in each mod of cam_mod.ini's mod_path, in that order (re-read when the file
//    changes: Extras > Mods writes it), and the game's own only when none has it. A mod that is off answers "not found";
//    misses are remembered until the list changes. kpf:/mods/<name> is mods/<name>/; a Workshop mod (workshop:<id>) is
//    mounted under its folder's name, the item id (0x4A40A0; not confirmed in a run yet). RmlUi keeps the path it asked
//    for, so a page's own links (rcss/x.rcss, lua/x.lua) come here too, and a mod needs only the files it changes.
//  - menu/lua/modscript.lua, the game's hook for mods ("Mods can override this file"; main.rml, main_extras.rml and
//    tpl_dialog.rml load it), had room for one: the first copy found hid every other. The engine serves one file made of
//    the game's own (or the campaign's) and then every enabled mod's from the bottom of the mod list up, each loaded and run
//    on its own (load / pcall: one that fails doesn't stop the rest). So the campaign's runs first and the mod listed first
//    runs last: whose changes to the menus win follows whose files win.
//  - Page extensions: a mod's menu/ext/<page>.lua adds to a game page instead of replacing it. When <page>.rml is opened
//    (any served copy: the game's, a campaign's, a mod's), the engine serves it with a script line for the helper
//    (menu/tfe_ext/_tfe/<page>.lua, which also clears the page's handlers) and one per mod that has an extension, from the
//    bottom of the mod list up (the first listed runs last, so its changes win, as its files do), before </head>, and with
//    tfe_ext.fire(<page>, "load" / "show", document) after the body's own onload / onshow. menu/tfe_ext/<mod>/<page>.lua is
//    that mod's file run under pcall between tfe_ext.begin / finish, so tfe_ext.on("load" | "show", fn) in it knows whose and
//    which page's handler it is (a page loaded again starts its handlers afresh).
//  - The files the engine makes are handles of its own with the game's layout (data, owner NULL, position, size: the game's
//    Read / Seek / Tell / Length use only those, disassembled 18 December 2026), so only Close is hooked: it frees ours and
//    passes the rest on.
// Both slots are shared (HookSlot): a plugin's hook on Open (Taffer's Co-op's MenuOpenHook) goes in after this one and runs
// first; next in the chain is the game's.
typedef uintptr_t (*EmOpenFn)(void *self, const void *path);
typedef void (*EmCloseFn)(void *self, void *h);
typedef size_t (*EmReadFn)(void *self, void *buf, size_t n, void *h);
typedef size_t (*EmLenFn)(void *self, void *h);
static EmOpenFn volatile g_emNext;
static EmCloseFn volatile g_emCloseNext;
static int g_emLogged;

typedef struct { union { char buf[16]; const char *ptr; }; size_t size, cap; } EmStr;   // MSVC x64 std::string

static uintptr_t EmOpenPath(void *self, const char *path)   // the next Open, for a path of ours
{
    EmStr s; memset(&s, 0, sizeof s);
    s.ptr = path; s.size = strlen(path); s.cap = s.size > 15 ? s.size : 15 + 1;   // always the pointer form: a capacity over 15 says so
    return g_emNext(self, &s);
}
static int EmNameOk(const char *s)   // a mod name or page name we put into paths and Lua strings
{
    if (!*s || *s == '.') return 0;   // (review) not ".", "..", nor hidden
    for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-' && *s != '.') return 0;
    return 1;
}

// --- the mod list ---
#define EM_MODS 64
static char g_emMod[EM_MODS][72];   // "tfcoop" (kpf:/mods/tfcoop), or a Workshop item id
static int g_emMods;
static FILETIME g_emIniTime;
static unsigned g_emGen;            // changes with the list (the miss cache follows it)
static void EmModsRefresh(void)     // game thread
{
    char path[MAX_PATH]; WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!SaveDir()[0]) return;
    _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\cam_mod.ini", SaveDir());
    if (!GetFileAttributesExA(path, GetFileExInfoStandard, &fa)) { if (g_emMods || !g_emGen) { g_emMods = 0; g_emGen++; } return; }
    if (g_emGen && CompareFileTime(&fa.ftLastWriteTime, &g_emIniTime) == 0) return;
    static char buf[65536];
    DWORD got = 0;
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE) return;   // being written: the next file asks again (the time isn't kept yet)
    BOOL rd = ReadFile(f, buf, sizeof buf - 1, &got, NULL);
    CloseHandle(f);
    if (!rd) return;
    g_emIniTime = fa.ftLastWriteTime;   // (review) only once it was read
    buf[got] = 0;
    int n = 0;
    for (char *l = buf; *l; ) {
        char *e = l; while (*e && *e != '\n') e++;
        char *s = l; while (s < e && (*s == ' ' || *s == '\t')) s++;
        if (e - s > 9 && _strnicmp(s, "mod_path", 8) == 0 && (s[8] == ' ' || s[8] == '\t')) {
            n = 0;   // the last mod_path line counts
            for (char *t = s + 9; t < e && n < EM_MODS; ) {
                char *te = t; while (te < e && *te != '+' && *te != '\r') te++;
                char *a = t; while (a < te && (*a == ' ' || *a == '\t' || *a == '*')) a++;
                char *z = te; while (z > a && (z[-1] == ' ' || z[-1] == '\t')) z--;
                char name[72] = "";
                size_t len = (size_t)(z - a);
                if (len > 10 && _strnicmp(a, "kpf:/mods/", 10) == 0 && len - 10 < sizeof name) { memcpy(name, a + 10, len - 10); name[len - 10] = 0; }
                else if (len > 9 && _strnicmp(a, "workshop:", 9) == 0 && len - 9 < sizeof name) { memcpy(name, a + 9, len - 9); name[len - 9] = 0; }
                size_t nl = strlen(name);
                if (nl > 4 && _stricmp(name + nl - 4, ".kpf") == 0) name[nl - 4] = 0;
                if (EmNameOk(name)) strcpy_s(g_emMod[n++], sizeof g_emMod[0], name);
                t = te < e ? te + 1 : te;
                if (te < e && *te == '\r') break;
            }
        }
        l = *e ? e + 1 : e;
    }
    g_emMods = n; g_emGen++;
    char list[1024] = "";
    for (int i = 0; i < n; i++) { if (i) strncat_s(list, sizeof list, ", ", _TRUNCATE); strncat_s(list, sizeof list, g_emMod[i], _TRUNCATE); }   // (review) never strcat_s: a full buffer ends the game
    Log("menu files: the mods' menu files in this order: %s", n ? list : "(no mods enabled)");
}
static int EmModFind(const char *name, size_t len)
{
    for (int i = 0; i < g_emMods; i++) if (strlen(g_emMod[i]) == len && _strnicmp(g_emMod[i], name, len) == 0) return i;
    return -1;
}

// --- files a mod hasn't got (remembered until the list changes) ---
#define EM_MISS 2048
static unsigned long long g_emMiss[EM_MISS];
static int g_emMissCount;
static unsigned g_emMissGen;
static unsigned long long EmHash(const char *s)
{
    unsigned long long h = 1469598103934665603ull;
    for (; *s; s++) { h ^= (unsigned char)tolower((unsigned char)*s); h *= 1099511628211ull; }
    return h ? h : 1;
}
static int EmMiss(unsigned long long h, int add)   // 1 = known missing (add: remember it)
{
    if (g_emMissGen != g_emGen) { memset(g_emMiss, 0, sizeof g_emMiss); g_emMissCount = 0; g_emMissGen = g_emGen; }
    unsigned i = (unsigned)(h % EM_MISS);
    for (int k = 0; k < EM_MISS; k++, i = (i + 1) % EM_MISS) {
        if (g_emMiss[i] == h) return 1;
        if (!g_emMiss[i]) {
            if (add && g_emMissCount < EM_MISS * 3 / 4) { g_emMiss[i] = h; g_emMissCount++; }
            return 0;
        }
    }
    return 0;
}
static uintptr_t EmModOpen(void *self, int m, const char *rel)   // mods/<mod>/<rel>, 0 when that mod hasn't got it
{
    char p[300];
    _snprintf_s(p, sizeof p, _TRUNCATE, "mods/%s/%s", g_emMod[m], rel);
    unsigned long long h = EmHash(p);
    if (EmMiss(h, 0)) return 0;
    uintptr_t r = EmOpenPath(self, p);
    if (!r) EmMiss(h, 1);
    return r;
}

// --- files the engine makes ---
typedef struct { char *data; void *owner; size_t pos, size; } EmHandle;   // the game's handle layout (see above)
#define EM_OWN 256
static EmHandle *g_emOwn[EM_OWN];
static SRWLOCK g_emOwnLock = SRWLOCK_INIT;
static uintptr_t EmServe(char *text, size_t n)   // a handle for text (malloc'd; the handle owns it from here)
{
    EmHandle *h = (EmHandle *)calloc(1, sizeof *h);
    int slot = -1;
    if (h) {
        AcquireSRWLockExclusive(&g_emOwnLock);
        for (int i = 0; i < EM_OWN && slot < 0; i++) if (!g_emOwn[i]) { g_emOwn[i] = h; slot = i; }
        ReleaseSRWLockExclusive(&g_emOwnLock);
    }
    if (slot < 0) { free(h); free(text); Log("ERROR menu files: too many open files of the engine's"); return 0; }
    h->data = text; h->size = n;
    return (uintptr_t)h;
}
static void EmCloseWrap(void *self, void *h)
{
    int ours = 0;
    if (h) {
        AcquireSRWLockExclusive(&g_emOwnLock);
        for (int i = 0; i < EM_OWN; i++) if (g_emOwn[i] == (EmHandle *)h) { g_emOwn[i] = NULL; ours = 1; break; }
        ReleaseSRWLockExclusive(&g_emOwnLock);
    }
    if (!ours) { g_emCloseNext(self, h); return; }
    free(((EmHandle *)h)->data);
    free(h);
}
static char *EmSlurp(void *self, uintptr_t h, size_t *n)   // the whole file (0-terminated), h closed either way; NULL: couldn't
{
    void **vt = *(void ***)self;
    char *b = NULL;
    __try {
        size_t len = ((EmLenFn)vt[6])(self, (void *)h);
        if (len < (8u << 20) && (b = (char *)malloc(len + 1)) != NULL) {
            size_t got = ((EmReadFn)vt[3])(self, b, len, (void *)h);
            if (got > len) got = len;
            b[got] = 0; *n = got;
            if (got >= 3 && (unsigned char)b[0] == 0xEF && (unsigned char)b[1] == 0xBB && (unsigned char)b[2] == 0xBF) { memmove(b, b + 3, got - 2); *n = got - 3; }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { free(b); b = NULL; }
    EmCloseWrap(self, (void *)h);
    return b;
}
// growing text (game thread only)
typedef struct { char *p; size_t n, cap; int bad; } EmBuf;
static void EmPut(EmBuf *b, const char *s, size_t n)
{
    if (b->bad) return;
    if (b->n + n + 1 > b->cap) {
        size_t c = (b->n + n + 1) * 2;
        char *q = (char *)realloc(b->p, c);
        if (!q) { b->bad = 1; return; }
        b->p = q; b->cap = c;
    }
    memcpy(b->p + b->n, s, n); b->n += n; b->p[b->n] = 0;
}
static void EmPuts(EmBuf *b, const char *s) { EmPut(b, s, strlen(s)); }
static uintptr_t EmServeBuf(EmBuf *b)
{
    if (b->bad || !b->p) { free(b->p); return 0; }
    return EmServe(b->p, b->n);
}

// --- the helper every extended page loads ---
static const char EM_HELPER[] =
    "-- Taffer's Engine (dxgi.dll): page extensions. A mod's menu/ext/<page>.lua runs each time that page loads, after the\n"
    "-- page's own scripts; tfe_ext.on(event, fn) in it adds fn(document, ...) for an event: \"load\" / \"show\" (after the page's\n"
    "-- own onload / onshow), \"ready\" (once the page has made its data-bound content, and each time that changes; 1.10.0),\n"
    "-- \"hide\" / \"close\" (the page covered or put away / closed), \"setting\" (a mod's setting changed: fn(document, key)),\n"
    "-- \"language\" (the game read its languages again), \"input\" (a key or gamepad button on the page: fn(document, action,\n"
    "-- event), true = handled), \"buy\" / \"sell\" (in the shop: fn(document, objid)) (1.11.0).\n"
    "-- The mods run from the bottom of the mod list up: the one listed first runs last, so its changes win, as its files do.\n"
    "tfe_ext = tfe_ext or { handlers = {} }\n"
    "tfe_ext.tpls = tfe_ext.tpls or {}   -- v74: page -> its templates, outermost first (template extensions)\n"
    "tfe_ext.docs = tfe_ext.docs or {}   -- v77: page -> its document (the last loaded)\n"
    "local TFE_EVENTS = { \"load\", \"show\", \"ready\", \"hide\", \"close\", \"setting\", \"language\", \"input\", \"buy\", \"sell\" }\n"
    "local TFE_EVENT = {}\n"
    "for _, e in ipairs(TFE_EVENTS) do TFE_EVENT[e] = true end\n"
    "function tfe_ext.begin(mod, page)\n"
    "    tfe_ext.cur_mod, tfe_ext.cur_page = mod, page\n"
    "    for _, ev in ipairs(TFE_EVENTS) do\n"
    "        local list = tfe_ext.handlers[page .. \":\" .. ev]\n"
    "        if list ~= nil then\n"
    "            for i = #list, 1, -1 do if list[i].mod == mod then table.remove(list, i) end end\n"
    "        end\n"
    "    end\n"
    "end\n"
    "function tfe_ext.finish() tfe_ext.cur_mod, tfe_ext.cur_page = nil, nil end\n"
    "-- the page is loading: its handlers come again from the extension files that follow (a mod switched off has none)\n"
    "function tfe_ext.reset(page)\n"
    "    for _, ev in ipairs(TFE_EVENTS) do tfe_ext.handlers[page .. \":\" .. ev] = nil end\n"
    "    tfe_ext.cur_mod, tfe_ext.cur_page = nil, nil\n"
    "    tfe_ext.loading = page\n"
    "end\n"
    "-- v74: a template's handlers come again from its extension files (a template's scripts run with each page built on it)\n"
    "function tfe_ext.reset_tpl(tpl)\n"
    "    for _, ev in ipairs(TFE_EVENTS) do tfe_ext.handlers[tpl .. \":\" .. ev] = nil end\n"
    "    tfe_ext.cur_mod, tfe_ext.cur_page = nil, nil\n"
    "end\n"
    "function tfe_ext.on(event, fn)\n"
    "    local page, mod = tfe_ext.cur_page, tfe_ext.cur_mod\n"
    "    if page == nil or type(fn) ~= \"function\" or not TFE_EVENT[event] then return false end\n"
    "    local key = page .. \":\" .. event\n"
    "    tfe_ext.handlers[key] = tfe_ext.handlers[key] or {}\n"
    "    table.insert(tfe_ext.handlers[key], { mod = mod, fn = fn })\n"
    "    return true\n"
    "end\n"
    "-- v71: from a template's own onload / onshow (they win over the page's): load = the page whose scripts just loaded (the\n"
    "-- mark is used once), show = the page on top\n"
    "function tfe_ext.fire_tpl(event, document)\n"
    "    local page = nil\n"
    "    if event == \"load\" then page = tfe_ext.loading\n"
    "    elseif kex ~= nil and kex.get_document_path ~= nil then\n"
    "        local p = kex.get_document_path()\n"
    "        if type(p) == \"string\" then page = string.match(p, \"^menu/([^/]+)%.rml$\") end\n"
    "    end\n"
    "    if page ~= nil then tfe_ext.fire(page, event, document) end\n"
    "end\n"
    "-- each handler under pcall; true when one returned true (the \"input\" event: handled)\n"
    "local function tfe_ext_run(key, event, document, ...)\n"
    "    local list = tfe_ext.handlers[key .. \":\" .. event]\n"
    "    if list == nil then return false end\n"
    "    local done = false\n"
    "    for _, h in ipairs(list) do\n"
    "        local ok, res = pcall(h.fn, document, ...)\n"
    "        if not ok then print(\"tfe_ext: \" .. tostring(h.mod) .. \" (\" .. key .. \", \" .. event .. \"): \" .. tostring(res))\n"
    "        elseif res == true then done = true end\n"
    "    end\n"
    "    return done\n"
    "end\n"
    "-- handlers for the page or its templates?\n"
    "local function tfe_ext_has(page, event)\n"
    "    local chain = tfe_ext.tpls[page]\n"
    "    local function any(key) local l = tfe_ext.handlers[key .. \":\" .. event]; return l ~= nil and #l > 0 end\n"
    "    if chain ~= nil then for _, t in ipairs(chain) do if any(t) then return true end end end\n"
    "    return any(page)\n"
    "end\n"
    "-- v75: \"ready\" once the page's data-bound content exists after a load / show, and again whenever it changes: the engine sends\n"
    "-- the custom event tfe_ready to the open pages after such a menu update (and after the first one an ask, tfe_call(\"engine.ready\"),\n"
    "-- came before); one listener per document\n"
    "local function tfe_ext_ask_ready(page, document)\n"
    "    if document == nil or type(tfe_call) ~= \"function\" or not tfe_ext_has(page, \"ready\") then return end\n"
    "    if document:GetAttribute(\"tfe-ready\") == nil then\n"
    "        document:SetAttribute(\"tfe-ready\", page)\n"
    "        document:AddEventListener(\"tfe_ready\", function()\n"
    "            if tfe_ext_has(page, \"ready\") then tfe_ext.fire(page, \"ready\", document) end\n"
    "        end, false)\n"
    "    end\n"
    "    tfe_call(\"engine.ready\")\n"
    "end\n"
    "-- v77: the keys and gamepad buttons \"input\" names (Rml's key identifiers; a name this game's Rml lacks is left out)\n"
    "local TFE_KEYS = { LEFT = \"left\", RIGHT = \"right\", UP = \"up\", DOWN = \"down\", RETURN = \"confirm\", ESCAPE = \"back\",\n"
    "    PRIOR = \"prev\", NEXT = \"next\", DELETE = \"delete\", JOY_DPAD_LEFT = \"left\", JOY_DPAD_RIGHT = \"right\", JOY_DPAD_UP = \"up\",\n"
    "    JOY_DPAD_DOWN = \"down\", JOY_FACE_DOWN = \"confirm\", JOY_FACE_RIGHT = \"back\", JOY_FACE_LEFT = \"x\", JOY_FACE_UP = \"y\",\n"
    "    JOY_LEFTSHOULDER = \"prev\", JOY_RIGHTSHOULDER = \"next\", JOY_LEFTTRIGGER = \"prev2\", JOY_RIGHTTRIGGER = \"next2\",\n"
    "    JOY_START = \"start\", JOY_BACK = \"select\" }\n"
    "local tfe_key_action = nil\n"
    "local function tfe_ext_action(id)\n"
    "    if tfe_key_action == nil then\n"
    "        tfe_key_action = {}\n"
    "        if rmlui ~= nil and rmlui.key_identifier ~= nil then\n"
    "            for name, act in pairs(TFE_KEYS) do\n"
    "                local ok, v = pcall(function() return rmlui.key_identifier[name] end)\n"
    "                if ok and v ~= nil then tfe_key_action[v] = act end\n"
    "            end\n"
    "        end\n"
    "    end\n"
    "    return tfe_key_action[id]\n"
    "end\n"
    "-- v77: the listeners a page's handlers need, once per document (at its load)\n"
    "local function tfe_ext_listen(page, document)\n"
    "    if document == nil or document:GetAttribute(\"tfe-events\") ~= nil then return end\n"
    "    document:SetAttribute(\"tfe-events\", page)\n"
    "    local tfe_has_close = tfe_ext_has(page, \"close\")\n"
    "    if tfe_ext_has(page, \"hide\") then document:AddEventListener(\"hide\", function() tfe_ext.fire(page, \"hide\", document) end, false) end\n"
    "    document:AddEventListener(\"unload\", function()   -- (review) a closed page is no longer the page's document\n"
    "        if tfe_has_close then tfe_ext.fire(page, \"close\", document) end\n"
    "        if tfe_ext.docs[page] == document then tfe_ext.docs[page] = nil end\n"
    "    end, false)\n"
    "    if tfe_ext_has(page, \"language\") then document:AddEventListener(\"tfe_language\", function() tfe_ext.fire(page, \"language\", document) end, false) end\n"
    "    if tfe_ext_has(page, \"input\") then\n"
    "        document:AddEventListener(\"keydown\", function(event)\n"
    "            local act = tfe_ext_action(event.parameters[\"key_identifier\"])\n"
    "            if act ~= nil and tfe_ext.fire(page, \"input\", document, act, event) then event:StopPropagation() end\n"
    "        end, true)   -- capture: before the page's own elements\n"
    "    end\n"
    "    if tfe_ext_has(page, \"setting\") and type(tfe_call) == \"function\" then\n"
    "        local first = tfe_call(\"engine.changed\", \"0\")\n"
    "        local seen = tonumber(first and string.match(first, \"^(%d+)\") or \"0\") or 0   -- changes from now on\n"
    "        document:AddEventListener(\"tfe_setting\", function()\n"
    "            local text = tfe_call(\"engine.changed\", tostring(seen))\n"
    "            if text == nil then return end\n"
    "            local n = 0\n"
    "            for line in string.gmatch(text, \"[^\\n]+\") do\n"
    "                n = n + 1\n"
    "                if n == 1 then seen = tonumber(line) or seen else tfe_ext.fire(page, \"setting\", document, line) end\n"
    "            end\n"
    "        end, false)\n"
    "    end\n"
    "end\n"
    "-- v77: the shop's buys and sells (the game's thief.loadout_move_merchandise, wrapped once): told to the engine (scripts get\n"
    "-- TfShop at the mission's start) and to the shop page's \"buy\" / \"sell\" handlers. The row's object differs between the\n"
    "-- two sides (the shop's ware, the bought item) and selling the last one removes it, so the archetype is asked first.\n"
    "local function tfe_ext_wrap_shop()\n"
    "    if tfe_ext.shop_orig ~= nil or thief == nil or type(thief.loadout_move_merchandise) ~= \"function\" then return end\n"
    "    tfe_ext.shop_orig = thief.loadout_move_merchandise\n"
    "    thief.loadout_move_merchandise = function(objid, dir, ...)\n"
    "        local arch = nil\n"
    "        if type(tfe_call) == \"function\" then\n"
    "            local okc, a = pcall(tfe_call, \"engine.archetype\", tostring(objid))\n"
    "            if okc then arch = tonumber(a) end\n"
    "        end\n"
    "        local r = table.pack(tfe_ext.shop_orig(objid, dir, ...))\n"
    "        local ok = r[1] ~= nil and r[1] ~= false and r[1] ~= 0   -- (review) 0 counts as true in Lua\n"
    "        if ok and tonumber(dir) ~= nil and tonumber(dir) ~= 0 then\n"
    "            if arch ~= nil then pcall(tfe_call, \"engine.shop_move\", tostring(arch), tostring(dir)) end\n"
    "            local d = tfe_ext.docs[\"pre_shop\"]\n"
    "            if d ~= nil then tfe_ext.fire(\"pre_shop\", tonumber(dir) > 0 and \"buy\" or \"sell\", d, objid, arch) end\n"
    "        end\n"
    "        return table.unpack(r, 1, r.n)\n"
    "    end\n"
    "end\n"
    "-- the page's templates' handlers (v74, outermost first), then its own; tfe_ext.page: the page they're for. True when an\n"
    "-- \"input\" handler said it handled the key.\n"
    "function tfe_ext.fire(page, event, document, ...)\n"
    "    if event == \"load\" then\n"
    "        tfe_ext.loading = nil\n"
    "        tfe_ext.docs[page] = document\n"
    "        tfe_ext_wrap_shop()\n"
    "        -- (review) the shop's record starts afresh at the main menu (Taffer's Engine's own extension of it serves this\n"
    "        -- helper there); a mission's start tells and empties it, so the next briefing's shop starts empty too\n"
    "        if page == \"main\" and type(tfe_call) == \"function\" then tfe_call(\"engine.shop_move\", \"reset\") end\n"
    "    end\n"
    "    tfe_ext.page = page\n"
    "    local done = false\n"
    "    local chain = tfe_ext.tpls[page]\n"
    "    if chain ~= nil then for _, t in ipairs(chain) do if tfe_ext_run(t, event, document, ...) then done = true end end end\n"
    "    if tfe_ext_run(page, event, document, ...) then done = true end\n"
    "    if event == \"load\" then tfe_ext_listen(page, document) end\n"
    "    if event == \"load\" or event == \"show\" then tfe_ext_ask_ready(page, document) end\n"
    "    return done\n"
    "end\n";

// a Lua long string holding text, at the lowest level text doesn't close (a newline after the opening bracket is skipped
// by Lua; one before the closing bracket keeps a text ending in ']' from joining it)
static void EmLongString(EmBuf *b, const char *text, size_t n)
{
    char close[72];
    int lvl = 0;
    for (; lvl < 64; lvl++) {
        close[0] = ']'; memset(close + 1, '=', (size_t)lvl); close[lvl + 1] = ']'; close[lvl + 2] = 0;
        int found = 0;
        for (size_t i = 0; i + lvl + 2 <= n && !found; i++) if (text[i] == ']' && memcmp(text + i, close, (size_t)lvl + 2) == 0) found = 1;
        if (!found) break;
    }
    EmPuts(b, "["); for (int i = 0; i < lvl; i++) EmPuts(b, "="); EmPuts(b, "[\n");
    EmPut(b, text, n);
    EmPuts(b, "\n");
    EmPuts(b, close);
}
// one part of the merged modscript.lua: text run on its own, its errors printed with label
static void EmModscriptPart(EmBuf *b, const char *label, const char *text, size_t n)
{
    char head[160];
    _snprintf_s(head, sizeof head, _TRUNCATE, "do local f, e = load(");
    EmPuts(b, head);
    EmLongString(b, text, n);
    _snprintf_s(head, sizeof head, _TRUNCATE, ", \"=%s\", \"t\") if f then local ok, err = pcall(f) e = (not ok) and err or nil end ", label);
    EmPuts(b, head);
    _snprintf_s(head, sizeof head, _TRUNCATE, "if e ~= nil then print(\"modscript.lua (%s): \" .. tostring(e)) end end\n", label);
    EmPuts(b, head);
}
static uintptr_t EmModscript(void *self, const void *str)   // menu/lua/modscript.lua
{
    char *mt[EM_MODS]; size_t mn[EM_MODS];
    int parts = 0;
    for (int m = 0; m < g_emMods; m++) {
        uintptr_t h = EmModOpen(self, m, "menu/lua/modscript.lua");
        mt[m] = h ? EmSlurp(self, h, &mn[m]) : NULL;
        if (h && !mt[m]) Log("ERROR menu files: %s's menu/lua/modscript.lua couldn't be read", g_emMod[m]);
        if (mt[m]) parts++;
    }
    uintptr_t g = g_emNext(self, str);
    if (!parts) return g;   // no mod has one: the game's (or the campaign's) as it is
    EmBuf b = { 0 };
    char label[120];
    EmPuts(&b, "-- menu/lua/modscript.lua, put together by Taffer's Engine (dxgi.dll): the game's own (or the campaign's), then every\n"
               "-- enabled mod's from the bottom of the mod list up (the first listed runs last: its changes win, as its files do)\n");
    size_t n = 0; char *t = g ? EmSlurp(self, g, &n) : NULL;
    if (g && !t) Log("ERROR menu files: the game's menu/lua/modscript.lua couldn't be read - the mods' run without it");
    if (t) { EmModscriptPart(&b, "game", t, n); free(t); }
    for (int m = g_emMods - 1; m >= 0; m--) {
        if (!mt[m]) continue;
        _snprintf_s(label, sizeof label, _TRUNCATE, "mods/%s", g_emMod[m]);
        EmModscriptPart(&b, label, mt[m], mn[m]);
        free(mt[m]);
    }
    if (g_emLogged < 60) { g_emLogged++; Log("menu files: menu/lua/modscript.lua put together from %s%d mod(s)", t ? "the game's and " : "", parts); }
    uintptr_t r = EmServeBuf(&b);
    if (!r) { Log("ERROR menu files: modscript.lua couldn't be put together - the game's alone"); r = g_emNext(self, str); }   // (review)
    return r;
}

// <page> of menu/<page>.rml (a page at menu/, not a template), into key. 1 = a page.
static int EmPageKey(const char *rel, char *key, size_t kn)
{
    size_t n = strlen(rel);
    if (n < 10 || _strnicmp(rel, "menu/", 5) != 0 || _stricmp(rel + n - 4, ".rml") != 0) return 0;
    if (n - 9 >= kn) return 0;
    memcpy(key, rel + 5, n - 9); key[n - 9] = 0;
    return !strchr(key, '/') && _strnicmp(key, "tpl_", 4) != 0 && EmNameOk(key);
}
static const char *EmFindCi(const char *s, const char *end, const char *what)
{
    size_t w = strlen(what);
    for (; s + w <= end; s++) if (_strnicmp(s, what, w) == 0) return s;
    return NULL;
}
static int EmIsWs(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
// the page text with the extensions' scripts and calls; 0 when it hasn't the expected </head> and <body ...> (then the page
// is served as it is). mods[]: the script lines' mods, lowest priority first; css[]: v67, the mods with a stylesheet
// (menu/ext/<page>.rcss), linked after the page's own in the same order, so the first listed mod's rules come last and win.
// The body tag of src (from <body): where its onload / onshow values end (the closing quote) and its end (tagStop). 0 when it
// can't be read safely (an unquoted handler, a tag that doesn't close).
// (review) the body tag's attributes one by one: a name, then an optional value skipped whole, so text inside a value
// (onload="local onshow = ...") is never taken for an attribute
static int EmBodyAttrs(const char *body, const char *end, const char *at[2], const char *valEnd[2], char quote[2], const char **tagStopOut)
{
    static const char *const EV[2] = { "onload", "onshow" };
    at[0] = at[1] = NULL; valEnd[0] = valEnd[1] = NULL; quote[0] = quote[1] = 0;
    const char *s = body + 5, *tagStop = NULL;
    while (s < end && !tagStop) {
        while (s < end && EmIsWs(*s)) s++;
        if (s >= end) return 0;
        if (*s == '>' || (*s == '/' && s + 1 < end && s[1] == '>')) { tagStop = s; break; }
        const char *nm = s;
        while (s < end && !EmIsWs(*s) && *s != '=' && *s != '>' && *s != '/' && *s != '"' && *s != '\'') s++;
        size_t nl = (size_t)(s - nm);
        if (!nl) { s++; continue; }   // a stray character
        int ev = -1;
        for (int e = 0; e < 2; e++) if (nl == strlen(EV[e]) && _strnicmp(nm, EV[e], nl) == 0) ev = e;
        const char *t = s; while (t < end && EmIsWs(*t)) t++;
        if (t >= end || *t != '=') continue;   // no value
        s = t + 1; while (s < end && EmIsWs(*s)) s++;
        if (s >= end) return 0;
        if (*s == '"' || *s == '\'') {
            char q = *s; const char *c = s + 1;
            while (c < end && *c != q) c++;
            if (c >= end) return 0;
            if (ev >= 0 && !at[ev]) { at[ev] = nm; valEnd[ev] = c; quote[ev] = q; }
            s = c + 1;
        } else {
            if (ev >= 0) return 0;   // an unquoted handler: nothing safe to append to
            while (s < end && !EmIsWs(*s) && *s != '>') s++;
        }
    }
    if (!tagStop) return 0;
    *tagStopOut = tagStop;
    return 1;
}
static int EmInject(EmBuf *b, const char *src, size_t n, const char *key, const int *mods, int k, const int *css, int kc, const char *chain)
{
    static const char *const EV[2] = { "onload", "onshow" }, *const EVN[2] = { "load", "show" };
    const char *end = src + n, *head = EmFindCi(src, end, "</head>");
    const char *body = head ? EmFindCi(head, end, "<body") : NULL;
    if (!body || body + 5 >= end || (!EmIsWs(body[5]) && body[5] != '>' && body[5] != '/')) return 0;
    const char *at[2], *valEnd[2], *tagStop = NULL; char quote[2];
    if (!EmBodyAttrs(body, end, at, valEnd, quote, &tagStop)) return 0;
    char line[300];
    EmPut(b, src, (size_t)(head - src));
    _snprintf_s(line, sizeof line, _TRUNCATE, "<script src=\"tfe_ext/_tfe/%s.lua\"></script>\n", key);   // the helper, this page's handlers cleared
    EmPuts(b, line);
    // v74: the templates it's built on, for their extensions' handlers ("" none)
    EmPuts(b, "<script>tfe_ext.tpls[\""); EmPuts(b, key); EmPuts(b, "\"] = { "); EmPuts(b, chain ? chain : ""); EmPuts(b, " }</script>\n");   // (review) in parts: never cut
    for (int i = 0; i < k; i++) {
        _snprintf_s(line, sizeof line, _TRUNCATE, "<script src=\"tfe_ext/%s/%s.lua\"></script>\n", g_emMod[mods[i]], key);
        EmPuts(b, line);
    }
    for (int i = 0; i < kc; i++) {
        _snprintf_s(line, sizeof line, _TRUNCATE, "<link type=\"text/rcss\" href=\"tfe_ext/%s/%s.rcss\" />\n", g_emMod[css[i]], key);
        EmPuts(b, line);
    }
    EmPut(b, head, (size_t)(body - head));
    int order[2], no = 0;   // the handlers found, in text order
    if (at[0]) order[no++] = 0;
    if (at[1]) order[no++] = 1;
    if (no == 2 && valEnd[1] < valEnd[0]) { order[0] = 1; order[1] = 0; }
    const char *pos = body;
    for (int i = 0; i < no; i++) {
        int e = order[i];
        if (valEnd[e] < pos || valEnd[e] > tagStop) return 0;
        char inner = quote[e] == '"' ? '\'' : '"';
        EmPut(b, pos, (size_t)(valEnd[e] - pos));
        _snprintf_s(line, sizeof line, _TRUNCATE, "; tfe_ext.fire(%c%s%c, %c%s%c, document)", inner, key, inner, inner, EVN[e], inner);
        EmPuts(b, line);
        pos = valEnd[e];
    }
    EmPut(b, pos, (size_t)(tagStop - pos));
    for (int e = 0; e < 2; e++) if (!at[e]) {
        _snprintf_s(line, sizeof line, _TRUNCATE, " %s=\"tfe_ext.fire('%s', '%s', document)\"", EV[e], key, EVN[e]);
        EmPuts(b, line);
    }
    EmPut(b, tagStop, (size_t)(end - tagStop));
    return !b->bad;
}
static uintptr_t EmExtendedText(char *t, size_t n, const char *key, const int *mods, int k, const int *css, int kc, const char *chain)   // takes t
{
    EmBuf b = { 0 };
    if (!EmInject(&b, t, n, key, mods, k, css, kc, chain)) {
        free(b.p);
        Log("ERROR menu files: %s.rml hasn't the expected </head> and <body> - served without its extensions", key);
        return EmServe(t, n);
    }
    free(t);
    return EmServeBuf(&b);
}
// v71 (1.8.0): a template's own body onload / onshow wins over a page's (a page using template="sim" never ran the onshow the
// engine adds to its body: the pause menu's pages and Options' lost the extensions' "show", Options' their "load" too).
// A template served here gets tfe_ext.fire_tpl(event, document) appended to each handler it has, for whichever page it is
// building; a template without one gets none (one added would win over the pages' own).
// --- v74 (1.9.0): template extensions ---------------------------------------------------------------------------------------
// A mod's menu/ext/tpl_<name>.lua / .rcss runs on every page built on that template (docs/menu-mods.md, "Template
// extensions"). The game's templates: tpl_menu (main-style pages), tpl_dialog, tpl_gamepad, and tpl_options and tpl_sim,
// themselves built on tpl_menu. A mod's own template (its menu/tpl_<name>.rml, <template name="<name>">, built on another
// template or on none) is found the first time a page or the menus name it: its file says what it is built on. A
// template's extensions go into its <head> as it is served (its head's scripts run with each page built on it); each page
// is served with its template chain (tfe_ext.tpls[page], outermost first), and tfe_ext.fire runs the chain's handlers
// before the page's own, whichever body handler (the template's or the page's) calls it. tfengine.kpf's interface library
// (menu/rcss/tfe_art.rcss: the game's art by name; menu/rcss/tfe_ui.rcss and menu/lua/tfe_ui.lua: the widgets;
// docs/ui.md) is linked into every template.
static const struct { const char *name, *parent; } TPL_GAME[] = {
    { "tpl_menu", NULL }, { "tpl_dialog", NULL }, { "tpl_gamepad", NULL }, { "tpl_options", "tpl_menu" }, { "tpl_sim", "tpl_menu" } };
#define TPL_GAME_N 5
#define TPL_MAX 32
// known: 1 the game's, 2 a mod's; 0 a name looked up that no mod has (remembered until the mod list changes)
typedef struct { char name[48]; int parent, known, luaN, cssN; int lua[EM_MODS], css[EM_MODS]; } TplRow;
static TplRow g_tpl[TPL_MAX];
static int g_tplN, g_tplGen = -3, g_tplUi;   // g_tplUi: tfengine.kpf has the interface library
static void TplProbe(void *self, TplRow *r)   // which mods extend it, from the bottom of the list up (as page extensions)
{
    char lr[80], cr[80];
    _snprintf_s(lr, sizeof lr, _TRUNCATE, "menu/ext/%s.lua", r->name);
    _snprintf_s(cr, sizeof cr, _TRUNCATE, "menu/ext/%s.rcss", r->name);
    r->luaN = r->cssN = 0;
    for (int m = g_emMods - 1; m >= 0; m--) {
        uintptr_t h = EmModOpen(self, m, lr);
        if (h) { EmCloseWrap(self, (void *)h); r->lua[r->luaN++] = m; }
        h = EmModOpen(self, m, cr);
        if (h) { EmCloseWrap(self, (void *)h); r->css[r->cssN++] = m; }
    }
}
static void TplExtLoad(void *self)   // game thread: which mods extend the game's templates (again when the mod list changes)
{
    EmModsRefresh();
    if ((int)g_emGen == g_tplGen) return;
    g_tplGen = (int)g_emGen; g_tplUi = 0;
    char who[600] = "";
    g_tplN = TPL_GAME_N;   // the mods' own are found again as they are named
    for (int t = 0; t < TPL_GAME_N; t++) {
        TplRow *r = &g_tpl[t];
        strcpy_s(r->name, sizeof r->name, TPL_GAME[t].name);
        r->known = 1; r->parent = -1;
        for (int p = 0; p < TPL_GAME_N && TPL_GAME[t].parent; p++) if (!strcmp(TPL_GAME[p].name, TPL_GAME[t].parent)) r->parent = p;
        TplProbe(self, r);
        if (r->luaN || r->cssN) {
            char one[120];
            _snprintf_s(one, sizeof one, _TRUNCATE, "%s%s (%d scripts, %d stylesheets)", who[0] ? ", " : "", r->name, r->luaN, r->cssN);
            strncat_s(who, sizeof who, one, _TRUNCATE);
        }
    }
    for (int m = 0; m < g_emMods; m++) if (!_stricmp(g_emMod[m], "tfengine")) {
        uintptr_t h = EmModOpen(self, m, "menu/lua/tfe_ui.lua");
        if (h) { EmCloseWrap(self, (void *)h); g_tplUi = 1; }
    }
    Log("menu files: template extensions: %s; the interface library %s", who[0] ? who : "none", g_tplUi ? "on" : "off (tfengine.kpf hasn't it)");
}
// the template name a page or template file names in its <body ... template="x"> ("tpl_x"); 0: none
static int TplNameOf(const char *t, size_t n, char *out, size_t on)
{
    const char *end = t + n, *head = EmFindCi(t, end, "</head>");
    const char *body = EmFindCi(head ? head : t, end, "<body");
    if (!body) return 0;
    const char *stop = body + 5;
    while (stop < end && *stop != '>') stop++;
    for (const char *a = body + 5; a + 8 < stop; a++) {
        if (!EmIsWs(a[-1]) || _strnicmp(a, "template", 8) != 0) continue;
        const char *q = a + 8;
        while (q < stop && EmIsWs(*q)) q++;
        if (q >= stop || *q != '=') continue;
        q++;
        while (q < stop && EmIsWs(*q)) q++;
        if (q >= stop || (*q != '"' && *q != '\'')) return 0;
        char qc = *q++;
        const char *v = q;
        while (q < stop && *q != qc) q++;
        size_t vl = (size_t)(q - v);
        if (vl == 0 || vl + 5 >= on) return 0;
        _snprintf_s(out, on, _TRUNCATE, "tpl_%.*s", (int)vl, v);
        return 1;
    }
    return 0;
}
// a template's row by name (the game's, or a mod's own: looked up in the mods the first time); -1: none
static int TplFind(void *self, const char *name, size_t len, int depth)
{
    for (int i = 0; i < g_tplN; i++)
        if (strlen(g_tpl[i].name) == len && _strnicmp(g_tpl[i].name, name, len) == 0) return g_tpl[i].known ? i : -1;
    if (!self || depth > 3 || g_tplN >= TPL_MAX || len + 1 > sizeof g_tpl[0].name) return -1;
    char nm[48];
    memcpy(nm, name, len); nm[len] = 0;
    if (!EmNameOk(nm)) return -1;
    int i = g_tplN++;
    TplRow *r = &g_tpl[i];
    memset(r, 0, sizeof *r);
    strcpy_s(r->name, sizeof r->name, nm);
    r->parent = -1;
    char rel[80];
    _snprintf_s(rel, sizeof rel, _TRUNCATE, "menu/%s.rml", nm);
    uintptr_t h = 0; int from = -1;
    for (int m = 0; m < g_emMods && !h; m++) if ((h = EmModOpen(self, m, rel)) != 0) from = m;   // as the menus read it
    size_t n = 0; char *t = h ? EmSlurp(self, h, &n) : NULL;
    if (!t) return -1;   // no mod's: remembered as none
    r->known = 2;   // (before its parent is looked up: a template naming itself is built on none)
    char pn[48];
    if (TplNameOf(t, n, pn, sizeof pn)) r->parent = TplFind(self, pn, strlen(pn), depth + 1);
    free(t);
    for (int k = r->parent, steps = 0; k >= 0 && steps < 6; k = g_tpl[k].parent, steps++)   // built on itself, round about: on none
        if (k == i) { Log("ERROR menu files: %s's template %s is built on itself - taken as built on none", g_emMod[from], nm); r->parent = -1; break; }
    TplProbe(self, r);
    Log("menu files: %s's template %s%s%s (%d extension scripts, %d stylesheets)", g_emMod[from], nm, r->parent >= 0 ? ", built on " : "",
        r->parent >= 0 ? g_tpl[r->parent].name : "", r->luaN, r->cssN);
    return i;
}
// a template's chain as Lua strings, outermost first ("\"tpl_menu\", \"tpl_sim\""); *has: one of them has extensions
static void TplChainText(int t, char *out, size_t on, int *has)
{
    int ch[8], n = 0;   // (review) up to 4 mods' templates on two of the game's: 6
    *has = 0;
    for (int i = t; i >= 0 && n < 8; i = g_tpl[i].parent) {
        ch[n++] = i;
        if (g_tpl[i].luaN || g_tpl[i].cssN) *has = 1;
    }
    out[0] = 0;
    for (int i = n - 1; i >= 0; i--) {
        char one[60];
        _snprintf_s(one, sizeof one, _TRUNCATE, "%s\"%s\"", i == n - 1 ? "" : ", ", g_tpl[ch[i]].name);
        strncat_s(out, on, one, _TRUNCATE);
    }
}
// the template a page names in its <body ... template="x"> (-1: none, or one neither the game nor a mod has)
static int TplOfPage(void *self, const char *t, size_t n)
{
    char nm[48];
    return TplNameOf(t, n, nm, sizeof nm) ? TplFind(self, nm, strlen(nm), 0) : -1;
}
static uintptr_t EmTemplate(void *self, uintptr_t h, const char *rel)
{
    size_t n = 0;
    char *t = EmSlurp(self, h, &n);
    if (!t) { Log("ERROR menu files: %s couldn't be read for the extensions' events", rel); return 0; }
    static const char *const EVN[2] = { "load", "show" };
    const char *end = t + n, *head = EmFindCi(t, end, "</head>");
    const char *body = head ? EmFindCi(head, end, "<body") : NULL;
    const char *at[2], *valEnd[2], *tagStop = NULL; char quote[2];
    int ok = body && body + 5 < end && (EmIsWs(body[5]) || body[5] == '>' || body[5] == '/') && EmBodyAttrs(body, end, at, valEnd, quote, &tagStop);
    // v74: a game template gets the interface library and the mods' template extensions, after its own head
    TplExtLoad(self);
    int ti = head ? TplFind(self, rel + 5, strlen(rel + 5) - 4, 0) : -1;   // rel: "menu/tpl_<name>.rml" (a mod's own too)
    int extra = ti >= 0 && (g_tplUi || g_tpl[ti].luaN || g_tpl[ti].cssN);
    if (!ok) at[0] = at[1] = NULL;
    if (!extra && (!at[0] && !at[1]))
        return EmServe(t, n);   // nothing of ours to add: as it is
    EmBuf b = { 0 };
    int order[2], no = 0;
    if (at[0]) order[no++] = 0;
    if (at[1]) order[no++] = 1;
    if (no == 2 && valEnd[1] < valEnd[0]) { order[0] = 1; order[1] = 0; }
    const char *pos = t;
    char line[160];
    if (extra) {
        EmPut(&b, t, (size_t)(head - t));
        if (g_tplUi) EmPuts(&b, "<link type=\"text/rcss\" href=\"rcss/tfe_art.rcss\" />\n<link type=\"text/rcss\" href=\"rcss/tfe_ui.rcss\" />\n<script src=\"lua/tfe_ui.lua\"></script>\n");
        const TplRow *tr = &g_tpl[ti];
        const char *tn = tr->name;
        if (tr->luaN || tr->cssN) {
            _snprintf_s(line, sizeof line, _TRUNCATE, "<script src=\"tfe_ext/_tfe/%s.lua\"></script>\n", tn);   // the helper, the template's handlers cleared
            EmPuts(&b, line);
        }
        for (int i = 0; i < tr->luaN; i++) {
            _snprintf_s(line, sizeof line, _TRUNCATE, "<script src=\"tfe_ext/%s/%s.lua\"></script>\n", g_emMod[tr->lua[i]], tn);
            EmPuts(&b, line);
        }
        for (int i = 0; i < tr->cssN; i++) {
            _snprintf_s(line, sizeof line, _TRUNCATE, "<link type=\"text/rcss\" href=\"tfe_ext/%s/%s.rcss\" />\n", g_emMod[tr->css[i]], tn);
            EmPuts(&b, line);
        }
        pos = head;
        if (g_emLogged < 60) { g_emLogged++; Log("menu files: %s with%s %d template extension scripts and %d stylesheets", rel, g_tplUi ? " the interface library," : "", tr->luaN, tr->cssN); }
    }
    for (int i = 0; i < no; i++) {
        int e = order[i];
        char inner = quote[e] == '"' ? '\'' : '"';
        EmPut(&b, pos, (size_t)(valEnd[e] - pos));
        _snprintf_s(line, sizeof line, _TRUNCATE, "; if tfe_ext ~= nil and tfe_ext.fire_tpl ~= nil then tfe_ext.fire_tpl(%c%s%c, document) end", inner, EVN[e], inner);
        EmPuts(&b, line);
        pos = valEnd[e];
    }
    EmPut(&b, pos, (size_t)(end - pos));
    free(t);
    if (g_emLogged < 60) { g_emLogged++; Log("menu files: %s calls the extensions' %s%s%s", rel, at[0] ? "load" : "", at[0] && at[1] ? " and " : "", at[1] ? "show" : ""); }
    return EmServeBuf(&b);
}
// menu/tfe_ext/_tfe/<page>.lua (the helper, then that page's handlers cleared) or menu/tfe_ext/<mod>/<page>.lua (that mod's
// menu/ext/<page>.lua, run in a function under pcall between tfe_ext.begin and finish: an error in it is printed and
// doesn't leave begin's page set, and a file ending in return still loads)
// (review) a template's head keeps its extensions' links for the session (RmlUi caches templates): a mod switched off since
// has its scripts and stylesheets served empty, so its handlers are simply not there (no error on every page)
static uintptr_t EmExtGone(const char *rest)
{
    if (g_emLogged < 60) { g_emLogged++; Log("menu files: tfe_ext/%s: that mod (or its file) isn't there now - served empty", rest); }
    char *e = (char *)malloc(1);
    if (!e) return 0;
    e[0] = 0;
    return EmServe(e, 0);
}
static uintptr_t EmExtFile(void *self, const char *rest)
{
    const char *sl = strchr(rest, '/');
    size_t rn = strlen(rest);
    if (sl && rn > 6 && _stricmp(rest + rn - 5, ".rcss") == 0) {   // v67: a mod's menu/ext/<page>.rcss, as it is
        char ck[96], crel[128];
        size_t cl = rn - (size_t)(sl + 1 - rest) - 5;
        if (cl == 0 || cl >= sizeof ck) return 0;
        memcpy(ck, sl + 1, cl); ck[cl] = 0;
        int cm = EmModFind(rest, (size_t)(sl - rest));
        if (!EmNameOk(ck)) return 0;
        if (cm < 0) return EmExtGone(rest);
        _snprintf_s(crel, sizeof crel, _TRUNCATE, "menu/ext/%s.rcss", ck);
        uintptr_t ch = EmModOpen(self, cm, crel);
        size_t cn = 0; char *ct = ch ? EmSlurp(self, ch, &cn) : NULL;
        if (!ct) return EmExtGone(rest);
        // "/mods/@self/" becomes the mod's own folder: a picture's path in a stylesheet is read as it is by the texture
        // loader, and a mod is mounted under its kpf's name, or a Steam Workshop item's number
        static const char SELF[] = "/mods/@self/";
        EmBuf cb = { 0 };
        const char *at = ct, *end = ct + cn;
        for (const char *f; (f = EmFindCi(at, end, SELF)) != NULL; at = f + sizeof SELF - 1) {
            EmPut(&cb, at, (size_t)(f - at));
            EmPuts(&cb, "/mods/"); EmPuts(&cb, g_emMod[cm]); EmPuts(&cb, "/");
        }
        EmPut(&cb, at, (size_t)(end - at));
        free(ct);
        return EmServeBuf(&cb);
    }
    if (!sl || rn < 5 || _stricmp(rest + rn - 4, ".lua") != 0) return 0;
    char key[96];
    size_t kl = rn - (size_t)(sl + 1 - rest) - 4;
    if (kl == 0 || kl >= sizeof key) return 0;
    memcpy(key, sl + 1, kl); key[kl] = 0;
    if (!EmNameOk(key)) return 0;
    EmBuf b = { 0 };
    char line[300];
    if ((size_t)(sl - rest) == 4 && _strnicmp(rest, "_tfe", 4) == 0) {
        EmPuts(&b, EM_HELPER);
        _snprintf_s(line, sizeof line, _TRUNCATE, _strnicmp(key, "tpl_", 4) == 0 ? "tfe_ext.reset_tpl(\"%s\")\n" : "tfe_ext.reset(\"%s\")\n", key);   // v74
        EmPuts(&b, line);
        return EmServeBuf(&b);
    }
    int m = EmModFind(rest, (size_t)(sl - rest));
    if (m < 0) return EmExtGone(rest);
    char rel[128];
    _snprintf_s(rel, sizeof rel, _TRUNCATE, "menu/ext/%s.lua", key);
    uintptr_t h = EmModOpen(self, m, rel);
    size_t n = 0; char *t = h ? EmSlurp(self, h, &n) : NULL;
    if (!t) return EmExtGone(rest);
    // same first line as the mod's: its line numbers stay
    _snprintf_s(line, sizeof line, _TRUNCATE, "tfe_ext.begin(\"%s\", \"%s\") local tfe_ok_, tfe_err_ = pcall(function(...) ", g_emMod[m], key);
    EmPuts(&b, line);
    EmPut(&b, t, n);
    _snprintf_s(line, sizeof line, _TRUNCATE, "\nend, ...) tfe_ext.finish() if not tfe_ok_ then print(\"tfe_ext: %s (menu/ext/%s.lua): \" .. tostring(tfe_err_)) end\n", g_emMod[m], key);
    EmPuts(&b, line);
    free(t);
    return EmServeBuf(&b);
}

// --- the mods' tfengine/shop.json (v57) -------------------------------------------------------------------------------------
// A small JSON reader (objects, arrays, strings with escapes, numbers, true / false / null) into nodes in one block, then
// SdApply takes what the shop uses from it (see the shop section above for the format). A file with an error is left
// out whole, with a log line naming the mod and the line.
typedef struct JVal { char type; char *s; double n; struct JVal *kid, *next; char *key; } JVal;   // type: o a s n b z
typedef struct { const char *p, *end; char *arena; size_t used, cap; const char *err; int line; } JP;
// v59 (review): room for the worst case: a value per 2 bytes of text ("1,"), each a 48-byte node; strings take less than
// their text (was n * 2 + 4096: a 2.6 KB settings.json was "too big")
#define JP_ARENA(n) ((n) * 24 + 4096)
static void *JAlloc(JP *j, size_t n)
{
    n = (n + 7) & ~(size_t)7;
    if (j->used + n > j->cap) { j->err = "the file is too big"; return NULL; }
    void *r = j->arena + j->used; j->used += n; memset(r, 0, n); return r;
}
static void JWs(JP *j) { while (j->p < j->end && (*j->p == ' ' || *j->p == '\t' || *j->p == '\r' || *j->p == '\n')) { if (*j->p == '\n') j->line++; j->p++; } }
static char *JStr(JP *j)   // at the opening quote
{
    const char *q = ++j->p;
    while (q < j->end && *q != '"') { if (*q == '\\') q++; if (*q == '\n') { j->err = "a line break in a string"; return NULL; } q++; }
    if (q >= j->end) { j->err = "a string isn't closed"; return NULL; }
    char *out = (char *)JAlloc(j, (size_t)(q - j->p) + 1);
    if (!out) return NULL;
    size_t o = 0;
    while (j->p < q) {
        char c = *j->p++;
        if (c == '\\') {
            char e = *j->p++;
            if (e == 'n') c = '\n'; else if (e == 't') c = '\t'; else if (e == 'r') c = '\r'; else if (e == 'b') c = '\b'; else if (e == 'f') c = '\f';
            else if (e == 'u') {
                unsigned v = 0;
                for (int i = 0; i < 4 && j->p < q; i++) { char h = *j->p++; v = v * 16 + (unsigned)(isdigit((unsigned char)h) ? h - '0' : (tolower((unsigned char)h) - 'a' + 10)); }
                c = v < 128 ? (char)v : '?';
            } else c = e;
        }
        out[o++] = c;
    }
    out[o] = 0; j->p = q + 1;
    return out;
}
static JVal *JParse(JP *j, int depth)
{
    JWs(j);
    if (j->err) return NULL;
    if (depth > 32) { j->err = "nested too deep"; return NULL; }
    if (j->p >= j->end) { j->err = "the file ends early"; return NULL; }
    JVal *v = (JVal *)JAlloc(j, sizeof *v);
    if (!v) return NULL;
    char c = *j->p;
    if (c == '{' || c == '[') {
        char close = c == '{' ? '}' : ']';
        v->type = c == '{' ? 'o' : 'a';
        j->p++;
        JVal **tail = &v->kid;
        JWs(j);
        if (j->p < j->end && *j->p == close) { j->p++; return v; }
        for (;;) {
            char *key = NULL;
            if (v->type == 'o') {
                JWs(j);
                if (j->p >= j->end || *j->p != '"') { j->err = "a key (in quotes) expected"; return NULL; }
                if (!(key = JStr(j))) return NULL;
                JWs(j);
                if (j->p >= j->end || *j->p != ':') { j->err = "':' expected after a key"; return NULL; }
                j->p++;
            }
            JVal *kid = JParse(j, depth + 1);
            if (!kid) return NULL;
            kid->key = key; *tail = kid; tail = &kid->next;
            JWs(j);
            if (j->p < j->end && *j->p == ',') { j->p++; continue; }
            if (j->p < j->end && *j->p == close) { j->p++; return v; }
            j->err = v->type == 'o' ? "',' or '}' expected" : "',' or ']' expected";
            return NULL;
        }
    }
    if (c == '"') { v->type = 's'; v->s = JStr(j); return v->s ? v : NULL; }
    if (c == 't' && j->end - j->p >= 4 && !memcmp(j->p, "true", 4)) { v->type = 'b'; v->n = 1; j->p += 4; return v; }
    if (c == 'f' && j->end - j->p >= 5 && !memcmp(j->p, "false", 5)) { v->type = 'b'; j->p += 5; return v; }
    if (c == 'n' && j->end - j->p >= 4 && !memcmp(j->p, "null", 4)) { v->type = 'z'; j->p += 4; return v; }
    if (c == '-' || isdigit((unsigned char)c)) {
        char num[64]; size_t k = 0;
        while (j->p < j->end && k < sizeof num - 1 && (isdigit((unsigned char)*j->p) || strchr("+-.eE", *j->p))) num[k++] = *j->p++;
        num[k] = 0; v->type = 'n'; v->n = atof(num); return v;
    }
    j->err = "a value expected";
    return NULL;
}
static JVal *JGet(JVal *o, const char *key) { for (JVal *k = o && o->type == 'o' ? o->kid : NULL; k; k = k->next) if (k->key && !strcmp(k->key, key)) return k; return NULL; }
static const char *JStrOf(JVal *o, const char *key) { JVal *v = JGet(o, key); return v && v->type == 's' ? v->s : NULL; }
static int SdNameOk(const char *s, size_t max) { size_t n = s ? strlen(s) : 0; if (!n || n >= max) return 0; for (; *s; s++) if (!isalnum((unsigned char)*s) && *s != '_' && *s != '-') return 0; return 1; }
static int SdItemFind(const char *a) { for (int i = 0; i < g_sdItems; i++) if (!_stricmp(g_sdItem[i], a)) return i; return -1; }
static int SdTagOk(const char *s)   // words of letters, digits, _ and -, one space between, at most 47 characters
{
    size_t n = s ? strlen(s) : 0;
    if (!n || n >= sizeof g_sdTag[0].tag || s[0] == ' ' || s[n - 1] == ' ') return 0;
    for (size_t i = 0; i < n; i++) {
        if (s[i] == ' ') { if (s[i + 1] == ' ') return 0; continue; }
        if (!isalnum((unsigned char)s[i]) && s[i] != '_' && s[i] != '-') return 0;
    }
    return 1;
}
static void SdCopy(char *d, size_t dn, const char *v) { if (v) strncpy_s(d, dn, v, _TRUNCATE); }
static void SdSpec(char *d, size_t dn, JVal *v)   // a sort value: text, or true / false
{
    if (!v) return;
    if (v->type == 's') strncpy_s(d, dn, v->s, _TRUNCATE);
    else if (v->type == 'b') strcpy_s(d, dn, v->n ? "1" : "0");
}
static void SdApply(const char *mod, JVal *root)
{
    int nf = 0, ni = 0, ns = 0, nm = 0, nt = 0, nsort = 0;
    for (JVal *f = JGet(root, "families") ? JGet(root, "families")->kid : NULL; f; f = f->next) {
        const char *name = JStrOf(f, "name"), *label = JStrOf(f, "label");
        JVal *archs = JGet(f, "archetypes");
        if (!SdNameOk(name, sizeof g_sdFam[0].name)) { Log("shop: %s: a family without a usable name (letters, digits, _ and -)", mod); continue; }
        int fi = SdFamilyFind(name);
        if (fi < 0) {   // a new family: before "other", which stays last
            if (g_sdFams >= SD_FAMS) { Log("shop: %s: too many families", mod); continue; }
            fi = g_sdOther;
            memmove(&g_sdFam[fi + 1], &g_sdFam[fi], (size_t)(g_sdFams - fi) * sizeof g_sdFam[0]);
            g_sdFams++; g_sdOther++;
            memset(&g_sdFam[fi], 0, sizeof g_sdFam[0]);
            strcpy_s(g_sdFam[fi].name, sizeof g_sdFam[fi].name, name);
            strncpy_s(g_sdFam[fi].label, sizeof g_sdFam[fi].label, label ? label : name, _TRUNCATE);
        } else if (label && fi != g_sdOther) strncpy_s(g_sdFam[fi].label, sizeof g_sdFam[fi].label, label, _TRUNCATE);
        for (JVal *a = archs && archs->type == 'a' ? archs->kid : NULL; a; a = a->next)
            if (a->type == 's' && SdNameOk(a->s, SD_NAME) && g_sdFam[fi].narch < SD_FAM_ARCHS && fi != g_sdOther) strcpy_s(g_sdFam[fi].arch[g_sdFam[fi].narch++], SD_NAME, a->s);
        nf++;
    }
    for (JVal *it = JGet(root, "items") ? JGet(root, "items")->kid : NULL; it; it = it->next) {
        const char *arch = JStrOf(it, "archetype"), *after = JStrOf(it, "after"), *before = JStrOf(it, "before");
        if (!SdNameOk(arch, SD_NAME)) { Log("shop: %s: an item without a usable archetype name", mod); continue; }
        int was = SdItemFind(arch);
        if (was >= 0) { memmove(&g_sdItem[was], &g_sdItem[was + 1], (size_t)(g_sdItems - was - 1) * SD_NAME); g_sdItems--; }   // placed again
        if (g_sdItems >= SD_ITEMS) { Log("shop: %s: too many items", mod); break; }
        int at = g_sdItems, anchor = after ? SdItemFind(after) : before ? SdItemFind(before) : -1;
        if (anchor >= 0) at = after ? anchor + 1 : anchor;
        else if (after || before) Log("shop: %s: %s is placed %s %s, which isn't in the order - at the end", mod, arch, after ? "after" : "before", after ? after : before);
        memmove(&g_sdItem[at + 1], &g_sdItem[at], (size_t)(g_sdItems - at) * SD_NAME);
        strcpy_s(g_sdItem[at], SD_NAME, arch); g_sdItems++; ni++;
    }
    for (JVal *s = JGet(root, "standins") ? JGet(root, "standins")->kid : NULL; s; s = s->next) {
        const char *arch = JStrOf(s, "archetype"), *quest = JStrOf(s, "quest");
        if (!SdNameOk(arch, SD_NAME) || !SdNameOk(quest, sizeof g_sdStand[0].quest) || g_sdStands >= SD_STANDINS) { Log("shop: %s: a stand-in left out (archetype and quest names, at most %d)", mod, SD_STANDINS); continue; }
        strcpy_s(g_sdStand[g_sdStands].arch, SD_NAME, arch); strcpy_s(g_sdStand[g_sdStands].quest, sizeof g_sdStand[0].quest, quest); g_sdStands++; ns++;
    }
    for (JVal *m = JGet(root, "markers") ? JGet(root, "markers")->kid : NULL; m; m = m->next)
        if (m->type == 's' && m->s[0] && strlen(m->s) < SD_NAME && g_sdMarkers < SD_MARKERS) { strcpy_s(g_sdMarker[g_sdMarkers++], SD_NAME, m->s); nm++; }
    // tags: this mod's rules before those of the mods below it in the list (read before it), in their own order
    int at = 0;
    for (JVal *t = JGet(root, "tags") ? JGet(root, "tags")->kid : NULL; t; t = t->next) {
        const char *tag = JStrOf(t, "tag"), *contains = JStrOf(t, "nameContains"), *after = JStrOf(t, "nameAfter"), *group = JStrOf(t, "group"), *when = JStrOf(t, "when");
        JVal *archs = JGet(t, "archetypes"), *objs = JGet(t, "objects");
        if (!SdTagOk(tag)) { Log("shop: %s: a tag rule without a usable \"tag\" (words of letters, digits, _ and -, at most 47 characters) - left out", mod); continue; }
        if (g_sdTags >= SD_TAGS) { Log("shop: %s: more than %d tag rules in all - the rest left out", mod, SD_TAGS); break; }
        SdTag r; memset(&r, 0, sizeof r);
        strcpy_s(r.tag, sizeof r.tag, tag); SdCopy(r.mod, sizeof r.mod, mod);
        for (JVal *a = archs && archs->type == 'a' ? archs->kid : NULL; a; a = a->next)
            if (a->type == 's' && SdNameOk(a->s, SD_NAME) && r.narch < SD_TAG_ARCHS) strcpy_s(r.arch[r.narch++], SD_NAME, a->s);
            else Log("shop: %s: tag %s: an archetype left out (a name, at most %d per rule)", mod, tag, SD_TAG_ARCHS);
        for (JVal *o = objs && objs->type == 'a' ? objs->kid : NULL; o; o = o->next)
            if (o->type == 's' && SdNameOk(o->s, SD_NAME) && r.nobj < 4) strcpy_s(r.obj[r.nobj++], SD_NAME, o->s);
            else Log("shop: %s: tag %s: an object left out (a name, at most 4 per rule)", mod, tag);
        if (contains) { if (strlen(contains) < sizeof r.contains) strcpy_s(r.contains, sizeof r.contains, contains); else Log("shop: %s: tag %s: nameContains longer than %d characters - ignored", mod, tag, (int)sizeof r.contains - 1); }
        if (after) { if (strlen(after) < sizeof r.after) strcpy_s(r.after, sizeof r.after, after); else Log("shop: %s: tag %s: nameAfter longer than %d characters - ignored", mod, tag, (int)sizeof r.after - 1); }
        if (group && SdNameOk(group, sizeof r.group)) strcpy_s(r.group, sizeof r.group, group);
        if (when) { if (when[0] == '@' && strlen(when) < sizeof r.when) strcpy_s(r.when, sizeof r.when, when); else Log("shop: %s: tag %s: \"when\" has to name a setting, \"@<mod>.<key>\" - ignored", mod, tag); }
        if (!r.narch && !r.nobj && !r.contains[0]) { Log("shop: %s: tag %s matches nothing (no archetypes, objects or nameContains) - left out", mod, tag); continue; }
        memmove(&g_sdTag[at + 1], &g_sdTag[at], (size_t)(g_sdTags - at) * sizeof r);
        g_sdTag[at++] = r; g_sdTags++; nt++;
    }
    // sort: the policy; a mod higher in the list (read after) replaces it
    JVal *so = JGet(root, "sort");
    if (so && (so->type == 'o' || (so->type == 'b' && so->n))) {
        memset(&g_sdSort, 0, sizeof g_sdSort);
        g_sdSort.have = 1; SdCopy(g_sdSort.mod, sizeof g_sdSort.mod, mod);
        if (so->type == 'o') {
            SdSpec(g_sdSort.on, sizeof g_sdSort.on, JGet(so, "on")); SdSpec(g_sdSort.by, sizeof g_sdSort.by, JGet(so, "by"));
            SdSpec(g_sdSort.order, sizeof g_sdSort.order, JGet(so, "order")); SdSpec(g_sdSort.first, sizeof g_sdSort.first, JGet(so, "first"));
        }
        nsort = 1;
    }
    Log("shop: %s's tfengine/shop.json: %d families, %d items, %d stand-ins, %d markers, %d tag rules%s", mod, nf, ni, ns, nm, nt, nsort ? ", the sort" : "");
}
static void *volatile g_emSelf;   // the RmlUi file interface (EmOpenWrap): the mods' shop.json are read through it
// The game's families and items, then every enabled mod's tfengine/shop.json, from the bottom of the mod list up (the first
// listed is applied last: its places win). Again whenever the mod list changes. Game thread.
static void SdLoad(void)
{
    void *self = g_emSelf;
    if (!self || !g_emCloseNext) return;   // before the menus: the game's own
    EmModsRefresh();
    if ((int)g_emGen == g_sdGenLoaded) return;
    g_sdGenLoaded = (int)g_emGen;
    SdGame();
    int files = 0;
    for (int m = g_emMods - 1; m >= 0; m--) {
        uintptr_t h = EmModOpen(self, m, "tfengine/shop.json");
        size_t n = 0; char *t = h ? EmSlurp(self, h, &n) : NULL;
        if (!t) continue;
        JP j; memset(&j, 0, sizeof j);
        j.p = t; j.end = t + n; j.line = 1; j.cap = JP_ARENA(n); j.arena = (char *)malloc(j.cap);
        if (j.arena) {
            JVal *root = JParse(&j, 0);
            if (root && !j.err) { JWs(&j); if (j.p < j.end) j.err = "text after the end"; }
            if (j.err || !root || root->type != 'o') Log("ERROR shop: %s's tfengine/shop.json: %s (line %d) - left out", g_emMod[m], j.err ? j.err : "not an object", j.line);
            else { SdApply(g_emMod[m], root); files++; }
            free(j.arena);
        }
        free(t);
    }
    Log("shop: %d families, %d items in the order, %d stand-ins, %d markers, %d tag rules, sort: %s (%d mods' shop.json)", g_sdFams, g_sdItems, g_sdStands, g_sdMarkers, g_sdTags, g_sdSort.have ? g_sdSort.mod : "none - the game's order", files);
}
static void SettingsPageStart(void);   // v52, below
static void *volatile g_luaL;          // v56: the Lua state tfe_call is registered in (the Lua bridge, below)
static int LuaRegister(void);

// v71 (review): the pages served with extensions this session (add: record key); 1 = key is one of them
static int EmExtSeen(const char *key, int add)
{
    static char seen[64][96];
    static int n;
    for (int i = 0; i < n; i++) if (!_stricmp(seen[i], key)) return 1;
    if (add && n < 64) { strcpy_s(seen[n], sizeof seen[n], key); n++; return 1; }
    return 0;
}
static void ActStart(void);                         // v73: keys for mods' actions (below)
static void LangStart(void);                        // v74: the mods' localization files (below)
static uintptr_t ActRows(void *self, uintptr_t h);
static uintptr_t EmOpenWrap(void *self, const void *str)   // game thread (RmlUi)
{
    static int started;
    if (!started) { started = 1; g_menuTid = GetCurrentThreadId(); SettingsPageStart(); PluginsMenus(); ActStart(); }   // v52/v56: the Lua bridge; v54: the plugins' commands, TFE_EV_MENUS; v72: the menus' thread; v73: +tfa / -tfa
    else if ((g_tfeFeat & FEAT_LUA_ADDRS) && g_luaL != *(void *volatile *)(g_exe + RVA_LUA_STATE_PTR)) LuaRegister();   // v56: a new Lua state (cheap test)
    const char *p = NULL; size_t n = 0;
    __try {
        n = *(const size_t *)((const char *)str + 0x10);
        size_t cap = *(const size_t *)((const char *)str + 0x18);
        p = cap > 15 ? *(const char *const *)str : (const char *)str;
        while (n && (*p == '/' || *p == '\\')) { p++; n--; }
        if (n < 6 || n > 200 || _strnicmp(p, "menu", 4) != 0 || (p[4] != '/' && p[4] != '\\')) p = NULL;
    } __except (EXCEPTION_EXECUTE_HANDLER) { p = NULL; }
    g_emSelf = self;   // v57: the mods' shop.json are read through it
    static int langStarted;
    if (!langStarted) { langStarted = 1; LangStart(); }   // v74: the mods' localization files (needs g_emSelf)
    if (!p) return g_emNext(self, str);
    char rel[208];
    memcpy(rel, p, n); rel[n] = 0;
    for (char *c = rel; *c; c++) if (*c == '\\') *c = '/';
    EmModsRefresh();
    if (_strnicmp(rel, "menu/tfe_ext/", 13) == 0) {   // the engine's own: never anyone else's
        uintptr_t h = g_emCloseNext ? EmExtFile(self, rel + 13) : 0;
        if (!h) Log("ERROR menu files: %s isn't there", rel);
        return h;
    }
    if (_stricmp(rel, "menu/lua/modscript.lua") == 0 && g_emCloseNext) return EmModscript(self, str);
    char key[96] = "";
    int ext[EM_MODS], k = 0, css[EM_MODS], kc = 0, isPage = 0;
    if (g_emCloseNext && EmPageKey(rel, key, sizeof key)) {
        isPage = 1;
        char er[128], cr[128];
        _snprintf_s(er, sizeof er, _TRUNCATE, "menu/ext/%s.lua", key);
        _snprintf_s(cr, sizeof cr, _TRUNCATE, "menu/ext/%s.rcss", key);
        for (int m = g_emMods - 1; m >= 0; m--) {   // from the bottom of the list up: the first listed runs last
            uintptr_t eh = EmModOpen(self, m, er);
            if (eh) { EmCloseWrap(self, (void *)eh); ext[k++] = m; }
            eh = EmModOpen(self, m, cr);   // v67: and its stylesheet comes last
            if (eh) { EmCloseWrap(self, (void *)eh); css[kc++] = m; }
        }
    }
    uintptr_t h = 0; int from = -1;
    for (int m = 0; m < g_emMods && !h; m++) if ((h = EmModOpen(self, m, rel)) != 0) from = m;
    if (_stricmp(rel, "menu/pre_shop.rml") == 0) {   // v51: the shop's rows tagged for tfengine.kpf's shop page, or not
        if (from >= 0 && _stricmp(g_emMod[from], "tfengine") == 0) {
            // (review) the lists may be built before the page is read (co-op builds them first): sort and tag them now too
            if (!InterlockedExchange(&g_emShopPage, 1))
                for (int s = 0; s < 3; s++) __try { if (SdSortPolicy()) ShopSort(s); ShopTag(s); } __except (EXCEPTION_EXECUTE_HANDLER) { }
        } else InterlockedExchange(&g_emShopPage, 0);   // another page: untagged rows
    }
    if (h && g_emLogged < 60) { g_emLogged++; Log("menu files: %s served from %s", rel, g_emMod[from]); }
    if (!h) h = g_emNext(self, str);
    if (h && (g_tfeFeat & FEAT_KEYS) && _stricmp(rel, "menu/options_kbmbinds.rml") == 0) {   // v73: the mods' actions as rows
        uintptr_t kh = ActRows(self, h);   // h itself when there are none; 0 when it couldn't be read (h is closed then)
        h = kh ? kh : (from >= 0 ? EmModOpen(self, from, rel) : g_emNext(self, str));
    }
    if (h && g_emCloseNext && _strnicmp(rel, "menu/tpl_", 9) == 0 && !strchr(rel + 5, '/') && _stricmp(rel + strlen(rel) - 4, ".rml") == 0) {   // v71
        uintptr_t th = EmTemplate(self, h, rel);
        h = th ? th : (from >= 0 ? EmModOpen(self, from, rel) : g_emNext(self, str));
    }
    // v74: a page built on a template with extensions is always served with its template chain (and its own extensions);
    // every page is read for the template it names (a mod's own template is found that way, before it is served)
    if (h && isPage && g_emCloseNext) {
        TplExtLoad(self);
        {
            size_t tn = 0;
            char *tt = EmSlurp(self, h, &tn);   // h is used up
            if (!tt) return from >= 0 ? EmModOpen(self, from, rel) : g_emNext(self, str);   // (couldn't read it: as it is)
            int ti = TplOfPage(self, tt, tn), has = 0;
            char chain[512] = "";
            if (ti >= 0) TplChainText(ti, chain, sizeof chain, &has);
            // a page that had extensions earlier this session, served without any now (their mods switched off), still gets
            // the helper (v71): its handlers are reset, and a template's call (tfe_ext.fire_tpl) doesn't run the old ones
            int seen = EmExtSeen(key, k || kc || has);
            if (!(k || kc || has || seen)) {
                uintptr_t ph = EmServe(tt, tn);   // (takes tt)
                return ph ? ph : (from >= 0 ? EmModOpen(self, from, rel) : g_emNext(self, str));   // (review) no slot: the game's own
            }
            if ((k || kc) && g_emLogged < 60) {
                char who[512] = "", whoc[512] = "";
                for (int i = 0; i < k; i++) { if (i) strncat_s(who, sizeof who, ", ", _TRUNCATE); strncat_s(who, sizeof who, g_emMod[ext[i]], _TRUNCATE); }
                for (int i = 0; i < kc; i++) { if (i) strncat_s(whoc, sizeof whoc, ", ", _TRUNCATE); strncat_s(whoc, sizeof whoc, g_emMod[css[i]], _TRUNCATE); }
                g_emLogged++;
                Log("menu files: %s with the extensions of %s (run in that order)%s%s, on template chain %s", rel, k ? who : "none", kc ? ", stylesheets of " : "", whoc, chain[0] ? chain : "none");
            }
            uintptr_t eh = EmExtendedText(tt, tn, key, ext, k, css, kc, has ? chain : "");
            return eh ? eh : (from >= 0 ? EmModOpen(self, from, rel) : g_emNext(self, str));
        }
    }
    return h;
}

static void InstallMenuFiles(unsigned char *img)   // DllMain: no game threads yet
{
    if (!RVA_RMLFILE_VT) { Log("menu files: the RmlUi file interface wasn't found - the mods' menu pages are off"); return; }
    // v54: shared slots (HookSlot): a plugin's hook on Open (Taffer's Co-op's) goes in later and calls this one next
    if (!HookSlot((void **)(img + RVA_RMLFILE_VT + 8), (void *)EmOpenWrap, (void *volatile *)&g_emNext, "menu files (RmlUi Open)")) return;
    Log("menu files: menu/ files are read from the enabled mods first");
    InterlockedOr(&g_tfeFeat, FEAT_MENU);
    // v55: Close, for the files the engine makes (merged modscript.lua, pages with extensions)
    if (HookSlot((void **)(img + RVA_RMLFILE_VT + 0x10), (void *)EmCloseWrap, (void *volatile *)&g_emCloseNext, "menu files (RmlUi Close)")) {
        Log("menu files: every mod's modscript.lua and page extensions (menu/ext/<page>.lua) on");
        InterlockedOr(&g_tfeFeat, FEAT_EXT);
    } else g_emCloseNext = NULL;
}

// --- The settings page (v52; v56: through the Lua bridge) ----------------------------------------------------------------
// tfengine.kpf's menu/tfe_settings.rml (Extras > Taffer's Engine). v52 kept <game>\tfengine\state.lua for the page (its Lua
// has no file functions but dofile) and took changes as the Kex command tfe_set; v56: the page asks the engine directly,
// tfe_call("engine.state") (Lua source of the state table) and tfe_call("engine.set", key, value), which writes tfengine.txt
// (EngineSettingPut) and applies it at once.
static int g_tsUnsaved;   // the last change couldn't be written to tfengine.txt (it counts for this session only)
static void TsLuaStr(char *out, size_t n, const char *s)   // a Lua string literal
{
    size_t o = 0;
    if (n < 3) { if (n) out[0] = 0; return; }
    out[o++] = '"';
    for (; *s && o + 3 < n; s++) {
        if (*s == '"' || *s == '\\') out[o++] = '\\';
        out[o++] = (*s == '\r' || *s == '\n') ? ' ' : *s;
    }
    out[o++] = '"'; out[o] = 0;
}
// the state table's Lua source: "return { version = ..., feat = { ... }, plugins = { ... } }". 1 = written.
static int SettingsStateText(char *body, size_t bn)
{
    char file[MAX_PATH], fileQ[2 * MAX_PATH], chainQ[2 * MAX_PATH];
    if (SaveDir()[0]) _snprintf_s(file, sizeof file, _TRUNCATE, "%s\\tfengine.txt", SaveDir());
    else strcpy_s(file, sizeof file, "(the Saved Games folder wasn't found)");
    TsLuaStr(fileQ, sizeof fileQ, file);
    TsLuaStr(chainQ, sizeof chainQ, g_fwdChain);   // v63: "" = Windows' own dxgi.dll
    long f = g_tfeFeat;
    // v54: one entry per plugin; 1.10.0: per copy the engine knows (installed and downloaded, loaded or not): file, title,
    // version, on (running now), src, setting (on / off / remove: from the next start), from, why (not running), once
    // (chosen or left out for this start by a co-op game), coop ("local" / "match"), sha (its first 12 hex digits)
    static char plug[PLUGREC_MAX * 700]; size_t po = 0;
    plug[0] = 0;
    AcquireSRWLockShared(&g_recLock);
    for (int i = 0; i < g_recs; i++) {
        const PlugRec *r = &g_rec[i];
        char fq[80], tq[100], vq[48], frq[80], wq[120], sq[20], sh[13];
        TsLuaStr(fq, sizeof fq, r->name);
        TsLuaStr(tq, sizeof tq, r->p ? r->p->title : ""); TsLuaStr(vq, sizeof vq, r->p ? r->p->version : "");
        TsLuaStr(frq, sizeof frq, r->from); TsLuaStr(wq, sizeof wq, r->why);
        strncpy_s(sh, sizeof sh, r->sha, _TRUNCATE); TsLuaStr(sq, sizeof sq, sh);
        int k = _snprintf_s(plug + po, sizeof plug - po, _TRUNCATE,
                            "%s{ file = %s, title = %s, version = %s, on = %s, src = \"%s\", setting = \"%s\", from = %s, why = %s, once = %s, coop = \"%s\", sha = %s }",
                            i ? ", " : "", fq, tq, vq, (r->p && r->p->in) ? "true" : "false", r->src == TFE_PLUG_DOWNLOADED ? "downloaded" : "installed",
                            r->remove ? "remove" : (r->on ? "on" : "off"), frq, wq, r->once ? "true" : "false",
                            (r->p && r->p->coop == TFE_COOP_LOCAL) ? "local" : "match", sq);
        if (k < 0) { plug[po] = 0; break; }   // (review) _TRUNCATE leaves a cut entry: drop it
        po += (size_t)k;
    }
    ReleaseSRWLockShared(&g_recLock);
    int n = _snprintf_s(body, bn, _TRUNCATE,
        "return { version = \"%s\", file = %s, chain = %s,\n"
        "  unsaved = %s, plugins = { %s },\n"
        "  feat = { pictures = %s, overlay = %s, icons = %s, lists = %s, menu = %s, lua = %s, ext = %s, items = %s, frame = %s, bitmaps = %s, keep = %s, dds = %s, menukeep = %s, handlers = %s, alpha = %s, mappages = %s, scripts = %s, keys = %s, tabs = %s, lang = %s, ready = %s, mission = %s, objectives = %s } }\n",
        TFE_VERSION, fileQ, chainQ,
        g_tsUnsaved ? "true" : "false", plug,
        (f & FEAT_PICTURES) ? "true" : "false", (f & FEAT_OVERLAY) ? "true" : "false", (f & FEAT_ICONS) ? "true" : "false",
        (f & FEAT_LISTS) ? "true" : "false", (f & FEAT_MENU) ? "true" : "false", (f & FEAT_LUA) ? "true" : "false",
        (f & FEAT_EXT) ? "true" : "false", (f & FEAT_OVL_ITEMS) ? "true" : "false", (f & FEAT_OVL_FRAME) ? "true" : "false", (f & FEAT_OVL_BITMAPS) ? "true" : "false", (f & FEAT_OVL_KEEP) ? "true" : "false", (f & FEAT_DDS32) ? "true" : "false", (f & FEAT_OVL_MENU) ? "true" : "false", (f & FEAT_OVL_HANDLERS) ? "true" : "false", (f & FEAT_OVL_ALPHA) ? "true" : "false", (f & FEAT_MAP_PAGES) ? "true" : "false", (f & FEAT_SQUIRREL) ? "true" : "false", (f & FEAT_KEYS) ? "true" : "false", (f & FEAT_TABS) ? "true" : "false", (f & FEAT_LANG) ? "true" : "false", (f & FEAT_READY) ? "true" : "false", (f & FEAT_MISSION) ? "true" : "false", (f & FEAT_OBJECTIVES) ? "true" : "false");
    return n > 0;
}
// --- Settings the mods and plugins declare (v59): the settings page's Mods tab ---------------------------------------------
// A mod's tfengine/settings.json (read through the menu-file route as shop.json is: only mods that are on, again when the
// mod list changes), or a plugin's api->SettingsDeclare text, in the same form (docs/settings.md):
//   { "title": "Taffer's Tools",
//     "settings": [ { "heading": "Flares" },
//                   { "key": "light", "label": "Flare light", "type": "onoff", "default": true, "help": "..." },
//                   { "key": "look", "label": "Look", "type": "choice", "choices": [ "plain", { "value": "red", "label": "Red" } ] },
//                   { "key": "count", "label": "Flares", "type": "number", "min": 0, "max": 10, "step": 1, "default": 3 },
//                   { "key": "order", "label": "Order", "type": "order", "items": [ "a", { "value": "b", "label": "B" } ] } ] }
// v67: "order" (a list put in order: one row per item, its value the items' values joined by commas; "itemsFrom":
// "shop.families" takes the shop's families, the game's and the mods'), and "enabledBy": the key of an onoff setting of the
// same owner that has to be on for the row to be changed (the page greys it out).
// Each setting is a row under the title. Its value is <owner>.<key> in tfengine.txt (owner: the mod's kpf name or Workshop
// id, or the plugin's name; a mod and a plugin of one name are one owner under one heading, so tfcoop.kpf's pages and
// tfcoop.dll share theirs). engine.set takes any <owner>.<key> of a mod that is on or of a plugin: a declared one checked
// against its declaration, any other as text (one line, at most 511 characters), so a mod's own pages can keep settings
// too. A plugin owner hears of each change (TFE_EV_SETTING). Game scripts read the file as user:tfengine.txt.
#define MS_OWNERS 48
#define MS_ROWS 512
#define MS_POOL (256 * 1024)
#define MS_CHOICES 32
typedef struct { int owner; char key[49]; char type; int label, help, choices, nchoices, def; double min, max, step; char enabledBy[49]; } MsRow;   // type: h heading, o onoff, c choice, n number, r order (v67: its items in choices); text: offsets into g_msPool (0 = "")
typedef struct { char name[72]; int title, mod; TfePlugin *plug; } MsOwner;   // mod: its place in the mod list, -1 none
static MsRow g_msRow[MS_ROWS]; static int g_msRows;
static MsOwner g_msOwner[MS_OWNERS]; static int g_msOwners;
static char g_msPool[MS_POOL]; static size_t g_msPoolUsed = 1;
static struct { TfePlugin *p; char *json; int told; } g_msDecl[PLUGIN_MAX]; static int g_msDecls;
static SRWLOCK g_msLock = SRWLOCK_INIT;   // g_msDecl (a plugin may declare from any thread; the tables are the game thread's)
static int g_msGen = -1;
static volatile long g_msDirty = 1;

static int MsStr(const char *s, size_t max)   // s (at most max bytes, not cut inside a UTF-8 character) into the pool; 0 = full
{
    size_t l = strlen(s);
    if (l > max) { l = max; while (l && ((unsigned char)s[l] & 0xC0) == 0x80) l--; }
    if (g_msPoolUsed + l + 1 > MS_POOL) return 0;
    int off = (int)g_msPoolUsed;
    memcpy(g_msPool + off, s, l); g_msPool[off + l] = 0;
    g_msPoolUsed += l + 1;
    return off;
}
static int MsKeyOk(const char *k)   // letters, digits, _ - . (not first), at most 48
{
    size_t n = strlen(k);
    if (!n || n > 48 || *k == '.') return 0;
    for (; *k; k++) if (!isalnum((unsigned char)*k) && *k != '_' && *k != '-' && *k != '.') return 0;
    return 1;
}
static int MsTextOk(const char *s, size_t max)   // a value for tfengine.txt: one line, no control characters, 1..max bytes
{
    size_t n = strlen(s);
    if (!n || n > max || s[0] == ' ' || s[n - 1] == ' ') return 0;   // (tfengine.txt's values are read trimmed)
    for (; *s; s++) if ((unsigned char)*s < 0x20) return 0;
    return 1;
}
static void MsNum(double v, char *out, size_t n) { if (v == 0) v = 0; _snprintf_s(out, n, _TRUNCATE, "%.10g", v); }
static const char *MsTypeName(char t) { return t == 'o' ? "onoff" : t == 'c' ? "choice" : t == 'n' ? "number" : t == 'r' ? "order" : "heading"; }
static int MsFindIn(int owner, const char *key)
{
    for (int i = 0; i < g_msRows; i++) if (g_msRow[i].owner == owner && g_msRow[i].type != 'h' && !_stricmp(g_msRow[i].key, key)) return i;
    return -1;
}
static int MsFind(const char *full)   // the declared setting <owner>.<key>, -1 when none
{
    for (int i = 0; i < g_msRows; i++) {
        const MsRow *r = &g_msRow[i];
        size_t ol = strlen(g_msOwner[r->owner].name);
        if (r->type != 'h' && !_strnicmp(full, g_msOwner[r->owner].name, ol) && full[ol] == '.' && !_stricmp(full + ol + 1, r->key)) return i;
    }
    return -1;
}
// in as this setting's value (on / off words, a choice in any case, a number snapped to the step) into out; 0 = it isn't one.
// strict: a number outside the range isn't one (else it is moved into it).
static int MsNormalize(const MsRow *r, const char *in, char *out, size_t on, int strict)
{
    while (*in == ' ') in++;
    if (r->type == 'o') {
        if (!_stricmp(in, "1") || !_stricmp(in, "on") || !_stricmp(in, "yes") || !_stricmp(in, "true")) { strcpy_s(out, on, "1"); return 1; }
        if (!_stricmp(in, "0") || !_stricmp(in, "off") || !_stricmp(in, "no") || !_stricmp(in, "false")) { strcpy_s(out, on, "0"); return 1; }
        return 0;
    }
    if (r->type == 'c') {
        const char *v = g_msPool + r->choices;
        for (int i = 0; i < r->nchoices; i++) {
            const char *l = v + strlen(v) + 1;
            if (!_stricmp(v, in)) { strcpy_s(out, on, v); return 1; }
            v = l + strlen(l) + 1;
        }
        return 0;
    }
    if (r->type == 'r') {   // v67: the known items named, in that order, then the rest in their own; strict: every name known
        char buf[600], done[MS_CHOICES] = { 0 };
        size_t o = 0;
        strncpy_s(buf, sizeof buf, in, _TRUNCATE);
        out[0] = 0;
        for (char *ctx = NULL, *tok = strtok_s(buf, ", ", &ctx); tok; tok = strtok_s(NULL, ", ", &ctx)) {
            const char *v = g_msPool + r->choices; int hit = -1;
            for (int i = 0; i < r->nchoices; i++) {
                const char *l = v + strlen(v) + 1;
                if (!_stricmp(v, tok)) { hit = i; break; }
                v = l + strlen(l) + 1;
            }
            if (hit < 0) { if (strict) return 0; continue; }
            if (done[hit]) continue;
            done[hit] = 1;
            if (o + strlen(v) + 2 > on) return 0;
            if (o) out[o++] = ',';
            strcpy_s(out + o, on - o, v); o += strlen(v);
        }
        const char *v = g_msPool + r->choices;
        for (int i = 0; i < r->nchoices; i++) {
            const char *l = v + strlen(v) + 1;
            if (!done[i]) {
                if (o + strlen(v) + 2 > on) return 0;
                if (o) out[o++] = ',';
                strcpy_s(out + o, on - o, v); o += strlen(v);
            }
            v = l + strlen(l) + 1;
        }
        return 1;
    }
    if (r->type == 'n') {
        char *end;
        double d = strtod(in, &end);
        while (*end == ' ') end++;
        if (end == in || *end || !isfinite(d)) return 0;
        double eps = r->step * 1e-6;
        if (strict && (d < r->min - eps || d > r->max + eps)) return 0;
        if (d < r->min) d = r->min;
        if (d > r->max) d = r->max;
        d = r->min + floor((d - r->min) / r->step + 0.5) * r->step;
        if (d > r->max + eps) d -= r->step;
        MsNum(d, out, on);
        return 1;
    }
    return 0;
}
static void MsValue(int ri, char *out, size_t on)   // the setting's value now: tfengine.txt's when it fits, else the default
{
    const MsRow *r = &g_msRow[ri];
    char full[128], raw[520];
    _snprintf_s(full, sizeof full, _TRUNCATE, "%s.%s", g_msOwner[r->owner].name, r->key);
    if (EngineSetting(full, raw, sizeof raw, NULL) && MsNormalize(r, raw, out, on, 0)) return;
    strncpy_s(out, on, g_msPool + r->def, _TRUNCATE);
}
static int MsOwnerGet(const char *name)   // the owner of that name (made when new), -1 when there are too many
{
    for (int i = 0; i < g_msOwners; i++) if (!_stricmp(g_msOwner[i].name, name)) return i;
    if (g_msOwners >= MS_OWNERS) return -1;
    MsOwner *o = &g_msOwner[g_msOwners];
    memset(o, 0, sizeof *o);
    strcpy_s(o->name, sizeof o->name, name);
    o->mod = -1;
    return g_msOwners++;
}
// one declaration into the tables. quiet: its log lines were written before (a plugin's text, read again)
static int MsParse(const char *owner, TfePlugin *p, int mod, const char *text, size_t n, const char *what, int quiet)
{
    JP j; memset(&j, 0, sizeof j);
    j.p = text; j.end = text + n; j.line = 1; j.cap = JP_ARENA(n); j.arena = (char *)malloc(j.cap);
    if (!j.arena) return 0;
    JVal *root = JParse(&j, 0);
    if (root && !j.err) { JWs(&j); if (j.p < j.end) j.err = "text after the end"; }
    JVal *list = root && !j.err ? JGet(root, "settings") : NULL;
    int oi = list && list->type == 'a' ? MsOwnerGet(owner) : -1;
    if (oi < 0) {
        if (!quiet) {
            if (j.err || !root || root->type != 'o') Log("ERROR settings: %s: %s (line %d) - left out", what, j.err ? j.err : "not an object { ... }", j.line);
            else if (!list || list->type != 'a') Log("ERROR settings: %s: no \"settings\": [ ... ] list - left out", what);
            else Log("ERROR settings: %s: more than %d mods and plugins have settings - left out", what, MS_OWNERS);
        }
        free(j.arena);
        return 0;
    }
    MsOwner *o = &g_msOwner[oi];
    if (mod >= 0) o->mod = mod;
    if (p) o->plug = p;
    const char *title = JStrOf(root, "title");
    if (!o->title) {
        if (title && *title) o->title = MsStr(title, 60);
        else if (p && p->title[0]) o->title = MsStr(p->title, 60);
    }
    int count = 0;
#define MS_WARN(...) do { if (!quiet) Log(__VA_ARGS__); } while (0)
    for (JVal *s = list->kid; s; s = s->next) {
        if (s->type != 'o') { MS_WARN("settings: %s: an entry that isn't { ... } - left out", what); continue; }
        if (g_msRows >= MS_ROWS) { MS_WARN("ERROR settings: %s: more than %d settings in all - the rest left out", what, MS_ROWS); break; }
        size_t poolWas = g_msPoolUsed;
        MsRow *r = &g_msRow[g_msRows];
        memset(r, 0, sizeof *r);
        r->owner = oi;
        const char *head = JStrOf(s, "heading");
        if (head) {
            if (!*head) { MS_WARN("settings: %s: an empty heading - left out", what); continue; }
            r->type = 'h'; r->label = MsStr(head, 60);
            g_msRows++;
            continue;
        }
        const char *key = JStrOf(s, "key"), *type = JStrOf(s, "type"), *label = JStrOf(s, "label"), *help = JStrOf(s, "help");
        if (!key || !MsKeyOk(key)) { MS_WARN("settings: %s: a setting without a usable \"key\" (letters, digits, _ - and ., at most 48) - left out", what); continue; }
        if (MsFindIn(oi, key) >= 0) { MS_WARN("settings: %s: %s is declared twice - the first counts", what, key); continue; }
        JVal *ch = JGet(s, "choices");
        char t = type ? (!_stricmp(type, "onoff") ? 'o' : !_stricmp(type, "choice") ? 'c' : !_stricmp(type, "number") ? 'n' : !_stricmp(type, "order") ? 'r' : 0)
                      : (ch ? 'c' : (JGet(s, "min") || JGet(s, "max")) ? 'n' : 'o');
        if (!t) { MS_WARN("settings: %s: %s's type \"%s\" isn't onoff, choice, number or order - left out", what, key, type); continue; }
        const char *eb = JStrOf(s, "enabledBy");
        if (eb) { if (MsKeyOk(eb)) strcpy_s(r->enabledBy, sizeof r->enabledBy, eb); else MS_WARN("settings: %s: %s's enabledBy isn't a key - ignored", what, key); }
        strcpy_s(r->key, sizeof r->key, key);
        r->type = t;
        r->label = MsStr(label && *label ? label : key, 60);   // (text for the page: a line break shows as a space)
        r->help = help && *help ? MsStr(help, 400) : 0;
        int bad = !r->label;
        if (t == 'r') {   // v67: the items, from "items" (as choices) or "itemsFrom": "shop.families"
            const char *from = JStrOf(s, "itemsFrom");
            r->choices = (int)g_msPoolUsed;
            if (from && !_stricmp(from, "shop.families")) {
                SdLoad();
                for (int f = 0; f < g_sdFams && !bad && r->nchoices < MS_CHOICES; f++) {
                    if (!MsStr(g_sdFam[f].name, 64) || !MsStr(g_sdFam[f].label, 60)) bad = 1; else r->nchoices++;
                }
            } else if (from) { MS_WARN("settings: %s: %s: itemsFrom \"%s\" isn't shop.families - left out", what, key, from); g_msPoolUsed = poolWas; continue; }
            else ch = JGet(s, "items");
        }
        size_t orderLen = 0;
        if (t == 'c' || (t == 'r' && !r->nchoices && !bad)) {
            r->choices = (int)g_msPoolUsed;
            for (JVal *c = ch && ch->type == 'a' ? ch->kid : NULL; c && !bad; c = c->next) {
                char num[40]; const char *v = NULL, *l = NULL;
                if (c->type == 's') v = l = c->s;
                else if (c->type == 'n') { MsNum(c->n, num, sizeof num); v = l = num; }
                else if (c->type == 'o') { v = JStrOf(c, "value"); l = JStrOf(c, "label"); if (!l || !*l) l = v; }
                if (!v || !MsTextOk(v, 64)) { MS_WARN("settings: %s: %s: a choice without a usable value (one line, at most 64 characters, no space at either end) - left out", what, key); continue; }
                if (t == 'r' && strpbrk(v, ", ")) { MS_WARN("settings: %s: %s: the item %s has a comma or a space - left out", what, key, v); continue; }
                int twice = 0;
                if (t == 'r') {   // (review) by name: an order's normalized text is the whole list
                    const char *e = g_msPool + r->choices;
                    for (int i = 0; i < r->nchoices && !twice; i++) { const char *el = e + strlen(e) + 1; twice = !_stricmp(e, v); e = el + strlen(el) + 1; }
                    if (!twice && orderLen + strlen(v) + 1 > 500) { MS_WARN("settings: %s: %s: the items' values together pass 500 characters - the rest left out", what, key); break; }
                } else { char dup[80]; twice = r->nchoices && MsNormalize(r, v, dup, sizeof dup, 1); }
                if (twice) { MS_WARN("settings: %s: %s: the choice %s is there twice", what, key, v); continue; }
                if (r->nchoices >= MS_CHOICES) { MS_WARN("settings: %s: %s: more than %d choices - the rest left out", what, key, MS_CHOICES); break; }
                if (!MsStr(v, 64) || !MsStr(l, 60)) bad = 1;
                else { r->nchoices++; orderLen += strlen(v) + 1; }
            }
            if (!bad && !r->nchoices) { MS_WARN("settings: %s: %s is a %s without %s - left out", what, key, t == 'r' ? "order" : "choice", t == 'r' ? "\"items\": [ ... ] or \"itemsFrom\"" : "\"choices\": [ ... ]"); g_msPoolUsed = poolWas; continue; }
        } else if (t == 'n') {
            JVal *mn = JGet(s, "min"), *mx = JGet(s, "max"), *st = JGet(s, "step");
            r->min = mn && mn->type == 'n' && isfinite(mn->n) ? mn->n : 0;
            r->max = mx && mx->type == 'n' && isfinite(mx->n) ? mx->n : 100;
            r->step = st && st->type == 'n' && isfinite(st->n) && st->n > 0 ? st->n : 1;
            if (r->max < r->min) { MS_WARN("settings: %s: %s's max is below its min - left out", what, key); g_msPoolUsed = poolWas; continue; }
        }
        JVal *dv = JGet(s, "default");
        char def[600] = "", norm[600] = "";
        if (dv && dv->type == 'b') strcpy_s(def, sizeof def, dv->n ? "1" : "0");
        else if (dv && dv->type == 's') strncpy_s(def, sizeof def, dv->s, _TRUNCATE);
        else if (dv && dv->type == 'n') MsNum(dv->n, def, sizeof def);
        if (!def[0] || !MsNormalize(r, def, norm, sizeof norm, 0)) {
            if (def[0]) MS_WARN("settings: %s: %s's default \"%s\" isn't one of its values - the first used", what, key, def);
            if (t == 'o') strcpy_s(norm, sizeof norm, "0");
            else if (t == 'c') strcpy_s(norm, sizeof norm, g_msPool + r->choices);
            else if (t == 'r') MsNormalize(r, "", norm, sizeof norm, 0);   // the items in their own order
            else MsNum(r->min, norm, sizeof norm);
        }
        r->def = bad ? 0 : MsStr(norm, sizeof norm - 1);
        if (bad || !r->def) { MS_WARN("ERROR settings: %s: no room for more settings' text - %s and the rest left out", what, key); g_msPoolUsed = poolWas; break; }
        g_msRows++; count++;
    }
#undef MS_WARN
    if (!quiet) Log("settings: %s: %d settings", what, count);
    free(j.arena);
    return 1;
}
// The tables again when a plugin declared or the mod list changed: the plugins' (in the order they declared), then every
// enabled mod's tfengine/settings.json. Game thread.
static void MsLoad(void)
{
    void *self = g_emSelf;
    int mods = self && g_emCloseNext;
    if (mods) EmModsRefresh();
    int gen = mods ? (int)g_emGen : -2;
    if (mods) SdLoad();   // v67: the shop's families, for "itemsFrom": "shop.families" (same mod list generation)
    if (gen == g_msGen && !g_msDirty) return;
    g_msGen = gen;
    InterlockedExchange(&g_msDirty, 0);
    g_msRows = 0; g_msOwners = 0; g_msPoolUsed = 1; g_msPool[0] = 0;
    struct { TfePlugin *p; char *json; int told; } d[PLUGIN_MAX];   // (review) copies, parsed outside the lock
    int nd = 0;
    AcquireSRWLockExclusive(&g_msLock);
    for (int i = 0; i < g_msDecls; i++) {
        d[nd].p = g_msDecl[i].p; d[nd].told = g_msDecl[i].told; d[nd].json = _strdup(g_msDecl[i].json);
        g_msDecl[i].told = 1;
        if (d[nd].json) nd++;
    }
    ReleaseSRWLockExclusive(&g_msLock);
    for (int i = 0; i < nd; i++) {
        char what[100];
        _snprintf_s(what, sizeof what, _TRUNCATE, "plugin %s", d[i].p->name);
        TfePlugin *prev = t_plugin;
        t_plugin = d[i].p;   // its lines into its log
        __try { MsParse(d[i].p->name, d[i].p, -1, d[i].json, strlen(d[i].json), what, d[i].told); }
        __except (EXCEPTION_EXECUTE_HANDLER) { Log("ERROR settings: %s: reading it faulted", what); }
        t_plugin = prev;
        free(d[i].json);
    }
    for (int m = 0; mods && m < g_emMods; m++) {
        uintptr_t h = EmModOpen(self, m, "tfengine/settings.json");
        size_t n = 0; char *t = h ? EmSlurp(self, h, &n) : NULL;
        if (!t) continue;
        char what[120];
        _snprintf_s(what, sizeof what, _TRUNCATE, "%s's tfengine/settings.json", g_emMod[m]);
        MsParse(g_emMod[m], NULL, m, t, n, what, 0);
        free(t);
    }
}
// api->SettingsDeclare (tfe_plugins.c; t_plugin is p): the text kept, read into the tables by the next MsLoad. Its JSON is
// checked here so the plugin's log says at once what is wrong with it.
static int MsDeclarePlugin(TfePlugin *p, const char *json)
{
    size_t n = strnlen(json, 65537);
    if (n > 65536) { Log("ERROR settings: the declaration is longer than 64 KB - not read"); return 0; }
    JP j; memset(&j, 0, sizeof j);
    j.p = json; j.end = json + n; j.line = 1; j.cap = JP_ARENA(n); j.arena = (char *)malloc(j.cap);
    if (!j.arena) return 0;
    JVal *root = JParse(&j, 0);
    if (root && !j.err) { JWs(&j); if (j.p < j.end) j.err = "text after the end"; }
    JVal *list = root && !j.err ? JGet(root, "settings") : NULL;
    int ok = list && list->type == 'a';
    if (!ok) Log("ERROR settings: %s (line %d) - not read", j.err ? j.err : !root || root->type != 'o' ? "not an object { ... }" : "no \"settings\": [ ... ] list", j.line);
    free(j.arena);
    char *copy = ok ? _strdup(json) : NULL;
    if (!copy) return 0;
    char *old = NULL;
    AcquireSRWLockExclusive(&g_msLock);
    int i = 0;
    for (; i < g_msDecls; i++) if (g_msDecl[i].p == p) break;
    if (i < PLUGIN_MAX) {
        old = i < g_msDecls ? g_msDecl[i].json : NULL;
        g_msDecl[i].p = p; g_msDecl[i].json = copy; g_msDecl[i].told = 0;
        if (i == g_msDecls) g_msDecls++;
        copy = NULL;
    }
    ReleaseSRWLockExclusive(&g_msLock);
    free(old);
    if (copy) { free(copy); return 0; }
    InterlockedExchange(&g_msDirty, 1);
    return 1;
}
// engine.set "<owner>.<key>": a declared setting checked against its declaration; else a mod that is on, or a plugin, any
// one-line text. Written, logged, the owner's plugin told. msg: "ok", or why not.
static void MsSet(const char *full, const char *val, char *msg, size_t mn)
{
    MsLoad();
    char norm[520], owner[72] = "", key[64] = "";
    int ri = MsFind(full);
    if (ri >= 0) {
        const MsRow *r = &g_msRow[ri];
        if (!MsNormalize(r, val, norm, sizeof norm, 1)) {
            char lo[40], hi[40];
            MsNum(r->min, lo, sizeof lo); MsNum(r->max, hi, sizeof hi);
            if (r->type == 'o') _snprintf_s(msg, mn, _TRUNCATE, "%s: \"%s\" is not on or off", full, val);
            else if (r->type == 'c') _snprintf_s(msg, mn, _TRUNCATE, "%s: \"%s\" is not one of its choices", full, val);
            else if (r->type == 'r') _snprintf_s(msg, mn, _TRUNCATE, "%s: \"%s\" names something that isn't one of its items", full, val);
            else _snprintf_s(msg, mn, _TRUNCATE, "%s: \"%s\" is not a number from %s to %s", full, val, lo, hi);
            return;
        }
        strcpy_s(owner, sizeof owner, g_msOwner[r->owner].name);
        strcpy_s(key, sizeof key, r->key);
    } else {
        size_t best = 0;   // the longest name that starts the key (a name may hold a dot)
        for (int i = 0; i < g_emMods + g_plugins; i++) {
            const char *nm = i < g_emMods ? g_emMod[i] : g_plugin[i - g_emMods].name;
            size_t l = strlen(nm);
            if (l > best && !_strnicmp(full, nm, l) && full[l] == '.') { best = l; strcpy_s(owner, sizeof owner, nm); }
        }
        if (!best) { _snprintf_s(msg, mn, _TRUNCATE, "\"%s\" is not a setting (a mod's own are <mod>.<key>, for a mod that is on)", full); return; }
        if (!MsKeyOk(full + best + 1)) { _snprintf_s(msg, mn, _TRUNCATE, "%s: after the mod's name, letters, digits, _ - and . only (at most 48)", full); return; }
        if (strlen(val) > 511 || strpbrk(val, "\r\n")) { _snprintf_s(msg, mn, _TRUNCATE, "%s: the value has to be one line of at most 511 characters", full); return; }
        // (review) an empty value takes the key out of tfengine.txt (else a mod's own keys could only pile up)
        strcpy_s(key, sizeof key, full + best + 1);
        strcpy_s(norm, sizeof norm, val);
    }
    char canon[128];
    _snprintf_s(canon, sizeof canon, _TRUNCATE, "%s.%s", owner, key);
    int kept, ok = EngineSettingPutK(canon, (ri < 0 && !norm[0]) ? NULL : norm, &kept);
    if (!kept) {   // (review) not even in memory: tfengine.txt is full (or was too long to read whole)
        Log("ERROR settings: %s=%s not changed: tfengine.txt is full", canon, norm);
        _snprintf_s(msg, mn, _TRUNCATE, "%s: the settings file is full (%d KB), so it can't be changed", canon, TFE_SETTINGS_MAX / 1024);
        return;
    }
    g_tsUnsaved = !ok;
    Log("settings: %s=%s%s", canon, norm, ok ? "" : " (ERROR tfengine.txt not written)");
    strcpy_s(msg, mn, "ok");
    PluginFireOwner(owner, TFE_EV_SETTING, key);
    EvSettingChanged(canon);   // v77: TfSetting, the page event "setting"
}
// engine.modsettings: the Lua source of the declared settings, owners in the mod list's order and then the plugins':
// "return { owners = { { name, title, rows = { { heading } | { key, label, type, value, help, choices | min, max, step } } } },
// more = <owners left out: no room> }"
typedef struct { char *p; size_t n, cap; int over; } MsOut;
static void MsPutN(MsOut *o, const char *s, size_t l)
{
    if (o->over || o->n + l + 1 > o->cap) { o->over = 1; return; }
    memcpy(o->p + o->n, s, l); o->n += l; o->p[o->n] = 0;
}
static void MsPut(MsOut *o, const char *s) { MsPutN(o, s, strlen(s)); }
static void MsPutQ(MsOut *o, const char *s)   // a Lua string literal
{
    MsPutN(o, "\"", 1);
    for (const char *a = s; *a; ) {
        const char *b = a;
        while (*b && *b != '"' && *b != '\\' && (unsigned char)*b >= 0x20) b++;
        MsPutN(o, a, (size_t)(b - a));
        if (!*b) break;
        if (*b == '"' || *b == '\\') { char e[2] = { '\\', *b }; MsPutN(o, e, 2); }
        else MsPutN(o, " ", 1);
        a = b + 1;
    }
    MsPutN(o, "\"", 1);
}
static int MsStateText(char *out, size_t on)
{
    MsOut o = { out, 0, on > 64 ? on - 64 : 0, 0 };   // room kept for the tail
    int order[MS_OWNERS], n = 0, more = 0;
    for (int i = 0; i < g_msOwners; i++) {   // by their place in the mod list; plugins alone after, as they declared
        int at = n;
        while (at > 0 && g_msOwner[i].mod >= 0 && (g_msOwner[order[at - 1]].mod < 0 || g_msOwner[order[at - 1]].mod > g_msOwner[i].mod)) at--;
        memmove(&order[at + 1], &order[at], (size_t)(n - at) * sizeof order[0]);
        order[at] = i; n++;
    }
    MsPut(&o, "return { owners = {");
    int put = 0;
    for (int k = 0; k < n; k++) {
        int oi = order[k];
        const MsOwner *ow = &g_msOwner[oi];
        size_t was = o.n;
        int rows = 0, any = 0;
        for (int i = 0; i < g_msRows && !any; i++) any = g_msRow[i].owner == oi && g_msRow[i].type != 'h';
        if (!any) continue;   // (review) every row left out: no empty heading
        MsPut(&o, put++ ? ",\n { name = " : "\n { name = "); MsPutQ(&o, ow->name);
        MsPut(&o, ", title = "); MsPutQ(&o, ow->title ? g_msPool + ow->title : ow->name);
        MsPut(&o, ow->plug ? ", plugin = true" : ", plugin = false");
        MsPut(&o, ", rows = {");
        for (int i = 0; i < g_msRows; i++) {
            const MsRow *r = &g_msRow[i];
            if (r->owner != oi) continue;
            MsPut(&o, rows++ ? ",\n   { " : "\n   { ");
            if (r->type == 'h') { MsPut(&o, "heading = "); MsPutQ(&o, g_msPool + r->label); MsPut(&o, " }"); continue; }
            char v[520], num[48];
            MsValue(i, v, sizeof v);
            MsPut(&o, "key = "); MsPutQ(&o, r->key);
            MsPut(&o, ", label = "); MsPutQ(&o, g_msPool + r->label);
            MsPut(&o, ", type = \""); MsPut(&o, MsTypeName(r->type));
            MsPut(&o, "\", value = "); MsPutQ(&o, v);
            if (r->help) { MsPut(&o, ", help = "); MsPutQ(&o, g_msPool + r->help); }
            if (r->enabledBy[0]) { MsPut(&o, ", enabledBy = "); MsPutQ(&o, r->enabledBy); }
            if (r->type == 'r') {   // v67: items, as choices
                MsPut(&o, ", items = {");
                const char *cv = g_msPool + r->choices;
                for (int c = 0; c < r->nchoices; c++) {
                    const char *cl = cv + strlen(cv) + 1;
                    MsPut(&o, c ? ", { value = " : " { value = "); MsPutQ(&o, cv);
                    MsPut(&o, ", label = "); MsPutQ(&o, cl); MsPut(&o, " }");
                    cv = cl + strlen(cl) + 1;
                }
                MsPut(&o, " }");
            }
            if (r->type == 'c') {
                MsPut(&o, ", choices = {");
                const char *cv = g_msPool + r->choices;
                for (int c = 0; c < r->nchoices; c++) {
                    const char *cl = cv + strlen(cv) + 1;
                    MsPut(&o, c ? ", { value = " : " { value = "); MsPutQ(&o, cv);
                    MsPut(&o, ", label = "); MsPutQ(&o, cl); MsPut(&o, " }");
                    cv = cl + strlen(cl) + 1;
                }
                MsPut(&o, " }");
            } else if (r->type == 'n') {
                MsNum(r->min, num, sizeof num); MsPut(&o, ", min = "); MsPut(&o, num);
                MsNum(r->max, num, sizeof num); MsPut(&o, ", max = "); MsPut(&o, num);
                MsNum(r->step, num, sizeof num); MsPut(&o, ", step = "); MsPut(&o, num);
            }
            MsPut(&o, " }");
        }
        MsPut(&o, " } }");
        if (o.over) { o.over = 0; o.n = was; out[was] = 0; more = n - k; break; }   // no room: this owner and the rest left out
    }
    char tail[64];
    _snprintf_s(tail, sizeof tail, _TRUNCATE, " },\n more = %d }\n", more);
    o.cap = on;
    MsPut(&o, tail);
    return !o.over;
}

// engine.set: a known key, the value checked, written and applied. msg: "ok", or why not.
static void TsSet(const char *key, const char *v0, char *msg, size_t mn)
{
    char val[520];
    while (*v0 == ' ') v0++;
    if (strlen(v0) >= sizeof val) { _snprintf_s(msg, mn, _TRUNCATE, "%s: the value is too long", key); return; }
    strcpy_s(val, sizeof val, v0);
    for (char *e = val + strlen(val); e > val && (e[-1] == ' ' || e[-1] == '\r' || e[-1] == '\n'); ) *--e = 0;
    if (strchr(key, '.')) { MsSet(key, val, msg, mn); return; }   // v59: a mod's or a plugin's (the engine's own have no dot)
    _snprintf_s(msg, mn, _TRUNCATE, "\"%s\" is not a setting (since 1.7.0 the engine has none of its own: a mod's are <mod>.<key>)", key);
}

// --- Keys for mods' actions (v73) ------------------------------------------------------------------------------------------
// A mod lists actions in tfengine/actions.json (docs/keys.md); each becomes a row of Options > Controls > Keyboard Bindings,
// saved in user.bnd like the game's own, and a key press reaches the mod's scripts as a message to the player.
// - The rows: menu/options_kbmbinds.rml is one <shock2_bind filter="kbm" label=".." command=".." /> per row (the game's
//   custom element: it shows the keys bound to its command and binds the next key pressed). The page served through the
//   menu route gets, before </body>, a heading per mod with actions and one row per action, command "+tfa <mod>.<key>".
// - The keys: a "+name args" bind runs "+name args" on press and "-name args" on release (the game's own alias table pairs
//   "+walkfast" with "+forward 4" and "-walkfast" with "-forward 4"), so two Dark commands serve every action: +tfa and -tfa,
//   each taking the action's name. Probed 18 December 2026: extra rows bind and save like the game's, binds in user.bnd
//   work after a restart (they're read before the engine adds its commands and looked up when pressed), a "+x" bind runs
//   "+x" / "-x".
// - The message: the script manager's PostMessage2 (RVA_SCRIPTMAN_PTR, vt+0xD8: from, to, name, three cMultiParm*, flags 8,
//   as SqRootScript.PostMessage calls it) posts "TfAction" to the player (RVA_PLAYER_OBJ): data = "<mod>.<key>" (a string,
//   cMultiParm type 3, from the game's allocator RVA_GAME_ALLOC; the post copies it and the caller frees its own, as the
//   game's wrapper does), data2 = 1 pressed / 0 released (type 1, an int). Nothing is posted outside a mission.
// - Default keys: an action's "default" key is bound once (tfengine.txt tfengine.keyOffered.<mod>.<key>=1), only when the
//   action has no key and nothing else uses that key in user.bnd (the game's defaults/dark.bnd before there is one). They're bound as a Controls row
//   binds: the bind service (RVA_BINDSVC_PTR) switched to the rows' bind set (1: kexShock2RmlElementBind's constructor;
//   only a "context" attribute changes it), Bind(key, "\"command\""), the set put back, then the game's SaveConfig
//   (RVA_FN_SAVECONFIG, as leaving Options does) writes user.bnd. The Kex console's "bind" (kex.execute) was tried first and
//   bound nothing the page showed (the menus' own set is current there). tfengine.kpf's modscript.lua calls
//   tfe_call("keys.defaults") on the menus' pages: work only when the mod list has changed.
#define ACT_MAX 160
typedef struct { char name[112], label[100], def[32]; int mod; } ActRow;   // name: <mod>.<key>
static ActRow g_act[ACT_MAX];
static int g_acts, g_actGen = -3;
static char g_actTitle[EM_MODS][100];
static volatile long g_actPosted;
static int ActKeyNameOk(const char *k)   // a key name as user.bnd writes it: f, f5, keypad_plus, alt+f ...
{
    size_t n = strlen(k);
    if (!n || n >= sizeof g_act[0].def) return 0;
    for (; *k; k++) if (!isalnum((unsigned char)*k) && *k != '_' && *k != '+') return 0;
    return 1;
}
static void ActLoad(void)   // game thread, the menus (reads the mods' files through the menu route)
{
    void *self = g_emSelf;
    if (!self || !g_emCloseNext) return;
    EmModsRefresh();
    if ((int)g_emGen == g_actGen) return;
    g_actGen = (int)g_emGen;
    g_acts = 0;
    int files = 0, dropped = 0;
    for (int m = 0; m < g_emMods; m++) {
        g_actTitle[m][0] = 0;
        uintptr_t h = EmModOpen(self, m, "tfengine/actions.json");
        size_t n = 0; char *t = h ? EmSlurp(self, h, &n) : NULL;
        if (!t) continue;
        JP j; memset(&j, 0, sizeof j);
        j.p = t; j.end = t + n; j.line = 1; j.cap = JP_ARENA(n); j.arena = (char *)malloc(j.cap);
        if (j.arena) {
            JVal *root = JParse(&j, 0);
            if (root && !j.err) { JWs(&j); if (j.p < j.end) j.err = "text after the end"; }
            JVal *list = root && !j.err && root->type == 'o' ? JGet(root, "actions") : NULL;
            if (j.err || !list || list->type != 'a')
                Log("ERROR keys: %s's tfengine/actions.json: %s (line %d) - left out", g_emMod[m], j.err ? j.err : "no \"actions\" list", j.line);
            else {
                files++;
                const char *title = JStrOf(root, "title");
                strncpy_s(g_actTitle[m], sizeof g_actTitle[m], title && MsTextOk(title, 96) ? title : g_emMod[m], _TRUNCATE);
                int row = 0;
                for (JVal *a = list->kid; a; a = a->next, row++) {
                    const char *key = a->type == 'o' ? JStrOf(a, "key") : NULL, *label = a->type == 'o' ? JStrOf(a, "label") : NULL;
                    const char *def = a->type == 'o' ? JStrOf(a, "default") : NULL;
                    char nm[112];
                    if (!key || !MsKeyOk(key) || strlen(g_emMod[m]) + 1 + strlen(key) >= sizeof nm) { Log("ERROR keys: %s's actions.json: action %d needs a \"key\" (letters, digits, _ - ., at most 48) - left out", g_emMod[m], row + 1); continue; }
                    _snprintf_s(nm, sizeof nm, _TRUNCATE, "%s.%s", g_emMod[m], key);
                    int dup = 0;
                    for (int i = 0; i < g_acts && !dup; i++) dup = !_stricmp(g_act[i].name, nm);
                    if (dup) { Log("ERROR keys: %s is listed twice - the second left out", nm); continue; }
                    if (def && !ActKeyNameOk(def)) { Log("ERROR keys: %s: \"default\" \"%s\" isn't a key name (f, f5, keypad_plus, alt+f) - no default", nm, def); def = NULL; }
                    if (g_acts >= ACT_MAX) { dropped++; continue; }
                    ActRow *r = &g_act[g_acts++];
                    strcpy_s(r->name, sizeof r->name, nm);
                    strncpy_s(r->label, sizeof r->label, label && MsTextOk(label, 96) ? label : key, _TRUNCATE);
                    strcpy_s(r->def, sizeof r->def, def ? def : "");
                    for (char *c = r->def; *c; c++) *c = (char)tolower((unsigned char)*c);
                    r->mod = m;
                }
            }
            free(j.arena);
        }
        free(t);
    }
    if (dropped) Log("ERROR keys: more than %d actions - %d left out", ACT_MAX, dropped);
    if (files || g_acts) Log("keys: %d actions from %d mods' tfengine/actions.json", g_acts, files);
}
static void ActXml(EmBuf *b, const char *s)   // s as RML text / attribute value
{
    for (; *s; s++) {
        if (*s == '&') EmPuts(b, "&amp;");
        else if (*s == '<') EmPuts(b, "&lt;");
        else if (*s == '>') EmPuts(b, "&gt;");
        else if (*s == '"') EmPuts(b, "&quot;");
        else EmPut(b, s, 1);
    }
}
// the keyboard page (h) with the mods' rows before </body>; h itself when there are none or the page isn't as expected
static uintptr_t ActRows(void *self, uintptr_t h)
{
    ActLoad();
    if (!g_acts) return h;
    size_t n = 0;
    char *t = EmSlurp(self, h, &n);
    if (!t) { Log("ERROR keys: options_kbmbinds.rml couldn't be read - no rows for the mods' actions"); return 0; }
    const char *end = t + n, *body = NULL;
    for (const char *s = t; (s = EmFindCi(s, end, "</body>")) != NULL; s++) body = s;   // the last one
    if (!body) { Log("ERROR keys: options_kbmbinds.rml has no </body> - no rows for the mods' actions"); return EmServe(t, n); }
    EmBuf b = { 0 };
    EmPut(&b, t, (size_t)(body - t));
    for (int m = 0; m < g_emMods; m++) {
        int any = 0;
        for (int i = 0; i < g_acts; i++) {
            if (g_act[i].mod != m) continue;
            if (!any++) { EmPuts(&b, "    <options_header>"); ActXml(&b, g_actTitle[m]); EmPuts(&b, "</options_header>\n"); }
            EmPuts(&b, "        <shock2_bind filter=\"kbm\" label=\""); ActXml(&b, g_act[i].label);
            EmPuts(&b, "\" command=\"+tfa "); ActXml(&b, g_act[i].name); EmPuts(&b, "\" />\n");
        }
    }
    EmPut(&b, body, (size_t)(end - body));
    free(t);
    uintptr_t r = EmServeBuf(&b);
    if (r) Log("keys: Keyboard Bindings with %d rows for the mods' actions", g_acts);
    return r;
}
// tfe_call("keys.defaults") (tfengine.kpf's modscript.lua, the menus): the mods' default keys bound and saved. Each action is
// offered once: tfengine.txt keeps tfengine.keyOffered.<mod>.<key>=1 once its default is bound, or found bound by the player,
// or its key found in use (review: one line per action - a list in one value got cut short - and written only after the
// bind worked, so a refused or failed bind is tried again later). The keys in use are user.bnd's; with no user.bnd yet (a
// new install, Controls never saved) the game's own defaults, defaults/dark.bnd (review: else every key looked free and a
// default could take a key from one of the game's actions); with neither readable nothing is bound. What isn't done (a
// refused bind, no file) is tried again at the next start or mod list change.
// The answer: how many were bound.
#define ACT_BIND_SET 1   // the Controls rows' bind set (kexShock2RmlElementBind's constructor: +0x1CC = 1)
static int g_actDefGen = -3;
static void ActBind(const char (*keys)[32], const char (*cmds)[128], int n, int *ok)   // game thread; ok[i] = bound
{
    void **svc = *(void ***)(g_exe + RVA_BINDSVC_PTR);
    for (int i = 0; i < n; i++) ok[i] = 0;
    if (!svc) { Log("ERROR keys: the game's bind service isn't there - default keys tried at the next start"); return; }
    typedef void (*GetSetFn)(void *, int *);
    typedef void (*SetSetFn)(void *, int, int);
    typedef int (*BindFn)(void *, const char *, const char *);
    int any = 0, saved = ACT_BIND_SET;
    __try {
        ((GetSetFn)(*(void ***)svc)[0xE0 / 8])(svc, &saved);
        ((SetSetFn)(*(void ***)svc)[0xD8 / 8])(svc, ACT_BIND_SET, 1);
        for (int i = 0; i < n; i++) {
            char q[132];
            _snprintf_s(q, sizeof q, _TRUNCATE, "\"%s\"", cmds[i]);
            if (((BindFn)(*(void ***)svc)[0x40 / 8])(svc, keys[i], q)) { ok[i] = 1; any = 1; }
            else Log("ERROR keys: the game refused to bind %s to %s", keys[i], cmds[i]);
        }
        ((SetSetFn)(*(void ***)svc)[0xD8 / 8])(svc, saved, 1);
        if (any) ((void (*)(void))(g_exe + RVA_FN_SAVECONFIG))();
    } __except (EXCEPTION_EXECUTE_HANDLER) { Log("ERROR keys: binding the default keys faulted"); for (int i = 0; i < n; i++) ok[i] = 0; }
}
static void ActOffered(const ActRow *r)   // tfengine.keyOffered.<mod>.<key>=1
{
    char sk[200];
    _snprintf_s(sk, sizeof sk, _TRUNCATE, "tfengine.keyOffered.%s", r->name);
    EngineSettingPut(sk, "1");
}
static int ActDefaults(char *out, size_t on)
{
    out[0] = 0;
    ActLoad();
    if (g_actGen == g_actDefGen) return 0;   // done for this mod list
    if (!g_acts) { g_actDefGen = g_actGen; return 0; }
    static char bnd[131072];
    static char keys[ACT_MAX][32], cmds[ACT_MAX][128];
    static int rowOf[ACT_MAX], ok[ACT_MAX];
    int nb = 0;
    char path[MAX_PATH];
    size_t got = 0;
    const char *from = "user.bnd";
    _snprintf_s(path, sizeof path, _TRUNCATE, "%s\\user.bnd", SaveDir());
    FILE *f = NULL;
    int have = 0;
    if (SaveDir()[0] && fopen_s(&f, path, "rb") == 0 && f) { got = fread(bnd, 1, sizeof bnd - 1, f); fclose(f); have = 1; }
    if (!have && g_emSelf) {   // no user.bnd yet: the game's own defaults
        uintptr_t h = EmOpenPath(g_emSelf, "defaults/dark.bnd");
        size_t n = 0; char *t = h ? EmSlurp(g_emSelf, h, &n) : NULL;
        if (t) { got = n < sizeof bnd - 1 ? n : sizeof bnd - 1; memcpy(bnd, t, got); free(t); have = 1; from = "defaults/dark.bnd"; }
    }
    g_actDefGen = g_actGen;   // once per mod list and session: what isn't done is tried at the next start or mod list
    if (!have) { Log("keys: neither user.bnd nor the game's defaults/dark.bnd could be read - default keys tried at the next start"); return 0; }
    bnd[got] = 0;
    for (int i = 0; i < g_acts; i++) {
        ActRow *r = &g_act[i];
        if (!r->def[0]) continue;
        char sk[200], v[8];
        _snprintf_s(sk, sizeof sk, _TRUNCATE, "tfengine.keyOffered.%s", r->name);
        if (EngineSetting(sk, v, sizeof v, NULL)) continue;   // offered before: the player's choice stands
        int cmdBound = 0, keyBound = 0;
        char cmd[128];
        _snprintf_s(cmd, sizeof cmd, _TRUNCATE, "+tfa %s", r->name);
        for (char *l = bnd; *l; ) {   // bind <key> <command> ("command" quoted when it has a space); "oumm bind" lines skipped
            char *e = l; while (*e && *e != '\n') e++;
            char line[400]; size_t ll = (size_t)(e - l) < sizeof line - 1 ? (size_t)(e - l) : sizeof line - 1;
            memcpy(line, l, ll); line[ll] = 0;
            char *s = line; while (*s == ' ' || *s == '\t') s++;
            if (_strnicmp(s, "bind", 4) == 0 && (s[4] == ' ' || s[4] == '\t')) {
                char *k = s + 5; while (*k == ' ' || *k == '\t') k++;
                char *ke = k; while (*ke && *ke != ' ' && *ke != '\t') ke++;
                char *c = ke; while (*c == ' ' || *c == '\t') c++;
                if (*c == '"') c++;
                char *ce = c + strlen(c); while (ce > c && (ce[-1] == '\r' || ce[-1] == ' ' || ce[-1] == '"')) ce--;
                *ce = 0;
                if (!_stricmp(c, cmd)) cmdBound = 1;
                if ((size_t)(ke - k) == strlen(r->def) && !_strnicmp(k, r->def, strlen(r->def))) keyBound = 1;
            }
            l = *e ? e + 1 : e;
        }
        if (cmdBound) { ActOffered(r); continue; }   // the player has a key for it already
        if (keyBound) { Log("keys: %s's default key %s is in use (%s) - left for the player to choose", r->name, r->def, from); ActOffered(r); continue; }
        if (nb < ACT_MAX) {
            strcpy_s(keys[nb], sizeof keys[nb], r->def); strcpy_s(cmds[nb], sizeof cmds[nb], cmd); rowOf[nb] = i; nb++;
            size_t bl = strlen(bnd);   // the next action of this pass mustn't take the same key
            _snprintf_s(bnd + bl, sizeof bnd - bl, _TRUNCATE, "\nbind %s \"%s\"\n", r->def, cmd);
        }
    }
    int bound = 0;
    if (nb) {
        ActBind(keys, cmds, nb, ok);
        for (int i = 0; i < nb; i++) if (ok[i]) { bound++; ActOffered(&g_act[rowOf[i]]); Log("keys: %s gets its default key %s", g_act[rowOf[i]].name, keys[i]); }
        Log("keys: %d of %d default keys bound%s", bound, nb, bound ? ", user.bnd saved" : "");
    }
    _snprintf_s(out, on, _TRUNCATE, "%d", bound);
    return 1;
}
// +tfa / -tfa <mod>.<key> (game thread): TfAction to the player
static void ActPost(const char *arg, int down)
{
    char name[112];
    const char *s = arg ? arg : "";
    while (*s == ' ' || *s == '"') s++;
    size_t n = strlen(s);
    while (n && (s[n - 1] == ' ' || s[n - 1] == '"' || s[n - 1] == '\r' || s[n - 1] == '\n')) n--;
    if (!n || n >= sizeof name) return;
    memcpy(name, s, n); name[n] = 0;
    if (!strchr(name, '.') || !MsKeyOk(strchr(name, '.') + 1)) return;
    void **sm = *(void ***)(g_exe + RVA_SCRIPTMAN_PTR);
    int player = *(int *)(g_exe + RVA_PLAYER_OBJ);
    if (!sm || player <= 0) return;   // not in a mission
    typedef struct { void *v; int type, pad; } MultiParm;   // cMultiParm: 1 int, 2 float, 3 string, 4 vector, 5 object
    typedef long (*PostFn)(void *, int, int, const char *, MultiParm *, MultiParm *, MultiParm *, unsigned);
    void *alloc = g_exe + RVA_GAME_ALLOC;
    char *str = NULL;
    long r = -1;
    __try {
        str = (char *)((void *(*)(void *, size_t))(*(void ***)alloc)[0x18 / 8])(alloc, n + 1);
        if (str) {
            memcpy(str, name, n + 1);
            MultiParm d1 = { str, 3, 0 }, d2 = { (void *)(INT_PTR)down, 1, 0 }, d3 = { NULL, 1, 0 };
            r = ((PostFn)(*(void ***)sm)[0xD8 / 8])(sm, 0, player, "TfAction", &d1, &d2, &d3, 8);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { r = -2; }
    if (str) __try { ((void (*)(void *, void *))(*(void ***)alloc)[0x28 / 8])(alloc, str); } __except (EXCEPTION_EXECUTE_HANDLER) { }
    if (r == -2) Log("ERROR keys: posting TfAction %s faulted", name);
    else if (!InterlockedExchange(&g_actPosted, 1) || g_verbose) Log("keys: TfAction %s %s to the player (%d)", name, down ? "pressed" : "released", player);
}
static void ActDown(const char *arg) { ActPost(arg, 1); }
static void ActUp(const char *arg) { ActPost(arg, 0); }
static DarkCmd g_actCmds[2] = {
    { "+tfa", 5, 0, (void *)ActDown, "Taffer's Engine: a mod's action key pressed (+tfa <mod>.<key>)", 0xFFFFFFFFull },
    { "-tfa", 5, 0, (void *)ActUp, "Taffer's Engine: a mod's action key released (-tfa <mod>.<key>)", 0xFFFFFFFFull },
};
static void ActStart(void)   // game thread: the menus' first file (the Dark console exists)
{
    if (!(g_tfeFeat & FEAT_KEYS_ADDRS)) return;
    int r = CoreAddDarkCmds(g_actCmds, 2);
    if (r < 0 && r != -2) { Log("ERROR keys: the commands +tfa / -tfa couldn't be added - mods' keys off"); return; }
    InterlockedOr(&g_tfeFeat, FEAT_KEYS);
    Log("keys: commands +tfa / -tfa in (set %d)", r);
}
static void InstallModKeys(void)   // DllMain: the addresses
{
    if (!RVA_SCRIPTMAN_PTR || !RVA_PLAYER_OBJ || !RVA_GAME_ALLOC || !RVA_BINDSVC_PTR || !RVA_FN_SAVECONFIG || !RVA_CMD_SETS || !RVA_CMD_TABLE || !RVA_CMD_COUNTS) { Log("keys: the game's code isn't where expected - mods' keys off"); return; }
    if (!(g_tfeFeat & FEAT_EXT)) { Log("keys: the menu files' route isn't in - mods' keys off"); return; }
    InterlockedOr(&g_tfeFeat, FEAT_KEYS_ADDRS);
}

// --- The Lua bridge (v56) --------------------------------------------------------------------------------------------------
// The menus' Lua (one lua_State for every page, RVA_LUA_STATE_PTR; Lua 5.4, linked in, its C API inlined into the game)
// gets one global function from the engine, tfe_call(name, ...): text in, text out (numbers and booleans arrive as text, nil
// as NULL; nil comes back when there is no answer). "engine.*" is the engine's own (version, state, set); "<plugin>.<name>"
// is a plugin's (api->LuaFunction). The function is a light C function (a TValue {pointer, tag 0x16}, as the game's own
// registrar 0x1D9200 pushes its handlers) set into the globals table with the game's auxsetstr (RVA_LUA_SETSTR) - the
// globals table being registry.array[1] (G+0x40, lua_getglobal's getGtable). Arguments are read off the stack (L+0x10 top,
// L+0x20 ci, ci->func first; 16-byte values: 8 the value, +8 the tag: 0x03 integer, 0x13 float, 0x44/0x54 short/long
// string (TString: +0x0B short length, +0x10 long length, +0x18 the text), 0x01/0x11 false/true); the answer is pushed as
// a TString from luaS_new (RVA_LUA_STRNEW). Registered at the menus' first file and again whenever the state pointer changes.
typedef void (*LuaSetStrFn)(void *L, const void *t, const char *k);
typedef void *(*LuaStrNewFn)(void *L, const char *s);
typedef int (*LuaCheckStackFn)(void *L, int n);
#define LUA_TOP(L) (*(unsigned char **)((unsigned char *)(L) + 0x10))
#define LUA_GSTATE(L) (*(unsigned char **)((unsigned char *)(L) + 0x18))
#define LUA_CI(L) (*(unsigned char **)((unsigned char *)(L) + 0x20))
static volatile long g_luaWarned;
#define LUA_FNS 128
static struct { TfePlugin *p; char name[64]; TfeLuaFn fn; void *user; } g_luaFn[LUA_FNS];
static int g_luaFns;
static SRWLOCK g_luaLock = SRWLOCK_INIT;

static const unsigned char *LuaGlobals(void *L)   // &globals (a TValue), checked against the layout above; NULL when not as expected
{
    const unsigned char *g = LUA_GSTATE(L);
    if (!g || g[0x40 + 8] != 0x45) return NULL;                       // l_registry: a table
    const unsigned char *reg = *(const unsigned char *const *)(g + 0x40);
    if (!reg || *(const unsigned *)(reg + 0x0C) < 2) return NULL;    // its array has LUA_RIDX_GLOBALS (2)
    const unsigned char *arr = *(const unsigned char *const *)(reg + 0x10);
    if (!arr || arr[0x10 + 8] != 0x45) return NULL;                   // array[1]: the globals table
    return arr + 0x10;
}
// v67: shop.rows <list>: the Lua source of one of the shop's lists ("starting", "cart", "wares"; or 0, 1, 2), each row
// { objid, item (what it stands for: a stand-in's item, an archetype id, else objid), name, price, count, family, tags }.
// nil when the lists aren't wrapped or the list doesn't exist.
static int ShopRowsText(const char *which, char *out, size_t on)
{
    int kind = (!_stricmp(which, "starting") || !strcmp(which, "0")) ? 0 : (!_stricmp(which, "cart") || !strcmp(which, "1")) ? 1
             : (!_stricmp(which, "wares") || !strcmp(which, "2")) ? 2 : -1;
    if (kind < 0 || !g_ssOrig) return 0;
    void **svc = *(void ***)(g_exe + RVA_OBJSRV_PTR);
    unsigned char **v = (unsigned char **)(g_exe + RVA_LOADOUT_LISTS + kind * 0x18);
    unsigned char *begin = v[0], *end = v[1];
    MsOut o = { out, 0, on > 16 ? on - 16 : 0, 0 };
    MsPut(&o, "return {");
    if (svc && begin && end > begin && (size_t)(end - begin) % SS_ROW == 0) {
        SdLoad(); SsStandIns(svc); SsFamilies(svc);
        int n = (int)((end - begin) / SS_ROW);
        for (int r = 0; r < n && !o.over; r++) {
            const unsigned char *row = begin + (size_t)r * SS_ROW;
            size_t len; const char *nm = SsName(row, &len);
            int obj = *(const int *)(row + 0x48), item = SsItemOf(svc, obj);
            char name[200], tags[256], num[160];
            _snprintf_s(name, sizeof name, _TRUNCATE, "%.*s", (int)len, nm);
            size_t tlen; const char *tg = SsName(row + 0x20, &tlen);   // +0x28: the second string, laid out as the name
            _snprintf_s(tags, sizeof tags, _TRUNCATE, "%.*s", g_emShopPage ? (int)tlen : 0, tg);
            _snprintf_s(num, sizeof num, _TRUNCATE, "%s\n { objid = %d, item = %d, price = %d, count = %d, name = ", r ? "," : "", obj, item, *(const int *)(row + 0x4C), *(const int *)(row + 0x50));
            MsPut(&o, num); MsPutQ(&o, name);
            MsPut(&o, ", family = "); MsPutQ(&o, obj ? g_sdFam[SsFamilyOf(svc, item)].name : "");
            MsPut(&o, ", tags = "); MsPutQ(&o, tags); MsPut(&o, " }");
        }
    }
    o.cap = on;
    MsPut(&o, " }\n");
    return !o.over;
}
// the engine's and plugins' answers (no Lua here: a fault is caught without touching Lua's own error handling)
// --- Menu tabs and menu entries (v74, Taffer's Engine 1.9.0) --------------------------------------------------------------
// The pause menu's two tabs (Objectives, Map) and the Options page's four are painted into their frame art, so a mod
// couldn't add one without repainting every page's picture; the game's menus' buttons are written into their pages. Now
// mods list them (docs/menu-mods.md, "Menu tabs" and "Menu entries"):
//   tfengine/tabs.json:
//   { "tabs": [ { "menu": "pause", "key": "stats", "label": "Statistics", "page": "mymod_stats.rml", "frame": "objectives",
//                 "after": "map", "when": "@self.statsTab" } ] }
//   tfengine/menu_entries.json:
//   { "entries": [ { "menu": "main", "key": "coop", "label": "Co-op", "page": "coop.rml", "after": "loadGame" },
//                  { "menu": "pause", "key": "notes", "label": "Notes", "lua": "mymod_notes()", "when": "@self.notes" },
//                  { "menu": "main", "hide": "intro" } ] }
// and a plugin declares the same lists in one text, api->MenuDeclare (interface 4): { "tabs": [ ... ], "entries": [ ... ] }.
// - A tab's "menu" is "pause" (pages on tpl_sim.rml) or "options" (pages on tpl_options.rml); one for a menu this engine
//   doesn't know is kept and ignored. Its page has to be one of the mod's menu/ files (a plugin's: its own mod's, or any
//   enabled mod's), built on that menu's template.
// - An entry's "menu" is "main", "extras" or "pause". One action each: "page" (pushed), "dialog" (opened), "lua" (run as
//   the button's onclick), or "hide" (one of the game's buttons of that menu taken away, by its name).
// - The engine reads every enabled mod's files through the menu route (again when the mod list changes or a plugin
//   declares). tfe_call("tabs.list") and tfe_call("entries.list") give them as Lua source in mod-list order, the plugins'
//   after; the order ("after") and "when" are worked out by the menus' Lua (lua/tfe_ui.lua), which reads the settings.
//   The owner of a row is the mod's kpf name (or Workshop id), or the plugin's name: "when" reads that owner's settings.
// - tfengine.kpf's template extensions (ext/tpl_sim.lua, ext/tpl_options.lua) cover the painted plates with a tab bar cut
//   from the game's own frame art when a mod's tab is to show, and its page extensions (ext/main.lua, ext/main_extras.lua)
//   and tpl_sim put the entries in as the game's own buttons.
#define TAB_MAX 24
typedef struct { char menu[24], owner[72], key[52], label[100], page[100], frame[16], after[124], when[124]; } TabRow;
static TabRow g_tab[TAB_MAX];
static int g_tabs;
#define ENT_MAX 48
typedef struct { char menu[24], owner[72], key[56], label[100], act[8], target[204], after[124], when[124], place[8]; } EntRow;   // place: "first" (page 1 if it can) or ""
static EntRow g_ent[ENT_MAX];
static int g_ents;
static int g_menuGen = -3;
static volatile LONG g_menuDirty;   // a plugin declared: read again
static SRWLOCK g_menuLock = SRWLOCK_INIT;   // g_menuDecl (a plugin may declare from any thread; the tables are the menus')
static struct { TfePlugin *p; char *json; } g_menuDecl[PLUGIN_MAX];
static int g_menuDecls;
static int TabPageOk(const char *p)   // a page directly under menu/: letters, digits, _ and -, then .rml; not a template
{
    size_t n = strlen(p);
    if (n < 5 || n > 96 || _stricmp(p + n - 4, ".rml") != 0 || _strnicmp(p, "tpl_", 4) == 0) return 0;
    for (size_t i = 0; i + 4 < n; i++) if (!isalnum((unsigned char)p[i]) && p[i] != '_' && p[i] != '-') return 0;
    return 1;
}
static int EntPageOk(const char *p)   // a menu page or dialog: letters, digits, _ - . and /, ending .rml; no quotes
{
    size_t n = strlen(p);
    if (n < 5 || n > 120 || _stricmp(p + n - 4, ".rml") != 0 || p[0] == '/' || strstr(p, "..")) return 0;
    for (size_t i = 0; i < n; i++) if (!isalnum((unsigned char)p[i]) && !strchr("_-./", p[i])) return 0;
    return 1;
}
// menu/<page> is in mod m; for a plugin (m -1) in its own mod (of its name) or else any enabled mod
static int MenuPageThere(void *self, const char *owner, int m, const char *page)
{
    if (m < 0) {
        int om = EmModFind(owner, strlen(owner));
        if (om >= 0 && MenuPageThere(self, owner, om, page)) return 1;
        for (int i = 0; i < g_emMods; i++) if (i != om && MenuPageThere(self, owner, i, page)) return 1;
        return 0;
    }
    char rel[128];
    _snprintf_s(rel, sizeof rel, _TRUNCATE, "menu/%s", page);
    uintptr_t h = EmModOpen(self, m, rel);
    if (!h) return 0;
    EmCloseWrap(self, (void *)h);
    return 1;
}
// (review) the first of keys that a row has but not as text ("menu": 5 would otherwise count as no "menu"), NULL: none
static const char *MenuNotText(JVal *a, const char *const *keys)
{
    for (; *keys; keys++) { JVal *v = JGet(a, *keys); if (v && v->type != 's') return *keys; }
    return NULL;
}
static const char *const TAB_KEYS[] = { "menu", "key", "label", "page", "frame", "after", "when", NULL };
static const char *const ENT_KEYS[] = { "menu", "key", "label", "after", "when", "page", "dialog", "lua", "hide", "place", NULL };
static void MenuTabRows(void *self, const char *owner, int m, JVal *list, const char *file, int *dropped)
{
    int row = 0;
    for (JVal *a = list->kid; a; a = a->next, row++) {
        const char *key = a->type == 'o' ? JStrOf(a, "key") : NULL, *label = a->type == 'o' ? JStrOf(a, "label") : NULL;
        const char *page = a->type == 'o' ? JStrOf(a, "page") : NULL, *frame = a->type == 'o' ? JStrOf(a, "frame") : NULL;
        const char *after = a->type == 'o' ? JStrOf(a, "after") : NULL, *when = a->type == 'o' ? JStrOf(a, "when") : NULL;
        const char *menu = a->type == 'o' ? JStrOf(a, "menu") : NULL;
        const char *nt = a->type == 'o' ? MenuNotText(a, TAB_KEYS) : NULL;
        if (nt) { Log("ERROR tabs: %s's %s: tab %d: \"%s\" is text in quotes - left out", owner, file, row + 1, nt); continue; }
        if (menu && !MsKeyOk(menu)) { Log("ERROR tabs: %s's %s: tab %d: \"menu\" is a name such as \"pause\" or \"options\" - left out", owner, file, row + 1); continue; }
        if (!key || !MsKeyOk(key)) { Log("ERROR tabs: %s's %s: tab %d needs a \"key\" (letters, digits, _ - ., at most 48) - left out", owner, file, row + 1); continue; }
        if (!page || !TabPageOk(page)) { Log("ERROR tabs: %s.%s: \"page\" must be a page directly under menu/, such as \"%s_%s.rml\" - left out", owner, key, owner, key); continue; }
        if (!MenuPageThere(self, owner, m, page)) { Log("ERROR tabs: %s.%s: menu/%s isn't in %s - left out", owner, key, page, m >= 0 ? owner : "an enabled mod"); continue; }
        int dup = 0;
        for (int i = 0; i < g_tabs && !dup; i++) dup = !_stricmp(g_tab[i].owner, owner) && !_stricmp(g_tab[i].key, key) && !_stricmp(g_tab[i].menu, menu ? menu : "pause");
        if (dup) { Log("ERROR tabs: %s.%s is listed twice - the second left out", owner, key); continue; }
        if (frame && _stricmp(frame, "objectives") && _stricmp(frame, "map")) { Log("ERROR tabs: %s.%s: \"frame\" is \"objectives\" or \"map\" - objectives used", owner, key); frame = NULL; }
        if (label && !MsTextOk(label, 96)) { Log("ERROR tabs: %s.%s: \"label\" is one line of at most 96 characters - the key used", owner, key); label = NULL; }
        if (after && !MsTextOk(after, 120)) after = NULL;
        if (when && !MsTextOk(when, 120)) { Log("ERROR tabs: %s.%s: \"when\" isn't readable - always shown", owner, key); when = NULL; }
        if (g_tabs >= TAB_MAX) { (*dropped)++; continue; }
        TabRow *r = &g_tab[g_tabs++];
        strncpy_s(r->menu, sizeof r->menu, menu ? menu : "pause", _TRUNCATE);
        for (char *c = r->menu; *c; c++) *c = (char)tolower((unsigned char)*c);
        strncpy_s(r->owner, sizeof r->owner, owner, _TRUNCATE);
        strcpy_s(r->key, sizeof r->key, key);
        strncpy_s(r->label, sizeof r->label, label ? label : key, _TRUNCATE);
        strcpy_s(r->page, sizeof r->page, page);
        strcpy_s(r->frame, sizeof r->frame, frame ? frame : "objectives");
        for (char *c = r->frame; *c; c++) *c = (char)tolower((unsigned char)*c);
        strcpy_s(r->after, sizeof r->after, after ? after : "");
        strcpy_s(r->when, sizeof r->when, when ? when : "");
    }
}
static void MenuEntRows(const char *owner, JVal *list, const char *file, int *dropped)
{
    int row = 0;
    for (JVal *a = list->kid; a; a = a->next, row++) {
        const char *menu = a->type == 'o' ? JStrOf(a, "menu") : NULL, *key = a->type == 'o' ? JStrOf(a, "key") : NULL;
        const char *label = a->type == 'o' ? JStrOf(a, "label") : NULL, *after = a->type == 'o' ? JStrOf(a, "after") : NULL;
        const char *when = a->type == 'o' ? JStrOf(a, "when") : NULL;
        const char *page = a->type == 'o' ? JStrOf(a, "page") : NULL, *dialog = a->type == 'o' ? JStrOf(a, "dialog") : NULL;
        const char *lua = a->type == 'o' ? JStrOf(a, "lua") : NULL, *hide = a->type == 'o' ? JStrOf(a, "hide") : NULL;
        const char *place = a->type == 'o' ? JStrOf(a, "place") : NULL;
        const char *nt = a->type == 'o' ? MenuNotText(a, ENT_KEYS) : NULL;
        if (nt) { Log("ERROR entries: %s's %s: entry %d: \"%s\" is text in quotes - left out", owner, file, row + 1, nt); continue; }
        char hkey[56];
        if (hide && MsKeyOk(hide) && !key) { _snprintf_s(hkey, sizeof hkey, _TRUNCATE, "hide-%s", hide); key = hkey; }   // a hide needs no key
        if (!menu || !MsKeyOk(menu) || !key || !MsKeyOk(key)) { Log("ERROR entries: %s's %s: entry %d needs a \"menu\" (main, extras, pause) and a \"key\" - left out", owner, file, row + 1); continue; }
        int acts = (page != NULL) + (dialog != NULL) + (lua != NULL) + (hide != NULL);
        if (acts != 1) { Log("ERROR entries: %s.%s: one of \"page\", \"dialog\", \"lua\" or \"hide\" - left out", owner, key); continue; }
        if ((page && !EntPageOk(page)) || (dialog && !EntPageOk(dialog))) { Log("ERROR entries: %s.%s: \"%s\" isn't a menu page such as \"mymod_page.rml\" - left out", owner, key, page ? page : dialog); continue; }
        if (lua && !MsTextOk(lua, 200)) { Log("ERROR entries: %s.%s: \"lua\" is one line of at most 200 characters - left out", owner, key); continue; }
        if (hide && !MsKeyOk(hide)) { Log("ERROR entries: %s.%s: \"hide\" names one of the game's buttons, such as \"intro\" - left out", owner, key); continue; }
        if (!hide && (!label || !MsTextOk(label, 96))) { Log("ERROR entries: %s.%s: \"label\" is one line of at most 96 characters - the key used", owner, key); label = NULL; }
        if (after && !MsTextOk(after, 120)) after = NULL;
        if (when && !MsTextOk(when, 120)) { Log("ERROR entries: %s.%s: \"when\" isn't readable - always used", owner, key); when = NULL; }
        if (place && _stricmp(place, "first")) { Log("ERROR entries: %s.%s: \"place\" is \"first\" or left out - ignored", owner, key); place = NULL; }
        int dup = 0;
        for (int i = 0; i < g_ents && !dup; i++) dup = !_stricmp(g_ent[i].owner, owner) && !_stricmp(g_ent[i].key, key) && !_stricmp(g_ent[i].menu, menu);
        if (dup) { Log("ERROR entries: %s.%s is listed twice for %s - the second left out", owner, key, menu); continue; }
        if (g_ents >= ENT_MAX) { (*dropped)++; continue; }
        EntRow *r = &g_ent[g_ents++];
        strncpy_s(r->menu, sizeof r->menu, menu, _TRUNCATE);
        for (char *c = r->menu; *c; c++) *c = (char)tolower((unsigned char)*c);
        strncpy_s(r->owner, sizeof r->owner, owner, _TRUNCATE);
        strcpy_s(r->key, sizeof r->key, key);
        strncpy_s(r->label, sizeof r->label, hide ? "" : label ? label : key, _TRUNCATE);
        strcpy_s(r->act, sizeof r->act, page ? "page" : dialog ? "dialog" : lua ? "lua" : "hide");
        strncpy_s(r->target, sizeof r->target, page ? page : dialog ? dialog : lua ? lua : hide, _TRUNCATE);
        strcpy_s(r->after, sizeof r->after, after ? after : "");
        strcpy_s(r->when, sizeof r->when, when ? when : "");
        strcpy_s(r->place, sizeof r->place, place ? "first" : "");
    }
}
// one text's lists (want: 1 "tabs", 2 "entries"; need: those it must have, a mod's file its own list)
static int MenuParse(void *self, const char *owner, int m, const char *t, size_t n, const char *file, int want, int need, int *dt, int *de)
{
    JP j; memset(&j, 0, sizeof j);
    j.p = t; j.end = t + n; j.line = 1; j.cap = JP_ARENA(n); j.arena = (char *)malloc(j.cap);
    if (!j.arena) return 0;
    JVal *root = JParse(&j, 0);
    if (root && !j.err) { JWs(&j); if (j.p < j.end) j.err = "text after the end"; }
    if (!j.err && (!root || root->type != 'o')) j.err = "not an object { ... }";
    JVal *tl = !j.err && (want & 1) ? JGet(root, "tabs") : NULL, *el = !j.err && (want & 2) ? JGet(root, "entries") : NULL;
    if (!j.err && ((tl && tl->type != 'a') || (el && el->type != 'a'))) j.err = "\"tabs\" and \"entries\" are lists [ ... ]";
    if (!j.err && (((need & 1) && !tl) || ((need & 2) && !el))) j.err = (want & 1) && !(want & 2) ? "no \"tabs\" list" : (want & 2) && !(want & 1) ? "no \"entries\" list" : "no \"tabs\" or \"entries\" list";
    int ok = !j.err;
    if (!ok) Log("ERROR menus: %s's %s: %s (line %d) - left out", owner, file, j.err, j.line);
    else {
        if (tl) MenuTabRows(self, owner, m, tl, file, dt);
        if (el) MenuEntRows(owner, el, file, de);
    }
    free(j.arena);
    return ok;
}
static void MenuLoad(void)   // game thread, the menus (the mods' files through the menu route)
{
    void *self = g_emSelf;
    if (!self || !g_emCloseNext) return;
    EmModsRefresh();
    int dirty = (int)InterlockedExchange(&g_menuDirty, 0);
    if ((int)g_emGen == g_menuGen && !dirty) return;
    g_menuGen = (int)g_emGen;
    g_tabs = g_ents = 0;
    int files = 0, dt = 0, de = 0;
    static const char *const FILE_OF[2] = { "tfengine/tabs.json", "tfengine/menu_entries.json" };
    for (int m = 0; m < g_emMods; m++) {
        for (int f = 0; f < 2; f++) {
            uintptr_t h = EmModOpen(self, m, FILE_OF[f]);
            size_t n = 0; char *t = h ? EmSlurp(self, h, &n) : NULL;
            if (!t) continue;
            files += MenuParse(self, g_emMod[m], m, t, n, FILE_OF[f], f + 1, f + 1, &dt, &de);
            free(t);
        }
    }
    // the plugins' declarations, after the mods' (copied out: a plugin may declare again meanwhile)
    char *copy[PLUGIN_MAX]; char owner[PLUGIN_MAX][64]; int nc = 0;
    AcquireSRWLockShared(&g_menuLock);
    for (int i = 0; i < g_menuDecls; i++) {
        if (!g_menuDecl[i].json || (copy[nc] = _strdup(g_menuDecl[i].json)) == NULL) continue;
        strcpy_s(owner[nc], sizeof owner[nc], g_menuDecl[i].p->name);
        nc++;
    }
    ReleaseSRWLockShared(&g_menuLock);
    for (int i = 0; i < nc; i++) {
        files += MenuParse(self, owner[i], -1, copy[i], strlen(copy[i]), "MenuDeclare", 3, 0, &dt, &de);
        free(copy[i]);
    }
    if (dt) Log("ERROR tabs: more than %d menu tabs - %d left out", TAB_MAX, dt);
    if (de) Log("ERROR entries: more than %d menu entries - %d left out", ENT_MAX, de);
    if (files || g_tabs || g_ents) Log("menus: %d menu tabs and %d menu entries from %d files and declarations", g_tabs, g_ents, files);
}
// api->MenuDeclare (tfe_plugins.c; t_plugin is p): the text kept, read into the tables by the next MenuLoad. Checked
// here so the plugin's log says at once what is wrong with it.
static int MenuDeclarePlugin(TfePlugin *p, const char *json)
{
    size_t n = strnlen(json, 65537);
    if (n > 65536) { Log("ERROR menus: the declaration is longer than 64 KB - not read"); return 0; }
    JP j; memset(&j, 0, sizeof j);
    j.p = json; j.end = json + n; j.line = 1; j.cap = JP_ARENA(n); j.arena = (char *)malloc(j.cap);
    if (!j.arena) return 0;
    JVal *root = JParse(&j, 0);
    if (root && !j.err) { JWs(&j); if (j.p < j.end) j.err = "text after the end"; }
    JVal *tl = root && !j.err ? JGet(root, "tabs") : NULL, *el = root && !j.err ? JGet(root, "entries") : NULL;
    // (review) neither list ({}) clears the plugin's; one that isn't a list is refused (the old declaration kept)
    int ok = root && !j.err && root->type == 'o' && (!tl || tl->type == 'a') && (!el || el->type == 'a');
    if (!ok) Log("ERROR menus: %s (line %d) - not read, the plugin's lists as they were", j.err ? j.err : !root || root->type != 'o' ? "not an object { ... }" : "\"tabs\" and \"entries\" are lists [ ... ]", j.line);
    free(j.arena);
    char *copy = ok ? _strdup(json) : NULL;
    if (!copy) return 0;
    char *old = NULL;
    AcquireSRWLockExclusive(&g_menuLock);
    int i = 0;
    for (; i < g_menuDecls; i++) if (g_menuDecl[i].p == p) break;
    if (i < PLUGIN_MAX) {
        old = i < g_menuDecls ? g_menuDecl[i].json : NULL;
        g_menuDecl[i].p = p; g_menuDecl[i].json = copy;
        if (i == g_menuDecls) g_menuDecls++;
        copy = NULL;
    }
    ReleaseSRWLockExclusive(&g_menuLock);
    free(old);
    if (copy) { free(copy); return 0; }
    InterlockedExchange(&g_menuDirty, 1);
    return 1;
}
static int TabListText(char *out, size_t on)   // tfe_call("tabs.list"): "return { { menu = ..., mod = ..., key = ..., ... }, ... }"
{
    MenuLoad();
    int k = _snprintf_s(out, on, _TRUNCATE, "return {\n");
    if (k < 0) return 0;
    size_t o = (size_t)k;
    for (int i = 0; i < g_tabs; i++) {
        const TabRow *r = &g_tab[i];
        char nq[60], mq[160], kq[120], lq[220], pq[220], fq[40], aq[260], wq[260];
        TsLuaStr(nq, sizeof nq, r->menu); TsLuaStr(mq, sizeof mq, r->owner); TsLuaStr(kq, sizeof kq, r->key); TsLuaStr(lq, sizeof lq, r->label);
        TsLuaStr(pq, sizeof pq, r->page); TsLuaStr(fq, sizeof fq, r->frame); TsLuaStr(aq, sizeof aq, r->after); TsLuaStr(wq, sizeof wq, r->when);
        k = _snprintf_s(out + o, on - o, _TRUNCATE, "  { menu = %s, mod = %s, key = %s, label = %s, page = %s, frame = %s, after = %s, when = %s },\n", nq, mq, kq, lq, pq, fq, aq, wq);
        if (k < 0) { out[o] = 0; break; }   // no room: the tabs so far
        o += (size_t)k;
    }
    k = _snprintf_s(out + o, on - o, _TRUNCATE, "}\n");
    return k >= 0;
}
static int EntListText(char *out, size_t on)   // tfe_call("entries.list"): "return { { menu = ..., mod = ..., ... }, ... }"
{
    MenuLoad();
    int k = _snprintf_s(out, on, _TRUNCATE, "return {\n");
    if (k < 0) return 0;
    size_t o = (size_t)k;
    for (int i = 0; i < g_ents; i++) {
        const EntRow *r = &g_ent[i];
        char nq[60], mq[160], kq[130], lq[220], aq[24], tq[440], fq[260], wq[260], pq[20];
        TsLuaStr(nq, sizeof nq, r->menu); TsLuaStr(mq, sizeof mq, r->owner); TsLuaStr(kq, sizeof kq, r->key); TsLuaStr(lq, sizeof lq, r->label);
        TsLuaStr(aq, sizeof aq, r->act); TsLuaStr(tq, sizeof tq, r->target); TsLuaStr(fq, sizeof fq, r->after); TsLuaStr(wq, sizeof wq, r->when);
        TsLuaStr(pq, sizeof pq, r->place);
        k = _snprintf_s(out + o, on - o, _TRUNCATE, "  { menu = %s, mod = %s, key = %s, label = %s, act = %s, target = %s, after = %s, when = %s, place = %s },\n", nq, mq, kq, lq, aq, tq, fq, wq, pq);
        if (k < 0) { out[o] = 0; break; }
        o += (size_t)k;
    }
    k = _snprintf_s(out + o, on - o, _TRUNCATE, "}\n");
    return k >= 0;
}
static void InstallMenuTabs(void)   // DllMain: needs the menu route (the templates served through it, the mods' files read)
{
    if (!(g_tfeFeat & FEAT_MENU) || !g_emCloseNext) { Log("tabs: the menu route is off - mods' menu tabs and menu entries off"); return; }
    InterlockedOr(&g_tfeFeat, FEAT_TABS);
    Log("tabs: mods' menu tabs (tfengine/tabs.json) and menu entries (tfengine/menu_entries.json) on");
}
// --- Mods' translated text (v74, Taffer's Engine 1.9.0) -----------------------------------------------------------------
// The game reads every .txt in localization/ (kexTranslationEx::ReloadLanguages) and adds files of one [!meta] id together
// (the first file's provider Load, then Add), but only the files the file system lists there: a mod's kpf is under
// mods/<mod>/, so its files are never among them (and at start-up the mods aren't even mounted yet: kexengine.log has
// base.kpf at 0.1 s, the mods at 1.5 s). So the engine hands the game's one-file loader each enabled mod's
// localization/<language>.txt itself (docs/menu-mods.md section 9): once at the menus' first file, and again after each
// time the game reads its languages again (ReloadLanguages wrapped: the menus reloading all their documents, a language
// changed). The bottom of the mod list first, so the one listed first is added last.
static const char *const LANG_FILES[] = { "english", "french", "german", "italian", "spanish", "portuguese", "japanese", "chinese_hans", "chinese_hant" };
typedef void *(*LangGetFn)(void);
typedef void (*LangReloadFn)(void *);
typedef char (*LangFileFn)(void *, const void *, size_t);
static LangReloadFn volatile g_langNext;
static int g_langFiles = -1;   // files added the last time (-1: not yet)
static void LangAddMods(void *tr)   // game thread
{
    void *self = g_emSelf;
    if (!self || !g_emCloseNext || !tr) return;
    EmModsRefresh();
    int n = 0, bad = 0;
    char who[400] = "";
    for (int m = g_emMods - 1; m >= 0; m--) {
        int mine = 0;
        for (int l = 0; l < (int)(sizeof LANG_FILES / sizeof LANG_FILES[0]); l++) {
            char rel[64];
            _snprintf_s(rel, sizeof rel, _TRUNCATE, "localization/%s.txt", LANG_FILES[l]);
            uintptr_t h = EmModOpen(self, m, rel);
            size_t len = 0; char *t = h ? EmSlurp(self, h, &len) : NULL;
            if (!t) continue;
            char ok = 0;
            __try { ok = ((LangFileFn)(g_exe + RVA_FN_LANG_FILE))(tr, t, len); } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 0; }
            free(t);
            if (ok) { n++; mine++; }
            else { bad++; Log("ERROR languages: %s's %s couldn't be read (it needs [!meta] and id = \"<language>\" first)", g_emMod[m], rel); }
        }
        if (mine) { char one[100]; _snprintf_s(one, sizeof one, _TRUNCATE, "%s%s (%d)", who[0] ? ", " : "", g_emMod[m], mine); strncat_s(who, sizeof who, one, _TRUNCATE); }
    }
    if (n != g_langFiles || bad) Log("languages: %d of the mods' localization files added%s%s", n, n ? ": " : "", who);
    g_langFiles = n;
}
static void LangReloadWrap(void *tr)   // the game reads its languages again: then the mods' files, as at the start
{
    g_langNext(tr);
    LangAddMods(tr);
    InterlockedIncrement(&g_langSeq);   // v77: the page event "language"
}
static void LangStart(void)   // the menus' first file: the mods are mounted, the menu route is up
{
    if (!(g_tfeFeat & FEAT_LANG)) return;
    void *tr = NULL;
    __try { tr = ((LangGetFn)(g_exe + RVA_FN_LANG_GET))(); } __except (EXCEPTION_EXECUTE_HANDLER) { tr = NULL; }
    LangAddMods(tr);
}
static void InstallLang(void)   // DllMain
{
    if (!RVA_FN_LANG_GET || !RVA_FN_LANG_RELOAD || !RVA_FN_LANG_FILE || !(g_tfeFeat & FEAT_MENU) || !g_emCloseNext) {
        Log("languages: the game's code isn't where expected (or the menu route is off) - mods' localization files aren't read");
        return;
    }
    if (!HookWrap(g_exe + RVA_FN_LANG_RELOAD, (const unsigned char *)"\x48\x89\x5C\x24\x18\x55\x56\x57", 8, (void *)LangReloadWrap, (void *volatile *)&g_langNext, "languages (ReloadLanguages)")) return;
    InterlockedOr(&g_tfeFeat, FEAT_LANG);
    Log("languages: mods' localization files (localization/<language>.txt) on");
}
// --- v75 (1.10.0): "ready" for page extensions ---------------------------------------------------------------------------
// A page's data-bound content (data-for rows: the objectives, the shop's lists ...) is made by Rml::Context::Update, after
// the page's onload / onshow, and made again whenever the game changes the data (the briefing's objectives once the
// mission's values are in). tfe_ext.on("ready", fn) runs fn after that: on each load / show of a page that has "ready"
// handlers, the helper listens on its document for the custom event "tfe_ready" and asks for it (tfe_call("engine.ready"));
// this wrap of Context::Update sends it to every open document of a context after its first update that began after an ask
// (an ask made during an update waits for the next, whose data pass covers a page opened inside the first), and after
// every update of it in which a data view changed (Rml::DataViews::Update said so) - any data model's, not only the
// page's. The type is the one the listener made (Rml adds custom types by name); before any listener there's none and
// nothing is sent.
typedef unsigned char (*RmlUpdateFn)(void *ctx);
typedef unsigned char (*RmlViewsFn)(void *views, void *model, void *dirty);
typedef unsigned char (*RmlDispatchFn)(void *target, unsigned short id, const void *type, const void *params,
                                       unsigned char interruptible, unsigned char bubbles, int phase);
static RmlUpdateFn volatile g_rmlUpdNext;
static RmlViewsFn volatile g_rmlViewsNext;
static int g_readyOn, g_readyErr, g_readyLogged;
// (review) Several Rml contexts can update in one frame, and a "ready" handler can open or close a page, which may run an
// update inside the send. So: an ask is a number (g_askSeq) and each context sends once for each new one, as does a data
// pass outside any update (Rml's LoadDocument updates a new page's views: g_loadSeq); a view changed during an update
// counts for that update's own context; nested updates (inside another update or inside a send) never send, their
// changes wait for the context's next outer update; a page closed during a send isn't sent to.
static volatile LONG g_askSeq, g_loadSeq;
static int g_updDepth, g_sendDepth, g_viewsFlag;   // game thread only
typedef struct { void *ctx; LONG ask, load, set, lang; int pending, run, warned; } ReadyCtx;
static ReadyCtx g_readyCtx[8];
static ReadyCtx *ReadySlot(void *ctx)
{
    for (int i = 0; i < 8; i++) if (g_readyCtx[i].ctx == ctx) return &g_readyCtx[i];
    for (int i = 0; i < 8; i++) if (!g_readyCtx[i].ctx) {   // (review) a new context hears only the changes after it
        g_readyCtx[i].ctx = ctx; g_readyCtx[i].set = g_setSeq; g_readyCtx[i].lang = g_langSeq;
        return &g_readyCtx[i];
    }
    return NULL;   // more contexts than that: none of the game's (logged once by the caller)
}

// the "tfe_ready" spec: its id, flags and type (a copy: inline, short), 0 when Rml has no such type yet
static int ReadySpec(const char *name, unsigned short *id, unsigned long long str[4], unsigned char *intr, unsigned char *bub, int *phase)
{
    size_t want = strlen(name);   // short names only (inline in the std::string: under 16)
    unsigned char **vec = *(unsigned char ***)(g_exe + RVA_RML_EVSPECS);   // std::vector<EventSpecification>*
    if (!vec || !vec[0]) return 0;
    for (unsigned char *sp = vec[0]; sp + 0x30 <= vec[1]; sp += 0x30) {
        size_t len = *(size_t *)(sp + 0x18), cap = *(size_t *)(sp + 0x20);
        const char *t = cap > 15 ? *(const char **)(sp + 8) : (const char *)(sp + 8);
        if (len != want || cap > 15 || memcmp(t, name, want) != 0) continue;
        *id = *(unsigned short *)sp; memcpy(str, sp + 8, 32);
        *intr = sp[0x28]; *bub = sp[0x29]; *phase = *(int *)(sp + 0x2C);
        return 1;
    }
    return 0;
}
// the root's DOM children now (the documents): a pointer to the first and how many
static void **ReadyDocs(unsigned char *root, ptrdiff_t *n)
{
    void **b = *(void ***)(root + OFF_ELEM_KIDS), **e = *(void ***)(root + OFF_ELEM_KIDS + 8);
    *n = (b && e > b) ? (e - b) - *(int *)(root + OFF_ELEM_NONDOM) : 0;
    if (*n < 0) *n = 0;
    return b;
}
static void ReadySend(void *ctx, const char *name)   // name: tfe_ready, tfe_setting, tfe_language (v77)
{
    unsigned short id; unsigned long long type[4]; unsigned char intr, bub; int phase;
    if (!ReadySpec(name, &id, type, &intr, &bub, &phase)) return;
    unsigned char *root = *(unsigned char **)((unsigned char *)ctx + OFF_CTX_ROOT);
    if (!root) return;
    ptrdiff_t n;
    void **b = ReadyDocs(root, &n), *docs[64];
    if (n > 64) n = 64;
    if (n <= 0) return;
    memcpy(docs, b, (size_t)n * sizeof docs[0]);   // a handler may open or close a page
    unsigned long long params[3] = { 0, 0, 0 };    // an empty Rml::Dictionary
    for (ptrdiff_t i = 0; i < n; i++) {
        ptrdiff_t m, k;
        void **now = ReadyDocs(root, &m);          // still open? (an earlier handler may have closed it)
        for (k = 0; k < m && now[k] != docs[i]; k++) {}
        if (!docs[i] || k == m) continue;
        ((RmlDispatchFn)(g_exe + RVA_RML_DISPATCH))(docs[i], id, type, params, intr, bub, phase);
    }
    if (!g_readyLogged && name[4] == 'r') { g_readyLogged = 1; Log("page extensions: the first \"ready\" sent (%d open pages)", (int)n); }
}
static unsigned char RmlViewsWrap(void *views, void *model, void *dirty)   // game thread
{
    unsigned char changed = g_rmlViewsNext(views, model, dirty);
    if (changed) {
        if (g_updDepth > 0) g_viewsFlag = 1;            // the update running now
        else InterlockedIncrement(&g_loadSeq);          // Rml's LoadDocument: every context's next update
    }
    return changed;
}
static void HooksLate(void);
static unsigned char RmlUpdateWrap(void *ctx)   // game thread (the menus' frame, and other callers)
{
    LONG ask = g_askSeq, load = g_loadSeq;   // an ask or load during this update waits for the next one
    int saved = g_viewsFlag;
    g_viewsFlag = 0; g_updDepth++;
    unsigned char r = g_rmlUpdNext(ctx);
    g_updDepth--;
    int changed = g_viewsFlag;
    g_viewsFlag = saved;
    if (g_updDepth == 0 && g_sendDepth == 0) HooksLate();   // v77: the mission end's and the objectives' slots, once their services answer
    if (!g_readyOn) return r;
    ReadyCtx *c = ReadySlot(ctx);
    if (!c) { if (!g_readyErr++) Log("page extensions: more than 8 menu contexts - \"ready\" left out for the rest"); return r; }
    if (g_updDepth > 0 || g_sendDepth > 0) { c->pending |= changed; return r; }   // nested: the outer update sends
    int send = changed || c->pending || c->ask != ask || c->load != load;
    LONG set = g_setSeq, lang = g_langSeq;
    int sendSet = c->set != set, sendLang = c->lang != lang;
    c->ask = ask; c->load = load; c->pending = 0; c->set = set; c->lang = lang;
    if (sendSet || sendLang) {   // v77: page events "setting" / "language" (each context once per change)
        g_sendDepth++;
        __try { if (sendSet) ReadySend(ctx, "tfe_setting"); if (sendLang) ReadySend(ctx, "tfe_language"); }
        __except (EXCEPTION_EXECUTE_HANDLER) { if (!g_readyErr++) Log("ERROR page extensions: sending an event failed (exception %08lX) - off", GetExceptionCode()); g_readyOn = 0; }
        g_sendDepth--;
        if (!g_readyOn) return r;
    }
    if (!send) { c->run = 0; return r; }
    if (changed && ++c->run == 300 && !c->warned) {   // about 5 s of updates in a row with changed data
        c->warned = 1;
        Log("page extensions: \"ready\" has come on %d menu updates in a row (a handler adding data-bound elements?)", c->run);
    }
    g_sendDepth++;
    __try { ReadySend(ctx, "tfe_ready"); }
    __except (EXCEPTION_EXECUTE_HANDLER) { if (!g_readyErr++) Log("ERROR page extensions: sending \"ready\" failed (exception %08lX) - off", GetExceptionCode()); g_readyOn = 0; }
    g_sendDepth--;
    return r;
}
// --- v77 (1.11.0): more events ------------------------------------------------------------------------------------------
// Script messages to the player (Garrett), as TfAction: TfMission (start / load / end with a reason), TfObjective (a
// goal's state or visibility changed), TfSetting (a mod's setting changed), TfShop (at a mission's start, each item
// bought or sold back in its shop). Page events (the helper's): setting (tfe_setting) and language (tfe_language) are
// sent by RmlUpdateWrap like tfe_ready; hide / close / input / buy / sell are the helper's own (Rml's hide and unload
// events, keydown, a wrap of thief.loadout_move_merchandise).
typedef struct { void *v; int type, pad; } EvParm;   // cMultiParm: 1 int, 2 float, 3 string, 4 vector, 5 object
static int g_evVerbose = 3;   // the first 3 messages logged (every one with verbose logging)
// send = 1: the script manager's SendMessage2 (vt+0xD0: the handlers run now; the mission's end, after which nothing
// posted would arrive); 0: PostMessage2 (vt+0xD8, as TfAction). data: s1 (a string) or i1; data2 i2; data3 i3.
static long ScriptMsg(int send, const char *name, const char *s1, int i1, int i2, int i3)
{
    if (!RVA_SCRIPTMAN_PTR || !RVA_PLAYER_OBJ || !RVA_GAME_ALLOC) return -1;   // (review) not found in this game build
    void **sm = *(void ***)(g_exe + RVA_SCRIPTMAN_PTR);
    int player = *(int *)(g_exe + RVA_PLAYER_OBJ);
    if (!sm || player <= 0) return -1;   // not in a mission
    void *alloc = g_exe + RVA_GAME_ALLOC;
    char *str = NULL;
    long r = -1;
    __try {
        if (s1) {
            size_t n = strlen(s1);
            str = (char *)((void *(*)(void *, size_t))(*(void ***)alloc)[0x18 / 8])(alloc, n + 1);
            if (str) memcpy(str, s1, n + 1);
        }
        if (!s1 || str) {
            EvParm d1 = { s1 ? (void *)str : (void *)(INT_PTR)i1, s1 ? 3 : 1, 0 }, d2 = { (void *)(INT_PTR)i2, 1, 0 }, d3 = { (void *)(INT_PTR)i3, 1, 0 };
            if (send) {
                typedef long (*SendFn)(void *, EvParm *, int, int, const char *, EvParm *, EvParm *, EvParm *, unsigned);
                EvParm reply = { NULL, 1, 0 };
                r = ((SendFn)(*(void ***)sm)[0xD0 / 8])(sm, &reply, 0, player, name, &d1, &d2, &d3, 0);
                if (reply.type > 2 && reply.type != 5 && reply.v) ((void (*)(void *, void *))(*(void ***)alloc)[0x28 / 8])(alloc, reply.v);   // as Squirrel's SendMessage frees it
            } else {
                typedef long (*PostFn)(void *, int, int, const char *, EvParm *, EvParm *, EvParm *, unsigned);
                r = ((PostFn)(*(void ***)sm)[0xD8 / 8])(sm, 0, player, name, &d1, &d2, &d3, 8);
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { r = -2; }
    if (str) __try { ((void (*)(void *, void *))(*(void ***)alloc)[0x28 / 8])(alloc, str); } __except (EXCEPTION_EXECUTE_HANDLER) { }
    if (r == -2) Log("ERROR events: %s to the player faulted", name);
    else if (g_evVerbose > 0 || g_verbose) { g_evVerbose--; Log("events: %s %s / %d / %d to the player (%d)", name, s1 ? s1 : "", s1 ? i2 : i1, s1 ? i3 : i2, player); }
    return r;
}

// --- the shop's moves (the helper: tfe_call("engine.shop_move", objid, dir | "reset")), told at the mission's start
#define SHOP_MAX 96
static struct { int obj, n; } g_shopMove[SHOP_MAX];
static int g_shopMoves;
static void ShopMove(int obj, int dir)
{
    for (int i = 0; i < g_shopMoves; i++) if (g_shopMove[i].obj == obj) { g_shopMove[i].n += dir; return; }
    if (g_shopMoves < SHOP_MAX) { g_shopMove[g_shopMoves].obj = obj; g_shopMove[g_shopMoves].n = dir; g_shopMoves++; }
}
static void ShopTell(void)   // TfShop: data = the item (an archetype's object id), data2 = how many bought (- sold back)
{
    for (int i = 0; i < g_shopMoves; i++) if (g_shopMove[i].n) ScriptMsg(0, "TfShop", NULL, g_shopMove[i].obj, g_shopMove[i].n, 0);
    g_shopMoves = 0;
}

// --- the mission: one state, driven by the game's own steps -----------------------------------------------------------
// The sim-time loop client (RVA_FN_SIMTIME_MSG, wrapped) gets the database messages and, while a mission runs, a frame
// message per sim frame; the loop manager's ChangeMode with EndMission's mode description is where a mission ends.
//   idle    -> running  the first sim frame with a player (sim time > 0, so every script has had BeginScript): "start",
//                       or "load" when a saved game's load was asked since (RVA_FN_LOADSAVE)
//   running -> ended    EndMission's ChangeMode: "end" with the reason; or LoadSave asked during the mission (the
//                       pause menu's Load doesn't pass EndMission, test 5): "end" 3 while its scripts are still there
//   any     -> idle     the database reset (before every load and new mission)
// The ended mission runs on a moment after "end" (frames, the load's ChangeMode, a saved game's goals being restored):
// none of that counts until the reset. (Tests 1-4 of 19 December 2026 found each way the earlier guesses failed: the
// menus' update doesn't run in play; a saved game loaded from the main menu passes EndMission's ChangeMode; LoadSave only
// starts a load, the ended mission's frames came after it.)
enum { MIS_IDLE, MIS_RUNNING, MIS_ENDED };
typedef long (*LoadSaveFn)(void *path);
static LoadSaveFn volatile g_loadSaveNext;
static int g_misOn, g_misState, g_misLoadAsked;   // game thread
static const char *const MIS_NAMES[] = { "idle", "running", "ended" };
static void MisState(int s, const char *why)
{
    static int logged;
    if (logged < 12 || g_verbose) { logged++; Log("events: mission %s -> %s (%s)", MIS_NAMES[g_misState], MIS_NAMES[s], why); }
    g_misState = s;
}
// TfObjective changes wait here until the sim frame's end (posted then) or the mission's end (sent before "end"), so the
// last goal's change isn't lost when it ends the mission in the same frame (review: a posted message still queued at the
// end never arrives)
#define OBJ_Q 32
static struct { int g, st, vis; } g_objQ[OBJ_Q];
static int g_objN;
static void ObjFlush(int send)
{
    int n = g_objN, i;
    struct { int g, st, vis; } q[OBJ_Q];
    for (i = 0; i < n; i++) { q[i].g = g_objQ[i].g; q[i].st = g_objQ[i].st; q[i].vis = g_objQ[i].vis; }
    g_objN = 0;   // a handler's own changes queue afresh
    for (i = 0; i < n; i++) ScriptMsg(send, "TfObjective", NULL, q[i].g, q[i].st, q[i].vis);
}
// the mission's end: told once (the state changes first: a handler that ends the mission again finds it ended), its
// waiting objective changes sent before it so the handlers run before the mission stops
static void MissionEnd(int reason, const char *why)
{
    MisState(MIS_ENDED, why);
    ObjFlush(1);
    ScriptMsg(1, "TfMission", "end", 0, reason, 0);
}
static long LoadSaveWrap(void *path)
{
    if (g_misOn && g_misState == MIS_RUNNING) MissionEnd(3, "a load asked during the mission");
    long hr = g_loadSaveNext(path);
    if (hr >= 0) g_misLoadAsked = 1;
    return hr;
}
static void MissionFrame(void)   // after each sim frame (game thread)
{
    HooksLate();
    if (!g_misOn) return;
    if (g_misState == MIS_RUNNING) { if (g_objN) ObjFlush(0); return; }
    if (g_misState != MIS_IDLE || *(int *)(g_exe + RVA_PLAYER_OBJ) <= 0 || *(int *)(g_exe + RVA_SIM_TIME_MS) <= 0) return;
    int loaded = g_misLoadAsked;
    g_misLoadAsked = 0; g_objN = 0;
    MisState(MIS_RUNNING, loaded ? "load" : "start");
    ScriptMsg(0, "TfMission", loaded ? "load" : "start", 0, 0, 0);
    if (loaded) g_shopMoves = 0; else ShopTell();
}
typedef long long (*SimMsgFn)(void *, int, unsigned *);
static SimMsgFn volatile g_simMsgNext;
static long long SimMsgWrap(void *self, int msg, unsigned *data)   // the sim-time loop client's messages (game thread)
{
    long long r = g_simMsgNext(self, msg, data);
    if (msg == 0x80000 && data && g_misOn) {   // a database message: data[0] low byte 0 = reset
        static int logged;
        if (logged < 16 || g_verbose) { logged++; Log("events: database message %08X", data[0]); }
        if ((data[0] & 0xFF) == 0) { g_objN = 0; MisState(MIS_IDLE, "the database reset"); }
    }
    if (msg == 0x40) __try { MissionFrame(); } __except (EXCEPTION_EXECUTE_HANDLER) { if (g_misOn) { g_misOn = 0; Log("ERROR events: the mission's frame check faulted (exception %08lX) - TfMission / TfShop off", GetExceptionCode()); } }
    return r;
}
// reason: 1 won (MISSION_COMPLETE), 2 died (player mode 7), 3 restart or load, 0 any other end (quit, the menu)
typedef long long (*LoopModeFn)(void *, int, const void *);
static LoopModeFn volatile g_loopModeNext;
static long long LoopModeWrap(void *self, int kind, const void *desc)   // game thread
{
    if (g_misOn && g_misState == MIS_RUNNING && kind == 2 && desc == (const void *)(g_exe + RVA_LOOP_ENDDESC)) {
        int reason = 0;
        __try {
            void **q = QuestIface();
            if (q) { if (QuestExists(q, "MISSION_COMPLETE") && QuestGet(q, "MISSION_COMPLETE")) reason = 1; QuestRelease(q); }
            unsigned char *pm = *(unsigned char **)(g_exe + RVA_PLAYER_MODE_PTR);
            if (!reason && pm && *(int *)(pm + OFF_PMODE_MODE) == 7) reason = 2;
            if (!reason && *(int *)(g_exe + RVA_END_NEXT) == 0x12) reason = 3;
        } __except (EXCEPTION_EXECUTE_HANDLER) { }
        MissionEnd(reason, "EndMission");
    }
    return g_loopModeNext(self, kind, desc);
}

// --- objectives: the quest data's local Set / Create (vt+0xA8 / +0xA0: every change ends there, the network forwarders
// at +0x20 / +0x18 jump to them; Taffer's Co-op swaps those two, so these stay clear of it) -------------------------------
typedef int (*QLocalSetFn)(void *, const char *, int);
typedef int (*QLocalCreateFn)(void *, const char *, int, int);
static QLocalSetFn volatile g_qLocalSetNext;
static QLocalCreateFn volatile g_qLocalCreateNext;
static int ObjGoal(const char *n, int *visible)   // goal_state_N / goal_visible_N -> N, else -1
{
    const char *d;
    if (!n) return -1;
    if (_strnicmp(n, "goal_state_", 11) == 0) { d = n + 11; *visible = 0; }
    else if (_strnicmp(n, "goal_visible_", 13) == 0) { d = n + 13; *visible = 1; }
    else return -1;
    if (*d < '0' || *d > '9') return -1;
    int g = 0;
    for (; *d >= '0' && *d <= '9' && g < 100000; d++) g = g * 10 + (*d - '0');
    return *d ? -1 : g;
}
static void ObjTell(void *q, int g)   // TfObjective: data = the goal, data2 = its state, data3 = visible (0 / 1)
{
    char a[40], b[40];
    _snprintf_s(a, sizeof a, _TRUNCATE, "goal_state_%d", g); _snprintf_s(b, sizeof b, _TRUNCATE, "goal_visible_%d", g);
    int st = QuestExists((void **)q, a) ? QuestGet((void **)q, a) : 0, vis = QuestExists((void **)q, b) ? QuestGet((void **)q, b) : 0;
    if (g_objN < OBJ_Q) { g_objQ[g_objN].g = g; g_objQ[g_objN].st = st; g_objQ[g_objN].vis = vis; g_objN++; }
    else ScriptMsg(0, "TfObjective", NULL, g, st, vis);   // a full queue: posted at once
}
static int QLocalSetWrap(void *q, const char *n, int v)
{
    int vis, g = g_misState == MIS_RUNNING ? ObjGoal(n, &vis) : -1, old = 0, had = 0;
    if (g >= 0) __try { had = QuestExists((void **)q, n); old = had ? QuestGet((void **)q, n) : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { g = -1; }
    int r = g_qLocalSetNext(q, n, v);
    if (g >= 0 && (!had || old != v)) ObjTell(q, g);
    return r;
}
static int QLocalCreateWrap(void *q, const char *n, int v, int type)
{
    int vis, g = g_misState == MIS_RUNNING ? ObjGoal(n, &vis) : -1, old = 0, had = 0;
    if (g >= 0) __try { had = QuestExists((void **)q, n); old = had ? QuestGet((void **)q, n) : 0; } __except (EXCEPTION_EXECUTE_HANDLER) { g = -1; }
    int r = g_qLocalCreateNext(q, n, v, type);
    if (g >= 0 && (!had || old != v)) ObjTell(q, g);
    return r;
}

// the loop manager's and the quest data's slots, once their services answer (game thread: the menus' update, MissionFrame).
// Both only with the mission events on: TfObjective goes only to a mission told "start" / "load".
static int g_hooksLate;   // 0 not yet, 1 done
static void HooksLate(void)
{
    if (g_hooksLate) return;
    void **loop = NULL, **q = NULL;
    __try { loop = ServiceIface(RVA_IID_LOOP); q = QuestIface(); } __except (EXCEPTION_EXECUTE_HANDLER) { }
    if (!loop || !q) { if (loop) QuestRelease(loop); if (q) QuestRelease(q); return; }
    g_hooksLate = 1;
    void **lvt = *(void ***)loop, **qvt = *(void ***)q;
    if (g_misOn && !HookSlot(&lvt[0x40 / 8], (void *)LoopModeWrap, (void *volatile *)&g_loopModeNext, "events (the mission's end: the loop manager's ChangeMode)"))
        Log("events: no TfMission end (the loop manager's slot)");
    if (g_misOn && HookSlot(&qvt[0xA8 / 8], (void *)QLocalSetWrap, (void *volatile *)&g_qLocalSetNext, "events (objectives: quest Set)")
        && HookSlot(&qvt[0xA0 / 8], (void *)QLocalCreateWrap, (void *volatile *)&g_qLocalCreateNext, "events (objectives: quest Create)")) {
        InterlockedOr(&g_tfeFeat, FEAT_OBJECTIVES);
        Log("events: TfObjective on");
    }
    QuestRelease(loop); QuestRelease(q);
}
// settings (MsSet, after a change is saved): TfSetting to the player, and the page event "setting"
#define SET_RING 32
static char g_setRing[SET_RING][128];
static LONG g_setRingSeq[SET_RING];
static void EvSettingChanged(const char *canon)
{
    LONG n = g_setSeq + 1;
    strcpy_s(g_setRing[n % SET_RING], sizeof g_setRing[0], canon);
    g_setRingSeq[n % SET_RING] = n;
    InterlockedExchange(&g_setSeq, n);
    ScriptMsg(0, "TfSetting", canon, 0, 0, 0);
}
static void InstallMission(void)   // DllMain
{
    if (!RVA_FN_LOADSAVE || !RVA_SIM_TIME_MS || !RVA_FN_SIMTIME_MSG || !RVA_PLAYER_MODE_PTR || !OFF_PMODE_MODE || !RVA_IID_LOOP || !RVA_LOOP_ENDDESC || !RVA_END_NEXT
        || !RVA_SCRIPTMAN_PTR || !RVA_PLAYER_OBJ || !RVA_GAME_ALLOC) {
        Log("events: the game's mission code isn't where expected - no TfMission / TfShop");
        return;
    }
    if (!HookWrap(g_exe + RVA_FN_LOADSAVE, (const unsigned char *)"\x48\x89\x5C\x24\x08", 5, (void *)LoadSaveWrap, (void *volatile *)&g_loadSaveNext, "events (a saved game's load)")) return;
    if (!HookWrap(g_exe + RVA_FN_SIMTIME_MSG, (const unsigned char *)"\x40\x55\x53\x56\x57", 5, (void *)SimMsgWrap, (void *volatile *)&g_simMsgNext, "events (the sim's frame)")) return;
    g_misOn = 1;
    InterlockedOr(&g_tfeFeat, FEAT_MISSION);
    Log("events: TfMission / TfShop on");
}

static void InstallReady(void)   // DllMain
{
    if (!RVA_RML_CTX_UPDATE || !RVA_RML_VIEWS_UPDATE || !RVA_RML_DISPATCH || !RVA_RML_EVSPECS || !OFF_CTX_ROOT || !OFF_ELEM_KIDS || !OFF_ELEM_NONDOM || !(g_tfeFeat & FEAT_MENU)) {
        Log("page extensions: the menus' update isn't where expected (or the menu route is off) - \"ready\" handlers never run");
        return;
    }
    if (!HookWrap(g_exe + RVA_RML_VIEWS_UPDATE, (const unsigned char *)"\x4C\x89\x44\x24\x18\x48\x89\x54\x24\x10", 10, (void *)RmlViewsWrap, (void *volatile *)&g_rmlViewsNext, "page extensions (ready: data views)")) return;
    if (!HookWrap(g_exe + RVA_RML_CTX_UPDATE, (const unsigned char *)"\x48\x89\x5C\x24\x20\x56\x57\x41\x57", 9, (void *)RmlUpdateWrap, (void *volatile *)&g_rmlUpdNext, "page extensions (ready: the menus' update)")) return;
    g_readyOn = 1;
    InterlockedOr(&g_tfeFeat, FEAT_READY);
    Log("page extensions: \"ready\" on");
}
static int LuaDispatch(int argc, const char *const *argv, char *out, size_t on)
{
    const char *name = argv[0];
    out[0] = 0;
    if (!_stricmp(name, "engine.shop_move")) {   // v77: the helper's record of the shop's buys / sells (TfShop at the mission's start)
        if (argc >= 2 && argv[1] && !_stricmp(argv[1], "reset")) { g_shopMoves = 0; strcpy_s(out, on, "ok"); return 1; }
        if (argc < 3 || !argv[1] || !argv[2]) return 0;
        int obj = atoi(argv[1]), dir = atoi(argv[2]);
        if (!obj || !dir) return 0;
        ShopMove(obj, dir > 0 ? 1 : -1);
        strcpy_s(out, on, "ok");
        return 1;
    }
    if (!_stricmp(name, "engine.archetype")) {   // v77: an object's archetype id (negative); an archetype's own id; nil when none
        if (argc < 2 || !argv[1] || !RVA_OBJSRV_PTR) return 0;
        int obj = atoi(argv[1]), a = obj;
        if (obj > 0) {
            void **svc = *(void ***)(g_exe + RVA_OBJSRV_PTR);
            a = 0;
            if (svc) __try { a = SsArchetype(svc, obj); } __except (EXCEPTION_EXECUTE_HANDLER) { a = 0; }
        }
        if (!a) return 0;   // nil in Lua
        _snprintf_s(out, on, _TRUNCATE, "%d", a);
        return 1;
    }
    if (!_stricmp(name, "engine.changed")) {   // v77: the settings changed after seq: "<newest seq>\n<mod>.<key>\n..." (the page event "setting")
        LONG since = (argc >= 2 && argv[1]) ? atol(argv[1]) : 0, now = g_setSeq;
        size_t o = (size_t)_snprintf_s(out, on, _TRUNCATE, "%ld\n", now);
        if (since < now - SET_RING) since = now - SET_RING;
        for (LONG k = since + 1; k <= now && o < on; k++)
            if (g_setRingSeq[k % SET_RING] == k) { int w = _snprintf_s(out + o, on - o, _TRUNCATE, "%s\n", g_setRing[k % SET_RING]); if (w > 0) o += (size_t)w; }
        return 1;
    }
    if (!_stricmp(name, "engine.ready")) {   // v75: the page extensions' "ready" (the helper asks after a page's load / show)
        if (!g_readyOn) return 0;
        InterlockedIncrement(&g_askSeq);
        strcpy_s(out, on, "ok");
        return 1;
    }
    if (!_stricmp(name, "engine.version")) { strcpy_s(out, on, TFE_VERSION); return 1; }
    if (!_stricmp(name, "engine.setting")) {   // v58: one of the engine's settings (tfengine.txt), nil when it isn't set
        if (argc < 2 || !argv[1]) return 0;
        if (strchr(argv[1], '.')) {   // v59: a declared one is its value or its default
            MsLoad();
            int ri = MsFind(argv[1]);
            if (ri >= 0) { MsValue(ri, out, on); return 1; }
        }
        return EngineSetting(argv[1], out, on, NULL);
    }
    if (!_stricmp(name, "engine.modsettings")) { MsLoad(); return MsStateText(out, on); }   // v59: the Mods tab
    if (!_stricmp(name, "keys.defaults")) return (g_tfeFeat & FEAT_KEYS) ? ActDefaults(out, on) : 0;   // v73: tfengine.kpf's modscript.lua
    if (!_stricmp(name, "engine.state")) return SettingsStateText(out, on);
    if (!_stricmp(name, "shop.rows")) { if (argc < 2 || !argv[1]) return 0; return ShopRowsText(argv[1], out, on); }   // v67
    if (!_stricmp(name, "tabs.list")) return (g_tfeFeat & FEAT_TABS) ? TabListText(out, on) : 0;   // v74: tfengine.kpf's ext/tpl_sim.lua
    if (!_stricmp(name, "entries.list")) return (g_tfeFeat & FEAT_TABS) ? EntListText(out, on) : 0;   // v74: tfengine.kpf's menu entries
    if (!_stricmp(name, "quest.get")) {   // v70 (1.8.0): a quest value (the mission's or the campaign's) as text, nil when there is none
        if (argc < 2 || !argv[1] || !argv[1][0]) return 0;
        void **q = QuestIface();
        if (!q) return 0;
        int r = 0;
        if (QuestExists(q, argv[1])) { _snprintf_s(out, on, _TRUNCATE, "%d", QuestGet(q, argv[1])); r = 1; }
        QuestRelease(q);
        return r;
    }
    if (!_stricmp(name, "quest.list")) {   // v70 (review): every quest value whose name starts with prefix, "name value" a line
        const char *pre = argc >= 2 && argv[1] ? argv[1] : "";
        size_t pl = strlen(pre), o = 0;
        void **q = QuestIface();
        if (!q) return 0;
        typedef void **(*IterFn)(void *, int);
        typedef int (*ItIntFn)(void *);
        typedef const char *(*ItStrFn)(void *);
        typedef void (*ItNextFn)(void *);
        for (int type = 0; type < 2; type++) {   // the mission's, then the campaign's (quest_data_list's calls, 0x46C2E0)
            void **it = ((IterFn)(*(void ***)q)[0x40 / 8])(q, type);
            for (int guard = 0; it && guard < 100000 && !((ItIntFn)(*(void ***)it)[0x18 / 8])(it); guard++) {
                const char *nm = ((ItStrFn)(*(void ***)it)[0x28 / 8])(it);
                int v = ((ItIntFn)(*(void ***)it)[0x30 / 8])(it);
                if (nm && _strnicmp(nm, pre, pl) == 0 && !strpbrk(nm, " \r\n")) {
                    int k = _snprintf_s(out + o, on - o, _TRUNCATE, "%s %d\n", nm, v);
                    if (k > 0) o += (size_t)k;
                }
                ((ItNextFn)(*(void ***)it)[0x20 / 8])(it);
            }
        }
        QuestRelease(q);
        return 1;
    }
    if (!_stricmp(name, "engine.plugin")) {   // 1.10.0: the Plugins tab - "set", <row from 1>, on | off | remove (from the next start)
        if (argc < 4 || !argv[1] || _stricmp(argv[1], "set")) { strcpy_s(out, on, "engine.plugin needs set, a row and a value"); return 1; }
        PlugSetting(argv[2], argv[3], out, on);
        return 1;
    }
    if (!_stricmp(name, "engine.set")) {
        if (argc < 3 || !argv[1] || !argv[2]) { strcpy_s(out, on, "engine.set needs a key and a value"); return 1; }
        TsSet(argv[1], argv[2], out, on);
        return 1;
    }
    const char *dot = strchr(name, '.');
    if (!dot) return 0;
    TfeLuaFn fn = NULL; void *user = NULL; TfePlugin *p = NULL;
    AcquireSRWLockShared(&g_luaLock);
    for (int i = 0; i < g_luaFns && !fn; i++)
        if (strlen(g_luaFn[i].p->name) == (size_t)(dot - name) && _strnicmp(g_luaFn[i].p->name, name, (size_t)(dot - name)) == 0
            && _stricmp(g_luaFn[i].name, dot + 1) == 0) { fn = g_luaFn[i].fn; user = g_luaFn[i].user; p = g_luaFn[i].p; }
    ReleaseSRWLockShared(&g_luaLock);
    if (!fn) return 0;
    TfePlugin *prev = t_plugin;
    t_plugin = p;
    int r = fn(argc - 1, argv + 1, out, on, user);
    t_plugin = prev;
    out[on - 1] = 0;
    return r == 1;
}
// v72: the menus' Lua and mods' scripts (the Squirrel bridge) both come here; one caller at a time (reentrant: a plugin's
// function may run engine code that comes back)
static CRITICAL_SECTION g_dispCs;
static int LuaDispatchSafe(int argc, const char *const *argv, char *out, size_t on)
{
    int r = 0;
    EnterCriticalSection(&g_dispCs);
    __try { r = LuaDispatch(argc, argv, out, on); }
    __except (EXCEPTION_EXECUTE_HANDLER) { r = 0; Log("ERROR Lua bridge: tfe_call(\"%s\") faulted", argv[0]); }
    LeaveCriticalSection(&g_dispCs);
    return r;
}
// tfe_call(name, ...) - the light C function. No __try here: Lua's own errors (a memory error in luaS_new) must pass through.
#define LUA_ARGS 16
static int __cdecl LuaTfeCall(void *L)
{
    static char out[262144], num[LUA_ARGS][40];   // the game thread only (v59: 256 KB, the Mods tab's settings)
    const char *argv[LUA_ARGS];
    int argc = 0;
    unsigned char *a = *(unsigned char **)LUA_CI(L) + 16, *top = LUA_TOP(L);
    for (; a < top && argc < LUA_ARGS; a += 16, argc++) {
        unsigned char tt = a[8];
        const unsigned char *v = *(const unsigned char *const *)a;
        if ((tt & 0x0F) == 4) argv[argc] = (const char *)v + 0x18;
        else if (tt == 0x03) { _snprintf_s(num[argc], sizeof num[0], _TRUNCATE, "%lld", *(const long long *)a); argv[argc] = num[argc]; }
        else if (tt == 0x13) { _snprintf_s(num[argc], sizeof num[0], _TRUNCATE, "%.17g", *(const double *)a); argv[argc] = num[argc]; }
        else if (tt == 0x01) argv[argc] = "false";
        else if (tt == 0x11) argv[argc] = "true";
        else argv[argc] = NULL;
    }
    int r = argc >= 1 && argv[0] ? LuaDispatchSafe(argc, argv, out, sizeof out) : 0;
    unsigned char *t = LUA_TOP(L);
    if (r) {
        void *ts = ((LuaStrNewFn)(g_exe + RVA_LUA_STRNEW))(L, out);
        t = LUA_TOP(L);
        *(void **)t = ts; t[8] = (unsigned char)(((unsigned char *)ts)[8] | 0x40);
    } else t[8] = 0;   // nil
    LUA_TOP(L) = t + 16;
    return 1;
}
// tfe_call into the menus' Lua state (game thread). 1 = in (or in already).
static int LuaRegister(void)
{
    if (!(g_tfeFeat & FEAT_LUA_ADDRS)) return 0;
    void *L = *(void *volatile *)(g_exe + RVA_LUA_STATE_PTR);
    if (!L) return 0;
    if (L == g_luaL) return 1;
    const unsigned char *gt = NULL;
    __try { gt = LuaGlobals(L); } __except (EXCEPTION_EXECUTE_HANDLER) { gt = NULL; }
    if (!gt) { if (!InterlockedExchange(&g_luaWarned, 1)) Log("ERROR Lua bridge: the menus' Lua state isn't laid out as expected - tfe_call left out"); return 0; }
    if (!((LuaCheckStackFn)(g_exe + RVA_LUA_CHECKSTACK))(L, 2)) return 0;
    unsigned char *t = LUA_TOP(L);
    *(void **)t = (void *)LuaTfeCall; t[8] = 0x16;   // a light C function
    LUA_TOP(L) = t + 16;
    ((LuaSetStrFn)(g_exe + RVA_LUA_SETSTR))(L, gt, "tfe_call");   // globals.tfe_call = it (popped)
    int again = g_luaL != NULL;
    g_luaL = L;
    InterlockedOr(&g_tfeFeat, FEAT_LUA);
    Log("Lua bridge: tfe_call is in the menus' Lua%s", again ? " (a new state)" : "");
    return 1;
}
// api->LuaFunction (tfe_plugins.c)
static int LuaFunctionAdd(TfePlugin *p, const char *name, TfeLuaFn fn, void *user)
{
    if (!p || !fn || !name || !EmNameOk(name) || strlen(name) >= sizeof g_luaFn[0].name || strchr(name, '.')) return 0;
    int ok = 0;
    AcquireSRWLockExclusive(&g_luaLock);
    int i = 0;
    for (; i < g_luaFns; i++) if (g_luaFn[i].p == p && !_stricmp(g_luaFn[i].name, name)) break;
    if (i < LUA_FNS) {
        g_luaFn[i].p = p; strcpy_s(g_luaFn[i].name, sizeof g_luaFn[i].name, name); g_luaFn[i].fn = fn; g_luaFn[i].user = user;
        if (i == g_luaFns) g_luaFns++;
        ok = 1;
    }
    ReleaseSRWLockExclusive(&g_luaLock);
    return ok;
}
static void SettingsPageStart(void)   // game thread: the menu hook's first file
{
    if (!LuaRegister()) Log("settings page: the Lua bridge isn't in - the page can't show or change the settings");
}
static void InstallLuaBridge(void)   // DllMain: the addresses (the state exists only once the menus start)
{
    if (!RVA_LUA_STATE_PTR || !RVA_LUA_SETSTR || !RVA_LUA_STRNEW || !RVA_LUA_CHECKSTACK) { Log("Lua bridge: the menus' Lua code isn't where expected - tfe_call (the settings page, plugins' menu functions) off"); return; }
    InterlockedOr(&g_tfeFeat, FEAT_LUA_ADDRS);
}

// --- The Squirrel bridge (v72) ---------------------------------------------------------------------------------------------
// Mods' scripts (sq_scripts, Squirrel 3.1 in the exe) get a global table TfEngine, a service like the game's own Quest or
// Debug. The game registers its script API from a table of services {name, methods} (each methods table {name,
// SQFUNCTION}, null-terminated) with one function, RegisterService(vm, &entry) (RVA_SQ_REGSERVICE: root[name] = a new
// table of native closures), called for each service by the API's set-up (RVA_SQ_API_INIT), which the VM's set-up
// tail-calls once the VM is in RVA_SQ_VM_PTR. The VM is made anew on every mission load (and save load), so the set-up is
// wrapped: after the game's services, TfEngine is registered the same way. Its functions are SQFUNCTIONs read and answer
// on the VM's stack as the game's own wrappers do. The game's Squirrel is built without _SQ64: 32-bit SQInteger and
// reference counts, float SQFloat. Offsets, from the game's own code (sq_setparamscheck, the service wrappers, iolib's
// file constructor): stack values v+0x30 (16 bytes each: type, value), top v+0x40, stack base v+0x44 (`this` there, the
// arguments after it), the root table v+0x50, the last error v+0x60, the shared state v+0xF0 (its string table +0x28),
// a string's characters +0x38 and length +0x28. An object type with bit 27 is reference counted: the count at +8, Release
// at vtable +8. A function returns 1 with its answer pushed, 0 for null, -1 with the last error set to throw.
// Tested with the probe plugin (18 December 2026: every type in and out, errors, settings, 2000 calls, two loads).
#define SQV_STACK(v)  (*(unsigned char **)((unsigned char *)(v) + 0x30))
#define SQV_TOP(v)    (*(unsigned *)((unsigned char *)(v) + 0x40))
#define SQV_BASE(v)   (*(unsigned *)((unsigned char *)(v) + 0x44))
#define SQV_ROOT(v)   ((unsigned char *)(v) + 0x50)
#define SQV_ERR(v)    ((unsigned char *)(v) + 0x60)
#define SQV_SS(v)     (*(unsigned char **)((unsigned char *)(v) + 0xF0))
#define SQS_TEXT(s)   ((const char *)(s) + 0x38)
enum { SQT_NULL = 0x01000001, SQT_BOOL = 0x01000008, SQT_INT = 0x05000002, SQT_FLOAT = 0x05000004, SQT_STRING = 0x08000010,
       SQT_TABLE = 0x0A000020, SQT_REFCOUNTED = 0x08000000 };
typedef void *(*SqStrCreateFn)(void *table, const char *s, int len);
typedef void (*SqRegServiceFn)(void *vm, const void *entry);
typedef int (*SqFn)(void *vm);
typedef struct { const char *name; SqFn fn; } SqMethod;
typedef struct { const char *name; const SqMethod *methods; } SqService;
typedef void *(*SqApiInitFn)(void *, void *, void *, void *);
static SqApiInitFn volatile g_sqInitNext;
static volatile long g_sqRegs, g_sqWarned;

// a stack slot or the last error = {type, value}: the new value referenced, the old one released (SQObjectPtr's operator=)
static void SqAssign(unsigned char *slot, unsigned type, void *val)
{
    unsigned ot = *(unsigned *)slot; void *ov = *(void **)(slot + 8);
    *(void **)(slot + 8) = val; *(unsigned *)slot = type;
    if (type & SQT_REFCOUNTED) ++*(int *)((unsigned char *)val + 8);
    if ((ot & SQT_REFCOUNTED) && --*(int *)((unsigned char *)ov + 8) == 0) (*(void (***)(void *))ov)[1](ov);
}
static void *SqString(void *v, const char *s) { return ((SqStrCreateFn)(g_exe + RVA_SQ_STRCREATE))(*(void **)(SQV_SS(v) + 0x28), s, -1); }
// a native call has room for a few values above the top (the VM's MIN_STACK_OVERHEAD): each function pushes one at most
static void SqPush(void *v, unsigned type, void *val) { unsigned t = SQV_TOP(v); SqAssign(SQV_STACK(v) + 16 * (size_t)t, type, val); SQV_TOP(v) = t + 1; }
static int SqRetStr(void *v, const char *s) { SqPush(v, SQT_STRING, SqString(v, s)); return 1; }
static int SqRetBool(void *v, int b) { SqPush(v, SQT_BOOL, (void *)(INT_PTR)(b ? 1 : 0)); return 1; }
static int SqThrow(void *v, const char *msg) { SqAssign(SQV_ERR(v), SQT_STRING, SqString(v, msg)); return -1; }
static int SqArgc(void *v) { return (int)(SQV_TOP(v) - SQV_BASE(v)) - 1; }   // the arguments after `this`
static const unsigned char *SqArg(void *v, int k) { return SQV_STACK(v) + 16 * ((size_t)SQV_BASE(v) + 1 + (size_t)k); }
// argument k as text (*out): a string as it is, a number or true/false written out into buf, NULL for null. 0 = another type.
static int SqArgText(void *v, int k, char *buf, size_t bn, const char **out)
{
    const unsigned char *a = SqArg(v, k);
    unsigned t = *(const unsigned *)a;
    *out = NULL;
    if (t == SQT_STRING) *out = SQS_TEXT(*(const unsigned char *const *)(a + 8));
    else if (t == SQT_INT) { _snprintf_s(buf, bn, _TRUNCATE, "%d", *(const int *)(a + 8)); *out = buf; }
    else if (t == SQT_FLOAT) { _snprintf_s(buf, bn, _TRUNCATE, "%.9g", (double)*(const float *)(a + 8)); *out = buf; }
    else if (t == SQT_BOOL) *out = *(const int *)(a + 8) ? "true" : "false";
    else if (t != SQT_NULL) return 0;
    return 1;
}
// one dispatch (tfe_call's names) for the functions below: 1 = an answer, 0 = null. The answer goes into a buffer of the
// call's own (*out, malloc'd: free it; NULL when there was no memory) - (review) not one shared buffer, which a nested call
// (a plugin's function reached from a script that makes a script ask TfEngine again) would overwrite under the outer one.
#define SQ_OUT 262144   // tfe_call's size (the Mods tab's settings)
static volatile long g_sqTidLogged;
// Checked in the game (19 December 2026): the scripts and the menus run on one thread, so the dispatch's menu-side work (the
// mod list, the mods' files, the settings tables) is never entered from two threads. Should a game build ever run them apart,
// the scripts' calls are refused (logged once) rather than racing the menus.
static int SqDispatch(int argc, const char *const *argv, char **out)
{
    DWORD me = GetCurrentThreadId(), menus = g_menuTid;
    if (!InterlockedExchange(&g_sqTidLogged, 1))
        Log("%sSquirrel bridge: scripts call on thread %lu, the menus run on %lu%s", menus && menus != me ? "ERROR " : "", me, menus,
            !menus ? " (not seen yet)" : menus == me ? " - the same thread" : " - not the same thread: TfEngine's calls refused");
    *out = NULL;
    if (menus && menus != me) return 0;
    *out = (char *)malloc(SQ_OUT);
    if (!*out) return 0;
    (*out)[0] = 0;
    return LuaDispatchSafe(argc, argv, *out, SQ_OUT);
}
static int SqRetAnswer(void *v, int r, char *out) { int k = r && out ? SqRetStr(v, out) : 0; free(out); return k; }

// TfEngine.Version(): Taffer's Engine's version, "1.8.0"
static int SqVersion(void *v) { return SqRetStr(v, TFE_VERSION); }
// TfEngine.SaveDir(): the game's Saved Games folder (where tfengine.txt and the logs are)
static int SqSaveDir(void *v) { return SqRetStr(v, SaveDir()); }
// TfEngine.Setting(key): a setting's value as text (a declared one's default when it was never changed), null when unknown
static int SqSetting(void *v)
{
    char nb[40]; const char *k;
    if (SqArgc(v) != 1 || !SqArgText(v, 0, nb, sizeof nb, &k) || !k || !k[0]) return SqThrow(v, "TfEngine.Setting(key): one key, such as \"mymod.speed\"");
    const char *argv[2] = { "engine.setting", k };
    char *out; int r = SqDispatch(2, argv, &out);
    return SqRetAnswer(v, r, out);
}
// TfEngine.Set(key, value): a setting changed and saved, as the settings page does it (a declared one's value checked);
// true, or an error saying why not
static int SqSet(void *v)
{
    char kb[40], vb[40]; const char *k, *val;
    if (SqArgc(v) != 2 || !SqArgText(v, 0, kb, sizeof kb, &k) || !k || !k[0] || !SqArgText(v, 1, vb, sizeof vb, &val) || !val)
        return SqThrow(v, "TfEngine.Set(key, value): a key such as \"mymod.speed\" and a value (text, a number or true/false)");
    const char *argv[3] = { "engine.set", k, val };
    char *out;
    SqDispatch(3, argv, &out);
    if (out && !strcmp(out, "ok")) { free(out); return SqRetBool(v, 1); }
    char msg[600];
    _snprintf_s(msg, sizeof msg, _TRUNCATE, "TfEngine.Set: %s", out && out[0] ? out : "not saved");
    free(out);
    return SqThrow(v, msg);
}
// TfEngine.Log(text): a line in the engine's log, "script: <text>" (at most 20 lines per 10 seconds, after the first minute)
static int SqLog(void *v)
{
    char nb[40]; const char *s;
    if (SqArgc(v) != 1 || !SqArgText(v, 0, nb, sizeof nb, &s)) return SqThrow(v, "TfEngine.Log(text)");
    Log("script: %.2000s", s ? s : "null");
    return 0;
}
// TfEngine.Call(name, ...): what the menus' tfe_call(name, ...) does - "engine.version", "engine.setting", "engine.set",
// "quest.get", "shop.rows", a plugin's "<plugin>.<name>" ... The arguments go as text (numbers and true/false written
// out, null as nil); the answer is text, or null when there is none.
#define SQ_ARGS 16
static int SqCall(void *v)
{
    char num[SQ_ARGS][40]; const char *argv[SQ_ARGS];
    int argc = SqArgc(v);
    if (argc < 1 || argc > SQ_ARGS) return SqThrow(v, "TfEngine.Call(name, ...): a name such as \"engine.version\" and up to 15 arguments");
    for (int k = 0; k < argc; k++) {
        if (!SqArgText(v, k, num[k], sizeof num[k], &argv[k])) {
            char msg[160];
            _snprintf_s(msg, sizeof msg, _TRUNCATE, "TfEngine.Call: argument %d is not text, a number, true/false or null", k + 1);
            return SqThrow(v, msg);
        }
    }
    if (!argv[0] || !argv[0][0]) return SqThrow(v, "TfEngine.Call: the first argument is the name, such as \"engine.version\"");
    // (review) the menus' own work, not a mission's: keys.defaults (branch mod-keybinds) binds keys and saves the game's config
    if (!_stricmp(argv[0], "keys.defaults")) return SqThrow(v, "TfEngine.Call: keys.defaults is for the menus only");
    char *out; int r = SqDispatch(argc, argv, &out);
    return SqRetAnswer(v, r, out);
}
static const SqMethod g_sqMethods[] = {
    { "Version", SqVersion }, { "SaveDir", SqSaveDir }, { "Setting", SqSetting }, { "Set", SqSet }, { "Log", SqLog },
    { "Call", SqCall }, { NULL, NULL }
};
static const SqService g_sqService = { "TfEngine", g_sqMethods };

// the script API's set-up (the scripts' thread, each new VM): the game's services, then TfEngine
static void *SqApiInit(void *a, void *b, void *c, void *d)
{
    void *r = g_sqInitNext(a, b, c, d);
    void *vm = *(void *volatile *)(g_exe + RVA_SQ_VM_PTR);
    int ok = 0;
    unsigned top = 0;
    __try {
        if (vm && SQV_SS(vm) && *(void **)(SQV_SS(vm) + 0x28) && SQV_STACK(vm) && *(unsigned *)SQV_ROOT(vm) == SQT_TABLE) {
            top = SQV_TOP(vm);
            ((SqRegServiceFn)(g_exe + RVA_SQ_REGSERVICE))(vm, &g_sqService);
            ok = SQV_TOP(vm) == top ? 1 : 2;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) { ok = 3; }
    if (ok == 1) {
        long n = InterlockedIncrement(&g_sqRegs);
        if (n == 1 || g_verbose) Log("Squirrel bridge: TfEngine is in the scripts' VM (%ld so far; thread %lu)", n, GetCurrentThreadId());
    } else if (!InterlockedExchange(&g_sqWarned, 1))
        Log("ERROR Squirrel bridge: %s - TfEngine left out", ok == 0 ? "the scripts' VM isn't laid out as expected" : ok == 2 ? "registering it left the VM's stack changed" : "registering it faulted");
    return r;
}
static void InstallSquirrelBridge(unsigned char *img)   // DllMain: before the game's code runs (the first VM is a mission's)
{
    static const unsigned char INIT_BYTES[8] = { 0x40, 0x53, 0x56, 0x57, 0x48, 0x83, 0xEC, 0x30 };   // push rbx/rsi/rdi; sub rsp,30h
    if (!RVA_SQ_API_INIT || !RVA_SQ_REGSERVICE || !RVA_SQ_STRCREATE || !RVA_SQ_VM_PTR) { Log("Squirrel bridge: the script API's code isn't where expected - TfEngine off"); return; }
    if (!HookWrap(img + RVA_SQ_API_INIT, INIT_BYTES, sizeof INIT_BYTES, (void *)SqApiInit, (void *volatile *)&g_sqInitNext, "Squirrel bridge (the script API's set-up)")) return;
    InterlockedOr(&g_tfeFeat, FEAT_SQUIRREL);
    Log("Squirrel bridge: mods' scripts get TfEngine (each mission's VM)");
}

// DllMain: the engine's features, before any plugin (a plugin hooking the same place goes in after them). No game threads yet.
static void EngineFeatures(void)
{
    unsigned char *img = g_exe;
    InitializeCriticalSection(&g_zipCs);
    InitializeCriticalSection(&g_dispCs);   // v72
    LogSplit(img);    // test runs: each copy's own engine log
    EngineSigsExe();   // the engine's addresses (each feature checks its own)
    if (g_gameDir[0]) InstallModPictures(img);
    InstallOverlayDestroyFix(img);   // v47
    InstallOverlayItems(img);        // v60
    InstallOverlayFrame(img);        // v61
    InstallOverlayBitmaps(img);      // v62
    InstallOverlayKeep(img);         // v64
    InstallDds32Fix(img);            // v65
    InstallOverlayMenuKeep(img);     // v66 (after v60 and v64)
    InstallOverlayHandlers(img);     // v68
    InstallOverlayAlpha(img);        // v69
    InstallMapPages(img);            // v70
    InstallShopIconFix(img);         // v48
    InstallShopSort(img);            // v49
    InstallMenuFiles(img);           // v50
    InstallLuaBridge();              // v56
    InstallSquirrelBridge(img);      // v72
    InstallModKeys();                // v73 (after v50: needs the menu route)
    InstallMenuTabs();              // v74 (after v50: needs the menu route)
    InstallLang();                  // v74 (needs the menu route)
    InstallReady();                 // v75 (needs the menu route)
    InstallMission();               // v77
}
