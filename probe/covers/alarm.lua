-- alarm.lua : how soon all the men of a camp know of the actor when one of them has seen him. After fight.lua and military.lua : alarm.go("bandit")
alarm = { men = {}, from = 0 }
function alarm.go(community)
	local center = military.crowd(community, 40)
	if not center then log("ALARM nobody of " .. community) return end
	alarm.men = {}
	-- before the face of one of them, where nothing is in the way : the farthest place of those up to nine metres
	local best, place, far
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and IsStalker(n) and n:alive() and n:id() ~= db.actor:id() and n:character_community() == community and n:position():distance_to(center) < 45 then
			alarm.men[n:id()] = { busy = n:best_enemy() ~= nil }
			local d = vector():set(n:direction().x, 0, n:direction().z):normalize()
			local lv = level.vertex_in_direction(n:level_vertex_id(), d, 9)
			local q = level.vertex_position(lv)
			local r = q:distance_to(n:position())
			if r < 9.5 and (not far or r > far) then best, place, far = n, vector():set(q), r end
		end
	end
	if not best or far < 3 then log("ALARM nobody of " .. community .. " has room before him") return end
	db.actor:set_actor_position(vector():set(place.x, place.y + 0.1, place.z))
	log(string.format("ALARM the actor stands %.1f m before %d of %s", far, best:id(), community))
	for id, _ in pairs(alarm.men) do level.object_by_id(id):set_relation(game_object.enemy, db.actor) end
	alarm.from = time_global()
	level.add_call(function()
		local t = time_global() - alarm.from
		for id, m in pairs(alarm.men) do
			local n = level.object_by_id(id)
			if n and n:alive() and not m.knows then
				local e = n:best_enemy()
				if e and e:id() == db.actor:id() then m.knows, m.sees, m.dist = t, n:see(db.actor), n:position():distance_to(db.actor:position()) end
			end
		end
		return t > 12000
	end, function()
		local all, knew, text = 0, {}, ""
		for id, m in pairs(alarm.men) do all = all + 1 if m.knows then table.insert(knew, m.knows) text = text .. string.format(" %d(%.0fm%s)", m.knows, m.dist, m.sees and " sees" or "") end end
		table.sort(knew)
		log(string.format("ALARM %s : %d men, %d know in 12 s, the first after %s ms, the half after %s ms, the last after %s ms :%s", community, all, #knew, tostring(knew[1]), tostring(knew[math.ceil(#knew / 2)]), tostring(knew[#knew]), text))
	end)
end
