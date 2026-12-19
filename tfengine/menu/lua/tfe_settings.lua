-- Taffer's Engine: the settings page (tfe_settings.rml). It asks dxgi.dll through the Lua bridge (1.3.0 and later):
-- tfe_call("engine.state") gives the values and which features are in, tfe_call("engine.set", key, value) changes one
-- (written to tfengine.txt and applied at once). The page keeps its own copy and redraws from it. The Mods tab (1.5.0)
-- shows the settings mods declare in their tfengine/settings.json and plugins through the engine
-- (tfe_call("engine.modsettings")); they are saved as <mod>.<key>. 1.7.0: the Shop tab is gone (the engine has no shop
-- settings of its own: Taffer's Tweaks and Taffer's Economy declare theirs), and the Mods tab has "order" rows (one row per
-- item, left / right moves it) and rows greyed out while their "enabledBy" setting is off.
tfe = tfe or {}
if tfe.tab ~= "engine" and tfe.tab ~= "plugins" then tfe.tab = "mods" end
tfe.focus_key = nil
tfe.shown = {}

local TABS = { "mods", "engine", "plugins" }
local PLUGIN_VALUE = { on = "On", off = "Off", remove = "Remove" }   -- 1.10.0: a plugin's setting

local PLACE = { "1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th", "9th", "10th", "11th", "12th", "13th", "14th", "15th", "16th" }

local HELP = {
    pictures = "Extras > Mods shows the picture of each mod in the mods folder. Off: this game version moved the code it needs.",
    overlay = "Removing one script overlay item (a mod's HUD icon) no longer blanks or swaps another's picture. Off: this game version moved the code it needs.",
    items = "Mods' scripts can show up to 256 overlay items (HUD icons, menus drawn in the game) at once, instead of the game's 64. Off: this game version reads the item table in a way the engine doesn't know.",
    dds = "Uncompressed 32-bit .dds textures (some texture packs and Thief II material use them) load with their own colours; the game swapped red and blue in them and could crash. Off: this game version moved the code it needs.",
    keys = "Mods can add their own actions to Options > Controls > Keyboard Bindings, saved like the game's, and a key bound to one reaches the mod's scripts. Mods had to use fixed keys. Off: this game version moved the code it needs.",
    mappages = "Mods can put map pages anywhere among a mission's pages and hide others; the game showed only its first-to-last run, so new pages went at either end. Off: this game version moved the code it needs.",
    tabs = "Mods can add tabs to the pause menu beside Objectives and Map and to Options (the game's tabs are painted into their frames), and buttons to the main menu, Extras and the pause menu. Off: the mods' menu pages are off.",
    ready = "Page extensions can work on a page's rows made from the game's data (the objectives, the shop's lists) once they exist, and again when they change: the game makes them after the page has loaded. Off: this game version moved the code it needs, and such handlers don't run.",
    mission = "Mods' scripts hear when a mission starts, is loaded from a save or ends (and how: won, died, restarted), and what was bought in its shop. The game's scripts couldn't tell a new mission from a loaded one. Off: this game version moved the code it needs.",
    objectives = "Mods' scripts hear when an objective is done, failed, shown or hidden. Off: this game version moved the code it needs.",
    lang = "Mods' own text in every language (their localization files): the game reads its languages before the mods are loaded, so the engine has it read them again. Off: a mod's text shows as its $ name.",
    scripts = "Mods' scripts can ask the engine through a TfEngine table: its version, settings (read and change them), a line in its log, and what plugins offer the menus. The game's scripts couldn't reach it at all. Off: this game version moved the code it needs.",
    alpha = "Overlay items made from pictures with soft edges, shadows or see-through parts show them as drawn; the game kept little more than the fully opaque pixels. Off: this game version moved the code it needs.",
    handlers = "A mod can take one of its overlay handlers away while the handlers are running, for example when a setting turns its feature off; the game crashed or skipped other mods' handlers for that frame. Off: this game version moved the code it needs.",
    menukeep = "Overlay items (mods' HUD icons) keep their pictures when the pause menu opens and closes; the game emptied them all. Off: this game version moved the code it needs.",
    keep = "An overlay item a script leaves out for a frame or more keeps its picture and size, and shows again as it was when drawn again. The game lost both. Off: this game version moved the code it needs.",
    bitmaps = "Mods' scripts can load up to 1024 different overlay pictures (DarkOverlay.GetBitmap) in a session, instead of the game's 128. Off: this game version reads the bitmap table in a way the engine doesn't know.",
    chain = "Another mod that is also a dxgi.dll (ReShade, Luma, a mouse fix) works beside this one when it is renamed dxgi_chain.dll (or dxgi_reshade.dll) in the game folder, or named by dxgiChain in tfengine.txt: the game's graphics calls go on to it. Windows: no other one is set up.",
    frame = "Overlay items made or redrawn in the same moment all get their pictures; the game drew only the first 15 and left the rest blank. Off: this game version moved the code it needs.",
    icons = "Shop rows scrolled into view with the mouse wheel get their item pictures. Off: this game version moved the code it needs.",
    lists = "Lets mods sort the shop's lists (Taffer's Tweaks) and mark rows with tags their stylesheets style (Taffer's Economy's boxes and ribbon). Off: this game version moved the code it needs.",
    menu = "Loads menu pages from every mod that is on in Extras > Mods, in the order of its list (this mod's shop and settings pages among them).",
    ext = "Runs every mod's modscript.lua, not only the first one found, and lets mods add to a game page (menu/ext/<page>.lua) instead of replacing it.",
    lua = "Lets this page show and change the settings, and plugins answer menu pages (tfe_call). Off: this game version moved the code it needs.",
}

