# Taffer's Engine: development log

The engine started inside Taffer's Co-op (its dxgi.dll proxy, v46-v52: the split from the co-op code, the overlay
destroy fix, the shop icon fix, the shop sort, the menu-file route, the shop page and the settings page). That history,
with how each part was found and tested, is in taffer-thief-coop's docs/devlog.md.

### Its own repository (v53; 16 December 2026)

**Built and checked offline; not run in the game yet.**
- The address table split from co-op's: sigs/tfe_sigs.txt (21 entries) -> tfe_sigs.h (`TFE_SIG_*`, `g_tfeSigDefs`,
  `g_tfeSigRva`); make_sigs.py takes `--list`, `--out`, `--prefix`, so a plugin keeps a table of its own (co-op:
  174 entries in tfc_sigs.h).
- tfe_sigs.c: the resolver works on any table (`SigTable`: entries, results, how a missing one is logged and counted;
  `SigResolveTable`); `EngineSigsExe` resolves the engine's, each missing entry switching off only its feature.
- tfe_main.c: the engine-only dxgi.dll (195 KB; imports kernel32 and advapi32 only; the 20 dxgi exports forwarded).
  Log `tfengine_<pid>.log` every start (`TFE_LOG_NAME`), detailed lines with `tfengine_debug.txt`.
- Checks: both builds of the co-op branch compile without warnings; test_sigs: the current build 0 missing, all at
  their hints; the old build (6B10AA78) after a full scan 0 wrong. package.py writes dist/tfengine-0.2.0.zip.

### 1.0.0 (18 December 2026)

The version is Taffer's Engine's own from here on (user: 1.0.0): `TFE_VERSION` is the text "1.0.0" (the log line, the
settings page's Engine tab, state.lua's `version`); tfengine.kpf is 1.0.0 too. Taffer's Co-op's dxgi.dll keeps its own
proxy number (v53) and names the engine version beside it, and its download now carries tfengine.kpf.
