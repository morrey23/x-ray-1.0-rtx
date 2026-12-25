-- fights that the choice of a place is checked with, after fight.lua and with boxes.lua after it
-- things.find() : boxes of this level with open ground around, things.fight(k) : the actor before the box number k, a soldier behind it
-- things.squads(x, y, z, node, x2, y2, z2, node2, count) : soldiers against stalkers, everybody has several enemies
things = things or {}
things.list = {}
local function say(s, ...) log("THINGS " .. string.format(s, ...)) end
function things.find()
	things.list = {}
	for i = 1, 65534 do
		local v = level.object_by_id(i)
		local box = v and things.boxes[v:name()]
		local p = box and v:position()
		local lv = p and level.vertex_id(p)
		if lv and lv < 4294967295 and level.vertex_position(lv):distance_to(p) < 1.5 then
			for k = 0, 7 do
				local d = vector():set(math.sin(k * math.pi / 4), 0, math.cos(k * math.pi / 4))
				local front = level.vertex_position(level.vertex_in_direction(lv, d, 18))
				local node = level.vertex_in_direction(lv, vector():set(-d.x, 0, -d.z), 5)
				local back = level.vertex_position(node)
				if front:distance_to(p) > 15 and back:distance_to(p) > 3.5 and math.abs(front.y - p.y) < 1.5 then
					table.insert(things.list, {pos = vector():set(p), front = front, back = back, node = node})
					if #things.list < 25 then say("%d : %s at %.1f %.1f %.1f, open to %.1f %.1f", #things.list, box, p.x, p.y, p.z, d.x, d.z) end
					break
				end
			end
		end
	end
	say("%d boxes with open ground", #things.list)
end
function things.fight(k)
	local t = things.list[k]
	fight.stop()
	fight.actor(t.front.x, t.front.y + 0.2, t.front.z, t.pos.x, t.pos.z)
	fight.start(t.back.x, t.back.y, t.back.z, t.node, 1)
	for _, id in ipairs(fight.ids) do local n = level.object_by_id(id) if n then n:invulnerable(true) end end
end
function things.squads(x, y, z, lv, x2, y2, z2, lv2, count, rank, rank2)
	fight.stop()
	fight.start(x, y, z, lv, count, nil, nil, rank)
	fight.start(x2, y2, z2, lv2, count, nil, "esc_stalker_respawn_1", rank2)
end
say("loaded")
