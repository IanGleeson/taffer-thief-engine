# etest.ps1: a fast in-game check of Taffer's Engine's menu side, in the test copy (D:\ThiefTest), driven in one go.
#
#   etest.ps1 [-Tag t] [-Dll <dxgi.dll>] [-Kpf <tfengine.kpf>] [-Plugins a.dll,b.dll] [-Mods x.kpf,y.kpf] [-NoCoop]
#             [-Steps main,extras,settings,ribbon,plugins,back] [-Attach] [-Keep]
#
#   Setup (not with -Attach): the dll as the test copy's dxgi.dll, the kpf as its mods\tfengine.kpf, the plugins into its
#   tfengine\plugins, the test mods into its mods\ (first in mod_path for the run); -NoCoop takes tfcoop out of mod_path for
#   the run. cam_mod.ini and tfengine.txt are backed up and put back afterwards; everything installed is removed (-Keep
#   leaves the game running and the files in place: run again with -Attach, then without -Keep... or close it and clean
#   up with -Steps none). Files in the test copy are deleted before anything is copied over them (they may be hardlinks to
#   the real install). The game starts from the exe in the test copy (no Steam).
#   Steps (each saves a window picture <Q>\et_<tag>_<step>.png and prints what it checked):
#     main      the main menu as it is
#     top       the focus moved to the main menu's first item, nothing pressed: shows the menu stops at the top (doesn't wrap),
#               which the other steps' counting relies on
#     extras    main menu -> Extras (from the top: Continue is never pressed)
#     settings  Extras -> Taffer's Engine (the link the extension adds before Back)
#     ribbon    settings page, Shop tab: Black Market ribbon off and back on, tfengine.txt read after each
#     plugins   settings page -> the Plugins tab
#     back      Esc back to the main menu
#   It only ever presses Enter on Extras and on the Taffer's Engine link, and loads no save.
param(
    [string]$Tag = 'et',
    [string]$Dll = '', [string]$Kpf = '', [string[]]$Plugins = @(), [string[]]$Mods = @(), [switch]$NoCoop,
    [string[]]$Steps = @('main', 'extras', 'settings', 'ribbon', 'plugins', 'back'),
    [switch]$Attach, [switch]$Keep
)
$ErrorActionPreference = 'Stop'
$SRC = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path          # the game folder (mods-src's parent)
$G = if ($env:TFCOOP_GAME) { $env:TFCOOP_GAME } else { 'D:\ThiefTest' }
if ($G -eq $SRC -or -not (Test-Path "$G\Thief1Remastered.exe")) { "no test copy at $G - run: python -I mods-src/_coop/make_testgame.py"; exit 1 }
$env:TFCOOP_GAME = $G
$SG = Join-Path $env:USERPROFILE 'Saved Games\Nightdive Studios\Thief Remastered'
$Q = Join-Path $env:TEMP 'tfcoop_runs'; New-Item -ItemType Directory -Force $Q | Out-Null
$CM = "$SG\cam_mod.ini"; $CMB = "$Q\cam_mod.ini.etest.bak"
$TE = "$SG\tfengine.txt"; $TEB = "$Q\tfengine.txt.etest.bak"; $TEN = "$Q\tfengine.txt.etest.none"
$MADE = "$Q\etest_installed.txt"   # what setup put in the test copy (for the cleanup; PowerShell names ignore case: no $made)
. (Join-Path $SRC 'mods-src\_coop\tools\tg.ps1')                          # tg in this process: no process start per key
$t0 = [Diagnostics.Stopwatch]::StartNew()

function Shot([string]$n) { tg wshot "$Q\et_${Tag}_$n.png" 1280 | Out-Null; "  picture: et_${Tag}_$n.png" }
function K([string]$k, [int]$n = 1, [int]$ms = 120) { tg key $k $n | Out-Null; Start-Sleep -Milliseconds $ms }
function Top([int]$down) { K up 9 60; if ($down) { K down $down 60 } }   # from the first item, whatever had the focus
function Setting([string]$key) {   # the value tfengine.txt has for key now (the last line counts)
    if (-not (Test-Path $TE)) { return '(no tfengine.txt)' }
    $v = '(not set)'; foreach ($l in [IO.File]::ReadAllLines($TE)) { if ($l -match "^\s*$key\s*=\s*(.*?)\s*$") { $v = $Matches[1] } }; return $v
}
function EngineLog { $f = Get-ChildItem "$SG\tfengine_*.log" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime | Select-Object -Last 1; return $f }

