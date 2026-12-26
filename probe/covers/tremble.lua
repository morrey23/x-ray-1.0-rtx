-- tremble.lua : after fight.lua and arena.lua. tremble.go() : six masters with pistols fall wounded some metres from the actor and fight on from the ground, every frame of
-- their bones is written for half a minute. tremble.js reads it
tremble = { ids = {} }
function tremble.go()
	fight.stop()
	for i = 1, 6 do
		local p, lv = arena.place(145 + i * 2.5, 104 + (i % 2) * 2)
		if p then fight.start(p.x, p.y, p.z, lv, 1, "wpn_pm", "esc_stalker_respawn_1", 950) table.insert(tremble.ids, fight.ids[#fight.ids]) end
	end
	db.actor:set_actor_position(vector():set(153, -20.9, 101))
	db.actor:set_actor_direction(0)
	wait(1500)
	for _, id in ipairs(tremble.ids) do
		local n = level.object_by_id(id)
		if n then n:set_character_community("bandit", 5, 5) n:set_relation(game_object.enemy, db.actor) n:enable_memory_object(db.actor, true) end
	end
	wait(2500)
	-- without a medicine nobody gets up again
	for _, id in ipairs(tremble.ids) do
		local n = level.object_by_id(id)
		if n and n:alive() then
			for _, s in ipairs({ "medkit", "medkit_army", "medkit_scientic", "bandage" }) do
				local o = n:object(s)
				if o then alife():release(alife():object(o:id()), true) end
			end
			n.health = 0.05 - n.health
		end
	end
	tremble.till = time_global() + 32000
	log("TREMBLE down " .. #tremble.ids)
	level.add_call(function()
		for _, id in ipairs(tremble.ids) do
			local n = level.object_by_id(id)
			if n and n:alive() and n:wounded() then
				local p, d, h, l, r, s = n:position(), n:direction(), n:bone_position("bip01_head"), n:bone_position("bip01_l_hand"), n:bone_position("bip01_r_hand"), n:bone_position("bip01_pelvis")
				log(string.format("TREMBLE %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f", time_global(), id, p.x, p.y, p.z, d.x, d.z, h.x, h.y, h.z, l.x, l.y, l.z, r.x, r.y, r.z, s.x, s.y, s.z))
			end
		end
		return time_global() > tremble.till
	end, function() log("TREMBLE end") end)
end
