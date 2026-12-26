-- drag.lua : a man falls in the open, his comrades are behind him and enemies hold the place under fire, on the arena of the Bar, after fight.lua and arena.lua. The actor watches from a container.
-- drag.start(rank, rank2) : the comrades and the enemies; drag.fall() : the first of the comrades falls; drag.where() : a line for each of them, call it once a second
-- Other places, before start : drag.man, drag.fellows, drag.enemies = { x, z }. drag.safe = false : the comrades can be hit, the one who drags lets go then. The log : PROBE_DRAG, PROBE_HELP
drag = drag or {}
drag.man = drag.man or { 150, 103 }
drag.fellows = drag.fellows or { { 157, 111 }, { 161, 114 } }
drag.enemies = drag.enemies or { { 142, 90 }, { 147, 88 } }
if drag.safe == nil then drag.safe = true end
local function safe(ids, value) for _, id in ipairs(ids) do local n = level.object_by_id(id) if n then n:invulnerable(value) end end end
function drag.start(rank, rank2)
	fight.stop()
	arena.watch()
	drag.own, drag.foes = {}, {}
	arena.join(drag.own, "stalker", 2, "esc_stalker_respawn_1", drag.man[1], 0, drag.man[2], 0, 1, rank or 600, "wpn_ak74")
	for _, at in ipairs(drag.fellows) do arena.join(drag.own, "stalker", 2, "esc_stalker_respawn_1", at[1], 0, at[2], 0, 1, rank or 600, "wpn_ak74") end
	for _, at in ipairs(drag.enemies) do arena.join(drag.foes, "arena_enemy", 1, "esc_soldier_respawn_1", at[1], 0, at[2], 0, 1, rank2 or 300, "wpn_ak74") end
	arena.look_away(drag.own) arena.look_away(drag.foes)
	safe(drag.own, true) safe(drag.foes, true)
	arena.wake(drag.own, drag.foes)
	log(string.format("DRAG %d comrades, %d enemies", #drag.own, #drag.foes))
end
-- the scheme of the wounded puts him down when his health is low
function drag.fall()
	local n = level.object_by_id(drag.own[1])
	if not n then log("DRAG nobody to fall") return end
	n.health = 0.12 - n.health
	safe(drag.own, drag.safe) n:invulnerable(true)
	log(string.format("DRAG %d falls at %.1f %.1f, health %.2f", n:id(), n:position().x, n:position().z, n.health))
end
function drag.where()
	arena.wake(drag.own, drag.foes)
	for i, id in ipairs(drag.own) do
		local n = level.object_by_id(id)
		if n then
			local p, h, w = n:position(), n:bone_position("bip01_head"), n:active_item()
			log(string.format("DRAG %d %s pos %.2f %.2f %.2f head %.2f wounded %s fights on %s health %.2f gun %s enemy %s", id, i == 1 and "man" or "comrade", p.x, p.y, p.z, h.y - p.y,
				tostring(n:wounded()), tostring(n:fights_on()), n.health, w and w:section() or "-", n:best_enemy() and n:best_enemy():name() or "-"))
		end
	end
end
log("DRAG loaded")
