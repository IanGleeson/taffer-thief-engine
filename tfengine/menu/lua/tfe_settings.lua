-- Taffer's Engine: the settings page (tfe_settings.rml). It asks dxgi.dll through the Lua bridge (1.3.0 and later):
-- tfe_call("engine.state") gives the values and which features are in, tfe_call("engine.set", key, value) changes one
-- (written to tfengine.txt and applied at once). The page keeps its own copy and redraws from it. The Mods tab (1.5.0)
-- shows the settings mods declare in their tfengine/settings.json and plugins through the engine
-- (tfe_call("engine.modsettings")); they are saved as <mod>.<key>.
tfe = tfe or {}
tfe.tab = tfe.tab or "shop"
tfe.focus_key = nil
tfe.shown = {}

local TABS = { "shop", "mods", "engine", "plugins" }
local PLUGIN_ROWS = 9   -- rows that fit under the heading (708 dp)

local TYPES = {
    arrows = "Arrows", throwables = "Bombs and Thrown Tools", potions = "Potions", tools = "Tools",
    maps = "Maps and Notes", other = "Everything Else",
}
local ROWS = { "normal", "compact", "dense" }
local ROWS_LABEL = { normal = "Normal", compact = "Compact", dense = "Dense" }
local PLACE = { "1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th", "9th", "10th", "11th", "12th", "13th", "14th", "15th", "16th" }

