-- the direction of the head, the weapon and the body of every fighter and where he moves, in every frame for 14 seconds; seen : he is before the camera and near
gaze = { till = time_global() + 14000 }
local function yaw(x, z) return math.deg(math.atan2(x, z)) end
level.add_call(function()
	local c, k = device().cam_pos, device().cam_dir
	for _, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n and n:alive() and string.find(n:section(), "respawn") then
			local l, r, h = n:bone_position("eye_left"), n:bone_position("eye_right"), n:bone_position("bip01_head")
			local a, b, d, p = n:bone_position("bip01_r_hand"), n:bone_position("bip01_l_hand"), n:direction(), n:position()
			local lt, rt = n:bone_position("bip01_l_foot"), n:bone_position("bip01_r_foot")
			local t = vector():set(p.x - c.x, p.y + 1 - c.y, p.z - c.z)
			local dist = t:magnitude()
			local seen = dist < 30 and (t.x * k.x + t.y * k.y + t.z * k.z) / dist > 0.8
			log(string.format("GAZE %d %d head %.1f gun %.1f body %.1f pos %.3f %.3f %.3f seen %d feet %.3f %.3f %.3f %.3f", time_global(), id, yaw((l.x + r.x) / 2 - h.x, (l.z + r.z) / 2 - h.z), yaw(b.x - a.x, b.z - a.z), yaw(d.x, d.z), p.x, p.y, p.z, seen and 1 or 0, lt.x, lt.z, rt.x, rt.z))
		end
	end
	return time_global() > gaze.till
end, function() log("GAZE end") end)
