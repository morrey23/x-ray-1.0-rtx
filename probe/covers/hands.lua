-- hands.lua : the player lifts a crate from another one, carries it and throws it into a man. After fight.lua, arena.lua, objects.lua and polygon.lua
hands = { x = 152, z = 110 }
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("HANDS " .. string.format(s, ...)) end
function hands.face(dx, dz) db.actor:set_actor_direction(math.atan2(dx, dz)) end
function hands.go(section, kind)
	fight.ids = fight.ids or {}
	for i = 1, 65534 do local o = alife():object(i) if o and o.community and o:clsid() == clsid.script_stalker and o.position:distance_to(V(hands.x, -21, hands.z)) < 60 then alife():release(o, true) end end
	local p = arena.place(hands.x, hands.z)
	db.actor:set_actor_position(V(p.x, p.y + 0.1, p.z)) hands.face(0, -1)
	hands.floor = p.y
	polygon.push(polygon.put_at("probe_box_wood_01", V(hands.x, p.y + 0.02, hands.z - 1.45)), 0, -0.05, 0) wait(900)	-- the game makes things asleep, in the air too
	hands.id = polygon.put_at(section or "probe_box_wood_01", V(hands.x, p.y + 0.88, hands.z - 1.45)) polygon.push(hands.id, 0, -0.05, 0)
	local q = arena.place(hands.x + 5, hands.z)
	fight.start(q.x, q.y, q.z, level.vertex_id(q), 1, "wpn_ak74", "esc_soldier_respawn_1", 300)
	hands.man = fight.ids[#fight.ids]
	for i = 1, 40 do wait(50) if level.object_by_id(hands.man) then break end end
	local n = level.object_by_id(hands.man) if n then n:set_relation(game_object.neutral, db.actor) end
	wait(1500) say("ready, crate %d man %d", hands.id, hands.man)
end
function hands.aim(y)	-- how much the look has to go down to the thing, or to the height y of the man
	local d = device() local c = d.cam_pos local t = y and V(hands.x + 5, hands.floor + y, hands.z) or level.object_by_id(hands.id):center()
	local want = (t.y - c.y) / t:distance_to(c)
	say("pitch %.3f wanted %.3f, to it %.2f", d.cam_dir.y, want, t:distance_to(c))
end
function hands.tell(what)
	local o, n, d = level.object_by_id(hands.id), level.object_by_id(hands.man), device()
	local s = o and o:get_physics_shell()
	local v = V(0, 0, 0) if s then s:get_linear_vel(v) end
	say("%s | thing at %.2f from the eyes, height %.2f, speed %.1f, mass %.1f | man %s %.2f at %.2f from it | hud %s", what, o:center():distance_to(d.cam_pos), o:center().y - hands.floor, v:magnitude(), s and s:get_element_by_order(0):get_mass() or 0,
		n and n:alive() and "alive" or "dead", n and n.health or -1, n and n:center():distance_to(o:center()) or -1, tostring(db.actor:active_item() and db.actor:active_item():section()))
end
function hands.watch(ms)
	local till, next = time_global() + ms, 0
	level.add_call(function() if time_global() >= next then next = time_global() + 100 hands.tell("t") end return time_global() > till end, function() say("end") end)
end
log("HANDS loaded")
-- a box lies on the crate, the crate is taken away from under it : does the box fall
function hands.under()
	local p = level.object_by_id(hands.id):position()
	hands.top = polygon.put_at("probe_box_metall_01", V(p.x, p.y + 0.90, p.z)) polygon.push(hands.top, 0, -0.05, 0) wait(3000)
	local q = level.object_by_id(hands.top):position() hands.top_y = q.y
	say("the box lies at %.2f over the floor", q.y - hands.floor)
end
function hands.fallen(what)
	local o = level.object_by_id(hands.top) local s = o:get_physics_shell() local v = V(0, 0, 0) s:get_linear_vel(v)
	say("%s : the box is at %.2f, it was at %.2f, speed %.2f", what, o:position().y - hands.floor, hands.top_y - hands.floor, v:magnitude())
end
