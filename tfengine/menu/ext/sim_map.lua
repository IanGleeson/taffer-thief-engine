-- Map pages in any order (Taffer's Engine 1.8.0, v70): the pause menu's map (sim_map.rml). pre_map.lua (the briefing's
-- map) is the same file apart from the end: keep the two alike.
-- The game shows the pages from its first to its last (quest values map_min_page / map_max_page), in number order. A
-- mod's script can list a page anywhere and hide pages, with mission quest values:
--   tfe_map_order_<page> = <key>   the page is listed, at that key (pages in the game's range have key page x 100)
--   tfe_map_hide_<page> = 1        the page isn't listed, even inside the game's range
-- e.g. Quest.Set("tfe_map_order_0", 150, eQuestDataType.kQuestDataMission) puts page 0 between pages 1 and 2. With none
-- of these set, the map is the game's own. docs/menu-mods.md, "Map pages in any order".
tfe_map = tfe_map or {}
local M = tfe_map
M.prefix = M.prefix or ""   -- the counter's text before the numbers

-- the engine's map patch is in (a page outside the game's range then stays); asked once a session
function M.patched()
    if M.patch == nil then
        M.patch = false
        local src = type(tfe_call) == "function" and tfe_call("engine.state") or nil
        local fn = src and load(src)
        local ok, st = false, nil
        if fn then ok, st = pcall(fn) end
        if ok and type(st) == "table" and type(st.feat) == "table" then M.patch = st.feat.mappages == true end
    end
    return M.patch
end

-- the pages to show, in order ({ page, ... }), and whether a mod changed anything; nil when the engine can't tell
function M.pages()
    if type(tfe_call) ~= "function" or thief == nil or thief.map_get_page_range == nil then return nil end
    local lo, hi = thief.map_get_page_range()
    if lo == nil or hi == nil then return nil end
    local text = tfe_call("quest.list", "tfe_map_")
    if text == nil then return nil end
    local order, hide, custom = {}, {}, false
    for name, v in string.gmatch(text, "(%S+) (%-?%d+)") do
        local p = tonumber(string.match(name, "^tfe_map_order_(%d+)$") or "")
        if p ~= nil then order[p] = tonumber(v); custom = true end
        p = tonumber(string.match(name, "^tfe_map_hide_(%d+)$") or "")
        if p ~= nil then hide[p] = tonumber(v) ~= 0; custom = true end
    end
    if not custom then return {}, false end
    local outside = M.patched()   -- without the engine's patch only the game's range can be shown (reordered, some hidden)
    local list, seen = {}, {}
    local function add(p, k) if not seen[p] and not hide[p] then seen[p] = true; list[#list + 1] = { p = p, k = k } end end
    for p = lo, hi do add(p, order[p] or p * 100) end
    for p, k in pairs(order) do if outside and (p < lo or p > hi) then add(p, k) end end
    table.sort(list, function(a, b) if a.k ~= b.k then return a.k < b.k end return a.p < b.p end)
    local out = {}
    for i, e in ipairs(list) do out[i] = e.p end
    return out, true
end

function M.index_of(list, page)
    for i, p in ipairs(list) do if p == page then return i end end
    return nil
end

-- the counter shows where the page is in the list ("2 / 3"), as the game's does for its own range
function M.counter(list, page)
    local doc = M.doc
    if doc == nil then return end
    local els = doc:GetElementsByTagName("map_paginator_pages")
    local el = els and els[1]
    if el == nil then return end
    el.inner_rml = string.format("%s%d / %d", M.prefix, M.index_of(list, page) or 1, #list)
end

-- the page shown is one of the list's (the player's own page when it is; else the first)
function M.settle()
    local list, custom = M.pages()
    if not custom or #list == 0 then return end
    local cur = thief.map_get_page()
    if M.index_of(list, cur) == nil then
        cur = list[1]
        thief.map_set_page(cur)
        thief.map_refresh()
    end
    M.counter(list, cur)
end

-- one page turn through the list (game_cycle: the game's own, for a map no mod changed)
function M.cycle(dir, game_cycle)
    local ok, list, custom = pcall(M.pages)
    if not ok or not custom or list == nil or #list == 0 then return game_cycle(dir) end
    local i = M.index_of(list, thief.map_get_page())
    if i == nil then i = dir > 0 and 0 or #list + 1 end
    i = i + dir
    if i < 1 then i = #list elseif i > #list then i = 1 end
    if thief.map_set_page(list[i]) then
        thief.sfx_play("pageturn")
        thief.map_refresh()
    end
    M.counter(list, list[i])
end

-- the game's page turn (the arrows, the gamepad triggers: gscript.cycle_map, looked up when used) wrapped, once per gscript
-- table (a mark on it). Every page on the menu or dialog template runs gscript.lua again, which makes a new table: so
-- this runs again each time the map is shown, and from tfengine.kpf's modscript.lua (dialogs load it after gscript.lua).
function M.wrap()
    if gscript ~= nil and gscript.cycle_map ~= nil and not gscript.tfe_map then
        gscript.tfe_map = true
        local game_cycle = gscript.cycle_map
        gscript.cycle_map = function(dir) return tfe_map.cycle(dir, game_cycle) end
    end
end
M.wrap()

-- after the page's own onshow (sim.on_show, from the sim template: the map opens on the player's page); again each time
-- the page comes back from a page or dialog over it
tfe_ext.on("show", function(document)
    M.doc = document
    M.prefix = ""
    M.wrap()
    M.settle()
end)
