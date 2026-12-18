# Settings for a mod

Taffer's Engine 1.5.0 and later keep settings for mods. A mod lists its settings in `tfengine/settings.json`, and they show up on the Mods tab of Extras > Taffer's Engine, where players change them with the arrow keys or the mouse. The engine saves them in `tfengine.txt` in the game's Saved Games folder, as `<mod>.<key>=<value>` lines, and the mod's scripts and menu pages read them from there.

A plugin declares settings the same way, with the same JSON (see the end of this page).

## tfengine/settings.json

Put it in the mod, at `tfengine/settings.json` (in the kpf: `tfengine/settings.json` beside `sq_scripts/`, `menu/` and the rest).

```json
{
  "title": "Taffer's Tools",
  "settings": [
    { "heading": "Flares" },
    { "key": "flareLight", "label": "Flare light", "type": "onoff", "default": true,
      "help": "Thrown flares light the room around them." },
    { "key": "flareColour", "label": "Flare colour", "type": "choice", "default": "red",
      "choices": [ { "value": "red", "label": "Red" }, { "value": "green", "label": "Green" }, "white" ] },
    { "key": "flareTime", "label": "Flare burns for (seconds)", "type": "number",
      "min": 10, "max": 120, "step": 5, "default": 30 }
  ]
}
```

- `title`: the heading of the mod's part of the Mods tab. Without one, the mod's name is used (its kpf name).
- `settings`: the rows, in order. Each one is a setting or a heading.
  - `{ "heading": "..." }`: a smaller heading inside the mod's part.
  - `key`: letters, digits, `_`, `-` and `.`, at most 48. It is saved as `<mod>.<key>`, where `<mod>` is the kpf's name (`tftools` for `tftools.kpf`). A mod installed from the Steam Workshop is mounted under its item number instead, so its settings are `<item number>.<key>`: a script or page of a Workshop mod has to use that name.
  - `label`: the row's text. Without one, the key.
  - `help`: a line shown under the rows while the row is selected. Say what the setting does and, if it matters, when it takes effect (for example: from the next mission).
  - `type`:
    - `onoff`: On or Off, saved as `1` or `0`. `default`: `true` / `false`.
    - `choice`: one of `choices`, each a text (value and label alike) or `{ "value": ..., "label": ... }`. The value is saved and the label shown. Values are one line of at most 64 characters. At most 32 choices.
    - `number`: from `min` to `max` (default 0 to 100), in steps of `step` (default 1). The arrow keys stop at the ends; a click goes round from the top back to `min`.
    - `order` (1.7.0): a list put in order. `items` as for `choices`, or `"itemsFrom": "shop.families"` for the shop's types (the game's and the mods'; [shop.md](shop.md)). The page shows the label as a heading and one row per item with its place; left and right move it. Saved as the values joined by commas; a saved list that leaves items out gets them added at the end, in their own order. `default`: values in order (the items' own order without one). Values mustn't contain commas or spaces.
  - `enabledBy` (1.7.0): the key of an `onoff` setting of the same mod. While that is off, the row is greyed out and can't be changed, and its help line says what to turn on.
  - `default`: the value while the player hasn't changed it. Without one: Off, the first choice, or `min`.

The engine reads the file of every mod that is on in Extras > Mods, and again when the mod list changes. A mod that is off has no settings on the page. Mistakes go to the engine's log (`tfengine_<number>.log` in Saved Games) with the mod's name and the line: a file that isn't valid JSON is left out whole, a row with a mistake is left out on its own.

The Mods tab lists the mods in the order of Extras > Mods, then plugins.

## Reading a setting in a game script

With Taffer's Engine 1.8.0, a game script (Squirrel) asks the engine: `TfEngine.Setting("<mod>.<key>")` gives the value (a declared setting's default until the player changes it) and `TfEngine.Set` changes one ([scripts.md](scripts.md), "Asking the engine"). For older engines, or to work without one, a script can read the file itself. `user:` is the Saved Games folder:

```squirrel
// Taffer's Engine's settings of one mod, from tfengine.txt: { key = "value" } (the key in lower case, without "<mod>.";
// the last line of a key counts). A setting never changed isn't in the file: use the default your settings.json declares.
function TfeSettings(mod, path = "user:tfengine.txt")
{
    local out = {}, f = null;
    try { f = file(path, "rb"); } catch (e) { return out; }   // no file: nothing changed yet
    local n = f.len(), b = n > 0 ? f.readblob(n) : null;
    f.close();
    local pre = mod.tolower() + ".", line = [];
    for (local i = 0; i <= n; i++) {
        local c = i < n ? (b[i] & 0xFF) : '\n';
        if (c != '\n') { if (c != '\r') line.append(c); continue; }
        local s = "";
        foreach (ch in line) s += format("%c", ch);
        line = [];
        local eq = s.find("=");
        if (eq == null || s.len() == 0 || s[0] == '#') continue;
        local k = strip(s.slice(0, eq)).tolower();
        if (k.len() > pre.len() && k.slice(0, pre.len()) == pre) out[k.slice(pre.len())] <- strip(s.slice(eq + 1));
    }
    return out;
}

local s = TfeSettings("tftools");
local light = ("flarelight" in s) ? s.flarelight == "1" : true;          // the default: on
local time = ("flaretime" in s) ? s.flaretime.tointeger() : 30;
```

Read it when your script starts (a mission loading, a save loading). A change on the settings page reaches the script the next time it reads the file. Each player has their own file, so in a co-op game each player's settings are their own.

A value someone typed into the file by hand may not be one of yours. The engine fixes the values it hands out (below), but a script reading the file gets the text as it is: check it.

A page extension knows its own mod's name while its file runs, as `tfe_ext.cur_mod` (keep it: `local MOD = tfe_ext.cur_mod`), so it can ask for `MOD .. ".flareTime"` and still work when the mod is installed from the Workshop. In `tfengine/shop.json`, `"@self.<key>"` does the same ([shop.md](shop.md)).

## In a menu page

The menus' Lua asks the engine (Taffer's Engine 1.5.0; check `type(tfe_call) == "function"` first):

- `tfe_call("engine.setting", "tftools.flareTime")`: the value as text. For a declared setting, its default when the player hasn't changed it or the file's value doesn't fit (a typo); a number outside the range comes back as the nearest value the range and step allow. `nil` for a key nobody declared that isn't in the file.
- `tfe_call("engine.set", "tftools.flareTime", 45)`: saves it. A declared setting has to fit its declaration. Any other `<mod>.<key>` of a mod that is on is saved as it is (one line, at most 511 characters), so a mod's own pages can keep settings that aren't on the Mods tab; an empty value takes such a key out of the file. The file holds 32 KB in all. Returns `"ok"`, or why not.
- `tfe_call("engine.modsettings")`: Lua source of every declared setting with its value (the Mods tab uses it).

## Plugins

`api->SettingsDeclare(self, json)` (plugin interface 3) takes the same JSON. The values are the plugin's own settings, `<plugin>.<key>`, which `api->Setting` and `api->SettingInt` read. When a player changes one, on the Mods tab or through `engine.set`, the plugin gets `TFE_EV_SETTING` with the key. A plugin and a mod of the same name (tfcoop.dll and tfcoop.kpf) share their settings and their heading on the page. See [plugins.md](plugins.md) and [examples/hello](../examples/hello/hello.c).