function Setup {
    if (Get-Process -Name Thief1Remastered -ErrorAction SilentlyContinue) { "Thief is running - close it first (or use -Attach)"; exit 1 }
    if ((Test-Path $CMB) -or (Test-Path $MADE)) { "an earlier etest run wasn't cleaned up: run etest.ps1 -Steps none first"; exit 1 }
    function Made([string]$f) { [IO.File]::AppendAllText($MADE, $f + "`r`n"); $script:installed += $f }   # recorded as it goes: a failed setup is cleaned up too
    $script:installed = @(); [IO.File]::WriteAllText($MADE, '')
    Copy-Item $CM $CMB -Force
    if (Test-Path $TE) { Copy-Item $TE $TEB -Force } else { [IO.File]::WriteAllText($TEN, '1') }
    if ($Dll) { Remove-Item "$G\dxgi.dll" -Force -ErrorAction SilentlyContinue; Copy-Item $Dll "$G\dxgi.dll"; Made 'dxgi.dll' }
    if ($Kpf) { Remove-Item "$G\mods\tfengine.kpf" -Force -ErrorAction SilentlyContinue; Copy-Item $Kpf "$G\mods\tfengine.kpf"; Made 'mods\tfengine.kpf' }
    if ($Plugins.Count) {
        New-Item -ItemType Directory -Force "$G\tfengine\plugins" | Out-Null; Made 'tfengine'
        foreach ($p in $Plugins) { Copy-Item $p "$G\tfengine\plugins\" -Force }
    }
    $t = [IO.File]::ReadAllText($CM); $pre = ''
    foreach ($m in $Mods) {
        $leaf = Split-Path $m -Leaf
        Remove-Item "$G\mods\$leaf" -Force -ErrorAction SilentlyContinue; Copy-Item $m "$G\mods\$leaf"; Made "mods\$leaf"
        $pre += 'kpf:/mods/' + [IO.Path]::GetFileNameWithoutExtension($m) + '+'
    }
    if ($pre) { $t = [regex]::Replace($t, '(?m)^mod_path ', 'mod_path ' + $pre) }
    if ($NoCoop) { $t = $t.Replace('kpf:/mods/tfcoop+', '') }
    [IO.File]::WriteAllText($CM, $t)
    [IO.File]::WriteAllText("$G\steam_appid.txt", '4200960'); Made 'steam_appid.txt'
    "setup: $($script:installed -join ', ')"
}
function Cleanup {
    Get-Process -Name Thief1Remastered -ErrorAction SilentlyContinue | Where-Object { $_.Path -like "$G*" } | ForEach-Object { Stop-Process -Id $_.Id -Force; $_.WaitForExit(10000) | Out-Null }
    Start-Sleep -Milliseconds 300
    if (Test-Path $MADE) { foreach ($f in [IO.File]::ReadAllLines($MADE)) { if ($f) { Remove-Item "$G\$f" -Recurse -Force -ErrorAction SilentlyContinue } }; Remove-Item $MADE -Force }
    if (Test-Path $CMB) { Copy-Item $CMB $CM -Force; Remove-Item $CMB -Force }
    if (Test-Path $TEB) { Copy-Item $TEB $TE -Force; Remove-Item $TEB -Force }
    elseif (Test-Path $TEN) { Remove-Item $TE, "$TE.new" -Force -ErrorAction SilentlyContinue; Remove-Item $TEN -Force }
    "cleanup: test copy and settings back as they were"
}

if ($Steps -contains 'none') { Cleanup; exit 0 }
try {
    if (-not $Attach) { Setup; tg start | Out-Null; "game at the main menu ($(tgTook))" }
    foreach ($s in $Steps) {
        "--- $s"
        switch ($s) {
            'main' { Shot main }
            'top' { Top 0; Shot top }                         # the focus at the first item (Continue), no Enter: checks the menu doesn't wrap
            'extras' { Top 5; K enter 1 1100; Shot extras }   # Continue, New Game, Load Game, Options, Intro, Extras
            'settings' {
                K down 9 60; K up 1 60                        # the last link is Back; the one above it is Taffer's Engine
                K enter 1 1100; Shot settings
            }
            'ribbon' {
                K down 1 150; $was = Setting 'shopRibbon'     # the Shop tab: Info boxes, then Black Market ribbon
                K right 1 400; $a = Setting 'shopRibbon'; Shot ribbon_changed
                K right 1 400; $b = Setting 'shopRibbon'
                "  tfengine.txt shopRibbon: $was -> $a -> $b"
            }
            'plugins' { K pgdn 2 400; Shot plugins }
            'back' { K esc 3 600; Shot back }
            default { "  (unknown step)" }
        }
    }
    $L = EngineLog
    if ($L) { "--- engine log $($L.Name): $((Select-String -Path $L.FullName -Pattern 'ERROR').Count) ERROR line(s)"; Select-String -Path $L.FullName -Pattern 'ERROR|Lua bridge|settings page' | ForEach-Object { '  ' + $_.Line } }
    "done in $("{0:N1}" -f $t0.Elapsed.TotalSeconds) s"
} finally {
    if (-not $Keep) { Cleanup }
}
