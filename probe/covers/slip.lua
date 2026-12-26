-- how the feet of everybody swing against the way he goes, with what he does : for 25 seconds, the table is made by slip.js
slip = { till = time_global() + 25000 }
level.add_call(function()
	for i = 1, #fight.ids do
		local n = level.object_by_id(fight.ids[i])
		if n and n:alive() then
			local p, d, l, r = n:position(), n:direction(), n:bone_position("bip01_l_foot"), n:bone_position("bip01_r_foot")
			log(string.format("SLIP %d %d %.2f %.2f dir %.2f %.2f l %.2f %.2f r %.2f %.2f mental %d move %d body %d", time_global(), n:id(), p.x, p.z, d.x, d.z, l.x - p.x, l.z - p.z, r.x - p.x, r.z - p.z, n:mental_state(), n:movement_type(), n:body_state()))
		end
	end
	return time_global() > slip.till
end, function() log("SLIP end") end)
