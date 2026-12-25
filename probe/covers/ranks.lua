-- ranks.lua : what the rank changes, after fight.lua. rank_check.people() : who has which rank, rank_check.watch() : how fast the fighters are, call it often
rank_check = {last = {}}
function rank_check.people()
	for i = 1, 65534 do
		local o = level.object_by_id(i)
		if o and o:clsid() == clsid.script_stalker and o:alive() then log(string.format("RANK %s %d %s", o:name(), o:character_rank(), o:character_community())) end
	end
end
function rank_check.watch()
	for i, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n then
			local p, t, l = vector():set(n:position()), time_global(), rank_check.last[i]
			if l and t - l.t > 150 then log(string.format("SPEED %d %.2f", n:character_rank(), p:distance_to(l.p) * 1000 / (t - l.t))) end
			if not l or t - l.t > 150 then rank_check.last[i] = {p = p, t = t} end
		end
	end
end
