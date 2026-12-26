-- the thickest crowd of a faction on this level against the actor alone, he has weapons and cannot die. After fight.lua, military.lua and pace.lua
crowd = crowd or {}
function crowd.go(community, distance)
	local c = military.crowd(community, 30)
	if not c then log("CROWD nobody of " .. community .. " here") return end
	local o = military.outside(c, distance)
	if not o then log("CROWD no way to them") return end
	crowd.community, crowd.center = community, c
	db.actor:set_actor_position(vector():set(o.p.x, o.p.y + 0.2, o.p.z))
	db.actor:set_actor_direction(math.atan2(c.x - o.p.x, c.z - o.p.z))
	local function give(s, n) for i = 1, n do alife():create(s, db.actor:position(), db.actor:level_vertex_id(), db.actor:game_vertex_id(), db.actor:id()) end end
	give("wpn_groza", 1) give("ammo_9x39_ap", 12) give("wpn_spas12", 1) give("ammo_12x70_buck", 6) give("grenade_f1", 4) give("grenade_gd-05", 2) give("medkit", 3)
	log(string.format("CROWD %s are at %.1f %.1f %.1f, the actor at %.1f %.1f %.1f", community, c.x, c.y, c.z, o.p.x, o.p.y, o.p.z))
end
-- those who are near learn of him
function crowd.look()
	if not crowd.center then return end
	local alive, near = 0, 0
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and n:clsid() == clsid.script_stalker and n:alive() and n:character_community() == crowd.community then
			alive = alive + 1
			if n:position():distance_to(db.actor:position()) < 50 then
				near = near + 1
				if not n:best_enemy() then n:make_object_visible_somewhen(db.actor) end
			end
		end
	end
	log(string.format("CROWD alive %d, near the actor %d", alive, near))
end
