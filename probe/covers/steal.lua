-- steal.lua : people steal up on one who looks away, in the light of a lamp of the level; after fight.lua and arena.lua. The log : PROBE_STEAL, PROBE_ACT, STEAL
-- steal.find() : lamps with open ground round them, steal.start("npc", 900, 50) : a master and a novice, each by himself; "player" : they steal up on the actor; "squad" : in one squad with a novice more, against two who fight
steal = steal or {}
local function say(s, ...) log("STEAL " .. string.format(s, ...)) end
local function at(x, y, z) return vector():set(x, y, z) end
local function node(p)
	for _, h in ipairs({ 0, -1, -2, -3, -4, -5, -6, -7 }) do
		local lv = level.vertex_id(at(p.x, p.y + h, p.z))
		if lv and lv < 4294967295 and math.abs(level.vertex_position(lv).y - p.y - h) < 1 then return lv end
	end
end
local function side(angle) return at(math.sin(angle), 0, math.cos(angle)) end
-- so far the ground is open from the node in this direction
local function open(lv, angle, distance)
	local q = level.vertex_position(level.vertex_in_direction(lv, side(angle), distance))
	return q, q:distance_to(level.vertex_position(lv))
end
function steal.find()
	steal.places = {}
	for i = 1, 65534 do
		local o = level.object_by_id(i)
		local lv = o and string.find(o:section(), "hanging_lamp") and node(o:position())
		if lv then
			local best = { way = 0 }
			for k = 0, 15 do
				local q, way = open(lv, k * math.pi / 8, 30)
				if way > best.way and math.abs(q.y - level.vertex_position(lv).y) < 2 then best = { way = way, angle = k * math.pi / 8, lv = lv, p = vector():set(level.vertex_position(lv)), name = o:name() } end
			end
			if best.way > 18 then table.insert(steal.places, best) end
		end
	end
	table.sort(steal.places, function(a, b) return a.way > b.way end)
	for k, t in ipairs(steal.places) do if k < 6 then say("%d : %s at %.1f %.1f %.1f, open for %.1f m", k, t.name, t.p.x, t.p.y, t.p.z, t.way) end end
	say("%d lamps with open ground", #steal.places)
end
-- he stands and looks where they are not, and turns his head to them for two seconds from time to time
local function watch(id, away, back)
	local turned, till = false, time_global() + 9000
	level.add_call(function()
		local n = level.object_by_id(id)
		if not n or not n:alive() then return true end
		if time_global() > till then
			turned = not turned
			till = time_global() + (turned and 2000 or 9000)
			n:set_sight(look.direction, turned and back or away, 0)
			say("%d looks %s", id, turned and "back" or "away")
		end
		return false
	end, function() end)
end
function steal.start(kind, rank, rank2, k)
	local t = steal.places and steal.places[k or 1]
	if not t then say("no lamp here, call steal.find() first") return end
	fight.stop()
	steal.kind, steal.men, steal.foes = kind, {}, {}
	arena.medkits, arena.smokes = false, false
	local away, back = side(t.angle + math.pi), side(t.angle)
	if kind == "player" then
		db.actor:set_actor_position(at(t.p.x, t.p.y + 0.2, t.p.z))
		db.actor:set_actor_direction(math.atan2(away.x, away.z))
	else
		-- the actor looks from the side and nobody takes notice of him
		local q = open(t.lv, t.angle + math.pi / 2, 8)
		db.actor:set_actor_position(at(q.x, q.y + 0.2, q.z))
		db.actor:set_actor_direction(math.atan2(t.p.x + back.x * 12 - q.x, t.p.z + back.z * 12 - q.z))
		arena.join(steal.foes, "stalker", 7, "esc_stalker_respawn_1", t.p.x, 3, t.p.z, 3, kind == "squad" and 2 or 1, 500, nil, nil, t.p.y, true)
	end
	-- a master, a novice, and in a squad one novice more
	for i, r in ipairs(kind == "squad" and { rank, rank2, rank2 } or { rank, rank2 }) do
		local q = open(t.lv, t.angle + (i - 2) * 0.35 + 0.17, math.min(t.way, 28))
		local squad = kind == "squad" and 5 or 4 + i
		arena.join(steal.men, "arena_enemy", squad, "esc_soldier_respawn_1", q.x, 0, q.z, 0, 1, r, nil, nil, q.y, true)
	end
	if kind == "npc" then
		local n = level.object_by_id(steal.foes[1])
		n:script(true, "steal")
		n:set_mental_state(anim.danger) n:set_body_state(move.standing) n:set_movement_type(move.stand)
		n:movement_enabled(false)
		n:set_sight(look.direction, away, 0)
		watch(steal.foes[1], away, back)
	end
	local foe = kind == "player" and db.actor or level.object_by_id(steal.foes[1])
	for _, id in ipairs(steal.men) do
		local n = level.object_by_id(id)
		if n then
			n:set_relation(kind == "player" and game_object.enemy or game_object.friend, db.actor)
			if kind ~= "player" then arena.look_away({ id }) end
			n:make_object_visible_somewhen(foe)
			say("%d rank %d, squad %d, %.1f m from %s", id, n:character_rank(), n:squad(), n:position():distance_to(foe:position()), foe:name())
		end
	end
	if kind ~= "player" then arena.look_away(steal.foes) end
end
-- once a second : where they are, how much light falls on them, the torch, how they go
function steal.where()
	local foe = steal.kind == "player" and db.actor or level.object_by_id((steal.foes or {})[1] or 0)
	for _, id in ipairs(steal.men or {}) do
		local n = level.object_by_id(id)
		if n and n:alive() and foe then
			local torch, p = n:object("device_torch"), n:position()
			say("%d rank %d %.1f m off at %.1f %.1f, light %.2f, torch %s, crouches %s, moves %d, seen %s", id, n:character_rank(), p:distance_to(foe:position()), p.x, p.z, n:get_luminocity(), torch and tostring(torch:attachable_item_enabled()) or "-", tostring(n:body_state() == move.crouch), n:movement_type(), tostring(foe:alive() and foe:see(n) and true or false))
		end
	end
	if foe then say("%s alive %s", foe:name(), tostring(foe:alive())) end
end
log("STEAL loaded")
