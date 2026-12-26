-- escape.lua : after fight.lua, and after arena.lua if the men should have an enemy. escape.drop(time) lets a grenade fall among those of fight.lua who are nearest to
-- each other, it goes off in so many milliseconds; escape.calm(count, rank, apart) puts men without an enemy on the arena first, apart : each for himself, so nobody
-- cries to them, it is good for novices, each of them is foolish in his own way; escape.ranks() a novice, an experienced man and
-- a master, ranks 50, 500 and 950, each for himself; escape.ranks(true) makes them one squad, then the cry of the experienced brings the novice to himself.
-- What they do is in the lines PROBE_ESCAPE, PROBE_JUMP and PROBE_FRIGHT
escape = escape or {}
local function stand(i, rank, squad)
	local p = vector():set(150 + 1.5 * (i % 2), -21, 104 + 1.5 * math.floor(i / 2))
	fight.start(p.x, p.y, p.z, level.vertex_id(p), 1, nil, "esc_stalker_respawn_1", rank)
	local n = level.object_by_id(fight.ids[#fight.ids])
	if not n then return end
	n:set_character_community("stalker", squad, squad)
	n:set_relation(game_object.friend, db.actor)
	n:add_restrictions("bar_restrictor,bar_arena_restrictor", "")
end
function escape.calm(count, rank, apart)
	fight.stop()
	for i = 1, count or 4 do stand(i, rank or 450, apart and 1 + i or 2) end
end
function escape.ranks(one_squad)
	fight.stop()
	for i, rank in ipairs({ 50, 500, 950 }) do stand(i, rank, one_squad and 2 or 1 + i) log(string.format("ESCAPE %d has rank %d", fight.ids[#fight.ids], rank)) end
end
function escape.drop(time, section)
	local men, best, near = {}, nil, 0
	for _, id in ipairs(fight.ids) do local n = level.object_by_id(id) if n and n:alive() then table.insert(men, n) end end
	for _, n in ipairs(men) do
		local c = 0
		for _, o in ipairs(men) do if o:position():distance_to(n:position()) < 8 then c = c + 1 end end
		if c > near then best, near = n, c end
	end
	if not best then log("ESCAPE nobody is alive") return end
	local p, d = best:position(), best:direction()
	local s = alife():create(section or "grenade_f1", vector():set(p.x + 2 * d.x, p.y + 1, p.z + 2 * d.z), best:level_vertex_id(), best:game_vertex_id())
	for i = 1, 40 do if level.object_by_id(s.id) then break end wait(50) end
	local g = level.object_by_id(s.id)
	if g then g:explode(time or 3500) log(string.format("ESCAPE grenade %d before %d, %d men are near it", s.id, best:id(), near)) end
end
log("ESCAPE loaded")
