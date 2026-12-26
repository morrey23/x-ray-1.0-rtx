-- beast.lua : three men against one beast on the arena of the Bar, after fight.lua and arena.lua. The actor watches from a container and nobody touches him.
-- beast.start(rank, section, count, gun) : beast.start(100, "bloodsucker_normal"), beast.start(950, "bloodsucker_normal", 1, "wpn_spas12"), beast.start(100, "dog_normal").
-- beast.pack = 4 before it : so many beasts. beast.boxes = true : each man stands on a container of 1.1 m and stays there, objects.lua is needed. 0 men : it goes for the actor. beasts.sh has ready scenes
-- beast.leader = 950 before it : the first man has this rank. beast.grenades = true : each man has two. beast.where() a line for each, beast.empty() takes their ammunition away. The log : PROBE_DANGER, PROBE_FRIGHT.
beast = beast or {}
beast.men, beast.lair = beast.men or { { 152, 92 }, { 155, 94 }, { 149, 94 } }, beast.lair or { 152, 118 }
local function put(at)
	for r = 0, 6 do for k = 0, 7 do
		local p = vector():set(at[1] + r * math.sin(k * 0.785), -21, at[2] + r * math.cos(k * 0.785))
		local lv = level.vertex_id(p)
		if lv and lv < 4294967295 and math.abs(level.vertex_position(lv).y + 21) < 1 then return level.vertex_position(lv), lv end
	end end
end
function beast.start(rank, section, count, gun)
	fight.stop()
	arena.watch()
	beast.ids = {}
	for i = 1, math.min(count or 3, #beast.men) do
		local p, lv = put(beast.men[i])
		if p and beast.boxes then
			local box = objects.crate("konteyner_01", p.x, p.z)
			for k = 1, 100 do if box and level.object_by_id(box) then break end wait(50) end
			wait(500)
			p.y = p.y + 1.2
		end
		if p then
			fight.start(p.x, p.y, p.z, lv, 1, gun, beast.profile or "esc_stalker_respawn_1", (i == 1 and beast.leader) or rank)
			local n = level.object_by_id(fight.ids[#fight.ids])
			if n then
				n:set_character_community(beast.community or "stalker", 2, 2)
				n:set_relation(game_object.friend, db.actor)
				n:add_restrictions("bar_restrictor,bar_arena_restrictor", "")
				if beast.boxes then n:movement_enabled(false) end
				if beast.grenades then for k = 1, 2 do alife():create("grenade_f1", n:position(), n:level_vertex_id(), n:game_vertex_id(), n:id()) end end
				table.insert(beast.ids, n:id())
			end
		end
	end
	for i = 1, beast.pack or 1 do
		local p, lv = put({ beast.lair[1] + 2 * (i - 1), beast.lair[2] })
		if not p then log("BEAST no place for it") return end
		local id = alife():create(section or "bloodsucker_normal", p, lv, db.actor:game_vertex_id()).id
		table.insert(fight.ids, id)	-- fight.stop() takes it away too
		for i = 1, 100 do if level.object_by_id(id) then break end wait(50) end
		local b = level.object_by_id(id)
		if not b then log("BEAST it has not come") return end
		b:add_restrictions("bar_restrictor,bar_arena_restrictor", "")
		beast.id = id
		-- it comes to them itself, it does not wait until it hears somebody: each to a man of its own, to the actor if there are none. They know of it too
		b:make_object_visible_somewhen(#beast.ids > 0 and level.object_by_id(beast.ids[(i - 1) % #beast.ids + 1]) or db.actor)
		for _, man in ipairs(beast.ids) do
			local n = level.object_by_id(man)
			if n and n:alive() then n:make_object_visible_somewhen(b) end
		end
		log(string.format("BEAST %s %d against %d men of the rank %d", b:section(), id, #beast.ids, rank or 0))
	end
end
function beast.empty()
	for _, id in ipairs(beast.ids) do
		local n = level.object_by_id(id)
		if n and n:alive() then
			n:iterate_inventory(function(npc, item)
				if string.find(item:section(), "ammo") then alife():release(alife():object(item:id()), true) elseif system_ini():line_exist(item:section(), "ammo_class") then item:set_ammo_elapsed(0) end
			end, n)
		end
	end
end
function beast.where()
	local b = level.object_by_id(beast.id)
	if b then log(string.format("BEAST alive %s health %.2f", tostring(b:alive()), b.health)) end
	for _, id in ipairs(beast.ids) do
		local n = level.object_by_id(id)
		if n then
			local p = n:position()
			log(string.format("BEAST man %d rank %d alive %s health %.2f pos %.1f %.1f %.1f, to it %.1f, enemy %s", id, n:character_rank(), tostring(n:alive()), n.health, p.x, p.y, p.z, b and b:position():distance_to(p) or -1, n:best_enemy() and n:best_enemy():name() or "-"))
		end
	end
end
log("BEAST loaded")
