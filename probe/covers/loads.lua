-- loads.lua : the loads that hanging_loads.script has hung on this level : the player goes to each of them, the last one is torn off
loads = { ids = {} }
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("LOADS " .. string.format(s, ...)) end
function loads.find()
	loads.ids = {}
	local v = game_graph():vertex(db.actor:game_vertex_id()):level_id()
	for i = 1, 65534 do local o = alife():object(i) if o and o:section_name() == "hanging_load" and game_graph():vertex(o.m_game_vertex_id):level_id() == v then table.insert(loads.ids, i) loads[i] = V(o.position.x, o.position.y, o.position.z) end end
	say("%s : %d hang", level.name(), #loads.ids)
end
function loads.go(k)
	local id = loads.ids[k] if not id then say("no load %d", k) return end
	local p, best, place = loads[id]
	for a = 0, 15 do for _, r in ipairs({ 6, 4.5 }) do
		local q = V(p.x + r * math.sin(a * 0.3927), p.y - 6.5, p.z + r * math.cos(a * 0.3927)) local lv = level.vertex_id(q)
		if lv < 4294967295 then local at = level.vertex_position(lv) local e = vector():set(at.x - q.x, 0, at.z - q.z):magnitude() + math.abs(at.y - q.y) * 0.3 if not best or e < best then best, place = e, at end end end end
	if not place then say("nobody can come to the load %d", k) return end
	db.actor:set_actor_position(V(place.x, place.y + 0.1, place.z)) db.actor:set_actor_direction(math.atan2(p.x - place.x, p.z - place.z))
	for i = 1, 60 do wait(50) local o = level.object_by_id(id) if o and o:get_physics_shell() then break end end wait(900)
	local o = level.object_by_id(id) local b = o and o:bone_position("bone04")
	say("load %d at %.1f %.1f %.1f : %s, its bottom is %.1f m over the floor, he stands %.1f m from it", k, p.x, p.y, p.z, o and "hangs" or "NOT THERE", b and b.y - 0.4 - place.y or -1, place:distance_to(V(p.x, place.y, p.z)))
end
function loads.tear(k)
	local id = loads.ids[k] local o = level.object_by_id(id) if not o then return end
	local h = hit() h.draftsman = db.actor h.type = hit.fire_wound h.direction = V(1, 0, 0) h.power = 0.4 h.impulse = 30 h:bone("bone02") o:hit(h) wait(2500)
	local n = 0 for i = 1, 65534 do local q = level.object_by_id(i) if q and q:section() == "ph_skeleton_object" then n = n + 1 end end say("torn, pieces %d", n)
end
log("LOADS loaded")
