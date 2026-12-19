-- Taffer's Engine 1.9.0: the interface library (docs/ui.md). The engine links this file, rcss/tfe_art.rcss (the game's
-- art by name) and rcss/tfe_ui.rcss (the widgets' styles) into every menu template, so every menu page has tfe_ui.
-- It may run more than once for one page (a page on tpl_sim gets tpl_sim's and tpl_menu's links): everything here is
-- safe to define again, and state lives in tables kept across runs.
tfe_ui = tfe_ui or {}
local U = tfe_ui
U.bars = U.bars or {}   -- tab bars by id: their tabs, scroll and handlers (kept while the pages come and go)

-- ---- small helpers ---------------------------------------------------------------------------------------------------
function U.esc(s) return (string.gsub(tostring(s), "[&<>\"]", { ["&"] = "&amp;", ["<"] = "&lt;", [">"] = "&gt;", ["\""] = "&quot;" })) end

function U.setting(key)
    if type(tfe_call) ~= "function" then return nil end
    return tfe_call("engine.setting", key)
end

-- a "when" of a mod's list entry: "@self.<key>" (shown while that setting of the mod is on) or "@self.<key>=<value>"
-- (while it has that value); anything else, or none: shown
function U.when(mod, w)
    if w == nil or w == "" then return true end
    local k, v = string.match(w, "^@self%.([%w_%-%.]+)=(.*)$")
    if k == nil then k = string.match(w, "^@self%.([%w_%-%.]+)$") end
    if k == nil then return true end
    local cur = U.setting(mod .. "." .. k)
    if v ~= nil then return cur == v end
    return cur ~= nil and cur ~= "" and cur ~= "0" and cur ~= "false"
end

-- Lua source from tfe_call(name) run into a table, or nil
function U.call_table(name, ...)
    if type(tfe_call) ~= "function" then return nil end
    local src = tfe_call(name, ...)
    local fn = src and load(src)
    if fn == nil then return nil end
    local ok, t = pcall(fn)
    if ok and type(t) == "table" then return t end
    return nil
end

-- entries placed by "after": each goes after the entry its after names (an id), entries after the same one keeping
-- their list order; one naming nothing there goes at the end. list: the fixed entries first ({ id = ... }); add: the
-- mods' (each { id, after }), in mod-list order. Returns list with them in.
function U.place(list, add)
    local function index(id) for i, t in ipairs(list) do if t.id == id then return i end end return nil end
    -- (review) placed after a, directly or through entries placed after it (a chain stays together, whatever the order)
    local function follows(t, a)
        for _ = 1, 64 do
            if t == nil or t.anchor == nil then return false end
            if t.anchor == a then return true end
            local j = index(t.anchor)
            t = j and list[j] or nil
        end
        return false
    end
    local pending, progress = {}, true
    for _, e in ipairs(add) do pending[#pending + 1] = e end
    while progress and #pending > 0 do
        progress = false
        local rest = {}
        for _, e in ipairs(pending) do
            local a = (e.after ~= nil and e.after ~= "") and e.after or nil
            local i = a and index(a) or nil
            if i ~= nil then
                while list[i + 1] ~= nil and follows(list[i + 1], a) do i = i + 1 end
                e.anchor = a
                table.insert(list, i + 1, e)
                progress = true
            else
                rest[#rest + 1] = e
            end
        end
        pending = rest
        if not progress then
            for _, e in ipairs(pending) do list[#list + 1] = e end
            pending = {}
        end
    end
    return list
end

-- an element of tag made in parent (CreateElement gives a holder with no methods: usable once it is in the page)
function U.add(doc, parent, tag, id)
    local el = parent:AppendChild(doc:CreateElement(tag)) or parent.last_child
    if el ~= nil and id ~= nil then el:SetAttribute("id", id) end
    return el
end

-- ---- tab bars --------------------------------------------------------------------------------------------------------
-- A row of tab plates in a look cut from the game's art (rcss/tfe_ui.rcss: .tfe_look_<name>); each plate stretches to
-- an equal share of the width, and with more tabs than fit an arrow plate at each end scrolls the row.
--   tfe_ui.tabs(document, parent, {
--       id = "mybar",                 -- one bar per id (kept: its scroll survives the page being shown again)
--       look = "pause",               -- the plates' look (looks below, or a mod's: tfe_ui.look_add)
--       width = 773,                  -- the row's width (dp), as the stylesheet places it
--       tabs = { { label = "..." }, ... },
--       current = 2,                  -- the tab of this page (shown pressed, kept in view), or nil
--       current_live = false,         -- true: the current plate can still be clicked (a page opened from that tab)
--       pick = function(i, tab) end,  -- a plate clicked (the sound is played already)
--   })
-- Returns the bar element. tfe_ui.tabs_step(id, dir) moves to the tab before / after current (the gamepad's bumpers).
-- A look: finish = the piece after the last plate (dp), arrow = an arrow plate's width, min = the narrowest plate before
-- the row scrolls, min_scroll = the narrowest while it scrolls, fonts = { { plate width, class or nil }, ... } widest
-- first: the class put on the bar while the plates are at least that wide (nil: the look's own text size).
U.looks = U.looks or {}
-- the pause menu's plates (rcss/tfe_art.rcss tfe_pause_plate_*): the pillar after the last plate 19dp
U.looks.pause = { finish = 19, arrow = 95, min = 125, min_scroll = 115,
    fonts = { { 230, nil }, { 175, "tfe_f17" }, { 145, "tfe_f15" }, { 0, "tfe_f13" } } }
-- the Options page's strip (tfe_options_plate_*): its right edge 16dp
U.looks.options = { finish = 16, arrow = 70, min = 150, min_scroll = 130,
    fonts = { { 190, nil }, { 160, "tfe_f19" }, { 0, "tfe_f17" } } }

-- a mod's own look (its plates styled in its stylesheet as tfe_tabbar.tfe_look_<name>); true when taken
function U.look_add(name, o)
    if type(name) ~= "string" or not string.match(name, "^[%w_]+$") or type(o) ~= "table" then return false end
    local function num(v, d) v = tonumber(v); if v == nil or v < 0 then return d end return v end
    local look = { finish = num(o.finish, 0), arrow = num(o.arrow, 60), min = math.max(1, num(o.min, 120)), fonts = {} }
    look.min_scroll = math.max(1, num(o.min_scroll, look.min))
    for _, f in ipairs(type(o.fonts) == "table" and o.fonts or {}) do
        if type(f) == "table" and tonumber(f[1]) ~= nil and (f[2] == nil or type(f[2]) == "string") then look.fonts[#look.fonts + 1] = { tonumber(f[1]), f[2] } end
    end
    table.sort(look.fonts, function(a, b) return a[1] > b[1] end)
    U.looks[name] = look
    return true
end

local function layout(look, total, width)
    local w = width - look.finish
    if total <= math.max(1, math.floor(w / look.min)) then return total, false, w / total end
    local k = math.max(1, math.floor((w - 2 * look.arrow) / look.min_scroll))
    return k, true, (w - 2 * look.arrow) / k
end

local function font_of(look, plate)
    for _, f in ipairs(look.fonts) do if plate >= f[1] then return f[2] end end
    return nil
end

-- draws bar id into its element (again after a scroll)
function U.tabs_draw(id)
    local b = U.bars[id]
    if b == nil or b.el == nil then return end
    local look = U.looks[b.look] or U.looks.pause
    local n = #b.tabs
    local k, scrolls, plate = layout(look, n, b.width)
    if not scrolls then b.offset = 0 else b.offset = math.max(0, math.min(b.offset or 0, n - k)) end
    local rml = {}
    if scrolls then
        rml[#rml + 1] = string.format('<tfe_tabarrow class="left%s" onclick="tfe_ui.tabs_scroll(\'%s\', -1)"><tfe_tabicon /></tfe_tabarrow>',
            b.offset == 0 and " tfe_end" or "", id)
    end
    for i = b.offset + 1, math.min(n, b.offset + k) do
        rml[#rml + 1] = string.format('<tfe_tab class="%s" onclick="tfe_ui.tabs_pick(\'%s\', %d)"><span>%s</span></tfe_tab>',
            i == b.current and (b.current_live and "tfe_cur tfe_live" or "tfe_cur") or "", id, i, U.esc(b.tabs[i].label or ""))
    end
    if scrolls then
        rml[#rml + 1] = string.format('<tfe_tabarrow class="right%s" onclick="tfe_ui.tabs_scroll(\'%s\', 1)"><tfe_tabicon /></tfe_tabarrow>',
            b.offset + k >= n and " tfe_end" or "", id)
    end
    rml[#rml + 1] = "<tfe_tabend />"
    local fc = font_of(look, plate)
    for _, f in ipairs(look.fonts) do if f[2] ~= nil then b.el:SetClass(f[2], f[2] == fc) end end
    b.el.inner_rml = table.concat(rml)
    b.k = k
    if gscript ~= nil and gscript.hover_tick ~= nil then
        for _, tag in ipairs({ "tfe_tab", "tfe_tabarrow" }) do
            for _, el in ipairs(b.el:GetElementsByTagName(tag)) do gscript.hover_tick(el) end
        end
    end
end

function U.tabs(doc, parent, o)
    local id = string.gsub(tostring(o.id or "tfe_tabs"), "[^%w_]", "_")   -- (review) it goes into the plates' onclick
    local b = U.bars[id] or { offset = 0 }
    U.bars[id] = b
    b.doc, b.look, b.width, b.tabs, b.current, b.pick = doc, o.look or "pause", o.width or 538, o.tabs or {}, o.current, o.pick
    b.current_live = o.current_live and true or false
    local el = doc:GetElementById(id)
    if el == nil then el = U.add(doc, parent, "tfe_tabbar", id) end
    if el == nil then return nil end
    for name in pairs(U.looks) do el:SetClass("tfe_look_" .. name, name == b.look) end
    b.el = el
    -- this page's tab in view
    local look = U.looks[b.look] or U.looks.pause
    local k, scrolls = layout(look, #b.tabs, b.width)
    if scrolls and b.current ~= nil then
        if b.current <= b.offset then b.offset = b.current - 1 end
        if b.current > b.offset + k then b.offset = b.current - k end
    end
    U.tabs_draw(id)
    return el
end

local function sound() if thief ~= nil and thief.meta_snd_play ~= nil then thief.meta_snd_play("select") end end

function U.tabs_pick(id, i)
    local b = U.bars[id]
    if b == nil or b.tabs[i] == nil or b.pick == nil then return end
    sound()
    local ok, err = pcall(b.pick, i, b.tabs[i])
    if not ok then print("tfe_ui (" .. id .. "): " .. tostring(err)) end
end

function U.tabs_scroll(id, dir)
    local b = U.bars[id]
    if b == nil then return end
    local o = math.max(0, math.min((b.offset or 0) + dir, #b.tabs - (b.k or #b.tabs)))
    if o == b.offset then return end
    b.offset = o
    sound()
    local ok, err = pcall(U.tabs_draw, id)
    if not ok then print("tfe_ui (" .. id .. "): " .. tostring(err)) end
end

function U.tabs_step(id, dir)
    local b = U.bars[id]
    if b == nil or #b.tabs == 0 then return false end
    local n = #b.tabs
    local to = b.current and ((b.current - 1 + dir) % n) + 1 or 1
    U.tabs_pick(id, to)
    return true
end

-- ---- menu entries ----------------------------------------------------------------------------------------------------
-- Buttons mods add to the game's menus (tfengine/menu_entries.json, tfe_call("entries.list")), put in as the game's own
-- buttons of that menu. The game's buttons are known by what they open (their onclick): "after" names one of them, or
-- another entry (<mod>.<key>); without it, an entry goes before the menu's last button (Quit, Back, End Game). An entry
-- with "hide" takes one of the game's buttons away (and leaves room for another entry).
-- A column holds `slots` buttons (main_items: 956dp of 112dp tiles; the pause menu: its six painted slots). Page 1 is the
-- game's column: its buttons, then the entries with "place": "first", then the others while there is room. The rest go on
-- more pages of the column, in mod-list order; an arrow at each side of the column (Left / Right, the bumpers in the main
-- menu and Extras) turns them. ends: the top and bottom tiles have their own pictures (classes first / last), set here
-- after each change.
U.MENUS = U.MENUS or {
    main = { box = "main_items", tag = "main_link", slots = 8, ends = true, bumpers = true, buttons = {
        { "continue", "continue_click" }, { "newGame", "mission_new.rml" }, { "loadGame", "load_game.rml" },
        { "options", "push_options_menu" }, { "intro", "thief.intro" }, { "extras", "main_extras.rml" }, { "quit", "dialog_quit" } } },
    extras = { box = "main_items", tag = "main_link", slots = 8, ends = true, bumpers = true, buttons = {
        { "vault", "vault_folder" }, { "mods", "mods.rml" }, { "achievements", "achievements.rml" },
        { "credits", "credits.rml" }, { "back", "pop_menu" } } },
    pause = { box = "sim_left", tag = "sim_button", class = "nav_auto", slots = 6, buttons = {
        { "continue", "pop_or_continue" }, { "saveGame", "save_game.rml" }, { "loadGame", "load_game.rml" },
        { "options", "push_options_menu" }, { "restart", "dialog_restart" }, { "endGame", "dialog_end" } } },
}
U.pages = U.pages or {}   -- by menu: { box, M, pages = { { element, ... }, ... }, cur } (made again each time the page loads)

local function entry_click(e)
    if e.act == "page" then return "kex.push_menu('" .. e.target .. "')" end
    if e.act == "dialog" then return "kex.open_dialog('" .. e.target .. "')" end
    return e.target
end

local function entry_el(doc, box, M, e, before)   -- the entry's button, made before element `before` (nil: at the end)
    local id = "tfe_entry_" .. string.gsub(e.id, "[^%w]", function(c) return string.format("_%02x", string.byte(c)) end)   -- (review) one id per entry
    local el = doc:GetElementById(id)
    if el ~= nil then return el end
    local holder = doc:CreateElement(M.tag)
    if before ~= nil then el = box:InsertBefore(holder, before) or before.previous_sibling
    else el = box:AppendChild(holder) or box.last_child end
    if el == nil then return nil end
    el:SetAttribute("id", id)
    if M.class ~= nil then el:SetClass(M.class, true) end
    el:SetAttribute("onclick", entry_click(e))
    el.inner_rml = "<span>" .. U.esc(e.label) .. "</span>"
    if gscript ~= nil and gscript.hover_tick ~= nil then gscript.hover_tick(el) end
    return el
end

-- the menu's entries put into this page (once: a page loads once each time it opens)
function U.entries_put(doc, menu)
    local M = U.MENUS[menu]
    if M == nil then return end
    local box = doc:QuerySelector(M.box)
    if box == nil then return end
    U.pages[menu] = nil
    local all = U.call_table("entries.list")
    if all == nil then return end
    -- the game's buttons on this page, by what they open
    local game, els, gameEls = {}, {}, {}
    for _, el in ipairs(box:GetElementsByTagName(M.tag)) do
        local click = el:GetAttribute("onclick") or ""
        for _, b in ipairs(M.buttons) do
            if els[b[1]] == nil and string.find(click, b[2], 1, true) then
                els[b[1]] = el
                game[#game + 1] = { id = b[1] }
                gameEls[#gameEls + 1] = el
            end
        end
    end
    if #game == 0 then return end
    local before_last = #game >= 2 and game[#game - 1].id or game[1].id
    local add, hidden = {}, 0
    for _, e in ipairs(all) do
        if e.menu == menu and U.when(e.mod, e.when) then
            if e.act == "hide" then
                local el = els[e.target]
                if el ~= nil and not el:IsClassSet("tfe_hidden") then el:SetClass("tfe_hidden", true); hidden = hidden + 1 end
            else
                e.id = e.mod .. "." .. e.key
                add[#add + 1] = e
            end
        end
    end
    -- page 1's room: every game button counted (Continue's data-if may hide it only after this), less those hidden here
    local room = math.max(0, M.slots - (#game - hidden))
    local first, rest = {}, {}
    for _, e in ipairs(add) do if e.place == "first" then first[#first + 1] = e end end
    for _, e in ipairs(add) do if e.place ~= "first" then first[#first + 1] = e end end
    for i = #first, room + 1, -1 do table.insert(rest, 1, table.remove(first, i)) end
    -- page 1: each one after the button or entry before it in the merged order
    for _, e in ipairs(first) do if e.after == nil or e.after == "" then e.after = before_last end end
    local page1 = {}
    local prev = nil
    for _, e in ipairs(U.place(game, first)) do
        if els[e.id] ~= nil then prev = els[e.id]
        elseif prev ~= nil then
            local el = entry_el(doc, box, M, e, prev.next_sibling)
            if el ~= nil then els[e.id] = el; prev = el end
        end
    end
    for _, el in ipairs(box:GetElementsByTagName(M.tag)) do page1[#page1 + 1] = el end
    -- the other pages: the rest in mod-list order (one after another of them kept together), at the column's end
    local P = { box = box, M = M, pages = { page1 }, cur = 1, menu = menu }
    if #rest > 0 then
        local order, n = U.place({}, rest), 0
        for _, e in ipairs(order) do
            local el = entry_el(doc, box, M, e, nil)
            if el ~= nil then
                if n % M.slots == 0 then P.pages[#P.pages + 1] = {} end
                local pg = P.pages[#P.pages]
                pg[#pg + 1] = el
                n = n + 1
            end
        end
        print("tfe_ui: " .. #rest .. " more buttons in the " .. menu .. " menu on " .. (#P.pages - 1) .. " more page(s)")
    end
    U.pages[menu] = P
    if #P.pages > 1 then U.page_arrows(doc, P) end
    U.page_show(menu, 1, false)
end

-- page p of the menu's column shown (focus: move the focus to its first button)
function U.page_show(menu, p, focus)
    local P = U.pages[menu]
    if P == nil then return end
    p = math.max(1, math.min(p, #P.pages))
    P.cur = p
    for i, pg in ipairs(P.pages) do
        for _, el in ipairs(pg) do el:SetClass("tfe_offpage", i ~= p) end
    end
    U.ends(P.box, P.M)
    if P.left ~= nil then P.left:SetClass("tfe_end", p == 1) end
    if P.right ~= nil then P.right:SetClass("tfe_end", p == #P.pages) end
    if P.num ~= nil then P.num.inner_rml = p .. " / " .. #P.pages end
    if focus then
        for _, el in ipairs(P.pages[p]) do
            if not el:IsClassSet("tfe_hidden") and el.style.display ~= "none" then el:Focus(); break end
        end
    end
end

function U.page_step(menu, dir)
    local P = U.pages[menu]
    if P == nil or #P.pages < 2 then return false end
    local to = P.cur + dir
    if to < 1 or to > #P.pages then return true end
    if thief ~= nil and thief.meta_snd_play ~= nil then thief.meta_snd_play("select") end
    U.page_show(menu, to, true)
    return true
end

-- the arrows beside the column, the page number under it, and the keys
function U.page_arrows(doc, P)
    local parent = P.box.parent_node
    if parent == nil then return end
    local function make(tag, cls, click)
        local el = parent:AppendChild(doc:CreateElement(tag)) or parent.last_child
        if el == nil then return nil end
        el:SetClass("tfe_pg_" .. P.menu, true)
        if cls ~= nil then el:SetClass(cls, true) end
        if click ~= nil then el:SetAttribute("onclick", click) end
        if click ~= nil and gscript ~= nil and gscript.hover_tick ~= nil then gscript.hover_tick(el) end
        return el
    end
    P.left = make("tfe_pagearrow", "left", "tfe_ui.page_step('" .. P.menu .. "', -1)")
    P.right = make("tfe_pagearrow", "right", "tfe_ui.page_step('" .. P.menu .. "', 1)")
    P.num = make("tfe_pagenum", nil, nil)
    local menu = P.menu
    -- (game run pg1) handled keys stop here: Right also moved the focus to the button on the right (main menu: Campaign);
    -- Esc on a later page goes back to page 1 (the button it presses, Back / Continue, is on page 1, hidden: it did nothing)
    doc:AddEventListener("keydown", function(ev)
        if rmlui == nil or rmlui.key_identifier == nil then return end
        local K, key = rmlui.key_identifier, ev.parameters["key_identifier"]
        local bump = U.MENUS[menu] and U.MENUS[menu].bumpers
        local Pm = U.pages[menu]
        if Pm == nil or #Pm.pages < 2 then return end
        if key == K["LEFT"] or (bump and key == K["JOY_LEFTSHOULDER"]) then U.page_step(menu, -1); ev:StopPropagation()
        elseif key == K["RIGHT"] or (bump and key == K["JOY_RIGHTSHOULDER"]) then U.page_step(menu, 1); ev:StopPropagation()
        elseif Pm.cur > 1 and key ~= nil and (key == K["ESCAPE"] or (K["JOY_FACE_RIGHT"] ~= nil and key == K["JOY_FACE_RIGHT"])) then
            U.page_show(menu, 1, true); ev:StopPropagation()
        end
    end)
end

-- the column's top and bottom tiles: classes first / last on the first and last button shown (menus with ends)
function U.ends(box, M)
    if not M.ends then return end
    local shown = {}
    for _, el in ipairs(box:GetElementsByTagName(M.tag)) do
        el:SetClass("first", false); el:SetClass("last", false)
        if not el:IsClassSet("tfe_hidden") and not el:IsClassSet("tfe_offpage") and el.style.display ~= "none" then shown[#shown + 1] = el end
    end
    if #shown > 0 then shown[1]:SetClass("first", true); shown[#shown]:SetClass("last", true) end
end

-- the page shown again (the menu's own on_show may have set the end tiles on the game's first and last)
function U.entries_show(menu)
    local P = U.pages[menu]
    if P ~= nil then U.page_show(menu, P.cur, false) end
end
