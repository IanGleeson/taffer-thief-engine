// tfe_main.c: Taffer's Engine on its own - dxgi.dll without Taffer's Co-op (v53). Build:
//   cl /nologo /O2 /W3 /LD tfe_main.c /Fe:dxgi.dll /link /NOLOGO
// The same engine files as the co-op build (tfe_core.c: dxgi exports, log, addresses, code patches, services, commands,
// settings; tfe_fixes.c: the engine features), no network code. Its log is tfengine_<process id>.log in the game's
// Saved Games folder (every start; tfengine_debug.txt in that folder adds the detailed lines).
#include <windows.h>
#include <math.h>
#include <intrin.h>
#include <stdio.h>
#include <string.h>
#include <share.h>
#include <tlhelp32.h>
#include <stdlib.h>
#include <stddef.h>

#define TFE_LOG_NAME "tfengine"
#include "tfe_core.c"
#include "tfe_fixes.c"

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        EngineInit(inst);
        OpenLog();
        g_verbose = FlagFile("tfengine_debug.txt");
        Log("Taffer's Engine dxgi.dll v%d loaded, image base %p", TFE_VERSION, g_exe);
        Log("start-up: Saved Games folder %s", SaveDir());
        EngineFeatures();
        g_loaderPhase = 0;
    }
    return TRUE;
}
