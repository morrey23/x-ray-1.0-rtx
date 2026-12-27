-- film.lua : the yard for a film, after yard.lua and launchers.lua. The soldiers are masters and veterans, among the bandits there are more novices than experienced men
yard.army = { guns = { "wpn_groza", "wpn_abakan", "wpn_spas12", "wpn_pkm", "wpn_svd", "wpn_ak74" }, ranks = { 950, 900, 900, 800, 950, 850 }, things = { "medkit", "medkit", "bandage", "grenade_f1", "grenade_gd-05", "wpn_pm", "ammo_9x18_fmj" } }
yard.gang = { guns = { "wpn_ak74", "wpn_toz34", "wpn_ak74u", "wpn_ak74", "wpn_spas12", "wpn_bm16", "wpn_ak74", "wpn_ak74u", "wpn_toz34" }, ranks = { 800, 100, 150, 550, 600, 60, 120, 450, 80 }, things = { "medkit", "bandage", "grenade_rgd5", "wpn_pm", "ammo_9x18_fmj" } }
yard.least = 1
film = { bodies = {}, most = 14 }
-- after yard.go() : the Monolith holds the yard and Dolg storms it, all of them know how to fight ; those who lived there go away
function film.monolith()
	local things = { "medkit", "medkit", "bandage", "grenade_f1", "grenade_f1", "grenade_gd-05", "wpn_knife" }
	yard.army = { community = "dolg", section = "bar_dolg_respawn_3", guns = { "wpn_groza", "wpn_spas12", "wpn_pkm", "wpn_abakan", "wpn_spas12", "wpn_groza", "wpn_ak74" }, ranks = { 900, 750, 850, 600, 800, 500, 950 }, things = things }
	yard.gang = { community = "monolith", section = "pri_monolith_respawn_2", guns = { "wpn_groza", "wpn_pkm", "wpn_spas12", "wpn_svd", "wpn_groza", "wpn_abakan", "wpn_spas12" }, ranks = { 950, 900, 850, 950, 700, 800, 900 }, things = things }
	yard.least = 2
	for i = 1, 65534 do
		local o = alife():object(i)
		if o and o.community and o:clsid() == clsid.script_stalker and o:community() == "bandit" and o.position:distance_to(yard.center) < 90 then alife():release(o, true) end
	end
end
-- on another level, instead of yard.go() : the storm of the place where the most people of a faction live, here the Monolith comes to Freedom
function film.storm(community)
	fight.ids = fight.ids or {}
	yard.center, yard.lv = military.crowd(community, 40)
	if not yard.center then log("FILM nobody of " .. community .. " lives here") return end
	yard.from = military.outside(yard.center, 45)
	yard.seat = military.outside(yard.center, 80) or yard.from
	db.actor:set_actor_position(vector():set(yard.seat.p.x, yard.seat.p.y + 0.2, yard.seat.p.z))
	local things = { "medkit", "bandage", "grenade_f1", "grenade_f1", "grenade_f1", "grenade_rgd5", "grenade_rgd5", "wpn_knife" }
	yard.army = { community = "monolith", section = "mil_monolit_rush_respawn_1", guns = { "wpn_groza", "wpn_pkm", "wpn_spas12", "wpn_svd", "wpn_groza", "wpn_spas12", "wpn_abakan", "wpn_spas12", "wpn_groza" }, ranks = { 950, 900, 850, 950, 700, 900, 800, 750, 900 }, things = things }
	yard.gang = { community = community, section = "mil_freedom_respawn_3", guns = { "wpn_groza", "wpn_spas12", "wpn_abakan", "wpn_pkm", "wpn_spas12" }, ranks = { 850, 600, 700, 900, 500 }, things = things }
	yard.least = 3
	film.barrel_count = 22
	film.third = { community = "dolg", section = "bar_dolg_respawn_3", guns = { "wpn_groza", "wpn_spas12", "wpn_pkm", "wpn_abakan", "wpn_spas12", "wpn_groza" }, ranks = { 900, 800, 850, 600, 500, 950 }, things = things, from = film.aside(yard.center, 45, yard.from.p) }
	log(string.format("FILM %s at %.1f %.1f %.1f, the Monolith comes from %.1f %.1f %.1f", community, yard.center.x, yard.center.y, yard.center.z, yard.from.p.x, yard.from.p.y, yard.from.p.z))
end
-- one fight from its beginning to its end : eight of the Monolith against eight of the faction that lives there, nobody comes to help. Half a minute after it is over the next one begins
function film.duel(community)
	film.storm(community)
	if not yard.center then return end
	film.third, film.barrel_count, yard.least = nil, 5, -1
	yard.from = military.outside(yard.center, 70) or yard.from
	local things = { "medkit", "medkit", "bandage", "grenade_f1", "grenade_gd-05" }
	yard.army.things, yard.gang.things = things, things
	yard.army.guns = { "wpn_abakan", "wpn_g36", "wpn_ak74", "wpn_pkm", "wpn_abakan", "wpn_svd", "wpn_ak74", "wpn_g36" }
	yard.army.ranks = { 950, 900, 850, 900, 800, 950, 750, 850 }
	yard.gang.guns = { "wpn_abakan", "wpn_g36", "wpn_pkm", "wpn_ak74", "wpn_abakan", "wpn_g36", "wpn_svd", "wpn_ak74" }
	yard.gang.ranks = { 950, 850, 900, 800, 850, 750, 900, 900 }
	film.rounds = 1
	for i = 1, 65534 do
		local o = alife():object(i)
		if o and o.community and o:clsid() == clsid.script_stalker and o.position:distance_to(yard.center) < 150 then alife():release(o, true) end
	end
