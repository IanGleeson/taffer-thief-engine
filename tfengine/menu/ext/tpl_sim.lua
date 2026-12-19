-- Taffer's Engine 1.9.0: the pause menu's tabs (docs/menu-mods.md, "Menu tabs"), tfengine.kpf's own template extension:
-- it runs with every page built on the pause menu's template (tpl_sim.rml), the game's two and mods' own.
-- Mods list tabs in tfengine/tabs.json ("menu": "pause"); with at least one to show, the pages get a tab bar
-- (tfe_ui.tabs, the "pause" look) in place of the two painted tabs: the game's Objectives and Map first, then the mods'
-- by "after". A click, PgUp / PgDn or the gamepad's bumpers go through them; a mod's page gets the frame it asked for. With none to
-- show, the pause menu is the game's own. It also puts mods' buttons in the left column ("menu": "pause" entries).
tfe_pause = tfe_pause or {}
local P = tfe_pause
local U = tfe_ui
P.BAR = "tfe_pause_tabs"
P.WIDE, P.NARROW = 773, 538   -- the bar's width: 16:10 over the plain rail beside the bumper plates too; 4:3 (ext/tpl_sim.rcss)

local function game_tabs()
    return { { id = "goals", label = "$sim:objectives", page = "sim_goals.rml" },
             { id = "map", label = "$sim:map", page = "sim_map.rml" } }
end

-- every mod's pause tab (whatever its "when")
function P.mod_tabs()
    local all = U and U.call_table("tabs.list") or nil
    local out = {}
    for _, e in ipairs(all or {}) do
        if e.menu == "pause" then e.id = e.mod .. "." .. e.key; out[#out + 1] = e end
    end
    return out
end

-- the tabs shown, in order, and every mod's tab
function P.list()
    local raw = P.mod_tabs()
    local shown = {}
    for _, e in ipairs(raw) do if U.when(e.mod, e.when) then shown[#shown + 1] = e end end
    return U.place(game_tabs(), shown), raw
end

local function page_now()
    local p = kex.get_document_path() or ""
    return string.lower(string.match(p, "([^/]+)$") or p)
end

function P.show(doc)
    if U == nil then return end
    local cont = doc:QuerySelector("sim_container")
    if cont == nil then return end
    local list, raw = P.list()
    local cur = page_now()
    -- a mod's own page: its frame and none of the Objectives page's or the map's actions, even while its tab is hidden
    local mine = nil
    for _, e in ipairs(raw) do if string.lower(e.page) == cur then mine = e end end
    cont:SetClass("tfe_frame_objectives", mine ~= nil and mine.frame ~= "map")
    cont:SetClass("tfe_frame_map", mine ~= nil and mine.frame == "map")
    doc:SetClass("tfe_tabpage", mine ~= nil)
    local bar = doc:GetElementById(P.BAR)
    if #list <= 2 then   -- only the game's own: its painted tabs
        P.on = false
        cont:SetClass("tfe_tabs_on", false)
        if bar ~= nil and bar.parent_node ~= nil then bar.parent_node:RemoveChild(bar) end
        return
    end
    local at = nil
    for i, e in ipairs(list) do if string.lower(e.page) == cur then at = i end end
    -- the 4:3 frame is narrower (sim_container 1448dp against 1736dp, both 1024dp high)
    local w, h = cont.offset_width or 0, cont.offset_height or 0
    U.tabs(doc, cont, { id = P.BAR, look = "pause", width = (h <= 0 or w / h > 1.55) and P.WIDE or P.NARROW,
        tabs = list, current = at, pick = function(i, t) kex.swap_menu(t.page) end })
    cont:SetClass("tfe_tabs_on", true)
    P.on = true
end

tfe_ext.on("show", P.show)

-- mods' buttons in the pause menu's left column (tfengine/menu_entries.json, "menu": "pause")
tfe_ext.on("load", function(document) if U ~= nil then U.entries_put(document, "pause") end end)
tfe_ext.on("show", function(document) if U ~= nil then U.entries_show("pause") end end)

-- PgUp / PgDn and the gamepad's bumpers through every tab, as in Options (lua/sim.lua runs again with each pause page: its
-- fresh table is wrapped once)
if sim ~= nil and not sim.tfe_pause_wrapped then
    sim.tfe_pause_wrapped = true
    local keydown = sim.on_keydown
    sim.on_keydown = function(ev)
        if P.on and rmlui ~= nil and rmlui.key_identifier ~= nil then
            local key = ev.parameters["key_identifier"]
            local K = rmlui.key_identifier
            if (key == K["JOY_LEFTSHOULDER"] or key == K["PRIOR"]) and U.tabs_step(P.BAR, -1) then return end
            if (key == K["JOY_RIGHTSHOULDER"] or key == K["NEXT"]) and U.tabs_step(P.BAR, 1) then return end
        end
        if keydown ~= nil then keydown(ev) end
    end
end
