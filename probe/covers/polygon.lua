-- polygon.lua : a testing ground of the physics on the arena of the Bar, after fight.lua, arena.lua and objects.lua. polygon.all() : every trial in turn, the results are in the log after POLY
-- drop : how fast a thing falls, how deep it goes into the floor, how long it takes to lie still ; stack : does a tower stand and does it tremble ; slide : how far it goes along the floor
-- wall : does it go through a wall at this speed ; pile : a dozen things on one place, are they still, is anything under the floor
polygon = {}
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("POLY " .. string.format(s, ...)) end
local function shell(id) local o = level.object_by_id(id) return o, o and o:get_physics_shell() end
local function speed(id) local _, s = shell(id) if not s then return 0, 0 end local v, w = V(0, 0, 0), V(0, 0, 0) s:get_linear_vel(v) s:get_angular_vel(w) return v:magnitude(), w:magnitude(), v end
local function mass(id) local _, s = shell(id) return s and s:get_element_by_order(0):get_mass() or 0 end
-- metres in a second, a force acts for one step of a hundredth
local function push(id, x, y, z) local _, s = shell(id) if s then local f = mass(id) * 100 s:apply_force(x * f, y * f, z * f) end end
polygon.speed, polygon.push, polygon.mass = speed, push, mass
local function put(section, x, z, height)
	local id = objects.item(section, x, z, height)
	for i = 1, 40 do wait(50) local _, s = shell(id) if s then break end end
	return id
end
local function clear(ids) for _, id in ipairs(ids) do local o = alife():object(id) if o then alife():release(o, true) end end wait(300) end
-- till it lies still for half a second, no longer than so many milliseconds
local function settle(id, limit)
	local begin, still, low, top, spin, hits, last = time_global(), nil, 1000, 0, 0, 0, 0
	while time_global() < begin + limit do
		local o = level.object_by_id(id)
		if not o then return nil end
		local v, w, d = speed(id)
		low, top, spin = math.min(low, o:position().y), math.max(top, v), math.max(spin, w)
		if d and last < -0.3 and d.y > 0.05 then hits = hits + 1 end
		last = d and d.y or 0
		if v < 0.05 and w < 0.1 then still = still or time_global() if time_global() > still + 500 then return (still - begin) / 1000, low, top, spin, hits end else still = nil end
		wait(10)
	end
	return limit / 1000, low, top, spin, hits, true
end
function polygon.drop(section, height)
	local id = put(section, 152, 100, height)
	local o = level.object_by_id(id)
	if not o then say("drop %s : it is not there", section) return end
	local from, begin = o:position().y, time_global()
	push(id, 0, -0.1, 0)
	-- the time of the free fall over the first metre tells the gravity
	local t0, y0
	for i = 1, 400 do wait(5) local y = level.object_by_id(id):position().y if from - y > 0.2 and not t0 then t0, y0 = time_global(), y end if from - y > 1.4 then local dt, _, _, v = (time_global() - t0) / 1000, 0, 0, speed(id) say("drop %s : mass %.0f, at 1.4 m down %.1f m/s, gravity by the speed %.1f", section, mass(id), v, v * v / 2 / (from - y)) break end end
	local time, low, top, spin, hits, never = settle(id, 9000)
	if time then say("drop %s from %.1f m : top speed %.1f, spin %.1f, jumps %d, %s %.1f s, sank %.3f m", section, height, top, spin, hits, never and "NEVER still in" or "still after", time, level.object_by_id(id):position().y - low) end
	clear({ id })
end
-- one is let down gently upon the other, the first two tell how high the thing is
local function put_at(section, p)
	local id = alife():create(section, p, level.vertex_id(p), db.actor:game_vertex_id()).id
	table.insert(fight.ids, id)
	for i = 1, 40 do wait(50) local _, s = shell(id) if s then break end end
	return id
