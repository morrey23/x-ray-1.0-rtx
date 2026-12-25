-- jump.lua : jumps over low walls, after fight.lua. jump.go(n) : man number n runs to the point where the actor looks, straight
jump = jump or {}
function jump.look(x, y, z, tx, tz) db.actor:set_actor_position(vector():set(x, y, z)) db.actor:set_actor_direction(math.atan2(tx - x, tz - z)) end
-- how high the body is over his feet and where he is, call it often
function jump.watch()
	for i, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n then
			local p, h = n:position(), n:bone_position("bip01_pelvis")
			log(string.format("JUMP %d %.2f %.2f %.2f pelvis %.2f", id, p.x, p.y, p.z, h.y - p.y))
		end
	end
end
log("JUMP loaded")
