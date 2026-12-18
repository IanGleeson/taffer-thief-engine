-- Taffer's Engine (tfengine.kpf): every page on the menu or dialog template runs gscript.lua again, which makes a new
-- gscript table; the map pages' wrapper of gscript.cycle_map (menu/ext/sim_map.lua) goes on the new one too. The engine runs
-- every enabled mod's modscript.lua.
if tfe_map ~= nil and tfe_map.wrap ~= nil then pcall(tfe_map.wrap) end
