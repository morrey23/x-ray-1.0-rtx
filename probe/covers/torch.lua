-- torch.lua : after fight.lua and arena.lua. torch.go() : a novice, a man of the middle rank and a master stand with their backs to the actor, who has his torch on, 12 metres behind them
torch = { ids = {} }
function torch.go()
	fight.stop()
	local ranks = { 100, 450, 950 }
	for i = 1, 3 do
		local p, lv = arena.place(149 + i * 1.8, 100)
		if p then fight.start(p.x, p.y, p.z, lv, 1, "wpn_ak74", "esc_stalker_respawn_1", ranks[i]) table.insert(torch.ids, fight.ids[#fight.ids]) end
	end
	db.actor:set_actor_position(vector():set(152.5, -20.9, 112))
	db.actor:set_actor_direction(math.pi)
	wait(1500)
	for _, id in ipairs(torch.ids) do
		local n = level.object_by_id(id)
		if n then
			n:set_character_community("bandit", 5, 5)
			n:set_relation(game_object.enemy, db.actor)
			n:script(true, "torch")
			local act = entity_action()
			act:set_action(move(move.standing, move.stand, move.line, n:position()))
			act:set_action(look(look.direction, vector():set(0, 0, -1)))
			act:set_action(cond(cond.time_end, 3000))
			n:command(act, true)
		end
	end
	wait(3500)
	for _, id in ipairs(torch.ids) do local n = level.object_by_id(id) if n then n:script(false, "torch") end end
	if not db.actor:object("device_torch") then alife():create("device_torch", db.actor:position(), db.actor:level_vertex_id(), db.actor:game_vertex_id(), db.actor:id()) wait(500) end
	local o = db.actor:object("device_torch")
	local t = o and o:get_torch()
	if t then t:enable(true) end
	log(string.format("TORCH is on %s at %d", tostring(t and t:on()), time_global()))
	local seen, till = {}, time_global() + 12000
	while time_global() < till do
		for _, id in ipairs(torch.ids) do
			local n = level.object_by_id(id)
			if n and not seen[id] then
				local e = n:best_enemy()
				if e and e:id() == db.actor:id() then seen[id] = true log(string.format("TORCH %d rank %d knows of the actor at %d, sees him %s", id, n:character_rank(), time_global(), tostring(n:see(db.actor)))) end
			end
		end
		wait(50)
	end
	log("TORCH the end")
end
