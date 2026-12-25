-- arena.lua : two teams on the arena of the Bar, after fight.lua. arena.start(count, rank, rank2, gun, gun2), the actor watches from above
arena = arena or {}
local function place(x, z)
	for r = 0, 6 do for k = 0, 7 do
		local p = vector():set(x + r * math.sin(k * 0.785), -21, z + r * math.cos(k * 0.785))
		local lv = level.vertex_id(p)
		if lv and lv < 4294967295 and math.abs(level.vertex_position(lv).y + 21) < 1 then return level.vertex_position(lv), lv end
	end end
end
-- the actor stands on the top of a container in the middle
function arena.watch() db.actor:set_actor_position(vector():set(152, -17.2, 112)) db.actor:set_actor_direction(math.atan2(-2, -10)) end
function arena.start(count, rank, rank2, gun, gun2)
	fight.stop()
	-- everybody has a place of his own, a few metres from the others
	for i = 1, count do
		local p, lv = place(142 + 4 * ((i - 1) % 4), 90 + 4 * math.floor((i - 1) / 4))
		if p then fight.start(p.x, p.y, p.z, lv, 1, gun, "esc_soldier_respawn_1", rank) end
		local q, lw = place(163 - 4 * ((i - 1) % 4), 122 - 4 * math.floor((i - 1) / 4))
		if q then fight.start(q.x, q.y, q.z, lw, 1, gun2, "esc_stalker_respawn_1", rank2) end
	end
	for _, id in ipairs(fight.ids) do local n = level.object_by_id(id) if n then n:invulnerable(true) n:set_relation(game_object.friend, db.actor) end end
end
log("ARENA loaded")
