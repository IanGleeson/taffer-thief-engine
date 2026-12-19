# The game's art by name

Pieces of the menus' frame art that a mod's page can use by name, as `decorator: image(<name>)` and in the
widgets ([ui.md](ui.md)). They are cut from the player's own game files when the menus load: nothing of the
art is in Taffer's Engine. Written by `tools/art_pieces.py` (run it with `--pictures <folder>` to see them).

| Name | Size (dp) | From | What it is |
| --- | --- | --- | --- |
| `tfe_pause_plate_l` | 47 x 118 | menu_fg_pause_objectives_16-10 | pause menu tab plate: its left pillar and border (tab bar, left piece) |
| `tfe_pause_plate_m` | 80 x 118 | menu_fg_pause_objectives_16-10 | pause menu tab plate: top and bottom border round the window (tab bar, middle piece, repeats) |
| `tfe_pause_plate_r` | 21 x 118 | menu_fg_pause_objectives_16-10 | pause menu tab plate: its right border (tab bar, right piece) |
| `tfe_pause_plate_end` | 19 x 118 | menu_fg_pause_objectives_16-10 | pause menu tab plate: the pillar after the last plate |
| `tfe_options_plate_l` | 18 x 84 | menu_fg_options | Options tab strip: its left edge (tab bar, the first plate's left piece) |
| `tfe_options_plate_post` | 18 x 84 | menu_fg_options | Options tab strip: a post between two plates (tab bar, left piece) |
| `tfe_options_plate_m` | 160 x 84 | menu_fg_options | Options tab strip: top and bottom border round the window (tab bar, middle piece, repeats) |
| `tfe_options_plate_r` | 4 x 84 | menu_fg_options | Options tab strip: a plate's right end (tab bar, right piece) |
| `tfe_options_plate_end` | 16 x 84 | menu_fg_options | Options tab strip: its right edge, after the last plate |
| `tfe_shop_box` | 336 x 90 | menu_fg_shop_16-10 | the shop's Cash frame (framed box; stretches) |
| `tfe_popup` | 1056 x 440 | menu_fg_tech_popup1_nobutton | a dialog's frame, title band and panel (popup frame, outer) |
| `tfe_popup_inner` | 876 x 240 | menu_fg_tech_popup1_nobutton | a dialog's frame: the part that stretches (popup frame, inner) |

The game's own named sprites (`menu/rcss/sprites.rcss` in base.kpf: arrows, check boxes, sliders, the main
menu's button tiles, backgrounds and frames) work the same way, by their names.
