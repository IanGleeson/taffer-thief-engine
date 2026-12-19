-- Taffer's Engine 1.9.0: mods' buttons on the Extras page (tfengine/menu_entries.json, "menu": "extras"; docs/menu-mods.md,
-- "Menu entries"), put in as the game's own Extras links. The engine's own link to its settings page (tfe_settings.rml)
-- is one of them (tfengine.kpf's tfengine/menu_entries.json).
tfe_ext.on("load", function(document)
    if tfe_ui ~= nil then tfe_ui.entries_put(document, "extras") end
end)
-- the column's page again on show (the game's own on_show sets the end tiles on its first and last buttons)
tfe_ext.on("show", function(document)
    if tfe_ui ~= nil then tfe_ui.entries_show("extras") end
end)
