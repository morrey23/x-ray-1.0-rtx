-- boards.lua : the boards that are nailed over the passages of the Cordon : a crate, a boar and a zombie against them. After fight.lua, arena.lua and polygon.lua
boards = { ids = {} }
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("BOARDS " .. string.format(s, ...)) end
boards.names = { "esc_physic_destroyable_object_0065", "esc_physic_destroyable_object_0064", "esc_physic_destroyable_object_0066", "esc_physic_destroyable_object_0067", "esc_physic_destroyable_object_0068", "esc_physic_destroyable_object_0069", "esc_physic_destroyable_object_0070", "esc_physic_destroyable_object_0076", "esc_physic_destroyable_object_0080", "esc_physic_destroyable_object_0082", "val_physic_destroyable_object_0023", "val_physic_destroyable_object_0024", "val_physic_destroyable_object_0025", "mil_physic_destroyable_object_0000", "mil_physic_destroyable_object_0001", "mil_physic_destroyable_object_0002", "mil_physic_destroyable_object_0003", "mil_physic_destroyable_object_0004", "mil_physic_destroyable_object_0005", "mil_physic_destroyable_object_0006", "mil_physic_destroyable_object_0007", "mil_physic_destroyable_object_0008", "mil_physic_destroyable_object_0009", "mil_physic_destroyable_object_0010", "mil_physic_destroyable_object_0011", "mil_physic_destroyable_object_0012", "mil_physic_destroyable_object_0013", "mil_physic_destroyable_object_0014", "mil_physic_destroyable_object_0015", "mil_physic_destroyable_object_0047", "mil_physic_destroyable_object_0048", "mil_physic_destroyable_object_0049", "mil_physic_destroyable_object_0050", "mil_physic_destroyable_object_0051", "mil_physic_destroyable_object_0057", "mil_physic_destroyable_object_0058", "mil_physic_destroyable_object_0064", "mil_physic_destroyable_object_0065", "mil_physic_destroyable_object_0066", "mil_physic_destroyable_object_0067", "mil_physic_destroyable_object_0068", "mil_physic_destroyable_object_0069", "mil_physic_destroyable_object_0070", "mil_physic_destroyable_object_0071", "mil_physic_destroyable_object_0072", "mil_physic_destroyable_object_0073", "mil_physic_destroyable_object_0074", "mil_physic_destroyable_object_0075", "mil_physic_destroyable_object_0076", "mil_physic_destroyable_object_0077", "mil_physic_destroyable_object_0078", "mil_physic_destroyable_object_0079", "mil_physic_destroyable_object_0041", "mil_physic_destroyable_object_0042", "mil_physic_destroyable_object_0044", "mil_physic_destroyable_object_0045", "mil_physic_destroyable_object_0052", "mil_physic_destroyable_object_0055", "mil_physic_destroyable_object_0056", "mil_physic_destroyable_object_0059", "mil_physic_destroyable_object_0060", "mil_physic_destroyable_object_0061", "mil_physic_destroyable_object_0062", "mil_physic_destroyable_object_0063", "mil_physic_destroyable_object_0080", "mil_physic_destroyable_object_0081", "mil_physic_destroyable_object_0082", "mil_physic_destroyable_object_0083", "rad_physic_destroyable_object_0028", "rad_physic_destroyable_object_0029", "rad_physic_destroyable_object_0013", "rad_physic_destroyable_object_0014", "rad_physic_destroyable_object_0015", "rad_physic_destroyable_object_0018", "rad_physic_destroyable_object_0020", "rad_physic_destroyable_object_0021", "rad_physic_destroyable_object_0030", "rad_physic_destroyable_object_0031", "rad_physic_destroyable_object_0032", "rad_physic_destroyable_object_0033", "rad_physic_destroyable_object_0034", "rad_physic_destroyable_object_0035", "rad_physic_destroyable_object_0001", "rad_physic_destroyable_object_0002", "rad_physic_destroyable_object_0036", "rad_physic_destroyable_object_0037", "rad_physic_destroyable_object_0038", "rad_physic_destroyable_object_0039", "rad_physic_destroyable_object_0040", "rad_physic_destroyable_object_0041", "rad_physic_destroyable_object_0042", "rad_physic_destroyable_object_0043", "rad_physic_destroyable_object_0044", "rad_physic_destroyable_object_0045", "rad_physic_destroyable_object_0046", "rad_physic_destroyable_object_0047", "rad_physic_destroyable_object_0048", "rad_physic_destroyable_object_0049", "rad_physic_destroyable_object_0050", "rad_physic_destroyable_object_0051", "rad_physic_destroyable_object_0052", "rad_physic_destroyable_object_0053", "rad_physic_destroyable_object_0054", "rad_physic_destroyable_object_0055", "rad_physic_destroyable_object_0056", "rad_physic_destroyable_object_0057", "rad_physic_destroyable_object_0058" }
-- the two sides of an opening where people walk, 0.9 m from the points that lie over against each other at most
local function sides(c)
	local best, result
	for a = 0, 7 do
		local d = V(math.sin(a * 0.785), 0, math.cos(a * 0.785)) local f, b = V(c.x + d.x * 3, c.y, c.z + d.z * 3), V(c.x - d.x * 2.4, c.y, c.z - d.z * 2.4)
		local lf, lb = level.vertex_id(f), level.vertex_id(b)
		if lf < 4294967295 and lb < 4294967295 then local pf, pb = level.vertex_position(lf), level.vertex_position(lb)
			local e = vector():set(pf.x - f.x, 0, pf.z - f.z):magnitude() + vector():set(pb.x - b.x, 0, pb.z - b.z):magnitude()
			if e < 0.9 and math.abs(pf.y - c.y) < 2 and math.abs(pb.y - c.y) < 2 and (not best or e < best) then best, result = e, { pf, pb, lb } end end
	end
	return result
