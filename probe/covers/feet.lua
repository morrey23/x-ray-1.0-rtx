-- the height of the feet, the pelvis and the head over the floor in every frame while a man does not simply stand, for 9 seconds
feet = { till = time_global() + 9000 }
level.add_call(function()
	for _, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n and n:alive() and n:character_rank() > 400 then
			local p, l, r, b, h = n:position(), n:bone_position("bip01_l_foot"), n:bone_position("bip01_r_foot"), n:bone_position("bip01_pelvis"), n:bone_position("bip01_head")
			local f = level.vertex_position(n:level_vertex_id()).y
			log(string.format("FEET %d %d %.2f %.2f pos %.2f l %.2f r %.2f pelvis %.2f head %.2f", time_global(), n:character_rank(), p.x, p.z, p.y - f, l.y - f, r.y - f, b.y - f, h.y - f))
		end
	end
	return time_global() > feet.till
end, function() log("FEET end") end)
