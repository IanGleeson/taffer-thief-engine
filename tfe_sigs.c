// tfe_sigs.c: finds the game addresses by byte pattern (v24; v53: any table of them, the engine's own first).
// The patterns come from sigs/make_sigs.py: tfe_sigs.h (the engine's, from sigs/tfe_sigs.txt) and each plugin's own
// (co-op: tfc_sigs.h). Each entry carries where it was in the build it was checked against; that place is tried first,
// and only patterns that don't match there are looked for in the module's code (one pass over .text for all of them). A
// pattern has to occur exactly once. kind 3 entries (OFF_*) are structure offsets read out of the game's own code: an
// instruction that uses the field (mov eax,[rcx+1CCh]) is found by pattern with the offset's bytes as wildcards, and
// the value there is what is used. A game update that changes such a structure moves the value with it, or breaks the
// pattern: then the entry is missing like an address, instead of the wrong field being read.
// #included by tfe_core.c (tfe_sigs.h first); sigs/test_sigs.c includes it alone (it needs Log).
#include "tfe_api.h"

typedef struct { unsigned char b[128], m[128]; int n, q; } SigPat;   // m: 1 = fixed byte; q: anchor (2 fixed bytes)

static int SigParse(const char *s, SigPat *p)
{
    p->n = 0;
    while (s && *s && p->n < 128) {
        while (*s == ' ') s++;
        if (!*s) break;
        // v40 (audit 1.10): two characters per byte, checked (a lone '?' or hex digit at the end stepped past the string)
        if (!s[1] || (s[2] && s[2] != ' ')) return 0;
        if (s[0] == '?' && s[1] == '?') { p->b[p->n] = 0; p->m[p->n] = 0; s += 2; }
        else {
            unsigned v = 0;
            for (int k = 0; k < 2; k++, s++) {
                char c = (char)(*s | 0x20);
                if (*s >= '0' && *s <= '9') v = v * 16 + (unsigned)(*s - '0');
                else if (c >= 'a' && c <= 'f') v = v * 16 + (unsigned)(c - 'a' + 10);
                else return 0;
            }
            p->b[p->n] = (unsigned char)v; p->m[p->n] = 1;
        }
        p->n++;
    }
    // anchor: the middle of the longest run of fixed bytes (a run of at least 2)
    int best = -1, bestLen = 0;
    for (int i = 0; i < p->n;) {
        if (!p->m[i]) { i++; continue; }
        int j = i;
        while (j < p->n && p->m[j]) j++;
        if (j - i > bestLen) { bestLen = j - i; best = i + (j - i - 2) / 2; }
        i = j;
    }
    p->q = bestLen >= 2 ? best : -1;
    return p->n > 0 && p->q >= 0;
}

static int SigMatch(const unsigned char *at, const SigPat *p)
{
    for (int i = 0; i < p->n; i++) if (p->m[i] && at[i] != p->b[i]) return 0;
    return 1;
}

static int SigText(unsigned char *base, unsigned *va, unsigned *size)
{
    IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
    IMAGE_SECTION_HEADER *sh = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++)
        if (memcmp(sh[i].Name, ".text", 6) == 0) { *va = sh[i].VirtualAddress; *size = sh[i].Misc.VirtualSize; return 1; }
    return 0;
}

// kind 1: RIP-relative (next instruction + disp32); kind 2: an image-base-relative table read, the disp32 is the rva;
// kind 3 (v41): a structure offset, the signed disp8 / disp32 / imm32 (end = its size) at dispOff
static unsigned SigData(unsigned char *base, int kind, unsigned at, int dispOff, int end, int addend)
{
    if (kind == 3) return end == 1 ? (unsigned)(int)*(signed char *)(base + at + dispOff) : (unsigned)*(int *)(base + at + dispOff);
    int disp = *(int *)(base + at + dispOff);
    return kind == 2 ? (unsigned)disp + (unsigned)addend : (unsigned)((long long)at + end + disp + addend);
}


// v53: one table of entries (the engine's, a plugin's): its definitions, results and how a missing one is logged and
// counted. v54: the type is tfe_api.h's TfeSigTable (plugins pass theirs through api->SigResolve); missPre / missPost /
// counts may be NULL (nothing around the line; every entry counts).
typedef TfeSigTable SigTable;
static const char *SigNoText(const char *name) { (void)name; return ""; }

