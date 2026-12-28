-- toys.lua : dogs and a boar that have nobody to fight, buckets, chairs and boxes round them. After fight.lua, arena.lua and polygon.lua
toys = { ids = {}, beasts = {}, kicks = {}, way = {}, last = {} }
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("TOYS " .. string.format(s, ...)) end
function toys.go(list, seconds)
	for i = 1, 65534 do local o = alife():object(i) if o and i ~= db.actor:id() and o.group and o.squad and o.position:distance_to(V(152, -21, 100)) < 60 then alife():release(o, true) end end
	-- behind a container : who sees the player has no time to play
	local h = arena.place(152, 113) db.actor:set_actor_position(V(h.x, h.y + 0.1, h.z)) wait(500)
	for i, s in ipairs({ "vedro_01", "stul_wood_01", "vedro_01", "box_metall_01", "stul_wood_01", "vedro_01" }) do
		local x, z = 149 + 1.6 * (i % 4), 98 + 2.2 * math.floor(i / 3)
		local p = arena.place(x, z) local id = polygon.put_at("probe_" .. s, V(p.x, p.y + 0.1, p.z)) polygon.push(id, 0, -0.05, 0) table.insert(toys.ids, id)
	end
	for i, section in ipairs(list) do
		local q = arena.place(148 + 1.8 * i, 95)
		local id = alife():create(section, q, level.vertex_id(q), db.actor:game_vertex_id()).id
		for k = 1, 40 do wait(50) if level.object_by_id(id) then break end end
		local b = level.object_by_id(id) if b then b:add_restrictions("bar_restrictor,bar_arena_restrictor", "") end table.insert(toys.beasts, id)
	end
	wait(1500)
	for _, id in ipairs(toys.ids) do local o = level.object_by_id(id) if o then toys.last[id] = V(0, 0, 0):set(o:position()) end end
	local till, fast, next = time_global() + 1000 * seconds, {}, 0
	while time_global() < till do
		if time_global() > next then next = time_global() + 9000
			for _, b in ipairs(toys.beasts) do local n = level.object_by_id(b)
				if n then local best = 99 for _, id in ipairs(toys.ids) do local o = level.object_by_id(id) if o then best = math.min(best, o:position():distance_to(n:position())) end end
					local e = n:alive() and n:get_enemy() say("%s %s at %.1f %.1f %.1f, enemy %s, the nearest toy %.1f m", n:section(), n:alive() and "lives" or "is dead", n:position().x, n:position().y, n:position().z, e and e:name() or "none", best) end end end
		for _, id in ipairs(toys.ids) do local o = level.object_by_id(id) local s = o and o:get_physics_shell()
			if s then local v = V(0, 0, 0) s:get_linear_vel(v) local m = v:magnitude()
				if m > 1.5 and not fast[id] then fast[id] = true toys.kicks[id] = (toys.kicks[id] or 0) + 1
					local best, who = 99, "?" for _, b in ipairs(toys.beasts) do local n = level.object_by_id(b) if n and n:position():distance_to(o:position()) < best then best, who = n:position():distance_to(o:position()), n:section() end end
					if toys.kicks[id] <= 6 then say("%s %d flies %.1f m/s, %s is %.1f m from it", o:section(), id, m, who, best) end
				elseif m < 0.8 then fast[id] = nil end
				toys.way[id] = (toys.way[id] or 0) + toys.last[id]:distance_to(o:position()) toys.last[id]:set(o:position()) end end
		wait(30)
	end
	local all, far = 0, 0 for _, id in ipairs(toys.ids) do all = all + (toys.kicks[id] or 0) far = far + (toys.way[id] or 0) end
	say("in %d s : pushes %d, the toys have gone %.0f m together", seconds, all, far) say("end")
end
log("TOYS loaded")
