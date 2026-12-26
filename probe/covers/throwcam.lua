-- throwcam.lua : after fight.lua and arena.lua. throwcam.go(seconds) : a fight of men with grenades goes on, the actor stands beside the one who takes a grenade
-- into his hand and time goes slowly till he has thrown it, for pictures of the throw
throwcam = {}
local function thrower()
	for _, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n and n:alive() then local w = n:active_item() if w and string.find(w:section(), "grenade") then return n end end
	end
end
function throwcam.go(seconds)
	local till, last, slow = time_global() + seconds * 1000, nil, false
	while time_global() < till do
		local n = thrower()
		if n and n:id() ~= last then
			local p, d = n:position(), n:direction()
			local x, z = p.x + 2.4 * d.z + 0.9 * d.x, p.z - 2.4 * d.x + 0.9 * d.z		-- to the right of him and a little before him
			db.actor:set_actor_position(vector():set(x, p.y, z))
			db.actor:set_actor_direction(math.atan2(p.x - x, p.z - z))
			last = n:id()
			get_console():execute("time_factor 0.3")
			slow = true
			log(string.format("THROWCAM %d at %d", last, time_global()))
		end
		if not n and slow then get_console():execute("time_factor 1") slow = false last = nil log("THROWCAM over at " .. time_global()) end
		if not n and math.fmod(math.floor(time_global() / 1000), 8) == 0 then arena.help() wait(1000) end
		wait(40)
	end
	get_console():execute("time_factor 1")
	log("THROWCAM the end")
end
