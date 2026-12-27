-- road.lua : a clear place on the road before the car yard of Kordon, the sun behind the camera. road.at(forward, aside) : a place and its vertex ; road.eye(back, up, pitch)
road = { x = 175.6, y = -8.2, z = -6.3, dx = 0.0, dz = 0.0 }
local dx, dz = 111.7 - road.x, -20.2 - road.z
local l = math.sqrt(dx * dx + dz * dz)
road.dx, road.dz = -dx / l, -dz / l
function road.at(f, s)
	local x, z = road.x + road.dx * f - road.dz * s, road.z + road.dz * f + road.dx * s
	local lv = level.vertex_id(vector():set(x, road.y, z))
	return vector():set(x, level.vertex_position(lv).y, z), lv
end
function road.eye(back, up, pitch)
	local p = road.at(-back, 0)
	db.actor:set_actor_position(vector():set(p.x, p.y + up, p.z))
	db.actor:set_actor_direction(math.atan2(road.dx, road.dz), pitch)
end
function road.man(f, s) local p, lv = road.at(f, s) return alife():create("esc_stalker_respawn_1", p, lv, db.actor:game_vertex_id()).id end
