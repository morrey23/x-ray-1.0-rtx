-- bang.lua : what a grenade does with the things round it. After fight.lua, arena.lua, objects.lua and polygon.lua
bang = {}
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("BANG " .. string.format(s, ...)) end
function bang.go(grenade)
	fight.ids = fight.ids or {} arena.watch()
	local c = arena.place(152, 100) local ids, top, from = {}, {}, {}
	for i, w in ipairs({ { "stul_wood_01", 1.5 }, { "box_wood_01", 1.5 }, { "bochka_close_1", 1.5 }, { "box_wood_01", 3 }, { "bochka_close_1", 3 }, { "box_wood_01", 5 } }) do
		local a = i * 1.047 local p = V(c.x + w[2] * math.sin(a), c.y + 0.05, c.z + w[2] * math.cos(a))
		local id = polygon.put_at("probe_" .. w[1], p) polygon.push(id, 0, -0.05, 0) ids[i] = { id, w[1], w[2] }
	end
	wait(1500) for i, w in ipairs(ids) do local o = level.object_by_id(w[1]) from[i] = V(0, 0, 0):set(o:position()) top[i] = 0 end
	local function parts() local n = 0 for i = 1, 65534 do local o = level.object_by_id(i) if o and o:section() == "physic_destroyable_object" and o:position():distance_to(c) < 25 then n = n + 1 end end return n end local before = parts()
	local g = objects.item(grenade or "grenade_f1", c.x, c.z, 0.2) for i = 1, 40 do wait(50) if level.object_by_id(g) then break end end wait(300) level.object_by_id(g):explode(0)
	local far, till = {}, time_global() + 4500
	while time_global() < till do
		for i, w in ipairs(ids) do local o = level.object_by_id(w[1]) local s = o and o:get_physics_shell() if s then local v = V(0, 0, 0) s:get_linear_vel(v) top[i] = math.max(top[i], v:magnitude()) far[i] = o:position():distance_to(from[i]) else far[i] = -1 end end wait(15)
	end
	for i, w in ipairs(ids) do say("%s at %.1f m : %.1f m/s, %s", w[2], w[3], top[i], (far[i] < 0 or (top[i] < 0.1 and string.find(w[2], "box_wood"))) and "in pieces" or string.format("has flown %.1f m", far[i])) end say("pieces of crates %d", parts() - before) say("end")
end
log("BANG loaded")
