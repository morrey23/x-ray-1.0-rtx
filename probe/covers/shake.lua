-- the wounded who lie, every frame for 3 seconds
shake = { till = time_global() + 3000 }
level.add_call(function()
	for _, i in ipairs(pace.ids) do
		local n = level.object_by_id(i)
		if n and n:alive() and n:wounded() then
			local p, d, h, l, r, s, f = n:position(), n:direction(), n:bone_position("bip01_head"), n:bone_position("bip01_l_hand"), n:bone_position("bip01_r_hand"), n:bone_position("bip01_pelvis"), n:bone_position("bip01_l_foot")
			log(string.format("SHAKE %d %d p %.3f %.3f %.3f d %.3f %.3f h %.3f %.3f %.3f l %.3f %.3f %.3f r %.3f %.3f %.3f s %.3f %.3f %.3f f %.3f %.3f %.3f", time_global(), i, p.x, p.y, p.z, d.x, d.z, h.x, h.y, h.z, l.x, l.y, l.z, r.x, r.y, r.z, s.x, s.y, s.z, f.x, f.y, f.z))
		end
	end
	return time_global() > shake.till
end, function() log("SHAKE end") end)
