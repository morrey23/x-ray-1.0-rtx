-- launchers.lua : after fight.lua and arena.lua, before arena.start. Those who have a launcher under the barrel get three grenades for it,
-- those who have a whole one lose their other rifles, a pistol stays. The first man of each team gets arena.gunner :
-- wpn_groza, wpn_fn2000 (the launcher is built in), wpn_rg-6, wpn_rpg7. All of them : arena.start(3, 900, 900, "wpn_groza", "wpn_groza")
-- The same for shotguns : GUNNER2=wpn_spas12, or wpn_bm16, wpn_toz34, wpn_wincheaster1300, wpn_protecta. With arena.both = true he keeps his rifle and changes them
launchers = launchers or {}
launchers.done = {}
local whole = { ["wpn_rg-6"] = true, ["wpn_rpg7"] = true }
local function single(s, ini) return whole[s] or (not arena.both and ini:line_exist(s, "ef_weapon_type") and ini:r_u32(s, "ef_weapon_type") == 9) end
function launchers.arm()
	local ini = system_ini()
	for _, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n and n:alive() then	-- a new thing comes to him a moment later, so it is looked for every time
			local guns, heavy = {}, false
			n:iterate_inventory(function(npc, item)
				local s = item:section()
				if ini:line_exist(s, "ammo_class") and ini:line_exist(s, "slot") and ini:r_u32(s, "slot") == 2 then table.insert(guns, { item:id(), s }) heavy = heavy or single(s, ini) end
			end, n)
			for _, g in ipairs(guns) do
				if heavy and not single(g[2], ini) then
					local o = alife():object(g[1]) if o then alife():release(o, true) end
				elseif ini:line_exist(g[2], "grenade_launcher_status") and ini:r_u32(g[2], "grenade_launcher_status") == 1 and not launchers.done[id] then
					launchers.done[id] = true
					local grenade = string.match(ini:r_string(g[2], "grenade_class"), "[%w_%.%-]+")
					for i = 1, 3 do alife():create(grenade, n:position(), n:level_vertex_id(), n:game_vertex_id(), id) end
					log(string.format("LAUNCHER %d has %s and three %s", id, g[2], grenade))
				end
				if whole[g[2]] and not launchers.done[id] then launchers.done[id] = true log(string.format("LAUNCHER %d has %s, rank %d", id, g[2], n:character_rank())) end
			end
		end
	end
end
if arena.help ~= launchers.help then	-- arena.lua may have been loaded anew
	local help = arena.help
	function launchers.help() help() launchers.arm() end
	arena.help = launchers.help
end
log("LAUNCHERS loaded")
