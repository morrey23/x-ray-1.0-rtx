-- cover probe: one stalker with an AK, one wall, the poses of stalker_animation.omf in turn
-- run_string dofile([[<this folder>/probe.lua]])
cov = cov or {}
local function V(x, y, z) return vector():set(x, y, z) end
function cov.say(s) log("COV " .. s) end

-- a stalker at the spot, lv is the node of the AI map next to it (the wall itself has none), held from the first moment he is online
function cov.spawn(x, y, z, lv, dx, dz, crouch)
	local p = V(x, y, z)
	local gv = db.actor:game_vertex_id()
	local o = alife():create("esc_stalker_respawn_1", p, lv, gv)
	cov.id, cov.at = o.id, p
	for i = 1, 100 do
		if cov.npc() then break end
		wait(50)
	end
	cov.hold(dx, dz, crouch)
	cov.arm()
end
function cov.npc() return level.object_by_id(cov.id) end
function cov.arm(gun, ammo)
	local n = cov.npc()
	if not n then cov.say("not online") return end
	alife():create(gun or "wpn_ak74", n:position(), n:level_vertex_id(), n:game_vertex_id(), n:id())
	alife():create_ammo(ammo or "ammo_5.45x39_fmj", n:position(), n:level_vertex_id(), n:game_vertex_id(), n:id(), 30)
	cov.say("armed")
end
-- dx, dz : where the enemy is, the back of the stalker looks there
function cov.hold(dx, dz, crouch)
	local n = cov.npc()
	n:script(true, "cov")
	n:invulnerable(true)
	n:set_relation(game_object.friend, db.actor)
	n:set_mental_state(anim.danger)
	n:set_body_state(crouch and move.crouch or move.standing)
	n:set_movement_type(move.stand)
	n:set_path_type(game_object.level_path)
	n:set_dest_level_vertex_id(n:level_vertex_id())
	n:movement_enabled(false)
	cov.dir = V(-dx, 0, -dz)
	n:set_sight(look.direction, cov.dir, 0)
end
function cov.gun()
	local g = cov.npc():item_in_slot(2)
	if g then cov.npc():set_item(object.idle, g) end
	cov.say("weapon " .. (g and g:section() or "none"))
end
-- names of motions, the last one is repeated
function cov.play(list, times, moves)
	local n = cov.npc()
	n:clear_animations()
	for i, a in ipairs(list) do
		for k = 1, (i == #list and (times or 60) or 1) do n:add_animation(a, true, moves or false) end
	end
end
function cov.where()
	local n = cov.npc()
	local function b(s) local p = n:bone_position(s) return string.format("%.2f %.2f %.2f", p.x, p.y, p.z) end
	local p, d = n:position(), n:direction()
	cov.say(string.format("pos %.2f %.2f %.2f dir %.2f %.2f queue %d head %s rhand %s lhand %s", p.x, p.y, p.z, d.x, d.z, n:animation_count(),
		b("bip01_head"), b("bip01_r_hand"), b("bip01_l_hand")))
end
-- the camera: the actor stands dist metres from the spot, at the angle deg from the direction to the enemy
function cov.cam(dx, dz, deg, dist, up)
	local a = math.atan2(dx, dz) + math.rad(deg)
	local p = V(cov.at.x + math.sin(a) * dist, cov.at.y + (up or 0.2), cov.at.z + math.cos(a) * dist)
	db.actor:set_actor_position(p)
	db.actor:set_actor_direction(math.atan2(cov.at.x - p.x, cov.at.z - p.z))
end
function cov.gone() local o = alife():object(cov.id) if o then alife():release(o, true) end end
cov.say("loaded")
