-- water.lua : things and the dead over the pond of the Dark Valley : what floats, what sinks. After fight.lua, arena.lua and polygon.lua
water = { ids = {}, names = {}, x = -82, z = 5, level = -6.81 }
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("WATER " .. string.format(s, ...)) end
local function add(name, id) table.insert(water.ids, id) water.names[id] = name end
function water.go()
	fight.ids = fight.ids or {}
	db.actor:set_actor_position(V(-78.7, -6.9, 12.3)) db.actor:set_actor_direction(math.atan2(-0.3, -0.95)) wait(1500)
	-- whoever gets a speed that a fall does not give
	water.look = function()
		for _, id in ipairs(water.ids) do local o = level.object_by_id(id) local s = o and o:get_physics_shell()
			if s then local v = V(0, 0, 0) s:get_linear_vel(v) local m = v:magnitude()
				if m > 9 and not water[id] then water[id] = true local c = o:center() say("SHOT %s has %.1f %.1f %.1f at %.2f %.2f %.2f, the water is %.2f under it", water.names[id], v.x, v.y, v.z, c.x, c.y, c.z, c.y - water.level) end end end
	end
	for i, s in ipairs({ "box_wood_01", "bochka_close_1", "box_metall_01", "stul_wood_01", "seif_01", "vedro_01" }) do
		local id = polygon.put_at("probe_" .. s, V(water.x + 2.2 - 1.5 * (i % 3), water.level + 1.2, water.z - 4 + 1.6 * i)) polygon.push(id, 0, -0.05, 0) add(s, id)
		for k = 1, 25 do water.look() wait(15) end
	end
	for i = 0, 1 do
		local p = V(water.x + 3 - 3 * i, water.level + 0.6, water.z + 1.5)
		local id = alife():create("esc_soldier_respawn_1", p, db.actor:level_vertex_id(), db.actor:game_vertex_id()).id
		for k = 1, 60 do wait(50) if level.object_by_id(id) then break end end
		local n = level.object_by_id(id) if n then n:set_actor_position(p) n:kill(n) add("dead man", id) end
	end
	say("all are in the water")
	for k = 1, 400 do water.look() wait(15) end
end
function water.tell(what)
	for _, id in ipairs(water.ids) do
		local o = level.object_by_id(id)
		if o then
			local s, v = o:get_physics_shell(), V(0, 0, 0) if s then s:get_linear_vel(v) end
			local c = o:center() if water.names[id] == "dead man" then c = o:bone_position("bip01_spine1") end
			say("%s : %s, the middle is %.2f %s the water, at %.1f %.1f, speed %.2f", what, water.names[id], math.abs(c.y - water.level), c.y > water.level and "over" or "under", c.x, c.z, v:magnitude())
		else say("%s : %s is no more", what, water.names[id]) end
	end
end
log("WATER loaded")
-- things on the bank, the player throws them in himself
function water.bank()
	for i, s in ipairs({ "box_wood_01", "bochka_close_1", "stul_wood_01", "box_metall_01", "box_wood_01", "vedro_01" }) do
		local x, z = -79.5 + 0.9 * (i % 3), 13.6 + 1.1 * math.floor(i / 3)
		local id = polygon.put_at("probe_" .. s, V(x, -4.6, z)) polygon.push(id, 0, -0.05, 0)
	end
	say("the bank is ready")
end