// Resolves every entry of table t for module mod (0 exe, 1 miss05) loaded at base. Returns the number of counted entries
// not found (each missing entry is 0; its user checks).
static int SigResolveTable(const SigTable *t, unsigned char *base, int mod)
{
    unsigned tva, tsize;
    if (!SigText(base, &tva, &tsize)) { Log("sigs: no .text section"); return t->count; }
    unsigned isize = ((IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew))->OptionalHeader.SizeOfImage;
    const int N = t->count;
    const char *(*missPre)(const char *) = t->missPre ? t->missPre : SigNoText, *(*missPost)(const char *) = t->missPost ? t->missPost : SigNoText;
    #define SIG_COUNTS(nm) (!t->counts || t->counts(nm))
    const SigDef *defs = t->defs;
    unsigned *rva = t->rva;
    SigPat (*pats)[2] = (SigPat (*)[2])calloc((size_t)N, sizeof *pats);
    int *pend = (int *)calloc((size_t)N * 2, sizeof *pend);
    unsigned (*found)[2] = (unsigned (*)[2])calloc((size_t)N, sizeof *found);
    int (*count)[2] = (int (*)[2])calloc((size_t)N, sizeof *count);
    char (*parsed)[2] = (char (*)[2])calloc((size_t)N, sizeof *parsed);
    short *next = (short *)calloc((size_t)N * 2, sizeof *next);
    int npend = 0, missing = 0, scanned = 0;
    if (!pats || !pend || !found || !count || !parsed || !next) {
        free(pats); free(pend); free(found); free(count); free(parsed); free(next);
        Log("sigs: out of memory"); return N;
    }
    for (int i = 0; i < N; i++) {
        const SigDef *d = &defs[i];
        count[i][0] = count[i][1] = 0;
        if (d->mod != mod) continue;
        rva[i] = 0;
        for (int k = 0; k < 2; k++) {
            const char *s = k ? d->pat2 : d->pat;
            unsigned at = k ? d->at2 : d->at;
            if (!s) continue;
            if (!SigParse(s, &pats[i][k])) { Log("sigs: %s: bad pattern", d->name); continue; }
            parsed[i][k] = 1;
            if (at >= tva && at + pats[i][k].n <= tva + tsize && SigMatch(base + at, &pats[i][k])) { found[i][k] = at; count[i][k] = 1; }
            else pend[npend++] = i * 2 + k;
        }
    }
    if (npend) {   // a hint missed: not the checked build, so EVERY pattern is searched and has to occur exactly once
        npend = 0;     // (a short pattern still matching at its old place could otherwise be a leftover of moved code)
        for (int i = 0; i < N; i++)
            for (int k = 0; k < 2; k++)
                if (defs[i].mod == mod && parsed[i][k]) { count[i][k] = 0; pend[npend++] = i * 2 + k; }
    }
    if (npend) {   // one pass over the code for all of them
        scanned = npend;
        static short heads[65536];   // DllMain / a mission DLL's load: one resolve at a time
        memset(heads, -1, sizeof heads);
        for (int j = 0; j < npend; j++) {
            SigPat *p = &pats[pend[j] / 2][pend[j] % 2];
            int key = p->b[p->q] | (p->b[p->q + 1] << 8);
            next[pend[j]] = heads[key]; heads[key] = (short)pend[j];
        }
        unsigned char *code = base + tva;
        for (unsigned x = 0; x + 1 < tsize; x++) {
            short e = heads[code[x] | (code[x + 1] << 8)];
            for (; e >= 0; e = next[e]) {
                SigPat *p = &pats[e / 2][e % 2];
                if ((int)x < p->q || x - p->q + p->n > tsize) continue;
                unsigned at = x - p->q;
                if (SigMatch(code + at, p)) { found[e / 2][e % 2] = tva + at; count[e / 2][e % 2]++; }
            }
        }
    }
    for (int i = 0; i < N; i++) {
        const SigDef *d = &defs[i];
        if (d->mod != mod) continue;
        if (count[i][0] != 1) { Log("%ssigs: %s: found %d times%s", missPre(d->name), d->name, count[i][0], missPost(d->name)); if (SIG_COUNTS(d->name)) missing++; continue; }
        unsigned v = d->kind == 0 ? found[i][0] + d->off : SigData(base, d->kind, found[i][0], d->dispOff, d->end, d->addend);
        if (d->kind == 3 ? (v == 0 || v >= 0x100000) : v >= isize) {   // v41: an offset is never 0 or negative here
            Log("%ssigs: %s: %X is %s%s", missPre(d->name), d->name, v, d->kind == 3 ? "no plausible structure offset" : "outside the module", missPost(d->name));
            if (SIG_COUNTS(d->name)) missing++;
            continue;
        }
        if (d->pat2 && count[i][1] == 1) {   // a second reference, if it is still there, has to agree
            unsigned v2 = SigData(base, d->kind, found[i][1], d->dispOff2, d->end2, d->addend);
            if (v2 != v) { Log("%ssigs: %s: references disagree (%X / %X)%s", missPre(d->name), d->name, v, v2, missPost(d->name)); if (SIG_COUNTS(d->name)) missing++; continue; }
        }
        rva[i] = v;
        if (v != d->hint) Log("sigs: %s %s %X (was %X in the checked build)", d->name, d->kind == 3 ? "is" : "at", v, d->hint);
    }
    Log("sigs: %s, module %d: %s, %d address(es) not found", t->what, mod,
        scanned ? "a hint missed - every pattern searched for" : "all at their hints", missing);
    free(pats); free(pend); free(found); free(count); free(parsed); free(next);
    #undef SIG_COUNTS
    return missing;
}


