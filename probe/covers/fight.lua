-- a fight to look at : two soldiers with rifles against the actor, who cannot die
-- run_string dofile([[<this folder>/fight.lua]]) , then fight.start(x, y, z, node), fight.where()
fight = fight or {}
fight.ids = {}
function fight.start(x, y, z, lv, count, gun, section, rank)
	local p = vector():set(x, y, z)
	for i = 1, count or 1 do
		local o = alife():create(section or "esc_soldier_respawn_1", p, lv, db.actor:game_vertex_id())
		if rank then o:set_rank(rank) end
		table.insert(fight.ids, o.id)
	end
	for i = 1, 100 do
		if level.object_by_id(fight.ids[#fight.ids]) then break end
		wait(50)
	end
	for i = #fight.ids - (count or 1) + 1, #fight.ids do	-- only the new ones, the others have their weapons
		local id = fight.ids[i]
		local n = level.object_by_id(id)
		if n then
			alife():create(gun or "wpn_ak74", n:position(), n:level_vertex_id(), n:game_vertex_id(), id)
			local ammo = string.match(system_ini():r_string(gun or "wpn_ak74", "ammo_class"), "[%w_%.%-]+")
			for k = 1, 6 do alife():create_ammo(ammo, n:position(), n:level_vertex_id(), n:game_vertex_id(), id, system_ini():r_u32(ammo, "box_size")) end
			n:change_team(n:team(), section and 2 or 1, section and 2 or 1)	-- two squads, not one
			n:set_relation(game_object.enemy, db.actor)
		end
	end
	log("FIGHT started " .. #fight.ids)
end
function fight.actor(x, y, z, tx, tz)
	db.actor:set_actor_position(vector():set(x, y, z))
	db.actor:set_actor_direction(math.atan2(tx - x, tz - z))
end
-- turns the actor to the first of them, a line for each : where he is, how far his head is from his feet to the side
function fight.where(look)
	for i, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n then
			local p, h, a, d = n:position(), n:bone_position("bip01_head"), db.actor:position(), n:direction()
			local w = n:active_item()
			log(string.format("FIGHT %d alive %s pos %.2f %.2f %.2f dir %.2f %.2f lean %.2f up %.2f dist %.1f gun %s enemy %s", i, tostring(n:alive()), p.x, p.y, p.z, d.x, d.z,
				math.sqrt((h.x - p.x)^2 + (h.z - p.z)^2), h.y - p.y, p:distance_to(a), w and w:section() or "-", n:best_enemy() and n:best_enemy():name() or "-"))
			if look and i == look then db.actor:set_actor_direction(math.atan2(p.x - a.x, p.z - a.z)) end
		end
	end
end
-- a grenade that is in the air when its owner is taken away never goes off, and everybody hides from it
function fight.stop()
	for i = 1, 65534 do local o = level.object_by_id(i) if o and not o:parent() and string.find(o:section(), "fake_missile") then o:explode(0) end end
	for _, id in ipairs(fight.ids or {}) do local o = alife():object(id) if o then alife():release(o, true) end end
	fight.ids = {}
end
log("FIGHT loaded")
