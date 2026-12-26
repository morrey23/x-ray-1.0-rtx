-- blast.lua : a barrel in the middle of the arena is set on fire and goes off before the actor, for pictures. After fight.lua, arena.lua and objects.lua : blast.go()
blast = {}
function blast.go()
	arena.watch()		-- from the top of the container, on the floor the crates are in the way
	objects.item("explosive_barrel", 150, 102)
	wait(700)
	for i = 1, 65534 do
		local o = level.object_by_id(i)
		if o and o:section() == "explosive_barrel" and o:position():distance_to(db.actor:position()) < 20 then
			local h = hit()
			h.draftsman, h.type, h.power, h.impulse, h.direction = db.actor, hit.fire_wound, 50, 1, vector():set(0, 0, 1)
			o:hit(h)
			log("BLAST burns " .. i)
		end
	end
end
-- blast.round() : for the one who watches : a barrel and a grenade by turns, each before the actor
function blast.round()
	arena.watch()
	blast.n = (blast.n or 0) + 1
	local grenade = blast.n % 2 == 0
	local x, z = grenade and 153 or 149, grenade and 103 or 101
	local id = objects.item(grenade and "grenade_f1" or "explosive_barrel", x, z)
	for i = 1, 40 do if level.object_by_id(id) then break end wait(50) end
	local o = level.object_by_id(id)
	if not o then return end
	if grenade then wait(1200) o:explode(0)
	else
		local h = hit()
		h.draftsman, h.type, h.power, h.impulse, h.direction = db.actor, hit.fire_wound, 50, 1, vector():set(0, 0, 1)
		o:hit(h)
	end
	log(string.format("BLAST round %d, %s %d at %d", blast.n, grenade and "grenade" or "barrel", id, time_global()))
end
