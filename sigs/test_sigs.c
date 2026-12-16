// Offline test of the engine's address table (tfe_sigs.h): maps an exe as an image and resolves every pattern.
//   test_sigs.exe <Thief1Remastered.exe> [expected list: tfe_sigs.txt for the build the patterns were made from] [off]
//   off: compare only the structure offsets (OFF_*, kind 3) with the list - for a build whose addresses moved
// Build (x64 prompt): cl /nologo /O2 /W3 test_sigs.c
#include <windows.h>
#include <stdio.h>
#include <string.h>
static void Log(const char *fmt, ...) { va_list a; va_start(a, fmt); vprintf(fmt, a); va_end(a); printf("\n"); }
#include "../tfe_sigs.h"
#include "../tfe_sigs.c"
int main(int argc, char **argv)
{
    if (argc < 2) { printf("usage: test_sigs <exe> [list] [off]\n"); return 2; }
    HMODULE h = LoadLibraryExA(argv[1], NULL, LOAD_LIBRARY_AS_IMAGE_RESOURCE);
    if (!h) { printf("load failed %lu\n", GetLastError()); return 2; }
    unsigned char *base = (unsigned char *)((ULONG_PTR)h & ~(ULONG_PTR)3);
    DWORD t0 = GetTickCount();
    int miss = SigResolveTable(&g_tfeSigTable, base, 0);
    printf("missing %d, %lu ms\n", miss, GetTickCount() - t0);
    int bad = 0, offOnly = argc > 3 && !strcmp(argv[3], "off");
    if (argc > 2) {
        FILE *f = fopen(argv[2], "r"); char line[512];
        while (f && fgets(line, sizeof line, f)) {
            char name[128]; unsigned v;
            if (line[0] == '#' || sscanf(line, "%127s %x", name, &v) < 2) continue;
            for (int i = 0; i < TFE_SIG_COUNT; i++) if (!strcmp(g_tfeSigDefs[i].name, name) && (!offOnly || g_tfeSigDefs[i].kind == 3))
                if (g_tfeSigRva[i] != v) { printf("WRONG %s: %X, expected %X\n", name, g_tfeSigRva[i], v); bad++; }
        }
        if (f) fclose(f);
        printf("compared with %s: %d wrong\n", argv[2], bad);
    } else {
        for (int i = 0; i < TFE_SIG_COUNT; i++) if (g_tfeSigRva[i] != g_tfeSigDefs[i].hint) { printf("NOT HINT %s\n", g_tfeSigDefs[i].name); bad++; }
        printf("%d differ from the hints\n", bad);
    }
    return miss || bad;
}
