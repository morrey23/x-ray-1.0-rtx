-- how far the weapon is from the right hand of its owner in every frame for 14 seconds, and where it is against the way he goes
hold = { till = time_global() + 14000 }
level.add_call(function()
	for _, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		local w = n and n:alive() and string.find(n:section(), "respawn") and n:active_item()
		if w then
			local h, p, o = n:bone_position("bip01_r_hand"), w:position(), n:position()
			log(string.format("HOLD %d %d %s off %.3f %.3f %.3f pos %.3f %.3f %.3f", time_global(), id, w:section(), p.x - h.x, p.y - h.y, p.z - h.z, o.x, o.y, o.z))
		end
	end
	return time_global() > hold.till
end, function() log("HOLD end") end)
