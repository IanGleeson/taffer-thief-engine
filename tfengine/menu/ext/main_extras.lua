-- Taffer's Engine: the Extras page's link to the settings page (tfe_settings.rml). An extension (menu/ext/<page>.lua,
-- served by dxgi.dll 1.2.0 or later): the link goes into whichever Extras page is loaded - the game's, a campaign's or
-- another mod's - before its last link (Back), instead of this mod replacing the page.
tfe_ext.on("load", function(document)
    if document:GetElementById("tfe_extras_link") ~= nil then return end
    local links = document:QuerySelectorAll("main_link")
    local back = links[#links]
    if back == nil or back.parent_node == nil then return end
    -- CreateElement gives a holder with no methods: the element is usable once it is in the page
    local link = back.parent_node:InsertBefore(document:CreateElement("main_link"), back) or back.previous_sibling
    if link == nil then return end
    link:SetAttribute("id", "tfe_extras_link")
    link:SetAttribute("onclick", "kex.push_menu('tfe_settings.rml')")
    link.inner_rml = "<span>Taffer's Engine</span>"
end)
