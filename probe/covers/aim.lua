-- where the weapon of every fighter looks in every frame for 20 seconds : by two joints of the finger that lies on the grip, as the engine puts it. For aim_steps.js
aim = { till = time_global() + 20000 }
level.add_call(function()
	for _, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n and n:alive() and string.find(n:section(), "respawn") and n:active_item() then
			local a, b, p, d = n:bone_position("bip01_r_finger1"), n:bone_position("bip01_r_finger11"), n:position(), n:direction()
			local x, y, z = b.x - a.x, b.y - a.y, b.z - a.z
			local yaw, pitch = math.deg(math.atan2(x, z)), math.deg(math.atan2(y, math.sqrt(x * x + z * z)))
			local e = n:best_enemy()
			local sees = e and n:see(e) and 1 or 0
			local far = e and e:position():distance_to(p) or 0
			log(string.format("AIM %d %d gun %.2f %.2f body %.1f pos %.3f %.3f %.3f sees %d far %.1f", time_global(), id, yaw, pitch, math.deg(math.atan2(d.x, d.z)), p.x, p.y, p.z, sees, far))
		end
	end
	return time_global() > aim.till
end, function() log("AIM end") end)
