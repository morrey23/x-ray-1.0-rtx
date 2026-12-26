-- the Wild Territory : the mercenaries of the level lie in ambush as they live there, the actor comes at them with a few loners. After fight.lua and military.lua
rostok = rostok or {}
-- who lives here, by factions and by places : one line for each crowd
function rostok.census()
	local sim, here, count = alife(), game_graph():vertex(db.actor:game_vertex_id()):level_id(), {}
	for i = 1, 65534 do
		local o = sim:object(i)
		if o and o.community and o:clsid() == clsid.script_stalker and o:alive() and game_graph():vertex(o.m_game_vertex_id):level_id() == here then
			count[o:community()] = (count[o:community()] or 0) + 1
			if o:community() == "killer" then log(string.format("ROSTOK %s rank %d at %.0f %.0f %.0f, online %s", o:name(), o:rank(), o.position.x, o.position.y, o.position.z, tostring(o.online))) end
		end
	end
	for c, n in pairs(count) do log(string.format("ROSTOK %s : %d men", c, n)) end
end
function rostok.go(distance)
	rostok.census()
	local c = military.crowd("killer", 40)
	if not c then log("ROSTOK no mercenaries here") return end
	military.center = c
	local o = military.outside(c, distance or 55)
	if not o then log("ROSTOK no way to them") return end
	rostok.start = o
	db.actor:set_actor_position(vector():set(o.p.x, o.p.y + 0.2, o.p.z))
	db.actor:set_actor_direction(math.atan2(c.x - o.p.x, c.z - o.p.z))
	log(string.format("ROSTOK the mercenaries are at %.1f %.1f %.1f, the actor at %.1f %.1f %.1f", c.x, c.y, c.z, o.p.x, o.p.y, o.p.z))
end
-- the loners who go with the actor
function rostok.squad(count, rank)
	local o = rostok.start
	if not o then return end
	fight.ids = fight.ids or {}
	rostok.men = {}
	for i = 1, count do
		local p = vector():set(o.p.x + 2 * (i % 3) - 2, o.p.y, o.p.z + 2 * math.floor(i / 3) + 1)
		local lv = level.vertex_id(p)
		if not lv or lv >= 4294967295 then p, lv = o.p, o.lv end
		local gun = ({ "wpn_ak74", "wpn_toz34", "wpn_ak74", "wpn_abakan", "wpn_ak74u" })[(i - 1) % 5 + 1]
		fight.start(p.x, p.y, p.z, lv, 1, gun, "esc_stalker_respawn_1", rank)
		local n = level.object_by_id(fight.ids[#fight.ids])
		if n then
			n:set_character_community("stalker", 3, 3)
			n:set_relation(game_object.friend, db.actor)
			for _, s in ipairs({ "medkit", "bandage", "grenade_f1" }) do alife():create(s, n:position(), n:level_vertex_id(), n:game_vertex_id(), n:id()) end
			table.insert(rostok.men, n:id())
			pcall(function() n:set_dest_level_vertex_id(level.vertex_id(military.center)) end)
		end
	end
	log(string.format("ROSTOK %d loners go with the actor", #rostok.men))
end
-- they learn of each other when they are near, says how many are alive on both sides
function rostok.look()
	local killers, near = 0, {}
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and n:clsid() == clsid.script_stalker and n:alive() and n:character_community() == "killer" then killers = killers + 1 table.insert(near, n) end
	end
	local men = 0
	for _, id in ipairs(rostok.men or {}) do
		local n = level.object_by_id(id)
		if n and n:alive() then
			men = men + 1
			for _, k in ipairs(near) do if k:position():distance_to(n:position()) < 45 then n:make_object_visible_somewhen(k) end end
		end
	end
	log(string.format("ROSTOK alive : %d mercenaries, %d loners", killers, men))
	return men
end
log("ROSTOK loaded")
