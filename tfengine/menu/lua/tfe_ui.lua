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
-- slots: the buttons the column holds (main_items 956dp of 112dp tiles; sim_left 815dp of 84dp with 22dp gaps); ends: the
-- top and bottom tiles have their own pictures (classes first / last), set again here (main.lua does it on show itself)
U.MENUS = U.MENUS or {
    main = { box = "main_items", tag = "main_link", slots = 8, buttons = {
        { "continue", "continue_click" }, { "newGame", "mission_new.rml" }, { "loadGame", "load_game.rml" },
        { "options", "push_options_menu" }, { "intro", "thief.intro" }, { "extras", "main_extras.rml" }, { "quit", "dialog_quit" } } },
    extras = { box = "main_items", tag = "main_link", slots = 8, ends = true, buttons = {
        { "vault", "vault_folder" }, { "mods", "mods.rml" }, { "achievements", "achievements.rml" },
        { "credits", "credits.rml" }, { "back", "pop_menu" } } },
    pause = { box = "sim_left", tag = "sim_button", class = "nav_auto", slots = 7, buttons = {
        { "continue", "pop_or_continue" }, { "saveGame", "save_game.rml" }, { "loadGame", "load_game.rml" },
        { "options", "push_options_menu" }, { "restart", "dialog_restart" }, { "endGame", "dialog_end" } } },
}

local function entry_click(e)
    if e.act == "page" then return "kex.push_menu('" .. e.target .. "')" end
    if e.act == "dialog" then return "kex.open_dialog('" .. e.target .. "')" end
    return e.target
end

-- the menu's entries put into this page (once: a page loads once each time it opens)
function U.entries_put(doc, menu)
    local M = U.MENUS[menu]
    if M == nil then return end
    local box = doc:QuerySelector(M.box)
    if box == nil then return end
    local all = U.call_table("entries.list")
    if all == nil then return end
    -- the game's buttons on this page, by what they open
    local game, els = {}, {}
    for _, el in ipairs(box:GetElementsByTagName(M.tag)) do
        local click = el:GetAttribute("onclick") or ""
        for _, b in ipairs(M.buttons) do
            if els[b[1]] == nil and string.find(click, b[2], 1, true) then
                els[b[1]] = el
                game[#game + 1] = { id = b[1] }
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
                if e.after == nil or e.after == "" then e.after = before_last end
                add[#add + 1] = e
            end
        end
    end
    -- the room left: every game button counted (Continue's data-if may hide it only after this), less those hidden here
    local room = math.max(0, M.slots - (#game - hidden))
    if #add > room then
        local names = {}
        for i = room + 1, #add do names[#names + 1] = add[i].id end
        print("tfe_ui: only " .. room .. " more buttons fit in the " .. menu .. " menu - left out: " .. table.concat(names, ", "))
        for i = #add, room + 1, -1 do table.remove(add, i) end
    end
    if #add == 0 then U.ends(box, M); return end
    -- each one after the button or entry before it in the merged order
    local order = U.place(game, add)
    local prev = nil
    for _, e in ipairs(order) do
        if els[e.id] ~= nil then
            prev = els[e.id]
        elseif prev ~= nil then
            local id = "tfe_entry_" .. string.gsub(e.id, "[^%w]", function(c) return string.format("_%02x", string.byte(c)) end)   -- (review) one id per entry
            local el = doc:GetElementById(id)
            if el == nil then
                local holder, nxt = doc:CreateElement(M.tag), prev.next_sibling
                if nxt ~= nil then el = box:InsertBefore(holder, nxt) or nxt.previous_sibling
                else el = box:AppendChild(holder) or box.last_child end
                if el ~= nil then
                    el:SetAttribute("id", id)
                    if M.class ~= nil then el:SetClass(M.class, true) end
                    el:SetAttribute("onclick", entry_click(e))
                    el.inner_rml = "<span>" .. U.esc(e.label) .. "</span>"
                    if gscript ~= nil and gscript.hover_tick ~= nil then gscript.hover_tick(el) end
                end
            end
            if el ~= nil then els[e.id] = el; prev = el end
        end
    end
    U.ends(box, M)
end

-- the column's top and bottom tiles: classes first / last on the first and last button shown (menus with ends)
function U.ends(box, M)
    if not M.ends then return end
    local shown = {}
    for _, el in ipairs(box:GetElementsByTagName(M.tag)) do
        el:SetClass("first", false); el:SetClass("last", false)
        if not el:IsClassSet("tfe_hidden") and el.style.display ~= "none" then shown[#shown + 1] = el end
    end
    if #shown > 0 then shown[1]:SetClass("first", true); shown[#shown]:SetClass("last", true) end
end
