-- flung.lua : flung.go(seconds) : how fast and how far a body goes in the two seconds after a death, for every man of the level. LUA FLUNG id : metres, the highest speed, when
flung = {}
function flung.go(seconds)
	local till, men, listed, dead = time_global() + seconds * 1000, {}, 0, {}
	while time_global() < till do
		local now = time_global()
		if now > listed + 4000 then
			listed = now
			for i = 1, 65534 do local o = level.object_by_id(i) if o and o:clsid() == clsid.script_stalker and o:alive() then men[i] = true end end
		end
		for id in pairs(men) do
			local n = level.object_by_id(id)
			if not n then men[id] = nil
			elseif not n:alive() then
				local b = n:bone_position("bip01_spine")
				local d = dead[id]
				if not d then dead[id] = { t = now, from = vector():set(b), last = vector():set(b), lt = now, top = 0, at = 0, up = 0 }
				elseif now > d.lt then
					local v = b:distance_to(d.last) * 1000 / (now - d.lt)
					if v > d.top then d.top, d.at = v, now - d.t end
					if b.y - d.from.y > d.up then d.up = b.y - d.from.y end
					d.last, d.lt = vector():set(b), now
					if now > d.t + 2000 then
						log(string.format("FLUNG %d : %.1f m, top speed %.1f m/s at %d ms, %.1f m up", id, b:distance_to(d.from), d.top, d.at, d.up))
						men[id] = nil
					end
				end
			end
		end
		wait(30)
	end
	log("FLUNG the end")
end
