-- Taffer's Engine (tfengine.kpf): every page on the menu or dialog template runs gscript.lua again, which makes a new
-- gscript table; the map pages' wrapper of gscript.cycle_map (menu/ext/sim_map.lua) goes on the new one too. The engine runs
-- every enabled mod's modscript.lua.
if tfe_map ~= nil and tfe_map.wrap ~= nil then pcall(tfe_map.wrap) end

-- Keys for mods' actions (1.8.0): the default keys the mods' tfengine/actions.json ask for, bound once (the engine says which:
-- an action without a key whose default key nothing else uses, never offered before). "bind" is the Kex console's command.
if tfe_keys_done == nil and tfe_call ~= nil and kex ~= nil and kex.execute ~= nil then
    tfe_keys_done = true
    local ok, list = pcall(tfe_call, "keys.defaults")
    if ok and type(list) == "string" then
        for key, cmd in string.gmatch(list, "([^\t\n]+)\t([^\n]+)\n") do
            pcall(kex.execute, "bind " .. key .. ' "' .. cmd .. '"')
        end
    end
end
