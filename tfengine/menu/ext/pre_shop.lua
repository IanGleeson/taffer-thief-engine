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

-- A fix to the game's page: the help box at the bottom (name, description, picture) follows the row with focus only when a
-- row gains focus. Buying the last of an item (or selling the last one back from the cart) empties its row, the list is
-- redrawn on the next frame with the next item in the row that has focus, and no focus event comes, so the help box kept
-- showing the item just bought. After a buy or sell, once the list has been redrawn, the row is selected again if it now
-- holds another item. A row that is gone (the game hides unused storefront rows and takes cart rows out) hands focus to
-- the nearest row of the same kind still shown (the one now in its place, else the one before), else to any row shown on
-- its side. Lua has no timers here, so the wait is a short animation on a hidden element, the game's own trick
-- (dialog_saving.rml); its end calls tfe_shop_reselect. No element handle is kept across frames (a removed row's element
-- is gone): the row carries a mark attribute, and the panel is found again by its id.
local pending = nil
local flip = false

local function shown(ele)
    return ele ~= nil and ele.parent_node ~= nil and ele.style.display ~= "none"
end

function tfe_shop_reselect(document)
    local p = pending
    pending = nil
    if p == nil or document == nil then return end
    local panel = document:GetElementById(p.panel)
    if panel == nil then return end
    local items = panel:QuerySelectorAll("shop_item")
    local row = nil
    for _, item in ipairs(items) do
        if item:HasAttribute("tfe_mark") then row = item end
    end
    if row ~= nil then row:RemoveAttribute("tfe_mark") end
    if shown(row) then
        local objid = row:GetAttribute("objid")
        if objid ~= p.objid then thief.loadout_select_merchandise(objid, p.dir, p.container) end
        return
    end
    local function same(item) return item:GetAttribute("onfocus") == p.kind end
    local function try_order(test)
        for i = p.index, #items do
            if shown(items[i]) and test(items[i]) then items[i]:Focus() return true end   -- its onfocus selects it
        end
        for i = math.min(p.index - 1, #items), 1, -1 do
            if shown(items[i]) and test(items[i]) then items[i]:Focus() return true end
        end
        return false
    end
    if not try_order(same) then try_order(function() return true end) end
end

local function wrap(document)
    if shop == nil or shop.tfe_wrapped then return end
    if document:GetElementById("tfe_tick") == nil then
        document:AppendChild(document:CreateElement("tfe_tick"))
        local tick = document:GetElementById("tfe_tick") or document.last_child
        if tick == nil or tick.tag_name ~= "tfe_tick" then return end
        tick:SetAttribute("id", "tfe_tick")
        tick:SetAttribute("onanimationend", "tfe_shop_reselect(document)")
    end
    local function after(fn, dir, container)
        return function(ele)
            local doc = ele.owner_document
            local panel = shop.get_container(ele)
            local tick = doc and doc:GetElementById("tfe_tick")
            if panel == nil or tick == nil or panel.id == "" then fn(ele) return end
            -- the row's place in its panel (marked: two Lua handles of one element needn't be equal)
            for _, item in ipairs(panel:QuerySelectorAll("shop_item")) do item:RemoveAttribute("tfe_mark") end
            ele:SetAttribute("tfe_mark", "1")
            local index = 1
            for i, item in ipairs(panel:QuerySelectorAll("shop_item")) do
                if item:HasAttribute("tfe_mark") then index = i end
            end
            local objid = ele:GetAttribute("objid")
            local kind = ele:GetAttribute("onfocus")
            fn(ele)
            pending = { panel = panel.id, index = index, objid = objid, kind = kind, dir = dir, container = container }
            flip = not flip
            tick:SetClass("tfe_tick_a", flip)
            tick:SetClass("tfe_tick_b", not flip)
        end
    end
    shop.buy = after(shop.buy, 1, 2)      -- the same dir/container as the game's storefront_focus / cart_focus
    shop.sell = after(shop.sell, -1, 1)
    shop.tfe_wrapped = true
end
tfe_ext.on("load", wrap)
