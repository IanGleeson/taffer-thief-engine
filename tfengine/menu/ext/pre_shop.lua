-- Taffer's Engine: the shop rows' height (setting shopRows: normal, compact or dense; rcss/tfe_shop.rcss has the sizes).
-- Read each time the shop opens, so a change on the settings page shows the next time.
local function rows(document)
    local v = type(tfe_call) == "function" and tfe_call("engine.setting", "shopRows") or nil
    if v ~= "normal" and v ~= "dense" then v = "compact" end
    document:SetClass("tfe_rows_compact", v == "compact")
    document:SetClass("tfe_rows_dense", v == "dense")
end
tfe_ext.on("load", rows)
tfe_ext.on("show", rows)
