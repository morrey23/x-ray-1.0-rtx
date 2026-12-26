-- smoke.lua : a smoke grenade in the middle of the arena, after fight.lua and arena.lua. Without a fight : smoke.show() , with one : smoke.throw() while it goes on
-- smoke.show() : the grenade goes off under the lamps, a man with a torch walks through the cloud there and back, another fires past it
-- smoke.look(n) : the actor stands 1 above, 2 at the edge on the floor, 3 inside of it, 4 behind it against the lamps
smoke = smoke or {}
smoke.x, smoke.z = 152, 106
local function ground(x, z) return arena.place(x, z) end
function smoke.throw(x, z)
	local p, lv = ground(x or smoke.x, z or smoke.z)
	if not p then log("SMOKE no place there") return end
	smoke.p = vector():set(p)
	local id = alife():create("grenade_gd-05", vector():set(p.x, p.y + 0.15, p.z), lv, db.actor:game_vertex_id()).id
	for i = 1, 100 do if level.object_by_id(id) then break end wait(50) end
	local o = level.object_by_id(id)
	if o then o:explode(0) log(string.format("SMOKE comes out at %.1f %.1f %.1f", p.x, p.y, p.z)) end
end
local function walk(n, p)
	n:script(true, "smoke")
	local act = entity_action()
	act:set_action(move(move.standing, move.walk, move.line, p))
	act:set_action(cond(cond.move_end))
	n:command(act, false)
end
function smoke.show()
	fight.stop()
	smoke.throw()
	local a, alv = ground(smoke.x - 9, smoke.z - 3)
	local b = ground(smoke.x + 9, smoke.z + 3)
	fight.start(a.x, a.y, a.z, alv, 1, "wpn_ak74", nil, 500)
	smoke.man = fight.ids[#fight.ids]
	local n = level.object_by_id(smoke.man)
	if n then
		n:set_relation(game_object.friend, db.actor)
		local torch = n:object("device_torch")
		if torch then torch:enable_attachable_item(true) end
		for i = 1, 3 do walk(n, b) walk(n, a) end
	end
	smoke.look(2)
end
-- the flashes light the cloud from inside : two men who are enemies, on both sides of it
function smoke.fire()
	for i = 0, 1 do
		local p, lv = ground(smoke.x + (i * 2 - 1) * 8, smoke.z + 6)
		fight.start(p.x, p.y, p.z, lv, 1, "wpn_ak74", nil, 500)
		local n = level.object_by_id(fight.ids[#fight.ids])
		if n then n:set_character_community(i == 0 and "arena_enemy" or "stalker", i + 1, i + 1) n:set_relation(game_object.friend, db.actor) end
	end
	arena.soldiers, arena.stalkers = { fight.ids[#fight.ids - 1] }, { fight.ids[#fight.ids] }
	arena.wake()
end
function smoke.look(n)
	local p = smoke.p or vector():set(smoke.x, -21, smoke.z)
	local from = ({ { 6, 4, 9 }, { 9, 0.2, 5 }, { 1.5, 0.2, 0 }, { -9, 0.2, -4 } })[n or 2]
	db.actor:set_actor_position(vector():set(p.x + from[1], p.y + from[2], p.z + from[3]))
	db.actor:set_actor_direction(math.atan2(-from[1], -from[3]))
end
log("SMOKE loaded")
