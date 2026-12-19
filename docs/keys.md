# Keys for a mod's actions

Taffer's Engine 1.8.0 lets a mod add its own actions to Options > Controls > Keyboard Bindings. Players bind keys to them there like any of the game's actions, the game saves those keys in `user.bnd` with the rest, and a key press reaches the mod's scripts as a message.

Without the engine, a mod can't add to Controls: it has to pick fixed keys, catch them itself (`DarkOverlay`'s `HandleKey`, letters and digits only), or ask players to edit `user.bnd`.

## tfengine/actions.json

Put it in the mod, at `tfengine/actions.json` (beside `tfengine/settings.json`, if the mod has one).

```json
{
  "title": "Taffer's Tools",
  "actions": [
    { "key": "flare", "label": "Light a flare", "default": "f" },
    { "key": "orbLook", "label": "Look through the scouting orb" }
  ]
}
```

- `title`: the heading over the mod's rows, at the end of the Keyboard Bindings page. Without one, the mod's name (its kpf name).
- `actions`: the rows, in order.
  - `key`: the action's name, letters, digits, `_`, `-` and `.`, at most 48. Scripts get it as `<mod>.<key>`, where `<mod>` is the kpf's name (`tftools.flare` for `tftools.kpf`). A mod from the Steam Workshop is mounted under its item number, so its actions are `<item number>.<key>`.
  - `label`: the row's text. Without one, the key.
  - `default`: a key to bind the first time the engine sees the action, written as `user.bnd` writes keys: `f`, `f5`, `keypad_plus`, `alt+f`. It is bound only if the action has no key yet and nothing else uses that key (in `user.bnd`, or the game's own default keys before there is a `user.bnd`); otherwise the player chooses one. Each action is offered once, so a key the player clears stays cleared. Leave it out to let players choose.

The engine reads the file of every mod that is on in Extras > Mods, and again when the mod list changes. Mistakes go to the engine's log (`tfengine_<number>.log` in Saved Games) with the mod's name.

Default keys are bound from tfengine.kpf's menu script, so they need Taffer's Engine enabled in Extras > Mods. The rows and the messages don't.

## In the script

Each press and each release of a bound key sends the message `TfAction` to the player (Garrett). Put the script that handles it on Garrett, for example through a metaproperty of your own (as the mods' `dbmods/*.dml` files do):

```squirrel
class MyToolKeys extends SqRootScript
{
    function OnTfAction()
    {
        local m = message();
        if (m.data != "mymod.flare") return;   // the action: "<mod>.<key>"
        if (m.data2 == 1) LightFlare();        // 1: pressed, 0: released
    }
}
```

- `message().data`: the action's name, `"<mod>.<key>"`. Every action of every mod comes to the same handler, so check the name.
- `message().data2`: `1` when the key goes down, `0` when it comes up. A key held down sends one of each, without repeats.
- Messages come only during a mission (not in the menus), and only for actions the player has bound.

A key bound to an action whose mod is switched off does nothing: the message still goes to the player, and no script answers it. The bind stays in `user.bnd` and works again when the mod is back.

"Reset All Binds" on the Keyboard Bindings page sets the game's default keys and takes the mods' keys away; their defaults aren't bound again (they were offered once). Players bind them again by hand.

## How it works

The engine adds the rows to the page as it serves it (`<shock2_bind filter="kbm" label="..." command="+tfa <mod>.<key>" />`, the game's own row element), and adds two console commands, `+tfa` and `-tfa`: a `+` bind runs `+tfa <mod>.<key>` on press and `-tfa <mod>.<key>` on release, as the game's own `+walkfast` does. Each one posts `TfAction` to the player.