end
-- each keeps only the rifle that he has been given, and his pistol
function film.one_gun(ids, guns)
	for i, id in ipairs(ids or {}) do
		local n = level.object_by_id(id)
		if n and n:alive() then
			local spare = {}
			n:iterate_inventory(function(_, o) local s = o:section() if string.find(s, "^wpn_") and not string.find(s, "addon") and s ~= guns[i] and not string.find(s, "_pm") and not string.find(s, "fort") and not string.find(s, "usp") and not string.find(s, "colt") and not string.find(s, "walther") and not string.find(s, "sig") and not string.find(s, "beretta") and not string.find(s, "hpsa") then table.insert(spare, o:id()) end end, n)
			for _, k in ipairs(spare) do local o = alife():object(k) if o then alife():release(o, true) end end
		end
	end
end
function film.next()
	if not film.rounds then return end
	local a, b = yard.living(yard.soldiers), yard.living(yard.bandits)
	if a > 0 and b > 0 then film.over = nil return end
	film.over = film.over or time_global()
	if time_global() < film.over + 30000 then return end
	for _, id in ipairs(fight.ids) do local o = alife():object(id) if o then alife():release(o, true) end end
	fight.ids, film.bodies, film.over, film.rounds = {}, {}, nil, film.rounds + 1
	yard.guard() yard.storm()
	log("FILM the fight " .. film.rounds .. " begins")
end
-- a place so far from the center, not on the side of the other one
function film.aside(center, distance, other)
	local best, value = nil, 1000
	local away = math.atan2(other.x - center.x, other.z - center.z)
	for k = -4, 4 do
		local a = away + math.pi + k * math.pi / 9
		local x, z = center.x + distance * math.sin(a), center.z + distance * math.cos(a)
		for _, h in ipairs({ 0, 2, -2, 5, -5 }) do
			local lv = level.vertex_id(vector():set(x, center.y + h, z))
			if lv and lv < 4294967295 then
				local q = level.vertex_position(lv)
				local v = math.sqrt((q.x - x) ^ 2 + (q.z - z) ^ 2) + 2 * math.abs(q.y - center.y)
				if v < value then best, value = { p = q, lv = lv }, v end
			end
		end
	end
	return best
end
-- the third side comes anew when it is beaten, and knows of the others
function film.others()
	local t = film.third
	if not t or not t.from then return end
	t.men = t.men or {}
	if yard.living(t.men) <= 2 then t.men = {} yard.spawn(t.men, t.community, 23, t.section, t.from.p, t.from.lv, t.guns, t.ranks, t.things) end
	local foes = {}
	for i = 1, 65534 do local n = level.object_by_id(i) if n and n:clsid() == clsid.script_stalker and n:alive() and n:character_community() ~= t.community and n:position():distance_to(yard.center) < 90 then table.insert(foes, n) end end
	for k, id in ipairs(t.men) do local n = level.object_by_id(id) if n and n:alive() and not n:best_enemy() and #foes > 0 then n:make_object_visible_somewhen(foes[(k - 1) % #foes + 1]) end end
end
-- barrels that explode lie where they fight, new ones come for those that are gone
function film.barrels(most)
	local count = 0
	for i = 1, 65534 do local o = level.object_by_id(i) if o and o:section() == "explosive_barrel" and o:position():distance_to(yard.center) < 60 then count = count + 1 end end
	for k = count + 1, most do
		local t, a = 0.15 + 0.75 * math.random(), 2 * math.pi * math.random()
		local x, z = yard.center.x + (yard.from.p.x - yard.center.x) * t + 9 * math.sin(a), yard.center.z + (yard.from.p.z - yard.center.z) * t + 9 * math.cos(a)
		local lv = level.vertex_id(vector():set(x, yard.center.y + (yard.from.p.y - yard.center.y) * t, z))
		if lv and lv < 4294967295 then local p = level.vertex_position(lv) alife():create("explosive_barrel", vector():set(p.x, p.y + 0.15, p.z), lv, db.actor:game_vertex_id()) end
	end
end
-- the oldest bodies go away where they are too many
function film.look()
	-- the game chooses another weather at every hour
	if film.weather and level.get_weather() ~= film.weather then level.set_weather(film.weather, true) end
	film.next()
	if film.rounds then film.one_gun(yard.soldiers, yard.army.guns) film.one_gun(yard.bandits, yard.gang.guns) end
	yard.look()
	film.others()
	yard.peace()		-- the new ones come as enemies of the actor
	launchers.arm()
	if film.barrel_count then film.barrels(film.barrel_count) end
	for _, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n and not n:alive() and not film.bodies[id] then film.bodies[id] = true table.insert(film.bodies, id) end
	end
	while #film.bodies > film.most do
		local o = alife():object(table.remove(film.bodies, 1))
		if o then alife():release(o, true) end
	end
end
-- the free camera begins where the actor looks from : for a moment he hangs over the yard with the soldiers before him, then he goes out of the way
function film.eye(pitch)
	local c, s = yard.center, yard.from.p
	local away = vector():set(c.x - s.x, 0, c.z - s.z):normalize()
	-- on another level he stands between the two sides, a little higher than they
	if film.third or film.rounds then
		local p = vector():set(c.x + (s.x - c.x) * 0.35, c.y + (s.y - c.y) * 0.35 + 3.5, c.z + (s.z - c.z) * 0.35)
		db.actor:set_actor_position(p)
		db.actor:set_actor_direction(math.atan2(away.x, away.z) + math.pi, 0.25)
		return
	end
	db.actor:set_actor_position(vector():set(c.x + 9 * away.x, c.y + 7, c.z + 9 * away.z))
	db.actor:set_actor_direction(math.atan2(-away.x, -away.z), pitch)
end
function film.leave() db.actor:set_actor_position(vector():set(yard.seat.p.x, yard.seat.p.y + 0.2, yard.seat.p.z)) end
