-- walk.lua : who of those that do not fight stops and starts again while he walks : every frame for a minute. A stop is shorter than 0.7 s, before and after it he goes. After it a line for each, the worst first
walk = { men = {}, from = time_global(), till = time_global() + 55000 }
level.add_call(function()
	local t = time_global()
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and IsStalker(n) and n:alive() and i ~= db.actor:id() and not n:best_enemy() then
			local p, m = n:position(), walk.men[i]
			if not m then m = { goes = 0, stops = 0, time = 0, still = 0, kinds = {} } walk.men[i] = m end
			if m.t and t > m.t then
				local dt = (t - m.t) / 1000
				local v = vector():set(p.x - m.p.x, 0, p.z - m.p.z):magnitude() / dt
				if v > 0.4 then
					m.goes = m.goes + dt
					if m.still > 0.06 and m.still < 0.7 and m.went then
						m.stops, m.time = m.stops + 1, m.time + m.still
						local s = db.storage[i]
						local k = tostring(s and s.active_scheme) .. "/" .. tostring(s and s.active_section)
						m.kinds[k] = (m.kinds[k] or 0) + 1
					end
					m.still, m.went = 0, true
				elseif v < 0.1 then
					m.still = m.still + dt
					if m.still > 0.7 then m.went = false end
				end
			end
			m.p, m.t = vector():set(p), t
		end
	end
	return t > walk.till
end, function()
	local list, goes, stops = {}, 0, 0
	for id, m in pairs(walk.men) do goes, stops = goes + m.goes, stops + m.stops if m.stops > 0 then table.insert(list, { id, m }) end end
	table.sort(list, function(a, b) return a[2].stops / math.max(a[2].goes, 3) > b[2].stops / math.max(b[2].goes, 3) end)
	log(string.format("WALK %s : men walked for %.0f s, %d stops, that is %.1f a minute of walking", level.name(), goes, stops, stops * 60 / math.max(goes, 1)))
	for k = 1, math.min(#list, 16) do
		local id, m, text = list[k][1], list[k][2], ""
		for kind, c in pairs(m.kinds) do text = text .. " " .. c .. " " .. kind end
		local n = level.object_by_id(id)
		log(string.format("WALK %d %s : %.0f s of walking, %d stops of %.0f ms :%s", id, n and n:name() or "-", m.goes, m.stops, m.time * 1000 / m.stops, text))
	end
end)
