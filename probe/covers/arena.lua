-- arena.lua : two teams on the arena of the Bar, after fight.lua. arena.start(count, rank, rank2, gun, gun2), the actor watches from above
-- arena.medkits = true before it : everybody has a medkit and a bandage, by the profiles only one of ten carries a medkit
arena = arena or {}
-- nobody is put on the head of another
local function free(p)
	for i = 1, 65534 do local o = level.object_by_id(i) if o and o:clsid() == clsid.script_stalker and o:alive() and o:position():distance_to(p) < 1.5 then return false end end
	return true
end
local function place(x, z, y)
	y = y or -21
	for r = 0, 6 do for k = 0, 7 do
		local p = vector():set(x + r * math.sin(k * 0.785), y, z + r * math.cos(k * 0.785))
		local lv = level.vertex_id(p)
		if lv and lv < 4294967295 and math.abs(level.vertex_position(lv).y - y) < 1 and free(level.vertex_position(lv)) then return level.vertex_position(lv), lv end
	end end
end
arena.place = place		-- the nearest free point of the ai map, or nothing. The floor of the arena is at -21
-- the actor stands on the top of a container in the middle
-- arena.spectator = true : the fighters take no notice of the actor, he only looks; without it they fight him too
local function no_actor(npc, enemy) return enemy:id() ~= db.actor:id() end
local function look_away(ids) for _, id in ipairs(ids or {}) do local n = level.object_by_id(id) if n and n:alive() then n:set_enemy_callback(no_actor) n:enable_memory_object(db.actor, false) end end end
arena.look_away = look_away
function arena.watch() db.actor:set_actor_position(vector():set(152, -17.2, 112)) db.actor:set_actor_direction(math.atan2(-2, -10)) end
-- the teams are of factions that leave the guards of the Bar alone, and each has a squad of its own. y, open : another place, without the restrictors of the arena
local function join(team, community, squad, section, x, dx, z, dz, count, rank, gun, gunner, y, open)
	for i = 1, count do
		local p, lv = place(x + dx * ((i - 1) % 4), z + dz * math.floor((i - 1) / 4), y)
		if p then
			fight.start(p.x, p.y, p.z, lv, 1, (i == 1 and gunner) or gun, section, rank)
			local id = fight.ids[#fight.ids]
			local n = level.object_by_id(id)
			if n then n:set_character_community(community, squad, squad) n:set_relation(game_object.friend, db.actor) if not open then n:add_restrictions("bar_restrictor,bar_arena_restrictor", "") end end	-- the arena is closed for everybody else
			if n and arena.smokes and i <= 2 then for k = 1, 2 do alife():create("grenade_gd-05", n:position(), n:level_vertex_id(), n:game_vertex_id(), id) end end
			if n and arena.medkits then for _, s in ipairs({ "medkit", "bandage" }) do alife():create(s, n:position(), n:level_vertex_id(), n:game_vertex_id(), id) end end
			table.insert(team, id)
		end
	end
end
arena.join = join
local function alive(team)
	local c = 0
	for _, id in ipairs(team) do local n = level.object_by_id(id) if n and n:alive() then c = c + 1 end end
	return c
end
-- everybody has a place of his own, people can die, a team that is beaten gets help : call arena.help() from time to time
function arena.start(count, rank, rank2, gun, gun2)
	fight.stop()
	arena.count, arena.rank, arena.rank2, arena.gun, arena.gun2, arena.soldiers, arena.stalkers = count, rank, rank2, gun, gun2, {}, {}
	arena.help()
end
-- a launched grenade that hangs where it was the last time is a dud, everybody would hide from it till the end
function arena.duds()
	local seen = {}
	for i = 1, 65534 do
		local o = level.object_by_id(i)
		if o and not o:parent() and string.find(o:section(), "fake_missile") then
			local p, was = o:position(), (arena.missiles or {})[i]
			if was and was:distance_to(p) < 0.1 then log(string.format("ARENA dud %s at %.1f %.1f %.1f is set off", o:section(), p.x, p.y, p.z)) o:explode(0) else seen[i] = vector():set(p) end
		end
	end
	arena.missiles = seen
end
function arena.help()
	arena.duds()
	local a, b = alive(arena.soldiers), alive(arena.stalkers)
	if a == 0 then arena.soldiers = {} join(arena.soldiers, "arena_enemy", 1, "esc_soldier_respawn_1", 142, 4, 90, 4, arena.count, arena.rank, arena.gun, arena.gunner) end
	if b == 0 then arena.stalkers = {} join(arena.stalkers, arena.side2 or "stalker", 2, "esc_stalker_respawn_1", 163, -4, 122, -4, arena.count, arena.rank2, arena.gun2, arena.gunner2 or arena.gunner) end
	if arena.spectator then look_away(arena.soldiers) look_away(arena.stalkers) end
	if a > 0 and b > 0 then arena.wake() end
	if a == 0 or b == 0 then log(string.format("ARENA soldiers %d stalkers %d, help has come", a, b)) end
end
-- who knows of no enemy feels a scratch from a man of the other team : behind the containers they may not see each other at the beginning
function arena.wake(team, team2)
	local function live(ids) local r = {} for _, id in ipairs(ids) do local n = level.object_by_id(id) if n and n:alive() then table.insert(r, n) end end return r end
	local a, b = live(team or arena.soldiers), live(team2 or arena.stalkers)
	local function poke(own, foe) for i, n in ipairs(own) do local e = n:best_enemy() if #foe > 0 and (not e or e:id() == db.actor:id()) then
		local by, h = foe[(i - 1) % #foe + 1], hit()
		h.draftsman, h.type, h.power, h.impulse, h.direction = by, hit.fire_wound, 0.01, 1, n:position():sub(by:position()):normalize()
		h:bone("bip01_spine1") n:hit(h)
	end end end
	poke(a, b) poke(b, a)
end
log("ARENA loaded")