-- the shop's types: the engine's list (the game's six and any a mod adds in its tfengine/shop.json), else the six
local function families(st)
    local list = {}
    if type(st.families) == "table" and #st.families > 0 then
        for _, f in ipairs(st.families) do list[#list + 1] = { name = f.name, label = f.label or f.name } end
    else
        for _, n in ipairs({ "arrows", "throwables", "potions", "tools", "maps", "other" }) do list[#list + 1] = { name = n, label = TYPES[n] } end
    end
    return list
end
local function family_label(st, name)
    for _, f in ipairs(families(st)) do if f.name == name then return f.label end end
    return name
end

local HELP = {
    shopBoxes = "Shows saved gold and the fence's cuts (Taffer's Economy) in boxes beside Cash, instead of as lines in your starting gear.",
    shopRibbon = "Puts a purple ribbon on Black Market offers, in the wares and in what you have bought.",
    shopRows = "How tall the shop's rows are: Normal is the game's, Compact fits about 11 rows, Dense about 13.",
    shopSort = "Sorts the shop's lists by type, then within each type as chosen below. Off keeps the game's own order.",
    shopSortBy = "Within each type: by price, cheapest first, or in the order the campaign first offers each item. A Black Market offer stays next to the item it copies.",
    order = "Where this type comes in the shop's lists. Left moves it up, right moves it down.",
    order_off = "Where this type comes in the shop's lists. Turn on Sort the lists to change it.",
    pictures = "Extras > Mods shows the picture of each mod in the mods folder. Off: this game version moved the code it needs.",
    overlay = "Removing one script overlay item (a mod's HUD icon) no longer blanks or swaps another's picture. Off: this game version moved the code it needs.",
    items = "Mods' scripts can show up to 256 overlay items (HUD icons, menus drawn in the game) at once, instead of the game's 64. Off: this game version reads the item table in a way the engine doesn't know.",
    dds = "Uncompressed 32-bit .dds textures (some texture packs and Thief II material use them) load with their own colours; the game swapped red and blue in them and could crash. Off: this game version moved the code it needs.",
    menukeep = "Overlay items (mods' HUD icons) keep their pictures when the pause menu opens and closes; the game emptied them all. Off: this game version moved the code it needs.",
    keep = "An overlay item a script leaves out for a frame or more keeps its picture and size, and shows again as it was when drawn again. The game lost both. Off: this game version moved the code it needs.",
    bitmaps = "Mods' scripts can load up to 1024 different overlay pictures (DarkOverlay.GetBitmap) in a session, instead of the game's 128. Off: this game version reads the bitmap table in a way the engine doesn't know.",
    chain = "Another mod that is also a dxgi.dll (ReShade, Luma, a mouse fix) works beside this one when it is renamed dxgi_chain.dll (or dxgi_reshade.dll) in the game folder, or named by dxgiChain in tfengine.txt: the game's graphics calls go on to it. Windows: no other one is set up.",
    frame = "Overlay items made or redrawn in the same moment all get their pictures; the game drew only the first 15 and left the rest blank. Off: this game version moved the code it needs.",
    icons = "Shop rows scrolled into view with the mouse wheel get their item pictures. Off: this game version moved the code it needs.",
    lists = "Lets the shop's lists be sorted and lets this mod's shop page mark rows. Off: this game version moved the code it needs.",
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

local function order_list(st)
    local known, list, seen = {}, {}, {}
    for _, f in ipairs(families(st)) do known[f.name] = true end
    for name in string.gmatch(tostring(st.shopOrder or ""), "[^,%s]+") do
        if known[name] and not seen[name] then list[#list + 1] = name seen[name] = true end
    end
    for _, f in ipairs(families(st)) do
        if not seen[f.name] then list[#list + 1] = f.name seen[f.name] = true end
    end
    return list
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

-- a Mods tab row: its key is "m_<owner>_<row>" (places in tfe.ms)
local function mod_row(key)
    local oi, ri = string.match(key or "", "^m_(%d+)_(%d+)$")
    local ms = tfe.ms
    if oi == nil or ms == nil then return nil end
    local o = ms.owners[tonumber(oi)]
    local r = o ~= nil and o.rows[tonumber(ri)] or nil
    if r == nil or r.key == nil then return nil end
    return o, r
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
            elseif r.key ~= nil then
                rows = rows .. row("m_" .. oi .. "_" .. ri, r.label or r.key, mod_value_text(r), st.feat ~= nil and st.feat.lua)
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
    elseif tfe.tab == "shop" then
        local can = st.feat ~= nil and st.feat.lua and st.feat.lists
        rows = '<tfe_sethead>The shop page</tfe_sethead>'
            .. row("shopBoxes", "Info boxes beside Cash", onoff(st.shopBoxes), can)
            .. row("shopRibbon", "Black Market ribbon", onoff(st.shopRibbon), can)
            .. row("shopRows", "Shop rows", ROWS_LABEL[st.shopRows] or "Compact", can)
            .. '<tfe_sethead>Sorting</tfe_sethead>'
            .. row("shopSort", "Sort the lists", onoff(st.shopSort), can)
            .. row("shopSortBy", "Within a type", st.shopSortBy == "campaign" and "Campaign order" or "Price", can and st.shopSort == 1)
        for i, name in ipairs(order_list(st)) do
            rows = rows .. row("ord_" .. name, family_label(st, name), PLACE[i] or tostring(i), can and st.shopSort == 1)
        end
        local key = tfe.focus_key
        if key ~= nil and string.sub(key, 1, 4) == "ord_" then key = (st.shopSort == 1) and "order" or "order_off" end
        help = HELP[key] or "Select a setting to change it. The shop shows a change the next time it opens."
        if st.feat == nil or not st.feat.lists then
            help = "This game version moved code the shop settings rely on, so they can't be changed until Taffer's Engine is updated."
        elseif tfe.why ~= nil then
            help = "Not changed: " .. tfe.why
        elseif st.unsaved then
            help = "The last change counts until you quit, but it couldn't be saved to the settings file."
        end
    elseif tfe.tab == "mods" then
        rows = mods_rows(st)
        local _, r = mod_row(tfe.focus_key)
        help = (r ~= nil and r.help) or (r == nil and "Select a setting to change it.") or ""
        if tfe.why ~= nil then
            help = "Not changed: " .. tfe.why
        elseif st.unsaved then
            help = "The last change counts until you quit, but it couldn't be saved to the settings file."
        end
    elseif tfe.tab == "plugins" then
        local list = st.plugins or {}
        rows = '<tfe_sethead>Plugins (tfengine\\plugins in the game folder)</tfe_sethead>'
        if #list == 0 then
            rows = rows .. '<tfe_note>No plugins are installed. A plugin is a DLL written for Taffer\'s Engine, placed in the tfengine\\plugins folder in the game folder; the game loads it at its next start.</tfe_note>'
        end
        for i, p in ipairs(list) do
            if i > PLUGIN_ROWS then break end
            local name = (p.title ~= nil and p.title ~= "") and p.title or p.file
            local value = p.on and ((p.version ~= nil and p.version ~= "") and p.version or "On") or "Off"
            rows = rows .. row("plugin_" .. i, name, value, false)
        end
        local i = tonumber(string.match(tfe.focus_key or "", "^plugin_(%d+)$") or "")
        local p = i and list[i]
        if p ~= nil then
            help = esc(p.file .. ".dll" .. (p.on and " is running." or " is loaded but chose not to run (see its log or the engine's log)."))
        elseif #list > PLUGIN_ROWS then
            help = esc((#list - PLUGIN_ROWS) .. " more plugins are loaded; the engine's log lists them all.")
        else
            help = ""
        end
        set_html(doc, "tfe_setrows", rows)
        set_html(doc, "tfe_sethelp", help)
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
            .. row("dds", "32-bit .dds textures", on(f.dds), false)
            .. row("icons", "Shop icons after a scroll", on(f.icons), false)
            .. row("lists", "Shop lists", on(f.lists), false)
            .. row("menu", "Menu pages from mods", on(f.menu), false)
            .. row("ext", "Page extensions", on(f.ext), false)
            .. row("lua", "Settings page", on(f.lua), false)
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
    if string.sub(key, 1, 2) == "m_" then
        local o, r = mod_row(key)
        if r == nil then return end
        local v
        if r.type == "onoff" then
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
    if not st.feat.lists then return end
    if key == "shopBoxes" or key == "shopRibbon" or key == "shopSort" then
        local v = (st[key] == 1) and 0 or 1
        if not set(key, v) then tfe.render() return end
    elseif key == "shopRows" then
        local at = 2
        for i, r in ipairs(ROWS) do if r == st.shopRows then at = i end end
        local to = ((at - 1 + d) % #ROWS) + 1
        if not set(key, ROWS[to]) then tfe.render() return end
    elseif key == "shopSortBy" then
        if st.shopSort ~= 1 then return end
        if not set(key, st.shopSortBy == "campaign" and "price" or "campaign") then tfe.render() return end
    elseif string.sub(key, 1, 4) == "ord_" then
        if st.shopSort ~= 1 then return end
        local name = string.sub(key, 5)
        local list = order_list(st)
        local at = 0
        for i, n in ipairs(list) do if n == name then at = i end end
        local to = at + d
        if at == 0 or to < 1 or to > #list then return end
        list[at], list[to] = list[to], list[at]
        if not set("shopOrder", table.concat(list, ",")) then tfe.render() return end
    else
        return
    end
    thief.sfx_play("tick2")
    tfe.render()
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
