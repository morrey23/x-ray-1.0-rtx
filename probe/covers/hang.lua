-- hang.lua : a load on a rope over a man, a bullet meets the rope. After fight.lua, arena.lua and polygon.lua
hang = {}
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("HANG " .. string.format(s, ...)) end
local function shot(o, bone, power, kind)
	local h = hit() h.draftsman = db.actor h.type = kind or hit.fire_wound h.direction = V(1, 0, 0) h.power = power h.impulse = 30 h:bone(bone) o:hit(h)
end
function hang.go(section, rope, load)
	for i = 1, 65534 do local o = alife():object(i) if o and i ~= db.actor:id() and o.group and o.squad and o.position:distance_to(V(152, -21, 100)) < 60 then alife():release(o, true) end end
	arena.watch() fight.ids = fight.ids or {}
	local q = arena.place(150, 100)
	fight.start(q.x, q.y, q.z, level.vertex_id(q), 1, "wpn_ak74", "esc_soldier_respawn_1", 300)
	local man = fight.ids[#fight.ids] local n = level.object_by_id(man) if n then n:set_relation(game_object.neutral, db.actor) end wait(1200)
	local at = level.object_by_id(man):position()
	hang.id = alife():create(section, V(at.x, at.y + 7.2, at.z), level.vertex_id(at), db.actor:game_vertex_id()).id
	for i = 1, 60 do wait(50) local o = level.object_by_id(hang.id) if o and o:get_physics_shell() then break end end
	local o = level.object_by_id(hang.id) if not o then say("it has not come") say("end") return end
	local function low() local p = level.object_by_id(hang.id) return p and p:bone_position(load) and p:bone_position(load).y - at.y or -9 end
	wait(1500) say("%s hangs, the load is %.2f m over the floor", section, low())
	shot(o, load, 1.0) wait(1200) say("a bullet into the load : %.2f", low())
	n = level.object_by_id(man) local before = n and n.health or 0
	shot(o, rope, 0.4) hang.torn = true wait(2200)
	n = level.object_by_id(man)
	local pieces = 0 for i = 1, 65534 do local p = level.object_by_id(i) if p and p:section() == "ph_skeleton_object" then pieces = pieces + 1 local c = p:center() say("a piece %s at %.2f over the floor", p:name(), c.y - at.y) end end
	say("a bullet into the rope : pieces %d, the man %.2f -> %.2f %s", pieces, before, n and n.health or 0, n and n:alive() and "alive" or "dead") say("end")
end
log("HANG loaded")
