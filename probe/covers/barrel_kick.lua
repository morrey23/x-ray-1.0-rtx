-- barrel_kick.lua : two masters with explosive barrels at their feet, and enemies ten metres off : do they kick them there and fire at them. After fight.lua, arena.lua and objects.lua; a new round every 14 seconds
barrel = { a = {}, b = {}, rounds = 0, next = 0 }
function barrel.round()
	for _, id in ipairs(barrel.a) do local o = alife():object(id) if o then alife():release(o, true) end end
	for _, id in ipairs(barrel.b) do local o = alife():object(id) if o then alife():release(o, true) end end
	barrel.a, barrel.b, barrel.rounds = {}, {}, barrel.rounds + 1
	arena.join(barrel.a, "arena_enemy", 1, "esc_soldier_respawn_1", 150, 4, 100, 4, 2, 900)
	arena.join(barrel.b, "stalker", 2, "esc_stalker_respawn_1", 150, 4, 110, 4, 2, 100)
	arena.look_away(barrel.a) arena.look_away(barrel.b)
	for _, id in ipairs(barrel.a) do local n = level.object_by_id(id) if n then local p = n:position() objects.item("explosive_barrel", p.x, p.z + 1.3) end end
	arena.wake(barrel.a, barrel.b)
	log("BARREL round " .. barrel.rounds)
end
level.add_call(function()
	if time_global() > barrel.next then barrel.next = time_global() + 14000 barrel.round() end
	return barrel.rounds > 5
end, function() end)
