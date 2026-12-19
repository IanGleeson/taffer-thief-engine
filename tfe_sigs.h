// tfe_sigs.h - written by make_sigs.py (tfe_sigs.txt): do not edit. Patterns made from Thief1Remastered.exe 6B10AA78,
// checked against 6B1C7F6F (hints = the addresses in that build, tried first).
// kind 0: code, address = match + off. kind 1: data, address = match + end + disp32 at match + dispOff (+ addend);
// kind 2: data read image-base-relative ([reg+reg*4+disp32]), address = disp32 at match + dispOff (+ addend);
// kind 3: a structure offset, the signed disp8/disp32/imm32 at match + dispOff (end = its size, 1 or 4), hint =
// its value in the checked build; the proxy uses the value read from the code;
// pat2 (when present) is a second reference that has to agree. at/at2 = where the pattern starts and hint =
// the address, both in the checked build: tried first, the code is scanned only when they do not match.

enum {
    TFE_SIG_RVA_CMD_SETS,
    TFE_SIG_RVA_CMD_TABLE,
    TFE_SIG_RVA_CMD_COUNTS,
    TFE_SIG_RVA_SERVICE_MGR,
    TFE_SIG_RVA_IID_QUESTDATA,
    TFE_SIG_RVA_LOADOUT_DIRTY,
    TFE_SIG_RVA_FN_LOADOUT_LIST,
    TFE_SIG_RVA_KEX_CONSOLE_FN,
    TFE_SIG_RVA_KEX_ARGS_PTR,
    TFE_SIG_RVA_ZIP_LOAD,
    TFE_SIG_RVA_RML_LOADTEX,
    TFE_SIG_RVA_OVL_DESTROY_ZERO,
    TFE_SIG_RVA_OVL_CREATE,
    TFE_SIG_RVA_OVL_GETBITMAP,
    TFE_SIG_RVA_OVL_PASS,
    TFE_SIG_RVA_OVL_RPASS,
    TFE_SIG_RVA_OVL_TEARDOWN,
    TFE_SIG_RVA_GAME_SETUP,
    TFE_SIG_RVA_DDS32_SWAP,
    TFE_SIG_RVA_HW2D_TARGET,
    TFE_SIG_RVA_HW2D_FLUSH_CALL,
    TFE_SIG_RVA_HW2D_RESET,
    TFE_SIG_RVA_FN_SHOP_ICON_CLAIM,
    TFE_SIG_RVA_SHOP_ICON_SLOTS,
    TFE_SIG_RVA_FN_LOADOUT_ADD,
    TFE_SIG_RVA_LOADOUT_LISTS,
    TFE_SIG_RVA_OBJSRV_PTR,
    TFE_SIG_RVA_SQ_INHERITS_CALL,
    TFE_SIG_RVA_RMLFILE_VT,
    TFE_SIG_OFF_KEX_HEAD,
    TFE_SIG_OFF_KEX_TAIL,
    TFE_SIG_RVA_LUA_STATE_PTR,
    TFE_SIG_RVA_LUA_SETSTR,
    TFE_SIG_RVA_LUA_STRNEW,
    TFE_SIG_RVA_LUA_CHECKSTACK,
    TFE_SIG_RVA_OVLSRV_PTR,
    TFE_SIG_RVA_2D_QUADS,
    TFE_SIG_RVA_HW2D_ITEM_CALL,
    TFE_SIG_RVA_OVL_COMPOSITE,
    TFE_SIG_RVA_MAP_CLAMP,
    TFE_SIG_RVA_SQ_API_INIT,
    TFE_SIG_RVA_SQ_REGSERVICE,
    TFE_SIG_RVA_SQ_STRCREATE,
    TFE_SIG_RVA_SQ_VM_PTR,
    TFE_SIG_RVA_SCRIPTMAN_PTR,
    TFE_SIG_RVA_PLAYER_OBJ,
    TFE_SIG_RVA_GAME_ALLOC,
    TFE_SIG_RVA_BINDSVC_PTR,
    TFE_SIG_RVA_FN_SAVECONFIG,
    TFE_SIG_RVA_FN_LANG_GET,
    TFE_SIG_RVA_FN_LANG_RELOAD,
    TFE_SIG_RVA_FN_LANG_FILE,
    TFE_SIG_RVA_RML_CTX_UPDATE,
    TFE_SIG_RVA_RML_DISPATCH,
    TFE_SIG_RVA_RML_EVSPECS,
    TFE_SIG_OFF_CTX_ROOT,
    TFE_SIG_OFF_ELEM_KIDS,
    TFE_SIG_OFF_ELEM_NONDOM,
    TFE_SIG_RVA_RML_VIEWS_UPDATE,
    TFE_SIG_RVA_IID_LOOP,
    TFE_SIG_RVA_LOOP_ENDDESC,
    TFE_SIG_RVA_END_NEXT,
    TFE_SIG_RVA_FN_LOADSAVE,
    TFE_SIG_RVA_SIM_TIME_MS,
    TFE_SIG_RVA_FN_SIMTIME_MSG,
    TFE_SIG_RVA_PLAYER_MODE_PTR,
    TFE_SIG_OFF_PMODE_MODE,
    TFE_SIG_COUNT
};

