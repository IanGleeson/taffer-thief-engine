-- Map pages in any order (Taffer's Engine 1.8.0, v70): the pause menu's map (sim_map.rml). pre_map.lua (the briefing's
-- map) is the same file: keep the two alike.
-- The game shows the pages from its first to its last (quest values map_min_page / map_max_page), in number order. A
-- mod's script can list a page anywhere and hide pages, with mission quest values:
--   tfe_map_order_<page> = <key>   the page is listed, at that key (pages in the game's range have key page x 100)
--   tfe_map_hide_<page> = 1        the page isn't listed, even inside the game's range
-- e.g. Quest.Set("tfe_map_order_0", 150, eQuestDataType.kQuestDataMission) puts page 0 between pages 1 and 2. With none
-- of these set, the map is the game's own. docs/menu-mods.md, "Map pages".
tfe_map = tfe_map or {}
local M = tfe_map
M.prefix = ""   -- the counter's text before the numbers

local function qnum(name)
    local v = tfe_call("quest.get", name)
    return v ~= nil and tonumber(v) or nil
end

-- the pages to show, in order ({ page, ... }), and whether a mod changed anything; nil when the engine can't tell
function M.pages()
    if type(tfe_call) ~= "function" or thief == nil or thief.map_get_page_range == nil then return nil end
    local lo, hi = thief.map_get_page_range()
    if lo == nil or hi == nil then return nil end
    local list, custom = {}, false
    for p = 0, math.max(31, hi) do
        local key = qnum("tfe_map_order_" .. p)
        local hide = qnum("tfe_map_hide_" .. p)
        if key ~= nil or (hide ~= nil and hide ~= 0) then custom = true end
        if not (hide ~= nil and hide ~= 0) then
            if key ~= nil then list[#list + 1] = { p = p, k = key }
            elseif p >= lo and p <= hi then list[#list + 1] = { p = p, k = p * 100 } end
        end
    end
    table.sort(list, function(a, b) if a.k ~= b.k then return a.k < b.k end return a.p < b.p end)
    local out = {}
    for i, e in ipairs(list) do out[i] = e.p end
    return out, custom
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

-- the game's page turn (the arrows, the gamepad triggers), wrapped once per gscript table (a mark on the table: a
-- reloaded gscript.lua gets wrapped again, and another mod's wrapper around ours is never wrapped a second time)
if gscript ~= nil and gscript.cycle_map ~= nil and not gscript.tfe_map then
    gscript.tfe_map = true
    local game_cycle = gscript.cycle_map
    gscript.cycle_map = function(dir)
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
end

-- The pause menu's pages take their onshow from the sim template (sim.on_show: the map opens on the player's page), and an
-- extension's "show" handler isn't called on them: the order is settled after sim.on_show, wrapped once per sim table.
tfe_ext.on("load", function(document)
    M.doc = document
    M.prefix = ""
    if sim ~= nil and sim.on_show ~= nil and not sim.tfe_map then
        sim.tfe_map = true
        local game_show = sim.on_show
        sim.on_show = function(doc)
            game_show(doc)
            if kex ~= nil and kex.get_document_path ~= nil and kex.get_document_path() == "menu/sim_map.rml" then
                M.doc = doc
                M.prefix = ""
                pcall(M.settle)
            end
        end
    end
end)
