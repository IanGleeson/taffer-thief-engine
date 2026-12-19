-- Taffer's Engine 1.9.0: mods' buttons on the main menu (tfengine/menu_entries.json, "menu": "main"; docs/menu-mods.md,
-- "Menu entries"), put in as the game's own main menu links.
tfe_ext.on("load", function(document)
    if tfe_ui ~= nil then tfe_ui.entries_put(document, "main") end
end)
-- the column's page again on show (the game's own on_show sets the end tiles on its first and last buttons)
tfe_ext.on("show", function(document)
    if tfe_ui ~= nil then tfe_ui.entries_show("main") end
end)
