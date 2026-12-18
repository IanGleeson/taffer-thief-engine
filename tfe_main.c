// tfe_main.c: Taffer's Engine, the dxgi.dll (1.4.0). Build (x64 Native Tools / vcvars64):
//   cl /nologo /O2 /W3 /LD tfe_main.c /Fe:dxgi.dll /link /NOLOGO
// tfe_core.c: dxgi exports, logs, addresses, code changes and shared hooks, services, commands, settings;
// tfe_plugins.c: the plugins in <game>\tfengine\plugins (tfe_api.h), loaded before the game's own code runs;
// tfe_fixes.c: the engine's features. No network code. The log is tfengine_<process id>.log in the game's Saved Games
// folder (every start; tfengine_debug.txt in that folder adds the detailed lines).
#include <windows.h>
#include <math.h>
#include <intrin.h>
#include <stdio.h>
#include <string.h>
#include <share.h>
#include <tlhelp32.h>
#include <stdlib.h>
#include <stddef.h>
#include <ctype.h>

#include "tfe_core.c"
#include "tfe_plugins.c"
#include "tfe_fixes.c"

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        EngineInit(inst);
        OpenLog();
        g_verbose = g_engLog.verbose = FlagFile("tfengine_debug.txt");
        Log("Taffer's Engine %s loaded (plugin interface %d), image base %p", TFE_VERSION, TFE_API_VERSION, g_exe);
        Log("start-up: Saved Games folder %s", SaveDir());
        if (g_pathLossy) Log("ERROR start-up: a folder path has characters outside this PC's code page ('?' above) - files there can't be used");
        FwdInit();   // v63: dxgi.dll's exports aimed (the next dxgi.dll, or Windows' own) before any of the game's code
        EngineFeatures();
        if (!(g_tfeFeat & FEAT_MENU)) {   // (review) no menu-file hook, so no TFE_EV_MENUS: plugins' commands go in when asked
            g_menusUp = 1;
            Log("plugins: no menus event in this game build - plugins add their commands themselves, on the game thread");
        }
        // v54: the plugins load from the game's entry point (no loader lock there); until then no game code runs, so
        // code changes skip pausing threads (g_loaderPhase stays 1 until PluginsLoadAll is done)
        if (!PluginsHook()) g_loaderPhase = 0;
    }
    return TRUE;
}