// Fills the displacement of a RIP-relative instruction at code address at (instruction length len, disp32 at
// dispOff) into buf so it points at the game address rva: the expected bytes of a check, or new ones of a patch.
static void SigRip(unsigned char *buf, const unsigned char *at, int dispOff, int len, unsigned char *base, unsigned rva)
{
    *(int *)(buf + dispOff) = (int)((long long)(base + rva) - (long long)(at + len));
}

// --- the engine's own table (tfe_sigs.h) --------------------------------------------------------------------------
// Every entry belongs to an engine feature: one not found switches that feature off (logged), nothing else. Co-op
// (tfc_sigs.c) checks the ones it uses itself.
static const char *EngineSigFeature(const char *name)
{
    static const struct { const char *sig, *feature; } feat[] = {
        { "RVA_ZIP_LOAD", "the Mods-page pictures" }, { "RVA_RML_LOADTEX", "the Mods-page pictures" },
        { "RVA_OVL_DESTROY_ZERO", "the overlay destroy fix" },
        { "RVA_OVL_CREATE", "256 overlay items" },
        { "RVA_OVL_GETBITMAP", "1024 overlay bitmaps" },
        { "RVA_DDS32_SWAP", "the 32-bit .dds fix" },
        { "RVA_OVLSRV_PTR", "safe overlay handler removal" },
        { "RVA_MAP_CLAMP", "map pages in any order" },
        { "RVA_SQ_API_INIT", "TfEngine for scripts" }, { "RVA_SQ_REGSERVICE", "TfEngine for scripts" },
        { "RVA_SQ_STRCREATE", "TfEngine for scripts" }, { "RVA_SQ_VM_PTR", "TfEngine for scripts" },
        { "RVA_SCRIPTMAN_PTR", "keys for mods' actions" }, { "RVA_PLAYER_OBJ", "keys for mods' actions" }, { "RVA_GAME_ALLOC", "keys for mods' actions" }, { "RVA_BINDSVC_PTR", "keys for mods' actions" }, { "RVA_FN_SAVECONFIG", "keys for mods' actions" },
        { "RVA_2D_QUADS", "soft edges in overlay items" }, { "RVA_HW2D_ITEM_CALL", "soft edges in overlay items" }, { "RVA_OVL_COMPOSITE", "soft edges in overlay items" },
        { "RVA_OVL_TEARDOWN", "overlay items through menus" }, { "RVA_GAME_SETUP", "overlay items through menus" },
        { "RVA_OVL_PASS", "overlay items keep their pictures" }, { "RVA_OVL_RPASS", "overlay items keep their pictures" },
        { "RVA_HW2D_TARGET", "overlay pictures past 15 a frame" },
        { "RVA_HW2D_FLUSH_CALL", "overlay pictures past 15 a frame" },
        { "RVA_HW2D_RESET", "overlay pictures past 15 a frame" },
        { "RVA_FN_SHOP_ICON_CLAIM", "the shop icon fix" }, { "RVA_SHOP_ICON_SLOTS", "the shop icon fix" }, { "RVA_LOADOUT_DIRTY", "the shop icon fix" },
        { "RVA_FN_LOADOUT_ADD", "the shop lists" }, { "RVA_LOADOUT_LISTS", "the shop lists" }, { "RVA_FN_LOADOUT_LIST", "the shop lists" },
        { "RVA_OBJSRV_PTR", "the shop lists" }, { "RVA_SQ_INHERITS_CALL", "the shop lists" },
        { "RVA_RMLFILE_VT", "the menu files" },
        { "RVA_KEX_CONSOLE_FN", "the Kex console commands" }, { "OFF_KEX_HEAD", "the Kex console commands" },
        { "OFF_KEX_TAIL", "the Kex console commands" }, { "RVA_KEX_ARGS_PTR", "the Kex console commands" },
        { "RVA_CMD_SETS", "the Dark console commands" }, { "RVA_CMD_TABLE", "the Dark console commands" }, { "RVA_CMD_COUNTS", "the Dark console commands" },
        { "RVA_IID_QUESTDATA", "quest values" }, { "RVA_SERVICE_MGR", "the game's services" },
        { "RVA_LUA_STATE_PTR", "tfe_call for the menus" }, { "RVA_LUA_SETSTR", "tfe_call for the menus" },
        { "RVA_LUA_STRNEW", "tfe_call for the menus" }, { "RVA_LUA_CHECKSTACK", "tfe_call for the menus" },
        { "RVA_FN_LANG_GET", "mods' text in every language" }, { "RVA_FN_LANG_RELOAD", "mods' text in every language" },
        { "RVA_FN_LANG_FILE", "mods' text in every language" },
        { "RVA_RML_CTX_UPDATE", "the page event \"ready\"" }, { "RVA_RML_VIEWS_UPDATE", "the page event \"ready\"" },
        { "RVA_RML_DISPATCH", "the page event \"ready\"" }, { "RVA_RML_EVSPECS", "the page event \"ready\"" },
        { "OFF_CTX_ROOT", "the page event \"ready\"" }, { "OFF_ELEM_KIDS", "the page event \"ready\"" }, { "OFF_ELEM_NONDOM", "the page event \"ready\"" },
        { "RVA_IID_LOOP", "mission events for scripts" }, { "RVA_LOOP_ENDDESC", "mission events for scripts" },
        { "RVA_END_NEXT", "mission events for scripts" }, { "RVA_FN_LOADSAVE", "mission events for scripts" },
        { "RVA_SIM_TIME_MS", "mission events for scripts" }, { "RVA_FN_SIMTIME_MSG", "mission events for scripts" },
        { "RVA_PLAYER_MODE_PTR", "mission events for scripts" }, { "OFF_PMODE_MODE", "mission events for scripts" },
    };
    for (int i = 0; i < (int)(sizeof feat / sizeof feat[0]); i++) if (strcmp(name, feat[i].sig) == 0) return feat[i].feature;
    return "an engine feature";
}
static const char *EngineSigPre(const char *name) { (void)name; return ""; }
static const char *EngineSigPost(const char *name)
{
    static char buf[96];
    _snprintf_s(buf, sizeof buf, _TRUNCATE, " (off: %s)", EngineSigFeature(name));
    return buf;
}
static int EngineSigCounts(const char *name) { (void)name; return 1; }   // the count is only logged: each feature checks its own
static const SigTable g_tfeSigTable = { "engine", g_tfeSigDefs, TFE_SIG_COUNT, g_tfeSigRva, EngineSigPre, EngineSigPost, EngineSigCounts };

// The engine's exe entries, resolved once (DllMain: EngineFeatures, or co-op's start-up first). Returns how many are missing.
static int EngineSigsExe(void)
{
    static int done, missing;
    if (!done) {
        done = 1;
        __try { missing = SigResolveTable(&g_tfeSigTable, (unsigned char *)GetModuleHandleW(NULL), 0); }
        __except (EXCEPTION_EXECUTE_HANDLER) { missing = TFE_SIG_COUNT; Log("sigs: the game's code isn't readable"); }
    }
    return missing;
}
