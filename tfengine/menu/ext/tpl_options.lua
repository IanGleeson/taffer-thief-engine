-- Taffer's Engine 1.9.0: the Options page's tabs (docs/menu-mods.md, "Menu tabs"), tfengine.kpf's own template extension:
-- it runs with every page built on the Options template (tpl_options.rml), the game's and mods' own. Mods list tabs in
-- tfengine/tabs.json ("menu": "options"); with at least one to show, the pages get a tab bar (tfe_ui.tabs, the "options"
-- look) over the painted strip: the game's Game, Controls, Video and Audio first, then the mods' by "after". A click,
-- PgUp / PgDn or the gamepad's bumpers go through them all. With none to show, Options is the game's own.
tfe_options = tfe_options or {}
local O = tfe_options
local U = tfe_ui
O.BAR = "tfe_options_tabs"
O.WIDTH = 990   -- the painted strip's width (ext/tpl_options.rcss places the bar on it)

local function game_tabs()
    return { { id = "game", label = "$options:tabGame", page = "options_game.rml" },
             { id = "controls", label = "$options:tabControls", page = "options_controls.rml" },
             { id = "video", label = "$options:tabVideo", page = "options_video.rml" },
             { id = "audio", label = "$options:tabAudio", page = "options_audio.rml" } }
end

-- every mod's Options tab (whatever its "when")
function O.mod_tabs()
    local all = U and U.call_table("tabs.list") or nil
    local out = {}
    for _, e in ipairs(all or {}) do
        if e.menu == "options" then e.id = e.mod .. "." .. e.key; out[#out + 1] = e end
    end
    return out
end

-- the tabs shown, in order, and every mod's tab
function O.list()
    local raw = O.mod_tabs()
    local shown = {}
    for _, e in ipairs(raw) do if U.when(e.mod, e.when) then shown[#shown + 1] = e end end
    return U.place(game_tabs(), shown), raw
end

local function page_now()
    local p = kex.get_document_path() or ""
    return string.lower(string.match(p, "([^/]+)$") or p)
end

local function mod_page(raw, cur)
    for _, e in ipairs(raw) do if string.lower(e.page) == cur then return e end end
    return nil
end

function O.show(doc)
    if U == nil then return end
    local win = doc:QuerySelector("options_window")
    if win == nil then return end
    local list, raw = O.list()
    local cur = page_now()
    -- the tab of this page; a page pushed from a tab (key bindings, video mode, a mod's own sub-page) shows the tab it came
    -- from, and its plate can still be clicked to go back to that tab's page
    local at = nil
    for i, e in ipairs(list) do if string.lower(e.page) == cur then at = i end end
    if at ~= nil then O.last = list[at].id end
    -- a mod's page, or one opened from a mod's tab: none of the game's Revert (it reverts the game's tab shown last)
    local from_mod = false
    if at == nil and O.last ~= nil then for _, e in ipairs(raw) do if e.id == O.last then from_mod = true end end end
    O.mine = mod_page(raw, cur) or (from_mod and { id = O.last }) or nil
    doc:SetClass("tfe_tabpage", O.mine ~= nil)
    local bar = doc:GetElementById(O.BAR)
    if #list <= 4 then   -- only the game's own: its painted tabs
        O.on = false
        win:SetClass("tfe_tabs_on", false)
        if bar ~= nil and bar.parent_node ~= nil then bar.parent_node:RemoveChild(bar) end
        return
    end
    local own = at ~= nil
    local from = O.last or thief_options_menu
    if at == nil then for i, e in ipairs(list) do if e.id == from then at = i end end end
    U.tabs(doc, win, { id = O.BAR, look = "options", width = O.WIDTH, tabs = list, current = at, current_live = not own,
        pick = function(i, t) options.menu(t.page) end })
    win:SetClass("tfe_tabs_on", true)
    O.on = true
end

tfe_ext.on("show", O.show)

-- lua/options.lua runs again with each Options page: its fresh table is wrapped once
if options ~= nil and not options.tfe_wrapped then
    options.tfe_wrapped = true
    -- a mod's tab page counts as one of Options' own pages: switching tabs from it swaps it (instead of backing out of
    -- Options), and leaving it saves the settings as the game's pages do
    local top = options.is_top_level
    options.is_top_level = function()
        if top ~= nil and top() then return true end
        return mod_page(O.mod_tabs(), page_now()) ~= nil
    end
    local keydown = options.on_keydown
    options.on_keydown = function(ev)
        local key = ev.parameters["key_identifier"]
        local K = rmlui ~= nil and rmlui.key_identifier or nil
        if K ~= nil then
            if O.on and (key == K["JOY_LEFTSHOULDER"] or key == K["PRIOR"]) and U.tabs_step(O.BAR, -1) then return end
            if O.on and (key == K["JOY_RIGHTSHOULDER"] or key == K["NEXT"]) and U.tabs_step(O.BAR, 1) then return end
            if O.mine ~= nil and (key == K["BACK"] or key == K["JOY_FACE_UP"]) then return end   -- the game's Revert
        end
        if keydown ~= nil then keydown(ev) end
    end
end
