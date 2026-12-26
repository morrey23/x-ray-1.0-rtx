-- alarm.lua : how soon all the men of a camp know of the actor when one of them has seen him. After fight.lua and military.lua : alarm.go("bandit")
alarm = { men = {}, from = 0 }
function alarm.go(community)
	local center = military.crowd(community, 40)
	if not center then log("ALARM nobody of " .. community) return end
	local best, bd
	alarm.men = {}
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and IsStalker(n) and n:alive() and n:id() ~= db.actor:id() and n:character_community() == community and n:position():distance_to(center) < 45 then
			alarm.men[n:id()] = { busy = n:best_enemy() ~= nil }
			local d = n:position():distance_to(center)
			if not bd or d < bd then best, bd = n, d end
		end
	end
	if not best then log("ALARM nobody near") return end
	local p, d = best:position(), best:direction()
	for _, r in ipairs({ 9, 7, 5, 3 }) do
		local q = vector():set(p.x + d.x * r, p.y, p.z + d.z * r)
		local lv = level.vertex_id(q)
		if lv and lv < 4294967295 and math.abs(level.vertex_position(lv).y - p.y) < 1.5 then
			q = level.vertex_position(lv)
			db.actor:set_actor_position(vector():set(q.x, q.y + 0.1, q.z)) db.actor:set_actor_direction(math.atan2(d.x, -d.z))
			break
		end
	end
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
