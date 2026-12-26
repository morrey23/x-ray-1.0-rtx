-- barrel_kick.lua : two masters with explosive barrels at their feet, and enemies ten metres off : do they kick them there and fire at them. After fight.lua, arena.lua and objects.lua : barrel.round() every 14 seconds
barrel = { a = {}, b = {}, rounds = 0 }
function barrel.round()
	for _, team in ipairs({ barrel.a, barrel.b }) do for _, id in ipairs(team) do local o = alife():object(id) if o then alife():release(o, true) end end end
	-- the barrels of the last round would lie in the way
	for i = 1, 65534 do local o = level.object_by_id(i) if o and o:section() == "explosive_barrel" and o:position():distance_to(db.actor:position()) < 40 then alife():release(alife():object(i), true) end end
	barrel.a, barrel.b, barrel.rounds = {}, {}, barrel.rounds + 1
	arena.join(barrel.a, "stalker", 11, "esc_soldier_respawn_1", 150, 4, 100, 4, 2, 900)
	arena.join(barrel.b, "stalker", 12, "esc_stalker_respawn_1", 150, 4, 110, 4, 2, 100)
	arena.look_away(barrel.a) arena.look_away(barrel.b)
	-- of one faction, that is no enemy of the actor, but not of one mind
	for _, i in ipairs(barrel.a) do for _, k in ipairs(barrel.b) do
		local n, m = level.object_by_id(i), level.object_by_id(k)
		if n and m then n:set_relation(game_object.enemy, m) m:set_relation(game_object.enemy, n) end
	end end
	for _, id in ipairs(barrel.a) do local n = level.object_by_id(id) if n then local p = n:position() objects.item("explosive_barrel", p.x, p.z + 1.3) end end
	arena.wake(barrel.a, barrel.b)
	log("BARREL round " .. barrel.rounds)
end
