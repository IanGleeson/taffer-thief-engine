# The shop in a mod: tfengine/shop.json

Taffer's Engine gives mods the shop's three lists (starting gear, the cart, the wares) to arrange and mark. Since 1.7.0 it has no shop settings of its own and changes nothing by itself: a mod asks for sorting, a mod tags rows, and a mod's stylesheet decides how tagged rows look. Taffer's Tweaks sorts the lists; Taffer's Economy puts its saved gold and the fence's cuts in boxes beside Cash and a ribbon on Black Market offers.

A mod describes its part in `tfengine/shop.json` inside its kpf. The engine reads that file from every enabled mod (1.4.0 and later), again whenever the mod list changes in Extras > Mods.

```json
{
  "families": [ { "name": "keys", "label": "Keys", "archetypes": ["Key"] },
                { "name": "throwables", "archetypes": ["MyBomb"] } ],
  "items":    [ { "archetype": "MyArrow", "after": "Noise" },
                { "archetype": "MyBomb", "before": "Flashbomb" } ],
  "standins": [ { "archetype": "MyDealSlot1", "quest": "my_deal_1" } ],
  "markers":  [ " (Special Offer" ],
  "tags":     [ { "tag": "my-offer", "nameContains": " (Special Offer", "when": "@self.offerMarks" },
                { "tag": "my-label", "objects": ["MyCounterLabel"], "nameAfter": ": " },
                { "tag": "my-heavy", "archetypes": ["MyBomb", "Mine"], "group": "weight" } ],
  "sort":     { "on": "@self.sort", "by": "price", "order": "@self.order", "first": "" }
}
```

Every part is optional. Names are archetype names as in the game's object hierarchy. Mods are read from the bottom of the mod list up, so where two mods disagree, the one listed first wins.

## Where items go: families, items, stand-ins, markers

These say where things belong when the lists are sorted. They do nothing while no mod sorts.

- **families**: the types the lists are grouped by. The game's six are `arrows` (Projectile), `throwables` (Grenadz), `potions` (Potions), `tools` (Tulz), `maps` (Scroll) and `other` (everything that is none of these). An entry with a new name adds a type before `other`; an entry with an existing name adds archetypes to that type. An item belongs to the most specific type archetype it inherits from.
- **items**: an item's place in the order, `after` or `before` an item already there (the game's own: Broadhead, Water, EarthArrow, RopeArrow, Noise, FireArr, GasArrow, Flashbomb, Mine, GasMine, HealingPotion, SpeedPotion, HolyH2O, AirPotion, LockPick, Papyrus; or one an earlier entry placed). Without a place it goes to the end. Anything inheriting from an item in the order takes that item's place, so one entry covers a family of objects.
- **standins**: an object sold in place of another, such as a Black Market deal dressed as an arrow: the mission quest value named by `quest` holds the archetype id (negative) of the item it stands in for. The engine sorts it, tags it and reports it (`item` below) as that item.
- **markers**: text in an offer's name that marks it as a variant of the plain item (Taffer's Economy: `" (Black Market"`). A marked offer sorts right after the plain one of the same name.

## Sorting: sort

The engine sorts only when an enabled mod has a `sort` block (the first one in the mod list counts). Each value is either a literal or a setting (see [settings.md](settings.md)): `"@self.<key>"` for one of your own mod's (it follows the name your mod is mounted under: the kpf's name, or a Steam Workshop item's number), or `"@<owner>.<key>"` for another's. A setting gives its value, or its declared default while the player hasn't changed it.

- `on`: sort or not (`1` / `0`, or a setting such as an onoff). Missing: on. `"sort": true` alone sorts with every default.
- `by`: within a type, `price` (cheapest first, the default) or `campaign` (the item order above).
- `order`: the types' names in order, separated by commas; types it leaves out follow in their own order. A setting of type `order` with `"itemsFrom": "shop.families"` gives players a row per type to move.
- `first`: archetype names that come first in the item order, separated by commas.

Within a type the rows go by price or place, then by place, then by name, a marked offer right after the plain one.

## Marking rows: tags

A tag rule gives every row it matches one or more tags (words of letters, digits, `_` and `-`, at most 47 characters, separated by spaces). On the shop page each row's tags are its classes, so a mod's stylesheet can style them (see [menu-mods.md](menu-mods.md), page extensions).

- A rule matches a row by `objects` (object names: the row's own object, such as a label object in the starting gear), by `archetypes` (the row's item inherits from one; a stand-in counts as its item) or by `nameContains` (text in the row's name, case ignored). Any one of them is enough.
- `when`: a setting, `"@self.<key>"` (or `"@<owner>.<key>"`), that has to be on for the rule to count (Taffer's Economy: its boxes and ribbon switches).
- `group`: of the rules in one group that match a row, only the most specific counts (by archetype: the one whose archetype inherits from the others'; else the first). Use it for one of several looks per row, such as icons per item.
- `nameAfter`: the row's name is cut to the part after this text ("Saved gold: 3093g" shows 3093g), for a row shown in a box with its own caption.

Rows get their tags in the order of the mod list. A row holds as many tags as its text field has room for, at least 15 characters (usually far more: the field held the item's description), so keep tags short. Tags that don't fit are left out, and the engine's log says so.

On the page (`menu/pre_shop.rml`), each list's `shop_item` has `data-attr-class="it.desc"` (its classes are the tags) and an empty `<tfe_deco />` as its first child, hidden until a stylesheet gives it a place and a picture. In data expressions, `it.desc` is the row's whole tag text, every mod's tags together, so a test like `it.desc == 'my-label'` fails once another mod tags the same row. To pick out a row in a list of your own, find its object with `shop.rows` and test `it.objid == <id>` (Taffer's Economy's boxes do), or style it by class.

## In the page's Lua: shop.rows

`tfe_call("shop.rows", "wares")` (or `"cart"`, `"starting"`, or 0, 1, 2) returns Lua source for that list as it is now:

```lua
local rows = load(tfe_call("shop.rows", "wares"))()
for _, r in ipairs(rows) do print(r.objid, r.item, r.name, r.price, r.count, r.family, r.tags) end
```

`item` is what the row stands for (a stand-in's item, as an archetype id; else the row's object id), `family` the type it sorts under, `tags` its tags while the engine's shop page is in use. The lists are rebuilt after every buy, sell and clear.

## Checking it

The engine's log (`tfengine_<number>.log` in Saved Games) lists what each file added, which mod's sort is used, and tags left out for lack of room. A file the engine can't read is left out whole, and the log names the mod and the line.

Taffer's own packs are examples: Taffer's Tools places its items (`tptools/tfengine/shop.json` in taffer-thief-mods), Taffer's Economy has the stand-ins, the marker and the tags its page styles (`tpeconomy/tfengine/shop.json`, `shopgoods/menu/ext/pre_shop.*`), and Taffer's Tweaks has the sort (`tptweaks/tfengine/shop.json`).
