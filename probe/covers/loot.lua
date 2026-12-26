-- loot.lua : three men have killed two enemies who lie some metres from them, and the fight is over : who searches the bodies. After fight.lua and arena.lua : loot.go(), five seconds later loot.over()
loot = {}
function loot.go()
	loot.winners, loot.losers = {}, {}
	arena.join(loot.winners, "arena_enemy", 1, "esc_soldier_respawn_1", 150, 3, 100, 3, 3, 300)
	arena.join(loot.losers, "stalker", 2, "esc_stalker_respawn_1", 152, 3, 108, 3, 2, 50)
	-- something that the winners have not
	for _, id in ipairs(loot.losers) do local n = level.object_by_id(id) if n then alife():create("medkit", n:position(), n:level_vertex_id(), n:game_vertex_id(), id) end end
	arena.look_away(loot.winners) arena.look_away(loot.losers)
	arena.wake(loot.winners, loot.losers)
end
function loot.over()
	local w
	for _, id in ipairs(loot.winners) do local n = level.object_by_id(id) if n and n:alive() then w = w or n end end
	for _, id in ipairs(loot.losers) do local n = level.object_by_id(id) if n and n:alive() and w then n:kill(w) end end
	log("LOOT the fight is over")
end
