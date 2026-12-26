-- pairs.lua : a squad of soldiers who fight by pairs against bandits in a field, after fight.lua and arena.lua, see pairs.sh
-- by_pairs.start(count, count2) , by_pairs.help() from time to time, by_pairs.look() : the actor stands aside and nobody takes notice of him
by_pairs = by_pairs or {}
by_pairs.community = by_pairs.community or "military"
by_pairs.community2 = by_pairs.community2 or "bandit"
local ranks = { 900, 800, 650, 550, 500 }		-- the experienced and the novices of the squad
local guns = { "wpn_ak74", "wpn_ak74", "wpn_abakan", "wpn_ak74", "wpn_pkm" }	-- the fifth one is the odd man, the machine gunner
local guns2 = { "wpn_ak74u", "wpn_ak74", "wpn_ak74u", "wpn_bm16", "wpn_ak74", "wpn_ak74u" }
local function say(s, ...) log("PAIRS " .. string.format(s, ...)) end
local function flat(a, b) return math.sqrt((a.x - b.x) ^ 2 + (a.z - b.z) ^ 2) end
-- the point of the ai map under or over this one
local function ground(x, y, z)
	for _, h in ipairs({ 0, 3, -3, 6, -6, 10, -10 }) do
		local lv = level.vertex_id(vector():set(x, y + h, z))
		if lv and lv < 4294967295 then
			local p = level.vertex_position(lv)
			if flat(p, { x = x, z = z }) < 2 then return vector():set(p), lv end
		end
	end
end
-- who lives on this level, they would take part in it
local function neighbours()
	local result, here = {}, game_graph():vertex(db.actor:game_vertex_id()):level_id()
	for i = 1, 65534 do
		local o = alife():object(i)
		if o and i ~= db.actor:id() and (IsStalker(o) or IsMonster(o)) and o:alive() and game_graph():vertex(o.m_game_vertex_id):level_id() == here then table.insert(result, vector():set(o.position)) end
	end
	return result
end
-- two even ends so far from each other, with ways and covers between them and nobody near
function by_pairs.find_field(distance)
	local others, center, best, value = neighbours(), db.actor:position(), nil, 1000
	for r = 60, 330, 30 do for k = 0, 23 do
		local a, alv = ground(center.x + r * math.sin(k * math.pi / 12), center.y, center.z + r * math.cos(k * math.pi / 12))
		for j = 0, a and 11 or -1 do
			local dx, dz = math.sin(j * math.pi / 6), math.cos(j * math.pi / 6)
			local b, blv = ground(a.x + distance * dx, a.y, a.z + distance * dz)
			if b and math.abs(a.y - b.y) < 4 then
				local middle = vector():set((a.x + b.x) / 2, (a.y + b.y) / 2, (a.z + b.z) / 2)
				local free = true
				for _, p in ipairs(others) do if flat(p, middle) < 75 then free = false break end end
				if free then
					local closed, covers, to_b = 0, 0, vector():set(dx, 0, dz)
					for s = 5, distance - 5, 5 do for _, w in ipairs({ -8, 0, 8 }) do
						local p, lv = ground(a.x + s * dx + w * dz, a.y + (b.y - a.y) * s / distance, a.z + s * dz - w * dx)
						if not p then closed = closed + 1 elseif level.cover_in_direction(lv, to_b) < 0.5 then covers = covers + 1 end
					end end
					local v = 2 * math.abs(a.y - b.y) + 2 * closed - 2 * math.min(covers, 8) + r / 60
					if v < value then best, value = { a = a, alv = alv, b = b, blv = blv, dx = dx, dz = dz, closed = closed, covers = covers }, v end
				end
			end
		end
	end end
	return best
end
local function living(ids) local r = {} for _, id in ipairs(ids or {}) do local n = level.object_by_id(id) if n and n:alive() then table.insert(r, n) end end return r end
local function join(team, community, squad, section, p, lv, guns, ranks, count)
	for i = 1, count do
		local side, back = 3 * ((i - 1) % 3 - 1), 3 * math.floor((i - 1) / 3)
		local q, qlv = ground(p.x + side, p.y, p.z + back)
		q, qlv = q or p, qlv or lv
		fight.start(q.x, q.y, q.z, qlv, 1, guns[(i - 1) % #guns + 1], section, ranks[(i - 1) % #ranks + 1])
		local n = level.object_by_id(fight.ids[#fight.ids])
		if n then
			n:set_character_community(community, squad, squad)
			n:set_relation(game_object.friend, db.actor)
			for _, s in ipairs({ "medkit", "bandage" }) do alife():create(s, n:position(), n:level_vertex_id(), n:game_vertex_id(), n:id()) end
			table.insert(team, n:id())
		end
	end
	arena.look_away(team)
end
function by_pairs.start(count, count2)
	fight.stop()
	by_pairs.count, by_pairs.count2 = count or by_pairs.count or 5, count2 or by_pairs.count2 or 6
	by_pairs.field = by_pairs.field or by_pairs.find_field(55)
	local f = by_pairs.field
	if not f then say("there is no field here") return end
	by_pairs.team, by_pairs.team2 = {}, {}
	join(by_pairs.team, by_pairs.community, 31, "esc_soldier_respawn_1", f.a, f.alv, guns, ranks, by_pairs.count)
	join(by_pairs.team2, by_pairs.community2, 32, "esc_stalker_respawn_1", f.b, f.blv, guns2, { 300 }, by_pairs.count2)
	say("%d of %s at %.1f %.1f %.1f against %d of %s at %.1f %.1f %.1f, covers between them %d, closed %d", #by_pairs.team, by_pairs.community, f.a.x, f.a.y, f.a.z, #by_pairs.team2, by_pairs.community2, f.b.x, f.b.y, f.b.z, f.covers, f.closed)
	arena.wake(by_pairs.team, by_pairs.team2)
	by_pairs.look()
end
-- beside the squad, a little behind it
function by_pairs.look()
	local own, f = living(by_pairs.team), by_pairs.field
	if #own == 0 then return end
	local c = vector():set(0, 0, 0)
	for _, n in ipairs(own) do c:add(n:position()) end
	c:set(c.x / #own, c.y / #own, c.z / #own)
	local p = ground(c.x - 10 * f.dx + 9 * f.dz, c.y, c.z - 10 * f.dz - 9 * f.dx) or c
	db.actor:set_actor_position(vector():set(p.x, p.y + 0.3, p.z))
	db.actor:set_actor_direction(math.atan2(c.x + 12 * f.dx - p.x, c.z + 12 * f.dz - p.z))
end
-- they learn of each other again, the next fight begins when one side is beaten
function by_pairs.help()
	if arena.duds then arena.duds() end
	local a, b = living(by_pairs.team), living(by_pairs.team2)
	if #a == 0 or #b == 0 then say("over : %d of %s and %d of %s are left", #a, by_pairs.community, #b, by_pairs.community2) by_pairs.start() return end
	arena.wake(by_pairs.team, by_pairs.team2)
end
log("PAIRS loaded")
