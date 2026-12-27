-- the car yard of Kordon (ATP) : soldiers storm the bandits who live there, the actor takes no part, a free camera flies over it. After fight.lua, military.lua and pace.lua
yard = yard or {}
-- who comes and with what, see film.lua ; a side that has no more than so many left comes anew
yard.army = { guns = { "wpn_ak74", "wpn_abakan", "wpn_spas12", "wpn_pkm", "wpn_ak74", "wpn_abakan" }, ranks = { 900, 700, 600, 500, 400, 800 }, things = { "medkit", "bandage", "grenade_f1", "wpn_pm", "ammo_9x18_fmj" } }
yard.gang = { guns = { "wpn_ak74", "wpn_bm16", "wpn_ak74u", "wpn_ak74", "wpn_toz34" }, ranks = { 700, 300, 500, 200, 400 }, things = { "medkit", "bandage", "grenade_rgd5", "wpn_pm", "ammo_9x18_fmj" } }
yard.least = 0
local function spawn(team, community, squad, section, p, lv, guns, ranks, things)
	for i = 1, #guns do
		local q = vector():set(p.x + 2.5 * ((i - 1) % 3 - 1), p.y, p.z + 2.5 * math.floor((i - 1) / 3))
		local qlv = level.vertex_id(q)
		if yard.place then local free, at = yard.place(q.x, q.z) if free then q, qlv = free, at end end	-- where nobody stands
		if not qlv or qlv >= 4294967295 then q, qlv = p, lv end
		fight.start(q.x, q.y, q.z, qlv, 1, guns[i], section, ranks[(i - 1) % #ranks + 1])
		local n = level.object_by_id(fight.ids[#fight.ids])
		if n then
			n:set_character_community(community, squad, squad)
			for _, s in ipairs(things) do alife():create(s, n:position(), n:level_vertex_id(), n:game_vertex_id(), n:id()) end
			table.insert(team, n:id())
		end
	end
end
yard.spawn = spawn
local function living(ids) local c = 0 for _, id in ipairs(ids or {}) do local n = level.object_by_id(id) if n and n:alive() then c = c + 1 end end return c end
yard.living = living
-- everybody near is neutral to the actor
function yard.peace()
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and n:clsid() == clsid.script_stalker and n:alive() and n:position():distance_to(yard.center) < 150 then n:set_relation(game_object.neutral, db.actor) end
	end
end
function yard.go()
	fight.ids = fight.ids or {}
	yard.center, yard.lv = military.crowd("bandit", 40)
	if not yard.center then log("YARD nobody lives here") return end
	yard.from = military.outside(yard.center, 48)
	yard.seat = military.outside(yard.center, 75) or yard.from
	db.actor:set_actor_position(vector():set(yard.seat.p.x, yard.seat.p.y + 0.2, yard.seat.p.z))
	db.actor:set_actor_direction(math.atan2(yard.center.x - yard.seat.p.x, yard.center.z - yard.seat.p.z))
	log(string.format("YARD the yard is at %.1f %.1f %.1f, the soldiers come from %.1f %.1f %.1f", yard.center.x, yard.center.y, yard.center.z, yard.from.p.x, yard.from.p.y, yard.from.p.z))
end
function yard.storm()
	yard.soldiers = {}
	spawn(yard.soldiers, yard.army.community or "military", 21, yard.army.section or "esc_soldier_respawn_1", yard.from.p, yard.from.lv, yard.army.guns, yard.army.ranks, yard.army.things)
end
function yard.guard()
	yard.bandits = {}
	spawn(yard.bandits, yard.gang.community or "bandit", 22, yard.gang.section or "esc_stalker_respawn_1", yard.center, yard.lv, yard.gang.guns, yard.gang.ranks, yard.gang.things)
end
-- they learn of each other, a side that is beaten comes anew
function yard.look()
	if living(yard.soldiers) <= yard.least then yard.storm() end
	if living(yard.bandits) <= yard.least then yard.guard() end
	yard.peace()
	local a, b = {}, {}
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and n:clsid() == clsid.script_stalker and n:alive() and n:position():distance_to(yard.center) < 90 then
			if n:character_community() == (yard.army.community or "military") then table.insert(a, n) elseif n:character_community() == (yard.gang.community or "bandit") then table.insert(b, n) end
		end
	end
	for _, x in ipairs(a) do for _, y in ipairs(b) do
		if not x:best_enemy() then x:make_object_visible_somewhen(y) end
		if not y:best_enemy() then y:make_object_visible_somewhen(x) end
	end end
	log(string.format("YARD alive : %d of %s, %d of %s", #a, yard.army.community or "soldiers", #b, yard.gang.community or "bandits"))
end
