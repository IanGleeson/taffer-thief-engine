// hello.c: an example plugin for Taffer's Engine (plugin interface 1).
//
// What it shows:
//  - checking the interface version and naming the plugin (SetInfo);
//  - logging (to the engine's log, as "[hello] ...");
//  - a setting of its own (tfengine.txt: hello.greeting=...);
//  - a Kex console command (type "hello some words" in the ~ console, or kex.execute("hello ...") from a menu page);
//  - a Dark console command for scripts (Debug.Command("hello_dark", "text") in Squirrel);
//  - events: the menus coming up, and each shop list as it is built;
//  - a function for the menus' Lua: tfe_call("hello.greet", "Garrett") returns "Hello, Garrett" (interface 2);
//  - a shared hook: the shop's list builder, which the engine wraps already (shop sort). Both wrappers run: this one
//    first (it went in last), then the engine's, then the game's.
//
// It needs Taffer's Engine 1.3.0 or later (plugin interface 2).
// Build (x64 Native Tools / vcvars64), from this folder:
//   cl /nologo /O2 /W4 /LD /I..\.. hello.c /Fe:hello.dll /link /NOLOGO
// Install: <game>\tfengine\plugins\hello.dll. Its lines are in Saved Games\Nightdive Studios\Thief Remastered\
// tfengine_<process id>.log.
#include <windows.h>
#include <stdio.h>
#include "tfe_api.h"

static const TfeApi *api;
static TfePlugin *me;
static char greeting[64];
#define LOG(...) api->Log(me, __FILE__, __LINE__, __VA_ARGS__)

// --- commands ---
static void HelloKex(void)
{
    char args[256];
    api->KexArgs(args, sizeof args);
    LOG("%s: %s", greeting, args[0] ? args : "(no words)");
}
static void HelloDark(const char *arg)
{
    LOG("a script says: %s", arg ? arg : "");
}
static TfeKexCmd kexCmds[] = { { "hello", NULL, HelloKex, NULL } };
static TfeDarkCmd darkCmds[] = { { "hello_dark", 5, 0, (void *)HelloDark, "hello_dark <text>: writes the text to the log", 0xFFFFFFFFull } };

// --- a function for the menus' Lua: tfe_call("hello.greet", name) ---
static int Greet(int argc, const char *const *argv, char *out, size_t outSize, void *user)
{
    (void)user;
    _snprintf_s(out, outSize, _TRUNCATE, "%s, %s", greeting, argc > 0 && argv[0] ? argv[0] : "taffer");
    return 1;
}

// --- events ---
static void OnMenus(int event, void *data, void *user)
{
    (void)event; (void)data; (void)user;
    LOG("the menus are up");
}
static void OnShopList(int event, void *data, void *user)
{
    (void)event; (void)user;
    LOG("shop list %d built", *(int *)data);
}

// --- a shared hook: the shop's list builder, void Build(void *, int kind, int container) ---
typedef void (*BuildFn)(void *, int, int);
static BuildFn volatile buildNext;
static void BuildWrap(void *a, int kind, int container)
{
    LOG("list builder: list %d, container %d", kind, container);
    buildNext(a, kind, container);
}
static const unsigned char BUILD_BYTES[5] = { 0x48, 0x89, 0x5C, 0x24, 0x18 };   // mov [rsp+18h], rbx

TFE_PLUGIN_EXPORT int TfePluginLoad(const TfeApi *a, TfePlugin *self)
{
    if (a->version < TFE_API_VERSION) return 0;   // an older engine: change nothing
    api = a; me = self;
    api->SetInfo(me, "Hello (example)", "1.0.0");
    api->Setting(me, "greeting", greeting, sizeof greeting, "Hello");
    LOG("loaded; Taffer's Engine %s, game folder %s", api->engineVersion, api->gameDir);
    api->AddKexCmds(me, kexCmds, 1);    // kept until the console exists, then added
    api->AddDarkCmds(me, darkCmds, 1);
    api->On(me, TFE_EV_MENUS, OnMenus, NULL);
    api->On(me, TFE_EV_SHOP_LIST, OnShopList, NULL);
    api->LuaFunction(me, "greet", Greet, NULL);
    unsigned rva = api->EngineAddr("RVA_FN_LOADOUT_LIST");
    if (rva && api->Wrap(me, api->exe + rva, BUILD_BYTES, sizeof BUILD_BYTES, (void *)BuildWrap, (void *volatile *)&buildNext, "hello (shop list builder)"))
        LOG("the shop's list builder is wrapped");
    return 1;
}
