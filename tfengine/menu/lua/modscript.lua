-- Taffer's Engine (tfengine.kpf): every page on the menu or dialog template runs gscript.lua again, which makes a new
-- gscript table; the map pages' wrapper of gscript.cycle_map (menu/ext/sim_map.lua) goes on the new one too. The engine runs
-- every enabled mod's modscript.lua.
if tfe_map ~= nil and tfe_map.wrap ~= nil then pcall(tfe_map.wrap) end

-- Keys for mods' actions (1.8.0): the default keys the mods' tfengine/actions.json ask for, bound and saved by the engine
-- (it binds an action's default only once, when the action has no key and nothing else uses that key; the call does
-- nothing until the mod list changes).
if tfe_call ~= nil then pcall(tfe_call, "keys.defaults") end
