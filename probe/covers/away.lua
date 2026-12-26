-- and how often two comrades stand closer than a metre to each other, both standing or going. away.lua : who of the people looks away from the enemy that a comrade near him sees. Four times a second; one line when he has looked away for a second, one when it is over
away = { men = {}, next = 0, all = 0, bad = 0, blind = 0, near = 0, fighters = 0 }
local function yaw(v) return math.deg(math.atan2(v.x, v.z)) end
local function diff(a, b) local d = math.abs(a - b) % 360; return d > 180 and 360 - d or d end
level.add_call(function()
	local t = time_global()
	if t < away.next then return false end
	away.next = t + 250
	local men = {}
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and IsStalker(n) and n:alive() and n:id() ~= db.actor:id() then table.insert(men, n) end
	end
	for _, n in ipairs(men) do
		local p, id, enemy, mate = n:position(), n:id(), nil, nil
		for _, m in ipairs(men) do
			if m:id() > id and n:best_enemy() and m:best_enemy() and m:character_community() == n:character_community() and m:position():distance_to(p) < 1 then away.near = away.near + 1 end
			if m:id() ~= id and not enemy and m:character_community() == n:character_community() and m:position():distance_to(p) < 10 then
				local e = m:best_enemy()
				if e and e:alive() and m:see(e) then enemy, mate = e, m end
			end
		end
		if n:best_enemy() then away.fighters = away.fighters + 1 end
		if enemy and not n:best_enemy() then away.blind = away.blind + 1 end
		local a = away.men[id]
		if enemy then
			away.all = away.all + 1
			local e = enemy:position()
			local angle = diff(yaw(n:direction()), yaw(vector():set(e.x - p.x, 0, e.z - p.z)))
			if angle > 70 then
				away.bad = away.bad + 1
				if not a then a = { from = t }; away.men[id] = a end
				a.last = t
				if not a.told and t - a.from > 1000 then
					a.told = true
					local own, s = n:best_enemy(), n:sight_params()
					log(string.format("AWAY %d %d %s rank %d looks %.0f off for %d ms, sight %s, enemy %s of the comrade %d m off, his own %s, comrade %d %.1f m off, body %d move %d", t, id, n:character_community(), n:character_rank(), angle, t - a.from,
						tostring(s and s.m_sight_type), tostring(enemy:id()), e:distance_to(p), tostring(own and own:id()), mate:id(), mate:position():distance_to(p), n:body_state(), n:movement_type()))
				end
			elseif a then
				if a.told then log(string.format("AWAY %d %d turns back after %d ms", t, id, t - a.from)) end
				away.men[id] = nil
			end
		elseif a and t - a.last > 2000 then away.men[id] = nil end
	end
	if t > (away.sum or 0) + 10000 then away.sum = t; log(string.format("AWAY %d sum %d of %d, knows of no enemy %d, pairs closer than a metre %d of %d", t, away.bad, away.all, away.blind, away.near, away.fighters)) end
	return false
end, function() end)
