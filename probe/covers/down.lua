-- three of the crowd who are 8 to 30 metres from the actor are knocked down : does anybody help them, and how do they lie. After pace.lua
local count = 0
for _, i in ipairs(pace.ids) do
	local n = level.object_by_id(i)
	local d = n and n:alive() and not n:wounded() and n:position():distance_to(db.actor:position()) or 0
	if d > 8 and d < 30 and count < 3 then
		count = count + 1
		log(string.format("DOWN %d %s rank %d, %.1f m from the actor, health %.2f", i, n:character_community(), n:character_rank(), d, n.health))
		n.health = 0.05 - n.health
	end
end
log("DOWN " .. count)
