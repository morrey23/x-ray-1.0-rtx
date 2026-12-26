-- loot.lua : three men have killed two enemies who lie some metres from them, and the fight is over : who searches the bodies. After fight.lua and arena.lua
loot = { winners = {}, losers = {} }
arena.join(loot.winners, "arena_enemy", 1, "esc_soldier_respawn_1", 150, 3, 100, 3, 3, 300)
arena.join(loot.losers, "stalker", 2, "esc_stalker_respawn_1", 152, 3, 108, 3, 2, 50)
arena.look_away(loot.winners) arena.look_away(loot.losers)
loot.time = time_global() + 5000
level.add_call(function() return time_global() > loot.time end, function()
	local w = level.object_by_id(loot.winners[1])
	for _, id in ipairs(loot.losers) do local n = level.object_by_id(id) if n and n:alive() then n:kill(w) end end
	log("LOOT the fight is over")
end)
