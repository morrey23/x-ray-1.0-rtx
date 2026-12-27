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
-- a war without an end : Dolg comes from one side and the Monolith from the other, between them there are covers, barrels and things to kick. Whoever has three men left gets new ones from behind
function film.war(community)
	film.duel(community)
	if not yard.center then return end
	film.rounds, film.barrel_count, film.most = nil, 9, 24
	yard.from = film.aside(yard.center, 55, vector():set(yard.center.x - 1, yard.center.y, yard.center.z)) or yard.from
	local other = film.aside(yard.center, 55, yard.from.p)
	local things = { "medkit", "medkit", "bandage", "grenade_f1", "grenade_rgd5", "grenade_gd-05" }
	film.sides = {
		{ community = "dolg", squad = 21, section = "bar_dolg_respawn_3", from = yard.from, guns = { "wpn_abakan", "wpn_ak74", "wpn_spas12", "wpn_pkm", "wpn_abakan", "wpn_svd", "wpn_ak74", "wpn_spas12" }, ranks = { 950, 850, 900, 900, 750, 950, 600, 800 } },
		{ community = "monolith", squad = 22, section = "pri_monolith_respawn_2", from = other, guns = { "wpn_g36", "wpn_abakan", "wpn_spas12", "wpn_pkm", "wpn_g36", "wpn_svd", "wpn_abakan", "wpn_spas12" }, ranks = { 950, 900, 900, 850, 800, 950, 700, 850 } },
		-- between them, against both
		{ community = "freedom", squad = 23, section = "mil_freedom_respawn_3", from = { p = yard.center, lv = yard.lv }, guns = { "wpn_abakan", "wpn_g36", "wpn_pkm", "wpn_spas12", "wpn_g36", "wpn_svd" }, ranks = { 950, 900, 850, 900, 800, 950 } } }
	for _, s in ipairs(film.sides) do s.men, s.things = {}, things end
	yard.army.community, yard.gang.community = "dolg", "monolith"
	local models = { "box_wood_01", "bochka_close_1", "stul_wood_01", "box_metall_01" }
	for i = 1, 14 do
		local a, d = i * 2.4, 4 + 1.6 * i
		local lv = level.vertex_id(vector():set(yard.center.x + d * math.sin(a), yard.center.y, yard.center.z + d * math.cos(a)))
		local s = "probe_" .. models[i % #models + 1]
		if lv and lv < 4294967295 and system_ini():section_exist(s) then local p = level.vertex_position(lv) alife():create(s, vector():set(p.x, p.y + 0.05, p.z), lv, db.actor:game_vertex_id()) end
	end
end
-- a few hungry dogs come to those who have lain there the longest
-- four factions, each against all the others : they hold the four sides of the place and every one has a sniper, a man with a launcher, a machine gunner, a shotgun and rifles
function film.royale(community)
	film.duel(community)
	if not yard.center then return end
	film.rounds, film.barrel_count, film.most = nil, 14, 26
	film.royale_sides()
end
-- corners : where each of them stands, otherwise they stand around the center
function film.royale_sides(corners)
	local c = yard.center
	local things = { "medkit", "medkit", "bandage", "grenade_f1", "grenade_f1", "grenade_gd-05" }
	local ranks = { 950, 900, 900, 800, 850, 700 }
	film.sides = {
		{ community = "dolg", squad = 21, section = "bar_dolg_respawn_3", guns = { "wpn_svd", "wpn_rg-6", "wpn_pkm", "wpn_spas12", "wpn_groza", "wpn_abakan" } },
		{ community = "monolith", squad = 22, section = "pri_monolith_respawn_2", guns = { "wpn_svd", "wpn_rg-6", "wpn_pkm", "wpn_spas12", "wpn_g36", "wpn_groza" } },
		{ community = "freedom", squad = 23, section = "mil_freedom_respawn_3", guns = { "wpn_svd", "wpn_rg-6", "wpn_pkm", "wpn_spas12", "wpn_g36", "wpn_abakan" } },
		{ community = "killer", squad = 24, section = "mil_killer_respawn_3", guns = { "wpn_vintorez", "wpn_rg-6", "wpn_pkm", "wpn_spas12", "wpn_groza", "wpn_g36" } },
	}
	local first = corners and 0 or math.atan2(yard.from.p.x - c.x, yard.from.p.z - c.z)
	for i, s in ipairs(film.sides) do
		local a = first + (i - 1) * math.pi / 2
		if corners then
			local p, lv = arena.place(corners[i][1], corners[i][2])
			s.from = { p = p, lv = lv }
		else
			s.from = film.aside(c, 38, vector():set(c.x - math.sin(a), c.y, c.z - math.cos(a)), math.pi / 36) or yard.from
		end
		s.men, s.things, s.ranks = {}, things, ranks
		log(string.format("FILM %s holds %.1f %.1f %.1f", s.community, s.from.p.x, s.from.p.y, s.from.p.z))
	end
	yard.army.community, yard.gang.community = "dolg", "monolith"
end
-- the same battle on the arena of the Bar, from the save "arena" : a faction in every corner, those who live near are sent away, nobody can go out
function film.arena()
	fight.ids, yard.least = fight.ids or {}, -1
	yard.center = vector():set(152, -21, 106)
	yard.seat = { p = vector():set(152, -17.4, 112) }
	for i = 1, 65534 do
		local o = alife():object(i)
		if o and o.community and o:clsid() == clsid.script_stalker and o.position:distance_to(yard.center) < 80 then alife():release(o, true) end
	end
	film.royale_sides({ { 143, 91 }, { 163, 121 }, { 143, 121 }, { 163, 91 } })
	film.sides[1].guns = { "wpn_groza", "wpn_spas12", "wpn_pkm", "wpn_abakan", "wpn_svd", "wpn_ak74", "wpn_abakan" }
	film.sides[2].guns = { "wpn_g36", "wpn_rg-6", "wpn_spas12", "wpn_pkm", "wpn_groza", "wpn_abakan", "wpn_g36" }
	film.sides[3].guns = { "wpn_abakan", "wpn_spas12", "wpn_g36", "wpn_groza", "wpn_svd", "wpn_ak74", "wpn_g36" }
	film.sides[4].guns = { "wpn_vintorez", "wpn_spas12", "wpn_groza", "wpn_g36", "wpn_pkm", "wpn_abakan", "wpn_g36" }
	yard.place, film.restrictors, film.dog_time = arena.place, "bar_restrictor,bar_arena_restrictor", math.huge
	film.barrel_count, film.most, film.round, yard.from = 6, 18, 0, film.sides[1].from
	-- with many grenades everybody only runs from them : the fanatics have one each for the last moment, the others have smoke
	for _, s in ipairs(film.sides) do s.things = { "medkit", "medkit", "bandage", s.community == "monolith" and "grenade_f1" or "grenade_gd-05" } end
end
function film.hounds()
	film.dogs = film.dogs or {}
	local alive = 0
	for i = #film.dogs, 1, -1 do local n = level.object_by_id(film.dogs[i]) if n and n:alive() then alive = alive + 1 elseif not n then table.remove(film.dogs, i) end end
	if alive >= 2 or #film.bodies < 4 or time_global() < (film.dog_time or 0) then return end
	film.dog_time = time_global() + 20000
	local old = level.object_by_id(film.bodies[math.random(3)])
	if not old then return end
	local p = old:position()
	local o = film.aside(p, 14, yard.center)
	if not o then return end
	table.insert(film.dogs, alife():create("dog_normal", o.p, o.lv, db.actor:game_vertex_id()).id)
	log("FILM a dog comes")
end
-- five or six men against five or six from the opposite corners (of three or four too few were left when the wounded had run away), two factions in every round, ten seconds after one side is gone the next round begins ; the dead stay where they lie.
-- Four factions at once were too many for the arena : an enemy is nearer than eight metres then and nobody takes a pose
film.pairs = { { 1, 2 }, { 3, 4 }, { 2, 3 }, { 1, 4 }, { 1, 3 }, { 2, 4 } }
-- whoever can hardly stand and has nothing left to heal himself with finds one more medkit
function film.supply()
	for _, s in ipairs(film.sides) do for _, id in ipairs(s.men) do
		local n = level.object_by_id(id)
		if n and n:alive() then
			local give = {}
			if n.health < 0.35 and not n:object("medkit") then table.insert(give, "medkit") end
			-- nobody is left with a pistol because his rifle is empty
			n:iterate_inventory(function(_, o)
				local s = o:section()
				if string.find(s, "^wpn_") and system_ini():line_exist(s, "ammo_class") and system_ini():line_exist(s, "slot") and system_ini():r_u32(s, "slot") == 2 then
					local a = string.match(system_ini():r_string(s, "ammo_class"), "[%w_%.%-]+")
					if a and not n:object(a) then table.insert(give, a) table.insert(give, a) end
				end
			end, n)
			for _, s in ipairs(give) do alife():create(s, n:position(), n:level_vertex_id(), n:game_vertex_id(), id) end
		end
	end end
end
function film.next_round()
	film.supply()
	local left, winner = 0, "nobody"
	for _, s in ipairs(film.sides) do if yard.living(s.men) > 0 then left, winner = left + 1, s.community end end
	if left > 1 then film.over = nil return end
	if film.round > 0 and not film.over then film.over = time_global() log(string.format("FILM round %d is over, %s is left", film.round, winner)) end
	if film.round > 0 and time_global() < film.over + 10000 then return end
	film.over, film.round = nil, film.round + 1
	film.corners = film.corners or { film.sides[1].from, film.sides[2].from }
	local pair = film.pairs[(film.round - 1) % #film.pairs + 1]
	for k, s in ipairs(film.sides) do
		for _, id in ipairs(s.men) do local n = level.object_by_id(id) if n and n:alive() then alife():release(alife():object(id), true) end end
		local pool, guns = {}, {}
		for _, g in ipairs(s.guns) do table.insert(pool, g) end
		for i = 1, math.random(5, 6) do table.insert(guns, table.remove(pool, math.random(#pool))) end
		s.men = {}
		local corner = (k == pair[1] and 1) or (k == pair[2] and 2)
		if corner then
		s.from = film.corners[corner]
		yard.spawn(s.men, s.community, s.squad, s.section, s.from.p, s.from.lv, guns, s.ranks, s.things)
		film.one_gun(s.men, guns)
		for _, id in ipairs(s.men) do local n = level.object_by_id(id) if n and film.restrictors then n:add_restrictions(film.restrictors, "") end end
		end
	end
	for _, s in ipairs(film.sides) do arena.look_away(s.men) end		-- nobody fights with the one who looks at them
	log(string.format("FILM round %d begins : %s against %s", film.round, film.sides[pair[1]].community, film.sides[pair[2]].community))
end
function film.reinforce()
	if film.round then return film.next_round() end
	for _, s in ipairs(film.sides) do
		if yard.living(s.men) <= 3 then
			local left = {}
			for _, id in ipairs(s.men) do local n = level.object_by_id(id) if n and n:alive() then table.insert(left, id) end end
			local fresh = {}
			yard.spawn(fresh, s.community, s.squad, s.section, s.from.p, s.from.lv, s.guns, s.ranks, s.things)
			film.one_gun(fresh, s.guns)
			for _, id in ipairs(fresh) do table.insert(left, id) end
			s.men = left
			for _, id in ipairs(fresh) do local n = level.object_by_id(id) if n and film.restrictors then n:add_restrictions(film.restrictors, "") end end
			log(string.format("FILM %d men of %s come", #fresh, s.community))
		end
	end
end
-- whoever has nobody to fight with learns of somebody from another side
function film.acquaint()
	local men = {}
	for k, s in ipairs(film.sides or {}) do for _, id in ipairs(s.men) do local n = level.object_by_id(id) if n and n:alive() then table.insert(men, { n = n, side = k }) end end end
	for i, m in ipairs(men) do
		if not m.n:best_enemy() then
			for k = 1, #men do local o = men[(i + 5 * k) % #men + 1] if o.side ~= m.side then m.n:make_object_visible_somewhen(o.n) break end end
		end
	end
end
-- one side after the other : both at once took each other for their own men, for a spawn waits
function film.begin()
	film.busy = true
	if film.sides then film.reinforce() else yard.guard() yard.storm() end
	film.busy = nil
end
function film.next()
	if not film.rounds then return end
	local a, b = yard.living(yard.soldiers), yard.living(yard.bandits)
	if a > 0 and b > 0 then film.over = nil return end
	film.over = film.over or time_global()
	if time_global() < film.over + 30000 then return end
	for _, id in ipairs(fight.ids) do local o = alife():object(id) if o then alife():release(o, true) end end
	fight.ids, film.bodies, film.over, film.rounds = {}, {}, nil, film.rounds + 1
	film.begin()
	log("FILM the fight " .. film.rounds .. " begins")
end
-- a place so far from the center, not on the side of the other one
function film.aside(center, distance, other, step)
	local best, value = nil, 1000
	local away = math.atan2(other.x - center.x, other.z - center.z)
	for k = -4, 4 do
		local a = away + math.pi + k * (step or math.pi / 9)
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
	if film.busy then return end
	if film.sides then film.busy = true film.reinforce() film.busy = nil film.hounds() end
	-- the game chooses another weather at every hour
	if film.weather and level.get_weather() ~= film.weather then level.set_weather(film.weather, true) end
	film.next()
	if film.rounds then film.one_gun(yard.soldiers, yard.army.guns) film.one_gun(yard.bandits, yard.gang.guns) end
	yard.look()
	film.acquaint()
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
	if film.third or film.rounds or film.sides then
		local p = vector():set(c.x + (s.x - c.x) * 0.35, c.y + (s.y - c.y) * 0.35 + 3.5, c.z + (s.z - c.z) * 0.35)
		db.actor:set_actor_position(p)
		db.actor:set_actor_direction(math.atan2(away.x, away.z) + math.pi, 0.25)
		return
	end
	db.actor:set_actor_position(vector():set(c.x + 9 * away.x, c.y + 7, c.z + 9 * away.z))
	db.actor:set_actor_direction(math.atan2(-away.x, -away.z), pitch)
end
function film.leave() db.actor:set_actor_position(vector():set(yard.seat.p.x, yard.seat.p.y + 0.2, yard.seat.p.z)) end