end
function boards.find()
	local known = {} for _, n in ipairs(boards.names) do known[n] = true end
	local v, all = game_graph():vertex(db.actor:game_vertex_id()):level_id(), 0
	for i = 1, 65534 do local o = alife():object(i)
		if o and known[o:name()] and game_graph():vertex(o.m_game_vertex_id):level_id() == v then
			all = all + 1
			local p, near = V(o.position.x, o.position.y, o.position.z), false
			for _, b in ipairs(boards.ids) do if boards[b]:distance_to(p) < 4 then near = true end end
			if not near and sides(p) then table.insert(boards.ids, i) boards[i] = p end
		end
	end
	say("boards of the level %d, openings where people walk %d", all, #boards.ids)
end
-- how many of them are left over this opening
local function left(p)
	local n = 0 for i = 1, 65534 do local o = level.object_by_id(i) if o and o:section() == "physic_destroyable_object" and string.find(o:name(), "^%a+_physic_destroyable") and vector():set(o:position().x - p.x, 0, o:position().z - p.z):magnitude() < 1.6 and o:get_physics_shell() then n = n + 1 end end
	return n
end
-- it comes from one side, the player stands on the other
function boards.go(k, what)
	local id = boards.ids[k] if not id then say("no board %d", k) return end
	-- it is far away and sleeps : he goes there first
	local p = boards[id] local lv = level.vertex_id(p) db.actor:set_actor_position(V(p.x, p.y + 0.3, p.z)) for i = 1, 60 do wait(50) if level.object_by_id(id) then break end end wait(600)
	local o = level.object_by_id(id) if not o then say("no board %d", k) return end
	say("%s at %.1f %.1f %.1f", o:name(), p.x, p.y, p.z)
	local c = o:center() local side = sides(c)
	if not side then say("nobody walks there") return end
	db.actor:set_actor_position(V(side[1].x, side[1].y + 0.1, side[1].z)) db.actor:set_actor_direction(math.atan2(c.x - side[1].x, c.z - side[1].z)) wait(700)
	local dir = V(c.x - side[2].x, 0, c.z - side[2].z) dir:normalize()
	local before = left(p)
	if what == "crate" then
		for t = 1, 3 do local s = polygon.put_at("probe_box_wood_01", V(c.x - dir.x * 1.6, c.y + 0.1, c.z - dir.z * 1.6)) polygon.push(s, dir.x * 7, 0.4, dir.z * 7) wait(900) if left(p) < before then break end end
	else
		local b = alife():create(what, side[2], side[3], db.actor:game_vertex_id()).id for i = 1, 40 do wait(50) if level.object_by_id(b) then break end end
		local n = level.object_by_id(b) if n then n:make_object_visible_somewhen(db.actor) end
		for i = 1, 110 do wait(100) if left(p) < before - 1 then break end end
		n = level.object_by_id(b) if n then say("%s is %.1f m from the player", what, n:position():distance_to(db.actor:position())) alife():release(alife():object(b), true) end
	end
	wait(400) local after = left(p) say("board %d against %s : there were %d, there are %d, %s", k, what, before, after, after < before and "BROKEN" or "they stand")
end
log("BOARDS loaded")
-- for pictures : dead men who walk break out of a house, the player stands outside, a little aside. Before it boards.find
function boards.film(k, count, aside, far, kinds)
	local id = boards.ids[k] if not id then say("no board %d", k) return end
	local p = boards[id] db.actor:set_actor_position(V(p.x, p.y + 0.3, p.z)) for i = 1, 60 do wait(50) if level.object_by_id(id) then break end end wait(800)
	local o = level.object_by_id(id) local c = o:center() local side = sides(c) if not side then say("nobody walks there") return end
	local out, right = V(side[1].x - c.x, 0, side[1].z - c.z):normalize(), nil right = V(out.z, 0, -out.x)
	local at = V(c.x + out.x * far + right.x * aside, side[1].y, c.z + out.z * far + right.z * aside) local lv = level.vertex_id(at) if lv < 4294967295 then at.y = level.vertex_position(lv).y end
	db.actor:set_actor_position(V(at.x, at.y + 0.1, at.z)) db.actor:set_actor_direction(math.atan2(c.x - at.x, c.z - at.z)) wait(900)
	boards.men = {}
	for i = 1, count do
		local q = V(c.x - out.x * (1.7 + 0.9 * i) + right.x * 0.35 * (i % 2 * 2 - 1), side[2].y, c.z - out.z * (1.7 + 0.9 * i) + right.z * 0.35 * (i % 2 * 2 - 1))
		local b = alife():create((kinds or { "zombie_normal", "zombie_strong", "zombie_weak" })[(i - 1) % #(kinds or { 1, 2, 3 }) + 1], q, side[3], db.actor:game_vertex_id()).id
		for j = 1, 40 do wait(50) if level.object_by_id(b) then break end end
		local n = level.object_by_id(b) if n then n:make_object_visible_somewhen(db.actor) end table.insert(boards.men, b)
	end
	boards.door = c say("filming, boards %d", left(c))
	local was = left(c) for i = 1, 900 do wait(20) local n = left(c) if n < was then say("a board has gone, %d are left", n) was = n end end say("film end")
end
