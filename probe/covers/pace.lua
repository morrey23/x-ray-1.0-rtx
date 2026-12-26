-- once in a second : everybody near the actor who has an enemy, how far he has gone since then and how. The table is made by pace.js
pace = { next = 0, find = 0, ids = {}, last = {} }
level.add_call(function()
	local t = time_global()
	if t < pace.next then return false end
	pace.next = t + 1000
	if t >= pace.find then
		pace.find, pace.ids = t + 10000, {}
		for i = 1, 65534 do
			local n = level.object_by_id(i)
			if n and n:clsid() == clsid.script_stalker and n:alive() and n:position():distance_to(db.actor:position()) < 120 then table.insert(pace.ids, i) end
		end
	end
	for _, id in ipairs(pace.ids) do
		local n = level.object_by_id(id)
		if n and n:alive() then
			local p, l = n:position(), pace.last[id]
			local e = n:best_enemy()
			if l and e then
				log(string.format("PACE %d %d %s rank %d gone %.1f move %d body %d enemy %.0f sees %d health %.2f", t, id, n:character_community(), n:character_rank(), l:distance_to(p), n:movement_type(), n:body_state(), p:distance_to(e:position()), n:see(e) and 1 or 0, n.health))
			end
			pace.last[id] = vector():set(p)
		end
	end
	return false
end, function() end)