end
polygon.put_at = put_at
function polygon.stack(section, count, height)
	local ids, size = {}, height
	for i = 1, count do
		local below = ids[1] and level.object_by_id(ids[#ids]):position()
		local id = ids[1] and put_at(section, V(below.x, below.y + size + 0.04, below.z)) or put(section, 152, 100, 0.03)
		table.insert(ids, id) push(id, 0, -0.05, 0) wait(1200)
		if i == 2 then size = level.object_by_id(id):position().y - below.y if size < 0.2 then say("stack %s : the second fell down", section) clear(ids) return end end
	end
	local at = {}
	wait(1500)
	for i, id in ipairs(ids) do local o = level.object_by_id(id) at[i] = o and V(0, 0, 0):set(o:position()) end
	local n, sum, most = 0, 0, 0
	for k = 1, 150 do wait(20) for _, id in ipairs(ids) do local v = speed(id) sum, n, most = sum + v, n + 1, math.max(most, v) end end
	local far, heights = 0, {}
	for i, id in ipairs(ids) do local o = level.object_by_id(id) if o and at[i] then far = math.max(far, o:position():distance_to(at[i])) table.insert(heights, string.format("%.2f", o:position().y - level.object_by_id(ids[1]):position().y)) end end
	say("stack of %d %s : heights %s, trembles at %.3f m/s, at most %.2f, went %.3f m in three seconds", count, section, table.concat(heights, " "), sum / n, most, far)
	clear(ids)
end
function polygon.slide(section, v)
	local id = put(section, 146, 100, 0.05)
	push(id, 0, -0.05, 0) wait(700)
	local a = V(0, 0, 0):set(level.object_by_id(id):position())
	push(id, v, 0, 0)
	local time, _, top, spin = settle(id, 7000)
	local far = level.object_by_id(id):position():distance_to(a)
	say("slide %s at %.0f m/s : began at %.1f, went %.2f m in %.1f s, spin %.1f", section, v, top, far, time, spin)
	clear({ id })
end
function polygon.wall(section, v)
	local id = put(section, 152, 100, 1.2)
	push(id, 0, 3, v)
	local time, low, top = settle(id, 6000)
	local p = level.object_by_id(id) and level.object_by_id(id):position()
	if p then say("wall %s at %.0f m/s : began at %.1f, lies at %.1f %.1f %.1f%s", section, v, top, p.x, p.y, p.z, (p.z > 128 or p.y < -23) and " THROUGH" or "") else say("wall %s at %.0f : it is gone", section, v) end
	clear({ id })
end
function polygon.pile(sections, count)
	local ids = {}
	for i = 1, count do table.insert(ids, put(sections[(i - 1) % #sections + 1], 152 + 0.25 * math.sin(i * 2.4), 100 + 0.25 * math.cos(i * 2.4), 0.6 + 0.55 * i)) push(ids[#ids], 0, -0.1, 0) end
	local begin = time_global()
	local quiet
	while time_global() < begin + 12000 do
		wait(100)
		local moving = 0
		for _, id in ipairs(ids) do local v, w = speed(id) if v > 0.05 or w > 0.1 then moving = moving + 1 end end
		if moving == 0 then quiet = quiet or time_global() if time_global() > quiet + 500 then break end else quiet = nil end
	end
	local moving, sum, under = 0, 0, 0
	for _, id in ipairs(ids) do local o, v, w = level.object_by_id(id), speed(id) if o then if v > 0.05 or w > 0.1 then moving, sum = moving + 1, sum + v end if o:position().y < -21.6 then under = under + 1 end end end
	say("pile of %d : %s, still moving %d at %.2f m/s, under the floor %d", count, quiet and string.format("still after %.1f s", (quiet - begin) / 1000) or "NEVER still in 12 s", moving, moving > 0 and sum / moving or 0, under)
	clear(ids)
end
function polygon.all()
	local crate, metal, barrel, chair = "probe_box_wood_01", "probe_box_metall_01", "probe_bochka_close_1", "probe_stul_wood_01"
	for _, s in ipairs({ crate, metal, barrel, chair }) do polygon.drop(s, 2.2) end
	polygon.stack(crate, 5, 0.83)
	polygon.stack(metal, 5, 0.24)
	polygon.stack(barrel, 3, 1.1)
	for _, s in ipairs({ crate, barrel }) do polygon.slide(s, 5) end
	for _, v in ipairs({ 14, 30 }) do polygon.wall(crate, v) end
	polygon.wall(chair, 30)
	polygon.pile({ crate, barrel, chair, metal }, 12)
	say("done")
end
log("POLYGON loaded")