local function esc(s)
    s = tostring(s or "")
    s = string.gsub(s, "&", "&amp;")
    s = string.gsub(s, "<", "&lt;")
    s = string.gsub(s, ">", "&gt;")
    s = string.gsub(s, "\"", "&quot;")
    return s
end

local function read_state()
    if type(tfe_call) ~= "function" then return nil end
    local src = tfe_call("engine.state")
    local f = src and load(src, "=engine.state", "t")
    local ok, st = false, nil
    if f then ok, st = pcall(f) end
    if ok and type(st) == "table" then return st end
    return nil
end

-- a setting changed through the engine; false when it refused (tfe.why says why)
local function read_mods()
    if type(tfe_call) ~= "function" then return nil end
    local src = tfe_call("engine.modsettings")
    local f = src and load(src, "=engine.modsettings", "t")
    local ok, ms = false, nil
    if f then ok, ms = pcall(f) end
    if ok and type(ms) == "table" and type(ms.owners) == "table" then return ms end
    return nil
end

local function set(key, value)
    local r = tfe_call("engine.set", key, tostring(value))
    if r == "ok" then tfe.why = nil tfe.st = read_state() or tfe.st tfe.ms = read_mods() or tfe.ms return true end
    tfe.why = r
    return false
end

local function set_html(doc, id, html)
    if tfe.shown[id] == html then return false end
    local el = doc:GetElementById(id)
    if el == nil then return false end
    el.inner_rml = html
    tfe.shown[id] = html
    return true
end

-- one row: label, then the value between arrows (changeable) or alone (read-only, "off")
local function row(key, label, value, changeable)
    -- (RmlUi drops bare text in a flex box: every piece of text has its own element)
    local inner = '<tfe_slabel>' .. esc(label) .. '</tfe_slabel><tfe_sval>'
    if changeable then
        inner = inner .. '<tfe_arr>‹</tfe_arr><tfe_svtext>' .. esc(value) .. '</tfe_svtext><tfe_arr>›</tfe_arr>'
    else
        inner = inner .. '<tfe_arr></tfe_arr><tfe_svtext>' .. esc(value) .. '</tfe_svtext><tfe_arr></tfe_arr>'
    end
    inner = inner .. '</tfe_sval>'
    local cls = changeable and "" or ' class="off"'
    local click = changeable and (' onclick="tfe.cycle(\'' .. key .. '\', 0)"') or ""
    return '<tfe_srow id="tfe_row_' .. key .. '"' .. cls .. ' onfocus="tfe.set_focus(\'' .. key .. '\')"' .. click .. '>' .. inner .. '</tfe_srow>'
