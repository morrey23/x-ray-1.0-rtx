-- the Army Warehouses : where the most people of Freedom are, a squad of Dolg comes at them from outside; the people of the level fight as they live
military = military or {}
local function dist(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.z - b.z) ^ 2) end
-- the thickest crowd of a faction on this level, by the server : those who are far away are not here yet
function military.crowd(community, radius)
	local sim, all, here = alife(), {}, game_graph():vertex(db.actor:game_vertex_id()):level_id()
	for i = 1, 65534 do
		local o = sim:object(i)
		if o and o.community and o:clsid() == clsid.script_stalker and o:alive() and game_graph():vertex(o.m_game_vertex_id):level_id() == here and o:community() == community then table.insert(all, o) end
	end
	local best, near = nil, 0
	for _, o in ipairs(all) do
		local c = 0
		for _, q in ipairs(all) do if dist(o.position, q.position) < (radius or 35) then c = c + 1 end end
		if c > near then best, near = o, c end
	end
	log(string.format("MILITARY %s : %d men on the level, %d of them together", community, #all, near))
	return best and vector():set(best.position), best and best.m_level_vertex_id
end
-- a point of the level graph so far from the crowd, in the direction where the ground is even
function military.outside(center, distance)
	local best, value = nil, 1000
	for k = 0, 23 do
		local a = k * math.pi / 12
		local p = vector():set(center.x + distance * math.sin(a), center.y, center.z + distance * math.cos(a))
		for _, h in ipairs({ 0, 2, -2, 5, -5 }) do
			local lv = level.vertex_id(vector():set(p.x, p.y + h, p.z))
			if lv and lv < 4294967295 then
				local q = level.vertex_position(lv)
				local v = dist(q, p) + 2 * math.abs(q.y - center.y)
				if v < value then best, value = { p = q, lv = lv }, v end
			end
		end
	end
	return best
end
function military.go()
	local c, lv = military.crowd("freedom")
	if not c then log("MILITARY nobody of Freedom here") return end
	military.center = c
	local o = military.outside(c, 22) or { p = c }
	db.actor:set_actor_position(vector():set(o.p.x, o.p.y + 0.2, o.p.z))
	db.actor:set_actor_direction(math.atan2(c.x - o.p.x, c.z - o.p.z))
	log(string.format("MILITARY the crowd is at %.1f %.1f %.1f, the actor at %.1f %.1f %.1f", c.x, c.y, c.z, o.p.x, o.p.y, o.p.z))
end
function military.raid(count, rank)
	local o = military.outside(military.center, 48)
	if not o then log("MILITARY no place for the raid") return end
	fight.ids = fight.ids or {}
	military.men = {}
	for i = 1, count do
		local p = vector():set(o.p.x + 2 * (i % 3), o.p.y, o.p.z + 2 * math.floor(i / 3))
		local lv = level.vertex_id(p)
		if not lv or lv >= 4294967295 then p, lv = o.p, o.lv end
		local gun = ({ "wpn_groza", "wpn_spas12", "wpn_groza", "wpn_ak74", "wpn_pkm", "wpn_ak74" })[(i - 1) % 6 + 1]
		fight.start(p.x, p.y, p.z, lv, 1, gun, "esc_stalker_respawn_1", rank)
		local n = level.object_by_id(fight.ids[#fight.ids])
		if n then
			n:set_character_community("dolg", 3, 3) n:set_relation(game_object.neutral, db.actor)
			for _, s in ipairs(i <= 3 and { "medkit", "bandage", "grenade_gd-05", "grenade_f1" } or { "medkit", "bandage" }) do alife():create(s, n:position(), n:level_vertex_id(), n:game_vertex_id(), n:id()) end
			table.insert(military.men, n:id())
			pcall(function() n:set_dest_level_vertex_id(level.vertex_id(military.center)) end)
		end
	end
	log(string.format("MILITARY %d of Dolg come from %.1f %.1f %.1f", #military.men, o.p.x, o.p.y, o.p.z))
end
-- they learn of each other : without it a squad that has no scheme only stands there
function military.wake()
	local alive, foes = 0, {}
	for i = 1, 65534 do local n = level.object_by_id(i) if n and n:clsid() == clsid.script_stalker and n:alive() and n:character_community() == "freedom" and n:position():distance_to(military.center) < 60 then table.insert(foes, n) end end
	for k, id in ipairs(military.men or {}) do
		local n = level.object_by_id(id)
		if n and n:alive() then
			alive = alive + 1
			if #foes > 0 and not n:best_enemy() then
				local by, h = foes[(k - 1) % #foes + 1], hit()
				h.draftsman, h.type, h.power, h.impulse, h.direction = by, hit.fire_wound, 0.01, 1, n:position():sub(by:position()):normalize()
				h:bone("bip01_spine1") n:hit(h)
			end
		end
	end
	log(string.format("MILITARY Dolg %d, Freedom near %d", alive, #foes))
	return alive
end
log("MILITARY loaded")