#ifndef SIGDEF_DEFINED
#define SIGDEF_DEFINED
typedef struct { const char *name; unsigned char mod, kind; int off; const char *pat;
                 int dispOff, end, addend; const char *pat2; int dispOff2, end2; unsigned at, at2, hint; } SigDef;
#endif

static const SigDef g_tfeSigDefs[TFE_SIG_COUNT] = {
    { "RVA_CMD_SETS", 0, 1, 0, "8B 0D ?? ?? ?? ?? 81 F9 00 01 00 00 75 17 48 8D 15 ?? ?? ?? ?? B9 01 00 00 00 E8 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 4C 8D 05 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? 85 C9 7E 12 49 8B C0 48 39 10 74 3A FF C3", 2, 6, 0, "48 83 EC 20 8B 0D ?? ?? ?? ?? 81 F9 00 01 00 00 75 17 48 8D 15 ?? ?? ?? ?? B9 01 00 00 00 E8 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 33 FF", 6, 10, 0x19056Bu, 0x1A5F68u, 0x19C7CE8u },
    { "RVA_CMD_TABLE", 0, 1, 0, "4C 8D 05 ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ?? 85 C9 7E 12 49 8B C0 48 39 10 74 3A FF C3", 3, 7, 0, "4C 8D 0D ?? ?? ?? ?? 4C 8D 05 ?? ?? ?? ?? 85 C9 7E 18 49 8B D1 66 0F 1F 44 00 00 4C 39 02 74 39 FF C0 48 83 C2 08 3B C1 7C F1 48 63 C1 4D 89 04 C1 48 8D 15 ?? ?? ?? ?? C7 04 82 01 00 00 00 39 3D ?? ?? ?? ?? 75 0A C7 05 ?? ?? ?? ?? FF FF FF FF FF C1 89 0D ?? ?? ?? ?? E8 ?? ?? ?? ??", 3, 7, 0x190590u, 0x1A5F95u, 0x19E7600u },
    { "RVA_CMD_COUNTS", 0, 1, 0, "48 8D 15 ?? ?? ?? ?? C7 04 82 01 00 00 00 83 3D ?? ?? ?? ?? 00 75 0A C7 05 ?? ?? ?? ?? FF FF FF FF FF C1 89 0D ?? ?? ?? ?? C7 44 24 48 01 00 00 00", 3, 7, 0, "48 8D 15 ?? ?? ?? ?? C7 04 82 01 00 00 00 39 3D ?? ?? ?? ?? 75 0A C7 05 ?? ?? ?? ?? FF FF FF FF FF C1 89 0D ?? ?? ?? ?? E8 ?? ?? ?? ??", 3, 7, 0x1905BBu, 0x1A5FC6u, 0x19E7E00u },
    { "RVA_SERVICE_MGR", 0, 1, 0, "48 8B 0D ?? ?? ?? ?? 33 DB 48 89 05 ?? ?? ?? ??", 3, 7, 0, "48 8B 0D ?? ?? ?? ?? 48 85 C9 74 1C 48 8B 01 4C 8D 44 24 70 48 8D 15 ?? ?? ?? ?? FF 10 85 C0 75 07 48 8B 5C 24 70 EB 02 33 DB 48 89 5C 24 78 48 8B 03", 3, 7, 0x3F2E3u, 0x3F714u, 0xF6F8370u },
    { "RVA_IID_QUESTDATA", 0, 1, 0, "48 8D 15 ?? ?? ?? ?? FF 10 85 C0 75 07 48 8B 7C 24 30 EB 02 33 FF 48 89 7C 24 30 48 8B 07 48 8D 15 ?? ?? ?? ?? 48 8B CF FF 50 30", 3, 7, 0, "48 8D 15 ?? ?? ?? ?? FF 10 85 C0 75 07 48 8B 5C 24 38 EB 02 33 DB 48 89 5C 24 38 48 8B 03 48 8D 15 ?? ?? ?? ?? 48 8B CB FF 50 30", 3, 7, 0x295F97u, 0x296047u, 0xC8FC90u },
    { "RVA_LOADOUT_DIRTY", 0, 1, 0, "83 3D ?? ?? ?? ?? 00 74 0F E8 ?? ?? ?? ?? C7 05 ?? ?? ?? ?? 00 00 00 00", 2, 7, 0, "BA 02 00 00 00 E8 ?? ?? ?? ?? 33 C0 C7 05 ?? ?? ?? ?? 01 00 00 00", 14, 22, 0x2B1BB3u, 0x2B2944u, 0xF7232B8u },
    { "RVA_FN_LOADOUT_LIST", 0, 0, 0, "48 89 5C 24 18 89 54 24 10 48 89 4C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 D9", 0, 0, 0, 0, 0, 0, 0x2B1410u, 0, 0x2B1410u },
    { "RVA_KEX_CONSOLE_FN", 0, 0, 0, "40 53 48 83 EC 20 65 48 8B 04 25 58 00 00 00 BA 30 01 00 00 48 8B 08 8B 04 0A 39 05 ?? ?? ?? ?? 7E 70", 0, 0, 0, 0, 0, 0, 0x13E420u, 0, 0x13E420u },
    { "RVA_KEX_ARGS_PTR", 0, 1, 0, "48 83 EC 28 E8 ?? ?? ?? ?? 48 89 05 ?? ?? ?? ??", 12, 16, 0, "48 8B 05 ?? ?? ?? ?? 8B B0 2C 00 01 00 E8 ?? ?? ?? ?? 83 F8 01", 3, 7, 0xA5D0u, 0x60F4Fu, 0x19C7E90u },
    { "RVA_ZIP_LOAD", 0, 0, 0, "48 89 4C 24 08 56 57 41 56 48 81 EC D0 02 00 00", 0, 0, 0, 0, 0, 0, 0x49E070u, 0, 0x49E070u },
    { "RVA_RML_LOADTEX", 0, 0, 0, "48 89 5C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 50 F9 FF FF", 0, 0, 0, 0, 0, 0, 0x5B1FA0u, 0, 0x5B1FA0u },
    { "RVA_OVL_DESTROY_ZERO", 0, 0, 15, "0F 11 44 37 10 0F 11 44 37 20 0F 11 44 37 30 48 89 44 37 40", 0, 0, 0, 0, 0, 0, 0x45205Fu, 0, 0x45206Eu },
    { "RVA_OVL_CREATE", 0, 0, 0, "8B 1D ?? ?? ?? ?? 45 33 F6 41 8B F9 83 FB 40 0F 8D ?? ?? ?? ??", 0, 0, 0, 0, 0, 0, 0x45194Cu, 0, 0x45194Cu },
    { "RVA_OVL_GETBITMAP", 0, 0, 0, "4C 8D 3D ?? ?? ?? ?? 8B 3D ?? ?? ?? ?? 85 FF 7E 13", 0, 0, 0, 0, 0, 0, 0x45134Bu, 0, 0x45134Bu },
    { "RVA_OVL_PASS", 0, 0, 0, "8B 53 04 39 2B 74 46 89 2B 83 FA FF 74 15 48 8B 05 ?? ?? ?? ??", 0, 0, 0, 0, 0, 0, 0x452DF7u, 0, 0x452DF7u },
    { "RVA_OVL_RPASS", 0, 0, 0, "80 7C 2E 30 00 0F 84 ?? ?? ?? ?? 48 8B 04 2E F6 40 12 40", 0, 0, 0, 0, 0, 0, 0x33AD3Bu, 0, 0x33AD3Bu },
    { "RVA_OVL_TEARDOWN", 0, 0, 0, "8B 05 ?? ?? ?? ?? 8B FD 85 C0 7E 3F 48 8D 1D ?? ?? ?? ??", 0, 0, 0, 0, 0, 0, 0x433A39u, 0, 0x433A39u },
    { "RVA_GAME_SETUP", 0, 0, 0, "40 53 56 57 48 83 EC 50 8B F1 48 8B 3D ?? ?? ?? ??", 0, 0, 0, 0, 0, 0, 0x4336B0u, 0, 0x4336B0u },
    { "RVA_DDS32_SWAP", 0, 0, 0, "45 84 E4 74 08 48 8B CB E8 ?? ?? ?? ?? 44 8B 45 94", 0, 0, 0, 0, 0, 0, 0x9CDADFu, 0, 0x9CDADFu },
    { "RVA_HW2D_TARGET", 0, 0, 0, "4C 8B C9 45 33 C0 48 63 89 24 0E 00 00 85 C9 7E 14", 0, 0, 0, 0, 0, 0, 0x347170u, 0, 0x347170u },
    { "RVA_HW2D_FLUSH_CALL", 0, 0, 0, "48 8B 01 48 8B 15 ?? ?? ?? ?? FF 90 18 01 00 00", 0, 0, 0, 0, 0, 0, 0x16010Bu, 0, 0x16010Bu },
    { "RVA_HW2D_RESET", 0, 0, 0, "45 33 D2 48 8B D1 44 89 51 10 45 8B C2 45 8B CA", 0, 0, 0, 0, 0, 0, 0x346AB0u, 0, 0x346AB0u },
    { "RVA_FN_SHOP_ICON_CLAIM", 0, 0, 0, "48 89 5C 24 18 48 89 6C 24 20 56 57 41 55 41 56 41 57 48 83 EC 20 80 79 2C 00", 0, 0, 0, 0, 0, 0, 0x424330u, 0, 0x424330u },
    { "RVA_SHOP_ICON_SLOTS", 0, 1, 0, "48 8D 1D ?? ?? ?? ?? F3 0F 10 35 ?? ?? ?? ?? 48 8D 05 ?? ?? ?? ??", 3, 7, 0, "48 8D 1D ?? ?? ?? ?? 48 6B C8 38 44 89 5C 19 28", 3, 7, 0x421B62u, 0x4241A1u, 0x19D3480u },
    { "RVA_FN_LOADOUT_ADD", 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 10 48 89 74 24 18 48 89 7C 24 20 41 54 41 56 41 57 48 81 EC 80 00 00 00 8B DA", 0, 0, 0, 0, 0, 0, 0x2AEDE0u, 0, 0x2AEDE0u },
    { "RVA_LOADOUT_LISTS", 0, 1, 0, "48 8B 1D ?? ?? ?? ?? 48 3B DF 74 29 48 8D 4B 28", 3, 7, 0, "48 8D 0D ?? ?? ?? ?? 48 8B 51 08 48 3B 51 10 0F 84 ?? ?? ?? ??", 3, 7, 0x2AE8D9u, 0x2AEE29u, 0x14B0240u },
    { "RVA_OBJSRV_PTR", 0, 1, 0, "48 8B 0D ?? ?? ?? ?? 48 8D 54 24 60 48 8B 01 FF 50 60 8B 18 E9 ?? ?? ?? ?? 41 8B C8", 3, 7, 0, "48 8B 0D ?? ?? ?? ?? 48 8B 01 48 8D 55 40 FF 50 60", 3, 7, 0x2C8A3Bu, 0x2C94CCu, 0xF723398u },
    { "RVA_SQ_INHERITS_CALL", 0, 0, 0, "48 8B 0D ?? ?? ?? ?? 48 8B 01 44 8B C7 48 8D 54 24 70 FF 90 80 00 00 00", 0, 0, 0, 0, 0, 0, 0x2EC688u, 0, 0x2EC688u },
    { "RVA_RMLFILE_VT", 0, 1, 0, "48 8D 05 ?? ?? ?? ?? 48 89 06 EB 03 49 8B F7 48 89 75 BF", 3, 7, 0, 0, 0, 0, 0x5AF82Cu, 0, 0xC70DE8u },
    { "OFF_KEX_HEAD", 0, 3, 0, "48 89 98 ?? ?? ?? ?? 48 8B 88 48 00 01 00 48 85 C9", 3, 4, 0, 0, 0, 0, 0x1406C1u, 0, 0x10040u },
    { "OFF_KEX_TAIL", 0, 3, 0, "48 89 98 ?? ?? ?? ?? EB 66 48 8D 05 ?? ?? ?? ??", 3, 4, 0, 0, 0, 0, 0x1406D8u, 0, 0x10048u },
    { "RVA_LUA_STATE_PTR", 0, 1, 0, "48 8B 1D ?? ?? ?? ?? 48 8B 43 20 4C 8B 73 10 4C 2B 30", 3, 7, 0, "48 89 1D ?? ?? ?? ?? 48 83 C4 20 5B E9 ?? ?? ?? ?? 48 8B C8", 3, 7, 0x1DA4AEu, 0xAE454Eu, 0xF74D4A0u },
    { "RVA_LUA_SETSTR", 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 18 48 89 74 24 20 57 48 83 EC 30 48 8B F2", 0, 0, 0, 0, 0, 0, 0xAB6960u, 0, 0xAB6960u },
    { "RVA_LUA_STRNEW", 0, 0, 0, "48 89 5C 24 08 57 48 83 EC 20 4C 8B D2 B8 B3 CF 21 35", 0, 0, 0, 0, 0, 0, 0xAC6630u, 0, 0xAC6630u },
    { "RVA_LUA_CHECKSTACK", 0, 0, 0, "48 89 5C 24 08 48 89 74 24 10 57 48 83 EC 20 4C 8B 41 10", 0, 0, 0, 0, 0, 0, 0xAB5BE0u, 0, 0xAB5BE0u },
    { "RVA_OVLSRV_PTR", 0, 1, 0, "48 89 05 ?? ?? ?? ?? 48 85 C0 74 31 48 89 5D 18 4C 8D 45 18 48 8B 08 48 8D 15 ?? ?? ?? ?? 4C 8B 09 48 8B C8 41 FF D1 48 8B 4D 18 48 85 C9 74 0D 48 8B 01 FF 50 10 48 89 1D ?? ?? ?? ?? 83 3D ?? ?? ?? ?? 01", 3, 7, 0, "48 8B 0D ?? ?? ?? ?? 48 89 1D ?? ?? ?? ?? 48 85 C9 74 06 48 8B 01 FF 50 10 83 3D ?? ?? ?? ?? 02 48 89 1D ?? ?? ?? ?? 0F 85 ?? ?? ?? ??", 3, 7, 0x2E1AB9u, 0x2E212Du, 0xF7233A0u },
    { "RVA_2D_QUADS", 0, 0, 0, "48 89 4C 24 08 53 48 83 EC 50 8B 05 ?? ?? ?? ?? 48 8B DA 85 C0 0F 84 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 3B C8 74 0B 2B C1 83 F8 03", 0, 0, 0, 0, 0, 0, 0x119BC0u, 0, 0x119BC0u },
    { "RVA_HW2D_ITEM_CALL", 0, 0, 0, "E8 ?? ?? ?? ?? 49 8B 06 49 8B CE FF 50 58 FF C7", 0, 0, 0, 0, 0, 0, 0x347356u, 0, 0x347356u },
    { "RVA_OVL_COMPOSITE", 0, 0, 0, "48 8B C4 53 41 57 48 81 EC 98 00 00 00 80 79 29 00", 0, 0, 0, 0, 0, 0, 0x33AAB0u, 0, 0x33AAB0u },
    { "RVA_MAP_CLAMP", 0, 0, 0, "8B 0D ?? ?? ?? ?? 8B 05 ?? ?? ?? ?? 3B C8 7C 0F", 0, 0, 0, 0, 0, 0, 0x2B6490u, 0, 0x2B6490u },
    { "RVA_SQ_API_INIT", 0, 0, 0, "40 53 56 57 48 83 EC 30 48 8B 3D ?? ?? ?? ?? 48 8D 15 ?? ?? ?? ??", 0, 0, 0, 0, 0, 0, 0x2DB3E0u, 0, 0x2DB3E0u },
    { "RVA_SQ_REGSERVICE", 0, 0, 0, "48 89 5C 24 10 48 89 74 24 18 57 41 56 41 57 48 83 EC 20 4C 8B FA", 0, 0, 0, 0, 0, 0, 0x3294E0u, 0, 0x3294E0u },
    { "RVA_SQ_STRCREATE", 0, 0, 0, "48 89 5C 24 10 48 89 6C 24 18 56 57 41 54 41 56 41 57 48 83 EC 20 41 8B F0", 0, 0, 0, 0, 0, 0, 0xA16A90u, 0, 0xA16A90u },
    { "RVA_SQ_VM_PTR", 0, 1, 0, "48 83 3D ?? ?? ?? ?? 00 74 62 48 8B 05 ?? ?? ?? ??", 3, 8, 0, "48 8B 1D ?? ?? ?? ?? 48 8B CB C6 05 ?? ?? ?? ?? 00", 3, 7, 0x2C7DD8u, 0x2C7F66u, 0x157B7C0u },
    { "RVA_SCRIPTMAN_PTR", 0, 1, 0, "48 8B 0D ?? ?? ?? ?? 48 8B 01 4C 8B 90 D0 00 00 00 44 89 7C 24 40", 3, 7, 0, "48 8B 0D ?? ?? ?? ?? 48 8B 01 4C 8B 90 D0 00 00 00 C7 44 24 40 04 00 00 00", 3, 7, 0x2C8DBCu, 0x2C91ECu, 0xF7258D0u },
    { "RVA_PLAYER_OBJ", 0, 1, 0, "8B 15 ?? ?? ?? ?? 85 D2 0F 84 ?? ?? ?? ?? 49 63 87 DC 09 00 00", 2, 6, 0, "44 8B 25 ?? ?? ?? ?? EB 10 49 8B 45 00 49 8B CD", 3, 7, 0x45768u, 0x47240u, 0xF721CF8u },
    { "RVA_GAME_ALLOC", 0, 1, 0, "48 8B 05 ?? ?? ?? ?? 48 8B 94 24 98 00 00 00 48 8D 0D ?? ?? ?? ?? FF 50 28 90 48 8D 4C 24 30 E8 ?? ?? ?? ?? 90 48 85 FF 74 0A 48 8B 07 48 8B CF FF 50 10 90 83 7B 44 00", 3, 7, 0, "48 8B 05 ?? ?? ?? ?? 48 8B 55 58 48 8D 0D ?? ?? ?? ?? FF 50 28", 3, 7, 0x5A6A7u, 0x5AAE8u, 0x14B7DC0u },
    { "RVA_BINDSVC_PTR", 0, 1, 0, "48 8B 0D ?? ?? ?? ?? 48 8B 01 48 8D 15 ?? ?? ?? ?? FF 50 60 48 8B C8 E8 ?? ?? ?? ?? 85 C0", 3, 7, 0, "48 81 C4 50 01 00 00 5F C3 48 8B 0D ?? ?? ?? ??", 12, 16, 0x15FF56u, 0x16DB31u, 0x157CB98u },
    { "RVA_FN_SAVECONFIG", 0, 0, 0, "48 89 5C 24 10 48 89 74 24 18 55 57 41 56 48 8D 6C 24 D0 48 81 EC 30 01 00 00 48 8B 05 ?? ?? ?? ??", 0, 0, 0, 0, 0, 0, 0x295BD0u, 0, 0x295BD0u },
    { "RVA_FN_LANG_GET", 0, 0, 0, "40 53 48 83 EC 20 65 48 8B 04 25 58 00 00 00 BA 30 01 00 00 48 8B 08 8B 04 0A 39 05 ?? ?? ?? ?? 7E 77", 0, 0, 0, 0, 0, 0, 0x3814B0u, 0, 0x3814B0u },
    { "RVA_FN_LANG_RELOAD", 0, 0, 0, "48 89 5C 24 18 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 60 FF FF FF", 0, 0, 0, 0, 0, 0, 0x296E0u, 0, 0x296E0u },
    { "RVA_FN_LANG_FILE", 0, 0, 0, "4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 E1 48 81 EC B8 00 00 00 49 8B F8", 0, 0, 0, 0, 0, 0, 0x2A2D0u, 0, 0x2A2D0u },
    { "RVA_RML_CTX_UPDATE", 0, 0, 0, "48 89 5C 24 20 56 57 41 57 48 83 EC 30 F3 0F 10 51 30", 0, 0, 0, 0, 0, 0, 0x829F20u, 0, 0x829F20u },
    { "RVA_RML_DISPATCH", 0, 0, 0, "48 89 5C 24 10 4C 89 4C 24 20 4C 89 44 24 18 48 89 4C 24 08 55 56 57 41 54 41 55 41 56 41 57 48 8D AC 24 70 F0 FF FF", 0, 0, 0, 0, 0, 0, 0x88E4A0u, 0, 0x88E4A0u },
    { "RVA_RML_EVSPECS", 0, 1, 0, "48 8B 05 ?? ?? ?? ?? 4C 8B 00 48 8B 48 08 49 2B C8 48 B8 AB AA AA AA AA AA AA 2A 48 F7 E9 48 C1 FA 03 48 8B C2 48 C1 E8 3F 48 03 D0 4C 3B CA 73 0D 4B 8D 14 49 48 C1 E2 04 49 03 D0 EB 03 49 8B D0 44 8B 4A 2C", 3, 7, 0, "48 8B C8 E8 ?? ?? ?? ?? 48 8B 05 ?? ?? ?? ?? 4C 8B 00", 11, 15, 0x1E364Au, 0x2768BEu, 0x19D72D8u },
    { "OFF_CTX_ROOT", 0, 3, 0, "49 8B 8F ?? ?? ?? ?? 48 8B 59 18 48 8B 51 20 48 2B D3", 3, 4, 0, 0, 0, 0, 0x82A110u, 0, 0xE0u },
    { "OFF_ELEM_KIDS", 0, 3, 0, "48 8B 59 ?? 48 8B 51 20 48 2B D3 48 C1 FA 03 8B C2 2B 41 30 3B F0 7D 71", 3, 1, 0, 0, 0, 0, 0x82A117u, 0, 0x18u },
    { "OFF_ELEM_NONDOM", 0, 3, 0, "2B 41 ?? 3B F0 7D 71 48 85 FF 78 0A 3B F2 7D 06", 2, 1, 0, 0, 0, 0, 0x82A128u, 0, 0x30u },
    { "RVA_RML_VIEWS_UPDATE", 0, 0, 0, "4C 89 44 24 18 48 89 54 24 10 48 89 4C 24 08 55 53 56 57 41 54 41 55 41 56 41 57 48 8D 6C 24 E1 48 81 EC B8 00 00 00 4C 8B E9", 0, 0, 0, 0, 0, 0, 0x903A20u, 0, 0x903A20u },
    { "RVA_IID_LOOP", 0, 1, 0, "48 8D 15 ?? ?? ?? ?? FF 10 85 C0 75 05 48 8B 7C 24 30 48 89 7C 24 30 48 8B 07 48 8B CF FF 50 20 48 8B 0D ?? ?? ?? ??", 3, 7, 0, "48 8D 15 ?? ?? ?? ?? FF 10 85 C0 75 07 48 8B 5C 24 50 EB 02 33 DB 48 89 5C 24 50 48 8B 03 48 8B CB", 3, 7, 0x160568u, 0x1606DEu, 0xC8FCB0u },
    { "RVA_LOOP_ENDDESC", 0, 1, 0, "48 8D 05 ?? ?? ?? ?? 48 89 05 ?? ?? ?? ?? 48 8B 0D ?? ?? ?? ?? 48 85 C9 74 18 48 8B 01 4C 8D 45 67", 3, 7, 0, "4C 8D 05 ?? ?? ?? ?? BA 02 00 00 00 48 8B CB FF 50 40", 3, 7, 0x4348B5u, 0x439848u, 0xF57BF8u },
    { "RVA_END_NEXT", 0, 1, 0, "8B 15 ?? ?? ?? ?? 89 15 ?? ?? ?? ?? 8D 42 FF 83 F8 14", 2, 6, 0, "89 05 ?? ?? ?? ?? 48 8B 03 48 8B CB FF 50 10 90 48 8B 5C 24 30", 2, 6, 0x438090u, 0x4398BFu, 0x19D3BCCu },
    { "RVA_FN_LOADSAVE", 0, 0, 0, "48 89 5C 24 08 48 89 6C 24 20 56 57 41 56 48 81 EC 60 04 00 00", 0, 0, 0, 0, 0, 0, 0x440EC0u, 0, 0x440EC0u },
    { "RVA_SIM_TIME_MS", 0, 1, 0, "48 8B 05 ?? ?? ?? ?? 85 C9 74 04 3B C1 76 19 83 4B 70 02", 3, 7, 0, "8B 05 ?? ?? ?? ?? 48 8D 0D ?? ?? ?? ?? BD FF FF FF FF", 2, 6, 0x5DEADu, 0x18F363u, 0x19DE0C0u },
    { "RVA_FN_SIMTIME_MSG", 0, 0, 0, "40 55 53 56 57 41 56 48 8B EC 48 83 EC 60 4D 8B F0", 0, 0, 0, 0, 0, 0, 0x1ACCF0u, 0, 0x1ACCF0u },
    { "RVA_PLAYER_MODE_PTR", 0, 1, 0, "48 8B 0D ?? ?? ?? ?? F3 0F 58 C0 48 8B 5C 24 30", 3, 7, 0, "48 8B 05 ?? ?? ?? ?? 83 78 24 07 75 23 66 0F 1F 84 00 00 00 00 00", 3, 7, 0x160DF2u, 0x16DB0Au, 0xF721D00u },
    { "OFF_PMODE_MODE", 0, 3, 0, "8B 14 90 89 51 0C 80 7B 4E 00 75 05 E8 ?? ?? ?? ?? 8B 43 24 89 7B ??", 22, 1, 0, 0, 0, 0, 0x1A2106u, 0, 0x24u },
};

static unsigned g_tfeSigRva[TFE_SIG_COUNT];

#define RVA_CMD_SETS (g_tfeSigRva[TFE_SIG_RVA_CMD_SETS])
#define RVA_CMD_TABLE (g_tfeSigRva[TFE_SIG_RVA_CMD_TABLE])
#define RVA_CMD_COUNTS (g_tfeSigRva[TFE_SIG_RVA_CMD_COUNTS])
#define RVA_SERVICE_MGR (g_tfeSigRva[TFE_SIG_RVA_SERVICE_MGR])
#define RVA_IID_QUESTDATA (g_tfeSigRva[TFE_SIG_RVA_IID_QUESTDATA])
#define RVA_LOADOUT_DIRTY (g_tfeSigRva[TFE_SIG_RVA_LOADOUT_DIRTY])
#define RVA_FN_LOADOUT_LIST (g_tfeSigRva[TFE_SIG_RVA_FN_LOADOUT_LIST])
#define RVA_KEX_CONSOLE_FN (g_tfeSigRva[TFE_SIG_RVA_KEX_CONSOLE_FN])
#define RVA_KEX_ARGS_PTR (g_tfeSigRva[TFE_SIG_RVA_KEX_ARGS_PTR])
#define RVA_ZIP_LOAD (g_tfeSigRva[TFE_SIG_RVA_ZIP_LOAD])
#define RVA_RML_LOADTEX (g_tfeSigRva[TFE_SIG_RVA_RML_LOADTEX])
#define RVA_OVL_DESTROY_ZERO (g_tfeSigRva[TFE_SIG_RVA_OVL_DESTROY_ZERO])
#define RVA_OVL_CREATE (g_tfeSigRva[TFE_SIG_RVA_OVL_CREATE])
#define RVA_OVL_GETBITMAP (g_tfeSigRva[TFE_SIG_RVA_OVL_GETBITMAP])
#define RVA_OVL_PASS (g_tfeSigRva[TFE_SIG_RVA_OVL_PASS])
#define RVA_OVL_RPASS (g_tfeSigRva[TFE_SIG_RVA_OVL_RPASS])
#define RVA_OVL_TEARDOWN (g_tfeSigRva[TFE_SIG_RVA_OVL_TEARDOWN])
#define RVA_GAME_SETUP (g_tfeSigRva[TFE_SIG_RVA_GAME_SETUP])
#define RVA_DDS32_SWAP (g_tfeSigRva[TFE_SIG_RVA_DDS32_SWAP])
#define RVA_HW2D_TARGET (g_tfeSigRva[TFE_SIG_RVA_HW2D_TARGET])
#define RVA_HW2D_FLUSH_CALL (g_tfeSigRva[TFE_SIG_RVA_HW2D_FLUSH_CALL])
#define RVA_HW2D_RESET (g_tfeSigRva[TFE_SIG_RVA_HW2D_RESET])
#define RVA_FN_SHOP_ICON_CLAIM (g_tfeSigRva[TFE_SIG_RVA_FN_SHOP_ICON_CLAIM])
#define RVA_SHOP_ICON_SLOTS (g_tfeSigRva[TFE_SIG_RVA_SHOP_ICON_SLOTS])
#define RVA_FN_LOADOUT_ADD (g_tfeSigRva[TFE_SIG_RVA_FN_LOADOUT_ADD])
#define RVA_LOADOUT_LISTS (g_tfeSigRva[TFE_SIG_RVA_LOADOUT_LISTS])
#define RVA_OBJSRV_PTR (g_tfeSigRva[TFE_SIG_RVA_OBJSRV_PTR])
#define RVA_SQ_INHERITS_CALL (g_tfeSigRva[TFE_SIG_RVA_SQ_INHERITS_CALL])
#define RVA_RMLFILE_VT (g_tfeSigRva[TFE_SIG_RVA_RMLFILE_VT])
#define OFF_KEX_HEAD (g_tfeSigRva[TFE_SIG_OFF_KEX_HEAD])
#define OFF_KEX_TAIL (g_tfeSigRva[TFE_SIG_OFF_KEX_TAIL])
#define RVA_LUA_STATE_PTR (g_tfeSigRva[TFE_SIG_RVA_LUA_STATE_PTR])
#define RVA_LUA_SETSTR (g_tfeSigRva[TFE_SIG_RVA_LUA_SETSTR])
#define RVA_LUA_STRNEW (g_tfeSigRva[TFE_SIG_RVA_LUA_STRNEW])
#define RVA_LUA_CHECKSTACK (g_tfeSigRva[TFE_SIG_RVA_LUA_CHECKSTACK])
#define RVA_OVLSRV_PTR (g_tfeSigRva[TFE_SIG_RVA_OVLSRV_PTR])
#define RVA_2D_QUADS (g_tfeSigRva[TFE_SIG_RVA_2D_QUADS])
#define RVA_HW2D_ITEM_CALL (g_tfeSigRva[TFE_SIG_RVA_HW2D_ITEM_CALL])
#define RVA_OVL_COMPOSITE (g_tfeSigRva[TFE_SIG_RVA_OVL_COMPOSITE])
#define RVA_MAP_CLAMP (g_tfeSigRva[TFE_SIG_RVA_MAP_CLAMP])
#define RVA_SQ_API_INIT (g_tfeSigRva[TFE_SIG_RVA_SQ_API_INIT])
#define RVA_SQ_REGSERVICE (g_tfeSigRva[TFE_SIG_RVA_SQ_REGSERVICE])
#define RVA_SQ_STRCREATE (g_tfeSigRva[TFE_SIG_RVA_SQ_STRCREATE])
#define RVA_SQ_VM_PTR (g_tfeSigRva[TFE_SIG_RVA_SQ_VM_PTR])
#define RVA_SCRIPTMAN_PTR (g_tfeSigRva[TFE_SIG_RVA_SCRIPTMAN_PTR])
#define RVA_PLAYER_OBJ (g_tfeSigRva[TFE_SIG_RVA_PLAYER_OBJ])
#define RVA_GAME_ALLOC (g_tfeSigRva[TFE_SIG_RVA_GAME_ALLOC])
#define RVA_BINDSVC_PTR (g_tfeSigRva[TFE_SIG_RVA_BINDSVC_PTR])
#define RVA_FN_SAVECONFIG (g_tfeSigRva[TFE_SIG_RVA_FN_SAVECONFIG])
#define RVA_FN_LANG_GET (g_tfeSigRva[TFE_SIG_RVA_FN_LANG_GET])
#define RVA_FN_LANG_RELOAD (g_tfeSigRva[TFE_SIG_RVA_FN_LANG_RELOAD])
#define RVA_FN_LANG_FILE (g_tfeSigRva[TFE_SIG_RVA_FN_LANG_FILE])
#define RVA_RML_CTX_UPDATE (g_tfeSigRva[TFE_SIG_RVA_RML_CTX_UPDATE])
#define RVA_RML_DISPATCH (g_tfeSigRva[TFE_SIG_RVA_RML_DISPATCH])
#define RVA_RML_EVSPECS (g_tfeSigRva[TFE_SIG_RVA_RML_EVSPECS])
#define OFF_CTX_ROOT (g_tfeSigRva[TFE_SIG_OFF_CTX_ROOT])
#define OFF_ELEM_KIDS (g_tfeSigRva[TFE_SIG_OFF_ELEM_KIDS])
#define OFF_ELEM_NONDOM (g_tfeSigRva[TFE_SIG_OFF_ELEM_NONDOM])
#define RVA_RML_VIEWS_UPDATE (g_tfeSigRva[TFE_SIG_RVA_RML_VIEWS_UPDATE])
#define RVA_IID_LOOP (g_tfeSigRva[TFE_SIG_RVA_IID_LOOP])
#define RVA_LOOP_ENDDESC (g_tfeSigRva[TFE_SIG_RVA_LOOP_ENDDESC])
#define RVA_END_NEXT (g_tfeSigRva[TFE_SIG_RVA_END_NEXT])
#define RVA_FN_LOADSAVE (g_tfeSigRva[TFE_SIG_RVA_FN_LOADSAVE])
#define RVA_SIM_TIME_MS (g_tfeSigRva[TFE_SIG_RVA_SIM_TIME_MS])
#define RVA_FN_SIMTIME_MSG (g_tfeSigRva[TFE_SIG_RVA_FN_SIMTIME_MSG])
#define RVA_PLAYER_MODE_PTR (g_tfeSigRva[TFE_SIG_RVA_PLAYER_MODE_PTR])
#define OFF_PMODE_MODE (g_tfeSigRva[TFE_SIG_OFF_PMODE_MODE])