end

local function onoff(v) return (v == 1 or v == true) and "On" or "Off" end

-- a Mods tab row: its key is "m_<owner>_<row>", or "m_<owner>_<row>_<place>" for an item of an order row (places in tfe.ms)
local function mod_row(key)
    local oi, ri, ii = string.match(key or "", "^m_(%d+)_(%d+)_(%d+)$")
    if oi == nil then oi, ri = string.match(key or "", "^m_(%d+)_(%d+)$") end
    local ms = tfe.ms
    if oi == nil or ms == nil then return nil end
    local o = ms.owners[tonumber(oi)]
    local r = o ~= nil and o.rows[tonumber(ri)] or nil
    if r == nil or r.key == nil then return nil end
    return o, r, tonumber(ii)
end

-- an order row's items in their order now (the value: the items' values joined by commas)
local function order_values(r)
    local list = {}
    for v in string.gmatch(tostring(r.value or ""), "[^,%s]+") do list[#list + 1] = v end
    return list
end
local function item_label(r, v)
    for _, it in ipairs(r.items or {}) do if it.value == v then return it.label end end
    return v
end

-- the row its enabledBy names (an onoff of the same owner); nil when it has none
local function enabler(o, r)
    if r.enabledBy == nil then return nil end
    for _, x in ipairs(o.rows or {}) do if x.key == r.enabledBy then return x end end
    return nil
end
local function row_enabled(o, r)
    local e = enabler(o, r)
    return e == nil or e.value == "1"
end

local function mod_value_text(r)
    if r.type == "onoff" then return r.value == "1" and "On" or "Off" end
    if r.type == "choice" then
        for _, c in ipairs(r.choices or {}) do if c.value == r.value then return c.label end end
    end
    return r.value
end

local function mods_rows(st)
    local ms = tfe.ms
    if ms == nil then
        return '<tfe_sethead>Mods</tfe_sethead><tfe_note>Mods\' settings need Taffer\'s Engine\'s dxgi.dll 1.5.0 or later in the game folder.</tfe_note>'
    end
    if #ms.owners == 0 and (ms.more or 0) == 0 then
        return '<tfe_sethead>Mods</tfe_sethead><tfe_note>None of the mods that are on in Extras &gt; Mods, and none of the plugins, has settings for this page.</tfe_note>'
    end
    local rows = ""
    for oi, o in ipairs(ms.owners) do
        rows = rows .. '<tfe_sethead>' .. esc(o.title) .. '</tfe_sethead>'
        for ri, r in ipairs(o.rows or {}) do
            if r.heading ~= nil then
                rows = rows .. '<tfe_sethead class="sub">' .. esc(r.heading) .. '</tfe_sethead>'
            elseif r.key ~= nil and r.type == "order" then
                rows = rows .. '<tfe_sethead class="sub">' .. esc(r.label or r.key) .. '</tfe_sethead>'
                local can = st.feat ~= nil and st.feat.lua and row_enabled(o, r)
                for i, v in ipairs(order_values(r)) do
                    rows = rows .. row("m_" .. oi .. "_" .. ri .. "_" .. i, item_label(r, v), PLACE[i] or tostring(i), can)
                end
            elseif r.key ~= nil then
                rows = rows .. row("m_" .. oi .. "_" .. ri, r.label or r.key, mod_value_text(r), st.feat ~= nil and st.feat.lua and row_enabled(o, r))
            end
        end
    end
    if (ms.more or 0) > 0 then
        rows = rows .. '<tfe_note>' .. esc(ms.more .. " more mods have settings that don't fit on this page.") .. '</tfe_note>'
    end
    return rows
end

function tfe.render()
    local doc = tfe.doc
    if doc == nil then return end
    for _, t in ipairs(TABS) do
        local el = doc:GetElementById("tfe_tab_" .. t)
        if el ~= nil then el:SetClass("on", t == tfe.tab) end
    end
    local st = tfe.st
    local rows, help
    if st == nil then
        rows = '<tfe_sethead>Taffer\'s Engine</tfe_sethead>'
            .. '<tfe_note>Taffer\'s Engine\'s dxgi.dll (1.3.0 or later, in the game folder) isn\'t running, or this game version moved the code it needs, so these settings can\'t be shown or changed.</tfe_note>'
        help = ""
    elseif tfe.tab == "mods" then
        rows = mods_rows(st)
        local o, r = mod_row(tfe.focus_key)
        help = (r ~= nil and r.help) or (r == nil and "Select a setting to change it.") or ""
        if r ~= nil and not row_enabled(o, r) then
            local e = enabler(o, r)
            help = help .. " Turn on " .. ((e and e.label) or r.enabledBy) .. " to change it."
        end
        if tfe.why ~= nil then
            help = "Not changed: " .. tfe.why
        elseif st.unsaved then
            help = "The last change counts until you quit, but it couldn't be saved to the settings file."
        end
    elseif tfe.tab == "plugins" then
        -- 1.10.0: every copy the engine knows, installed (tfengine\plugins) or downloaded from a co-op game
        -- (tfengine\plugins_downloaded); the value is the player's setting, from the next start
        local list = st.plugins or {}
        rows = '<tfe_sethead>Plugins (tfengine\\plugins in the game folder)</tfe_sethead>'
        if #list == 0 then
            rows = rows .. '<tfe_note>No plugins are installed. A plugin is a DLL written for Taffer\'s Engine, placed in the tfengine\\plugins folder in the game folder; the game loads it at its next start.</tfe_note>'
        end
        local can = st.feat ~= nil and st.feat.lua
        -- the installed ones, then the downloaded ones under their own heading (the list itself is in name order; a row's
        -- key keeps its place in it)
        for pass = 1, 2 do
            local head = false
            for i, p in ipairs(list) do
                if (p.src == "downloaded") == (pass == 2) then
                    if pass == 2 and not head then
                        head = true
                        rows = rows .. '<tfe_sethead class="sub">Downloaded from co-op games</tfe_sethead>'
                    end
                    local name = (p.title ~= nil and p.title ~= "") and p.title or p.file
                    rows = rows .. row("plugin_" .. i, name, PLUGIN_VALUE[p.setting] or "On", can)
                end
            end
        end
        local i = tonumber(string.match(tfe.focus_key or "", "^plugin_(%d+)$") or "")
        local p = i and list[i]
        if tfe.why ~= nil then
            help = "Not changed: " .. tfe.why
        elseif p ~= nil then
            help = p.file .. ".dll" .. ((p.version ~= nil and p.version ~= "") and (" " .. p.version) or "") .. ". "
            if p.on then
                help = help .. "Running now" .. (p.once and ", for this start only: a co-op game asked for it" or "") .. ". "
            elseif p.why ~= nil and p.why ~= "" then
                help = help .. "Not running now: " .. p.why .. ". "
            else
                help = help .. "Not running now. "
            end
            if p.src == "downloaded" then
                help = help .. "Downloaded from " .. ((p.from ~= nil and p.from ~= "") and (p.from .. "'s") or "another player's") .. " co-op game"
                    .. ((p.sha ~= nil and p.sha ~= "") and (" (SHA-256 " .. p.sha .. "...)") or "") .. ". Remove deletes it at the next start. "
            end
            if p.on and p.coop == "local" then help = help .. "In co-op it is each player's own. " end
            help = help .. "A change counts from the next start of the game."
        else
            help = ""
        end
        if set_html(doc, "tfe_setrows", rows) and tfe.focus_key ~= nil then
            local el = doc:GetElementById("tfe_row_" .. tfe.focus_key)
            if el ~= nil then el:Focus() end
        end
        set_html(doc, "tfe_sethelp", esc(help))
        return
    else
        local f = st.feat or {}
        local function on(v) return v and "On" or "Off" end
        rows = '<tfe_sethead>What Taffer\'s Engine ' .. esc(st.version) .. ' does in this game</tfe_sethead>'
            .. row("pictures", "Mods page pictures", on(f.pictures), false)
            .. row("overlay", "Overlay picture fix", on(f.overlay), false)
            .. row("items", "256 overlay items", on(f.items), false)
            .. row("frame", "Overlay pictures past 15", on(f.frame), false)
            .. row("bitmaps", "1024 overlay bitmaps", on(f.bitmaps), false)
            .. row("keep", "Overlay items keep pictures", on(f.keep), false)
            .. row("menukeep", "Overlay items through menus", on(f.menukeep), false)
            .. row("alpha", "Soft edges in overlay items", on(f.alpha), false)
            .. row("mappages", "Map pages in any order", on(f.mappages), false)
            .. row("handlers", "Overlay handlers taken away safely", on(f.handlers), false)
            .. row("dds", "32-bit .dds textures", on(f.dds), false)
            .. row("icons", "Shop icons after a scroll", on(f.icons), false)
            .. row("lists", "Shop lists", on(f.lists), false)
            .. row("menu", "Menu pages from mods", on(f.menu), false)
            .. row("ext", "Page extensions", on(f.ext), false)
            .. row("ready", "Page extensions: rows ready", on(f.ready), false)
            .. row("mission", "Mission events for scripts", on(f.mission), false)
            .. row("objectives", "Objective events for scripts", on(f.objectives), false)
            .. row("lua", "Settings page", on(f.lua), false)
            .. row("scripts", "Engine calls from scripts", on(f.scripts), false)
            .. row("keys", "Keys for mods' actions", on(f.keys), false)
            .. row("tabs", "Mods' tabs and buttons", on(f.tabs), false)
            .. row("lang", "Mods' translated text", on(f.lang), false)
            .. row("chain", "Graphics calls go to", (st.chain and st.chain ~= "") and esc(st.chain) or "Windows", false)
            .. row("file", "Settings file", "tfengine.txt", false)
        if tfe.focus_key == "file" then
            help = esc(st.file)
        else
            help = esc(HELP[tfe.focus_key] or "")
        end
        set_html(doc, "tfe_setrows", rows)
        set_html(doc, "tfe_sethelp", help)
        return
    end
    if set_html(doc, "tfe_setrows", rows) and tfe.focus_key ~= nil then
        local el = doc:GetElementById("tfe_row_" .. tfe.focus_key)
        if el ~= nil then el:Focus() end
    end
    set_html(doc, "tfe_sethelp", esc(help))
end

local function focus_first()
    local doc = tfe.doc
    local rows = doc and doc:GetElementById("tfe_setrows")
    if rows == nil then return end
    local el = rows.first_child
    while el ~= nil and el.tag_name ~= "tfe_srow" do el = el.next_sibling end
    if el ~= nil then el:Focus() end
end

function tfe.on_load(doc)
    tfe.doc = doc
end

function tfe.on_show(doc)
    tfe.doc = doc
    tfe.shown = {}
    tfe.st = read_state()
    tfe.ms = read_mods()
    tfe.focus_key = nil
    tfe.render()
    focus_first()
end

-- the rows scroll: the focused one is kept in view (moved just enough, as a list does)
local function keep_in_view(key)
    local doc = tfe.doc
    local rows = doc and doc:GetElementById("tfe_setrows")
    local el = doc and key and doc:GetElementById("tfe_row_" .. key)
    if rows == nil or el == nil then return end
    local top, bottom = el.offset_top, el.offset_top + el.offset_height
    local prev = el.previous_sibling   -- the headings right above the row come into view with it
    while prev ~= nil and prev.tag_name == "tfe_sethead" do top = prev.offset_top prev = prev.previous_sibling end
    local view = rows.client_height
    if top < rows.scroll_top then
        rows.scroll_top = top - 8
    elseif bottom > rows.scroll_top + view then
        rows.scroll_top = bottom - view + 8
    end
end

function tfe.set_focus(key)
    if tfe.focus_key ~= key then
        tfe.focus_key = key
        tfe.why = nil   -- (review) "Not changed: ..." belongs to the row it happened on
        tfe.render()
    end
    keep_in_view(key)
end

function tfe.set_tab(tab)
    tfe.tab = tab
    tfe.focus_key = nil
    tfe.render()
    focus_first()
end

-- dir: -1 / 1 the arrow keys, 0 a click (as 1, but a number goes round from its top to its bottom)
function tfe.cycle(key, dir)
    local st = tfe.st
    if st == nil or st.feat == nil or not st.feat.lua then return end
    local d = (dir == nil or dir == 0) and 1 or dir
    local pi = tonumber(string.match(key, "^plugin_(%d+)$") or "")
    if pi ~= nil then   -- 1.10.0: on / off (and remove, for a downloaded copy), from the next start
        local p = (st.plugins or {})[pi]
        if p == nil then return end
        local list = p.src == "downloaded" and { "on", "off", "remove" } or { "on", "off" }
        local at = 1
        for k, v in ipairs(list) do if v == p.setting then at = k end end
        local v = list[((at - 1 + d) % #list) + 1]
        local r = tfe_call("engine.plugin", "set", pi, v)
        if r == "ok" then tfe.why = nil tfe.st = read_state() or tfe.st else tfe.why = r end
        thief.sfx_play("tick2")
        tfe.render()
        return
    end
    if string.sub(key, 1, 2) == "m_" then
        local o, r, ii = mod_row(key)
        if r == nil or not row_enabled(o, r) then return end
        local v
        if r.type == "order" then
            local list = order_values(r)
            local to = (ii or 0) + d
            if ii == nil or to < 1 or to > #list then return end
            list[ii], list[to] = list[to], list[ii]
            if not set(o.name .. "." .. r.key, table.concat(list, ",")) then tfe.render() return end
            tfe.focus_key = string.gsub(key, "_%d+$", "_" .. to)   -- the focus moves with the item
            thief.sfx_play("tick2")
            tfe.render()
            return
        elseif r.type == "onoff" then
            v = (r.value == "1") and "0" or "1"
        elseif r.type == "choice" then
            local list = r.choices or {}
            if #list < 2 then return end
            local at = 1
            for i, c in ipairs(list) do if c.value == r.value then at = i end end
            v = list[((at - 1 + d) % #list) + 1].value
        else
            local lo, hi, step = tonumber(r.min) or 0, tonumber(r.max) or 100, tonumber(r.step) or 1
            local eps = step * 1e-6
            hi = lo + math.floor((hi - lo) / step + 1e-6) * step   -- the top value a step reaches
            local was = tonumber(r.value) or lo
            local x = was + d * step
            if x > hi + eps then x = (dir == 0) and lo or hi end
            if x < lo - eps then x = lo end
            if math.abs(x - was) < eps then return end
            v = string.format("%.10g", x)
        end
        if not set(o.name .. "." .. r.key, v) then tfe.render() return end
        thief.sfx_play("tick2")
        tfe.render()
        return
    end
end

function tfe.on_keydown(ev)
    local key = ev.parameters["key_identifier"]
    local K = rmlui.key_identifier
    if key == K["PRIOR"] or key == K["JOY_LEFTSHOULDER"] or key == K["NEXT"] or key == K["JOY_RIGHTSHOULDER"] then
        local d = (key == K["PRIOR"] or key == K["JOY_LEFTSHOULDER"]) and -1 or 1
        local at = 1
        for i, t in ipairs(TABS) do if t == tfe.tab then at = i end end
        tfe.set_tab(TABS[((at - 1 + d) % #TABS) + 1])
    elseif (key == K["LEFT"] or key == K["RIGHT"]) and tfe.focus_key ~= nil then
        tfe.cycle(tfe.focus_key, key == K["LEFT"] and -1 or 1)
    end
end
