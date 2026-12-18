# The shop in a mod: tfengine/shop.json

Taffer's Engine sorts the shop's lists by type, then by price (or, as a player setting, in the order the campaign first offers each item; that order also breaks ties between equal prices). With TFENGINE enabled it also shows info boxes beside Cash and puts a ribbon on marked offers. The engine only knows the game's own items. A mod that adds items, boxes or offers describes them in `tfengine/shop.json` inside its kpf, and the engine reads that file from every enabled mod (Taffer's Engine 1.4.0 and later). The file is read again when the mod list changes in Extras > Mods.

```json
{
  "families": [ { "name": "keys", "label": "Keys", "archetypes": ["Key"] },
                { "name": "throwables", "archetypes": ["MyBomb"] } ],
  "items":    [ { "archetype": "MyArrow", "after": "Noise" },
                { "archetype": "MyBomb", "before": "Flashbomb" } ],
  "standins": [ { "archetype": "MyDealSlot1", "quest": "my_deal_1" } ],
  "markers":  [ " (Special Offer" ],
  "boxes":    [ { "archetype": "MyCounterLabel", "caption": "Coins saved" } ]
}
```

Every part is optional. Names are archetype names as in the game's object hierarchy.

- **families**: the types the lists are grouped by. The game's six are `arrows` (Projectile), `throwables` (Grenadz), `potions` (Potions), `tools` (Tulz), `maps` (Scroll) and `other` (everything that is none of these). An entry with a new name adds a type before `other`, shown with its label on the settings page and placed by the player in Extras > Taffer's Engine. An entry with an existing name adds archetypes to that type. An item belongs to the most specific type archetype it inherits from.
- **items**: an item's place in the order, `after` or `before` an item already there (the game's own: Broadhead, Water, EarthArrow, RopeArrow, Noise, FireArr, GasArrow, Flashbomb, Mine, GasMine, HealingPotion, SpeedPotion, HolyH2O, AirPotion, LockPick, Papyrus; or one an earlier entry placed). Without a place it goes to the end. Anything inheriting from an item in the order takes that item's place, so one entry covers a family of objects. An item in no entry goes to the end of its type.
- **standins**: an object sold in place of another, such as a Black Market deal dressed as an arrow: the mission quest value named by `quest` holds the archetype id (negative) of the item it stands in for. The engine sorts the stand-in as that item.
- **markers**: text in an offer's name that marks it (Taffer's Economy: `" (Black Market"`). A marked offer sorts right after the plain one of the same name, and the shop page gives it a ribbon.
- **boxes**: an object in the player's starting gear shown as a box beside Cash instead of as a line in the list (at most eight boxes in all). Its caption goes on top, and its name is the value: the part after `": "` when the name has one ("Coins saved: 12" shows 12).

Mods are read from the bottom of the mod list up, so where two mods place the same item, the one listed first wins. A file the engine can't read is left out whole, and the engine's log (`tfengine_<number>.log`) names the mod and the line. It also lists what each file added.

Taffer's own packs are examples: Taffer's Tools places its items (`tptools/tfengine/shop.json` in taffer-thief-mods), and Taffer's Economy has the stand-ins, the marker and the boxes.
