-- abduct.lua : a bloodsucker carries off a man who stands apart from two others, on the arena of the Bar, after fight.lua and arena.lua. The actor watches from a container.
-- abduct.start() puts them there, the beast waits unseen until it is thirsty (45 s), abduct.go() lets it loose, abduct.where() a line for each, abduct.hurt(0.3) a hit : it lets the man go.
-- The log : PROBE_ABDUCT. Other places : abduct.man, abduct.fellows, abduct.beast = { x, z }, abduct.section, abduct.gun, before start. The man must be nearer to the beast than the actor.
-- abduct.start(100) : novices, they back away from the beast or run and are seized on the way (afraid 1 in the log); abduct.start() : rank 450. The game is started with KEEP=1, the config of the hand is read later.
abduct = abduct or {}
abduct.man, abduct.beast = abduct.man or { 149, 101 }, abduct.beast or { 147, 92 }
abduct.fellows = abduct.fellows or { { 162, 100 }, { 164, 97 } }
local thirst = 45000
local function person(at, rank)
	local p, lv = arena.place(at[1], at[2])
	if not p then log(string.format("ABDUCT no place at %.0f %.0f", at[1], at[2])) return end
	fight.start(p.x, p.y, p.z, lv, 1, abduct.gun, "esc_stalker_respawn_1", rank or 450)
	local n = level.object_by_id(fight.ids[#fight.ids])
	if n then n:set_character_community("stalker", 2, 2) n:set_relation(game_object.friend, db.actor) n:add_restrictions("bar_restrictor,bar_arena_restrictor", "") end
	return n and n:id()
end
function abduct.start(rank)
	fight.stop()
	arena.watch()
	abduct.victim = person(abduct.man, rank)
	for _, at in ipairs(abduct.fellows) do person(at, rank) end
	local p, lv = arena.place(abduct.beast[1], abduct.beast[2])
	if not p or not abduct.victim then log("ABDUCT no place for the beast or no man") return end
	local id = alife():create(abduct.section or "bloodsucker_normal", p, lv, db.actor:game_vertex_id()).id
	table.insert(fight.ids, id)		-- fight.stop() takes it away too
	for i = 1, 100 do if level.object_by_id(id) then break end wait(50) end
	local b = level.object_by_id(id)
	if not b then log("ABDUCT the beast has not come") return end
	b:add_restrictions("bar_restrictor,bar_arena_restrictor", "")
	b:script(true, "abduct")
	b:set_invisible(true)
	action(b, look(look.point, level.object_by_id(abduct.victim):position()), cond(cond.look_end))
	abduct.id, abduct.time = id, time_global()
	log(string.format("ABDUCT beast %d, man %d at %.1f m, abduct.go() in %d s", id, abduct.victim, b:position():distance_to(level.object_by_id(abduct.victim):position()), thirst/1000))
end
function abduct.go()
	local b, left = level.object_by_id(abduct.id), abduct.time + thirst - time_global()
	if left > 0 then log(string.format("ABDUCT it is not thirsty yet, %.0f s", left/1000)) return end
	b:set_invisible(false)
	b:script(false, "abduct")
	log("ABDUCT it is loose")
end
function abduct.hurt(power)
	local b, h = level.object_by_id(abduct.id), hit()
	h.draftsman, h.type, h.power, h.impulse, h.direction = db.actor, hit.wound, power or 0.3, 1, vector():set(0, 0, 1)
	h:bone("bip01_spine") b:hit(h)
	log(string.format("ABDUCT hurt, health %.2f", b.health))
end
function abduct.where()
	local b = level.object_by_id(abduct.id)
	for i, id in ipairs(fight.ids) do
		local n = level.object_by_id(id)
		if n then
			local p, h = n:position(), n:bone_position("bip01_head")
			log(string.format("ABDUCT %d %s alive %s health %.2f pos %.1f %.1f %.1f head %.2f, to the beast %.1f, enemy %s", id, n:section(), tostring(n:alive()), n.health, p.x, p.y, p.z, h.y - p.y, b and b:position():distance_to(p) or -1, n:best_enemy() and n:best_enemy():name() or "-"))
		end
	end
end
log("ABDUCT loaded")
