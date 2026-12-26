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
