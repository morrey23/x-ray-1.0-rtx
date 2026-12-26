-- objects.lua : things for a fight on the arena of the Bar, after fight.lua and arena.lua. The log : PROBE_THING.
-- objects.item("explosive_barrel", x, z) : a thing that has a section of its own : explosive_barrel, explosive_barrel_low, explosive_fuelcan, explosive_mobiltank, explosive_tank
-- objects.crate("box_wood_01", x, z) : a thing of the level by its model, one of those that have a section in objects.ltx. fight.stop() takes all of them away
-- objects.before(ids, { x, z }) : light things before these men
-- objects.pack("dog_normal", 4, { x, z }), then objects.hunt(beast.ids) : a pack of beasts
-- objects.litter() : light things on the way of both teams
-- objects.barrels() : barrels beside the places of both teams, call it after arena.start
objects = objects or {}
-- height : it is put so high above the floor
function objects.item(section, x, z, height)
	if not system_ini():section_exist(section) then log("OBJECTS there is no section " .. section .. ", cover.sh has to start the game") return end
	local p, lv = arena.place(x, z)
	if not p then log("OBJECTS no place for " .. section) return end
	p.y = p.y + (height or 0.15)
	local id = alife():create(section, p, lv, db.actor:game_vertex_id()).id
	table.insert(fight.ids, id)
	log(string.format("OBJECTS %s %d at %.1f %.1f", section, id, p.x, p.z))
	return id
end
-- it sleeps till somebody touches it, so it is put on the floor and does not hang in the air
function objects.crate(model, x, z) return objects.item("probe_" .. model, x, z, 0.03) end
function objects.barrels(section)
	for _, at in ipairs({ { 144, 94 }, { 149, 97 }, { 139, 95 }, { 161, 118 }, { 156, 116 }, { 165, 117 }, { 152, 106 } }) do objects.item(section or "explosive_barrel", at[1], at[2]) end
end
-- light things before these men, on the side from where { x, z } comes, and a barrel that explodes for every third of them : they kick them
function objects.before(ids, from)
	local models = { "box_wood_01", "bochka_close_1", "stul_wood_01", "box_metall_01" }
	for i, id in ipairs(ids) do
		local n = level.object_by_id(id)
		if n then
			local p, d = n:position(), vector():set(from[1], n:position().y, from[2])
			d:sub(p) d:normalize()
			for k, far in ipairs({ 1.6, 4 }) do
				if (i + k) % 3 == 0 then objects.item("explosive_barrel", p.x + d.x * far, p.z + d.z * far) else objects.crate(models[(i + k) % #models + 1], p.x + d.x * far, p.z + d.z * far) end
			end
		end
	end
end
-- a pack : more beasts round the place { x, z }, after beast.start
function objects.pack(section, count, at)
	for i = 1, count do
		local p, lv = arena.place(at[1] + 1.5 * (i % 3), at[2] + 1.5 * math.floor(i / 3))
		if p then
			local id = alife():create(section, p, lv, db.actor:game_vertex_id()).id
			table.insert(fight.ids, id)
			table.insert(objects.beasts, id)
		end
	end
end
objects.beasts = {}
-- they know at once where the men are, and nobody comes out of the arena
function objects.hunt(ids)
	for k, id in ipairs(objects.beasts) do
		local b, n = level.object_by_id(id), level.object_by_id(ids[(k - 1) % #ids + 1])
		if b and b:alive() then
			b:add_restrictions("bar_restrictor,bar_arena_restrictor", "")
			if n then b:make_object_visible_somewhen(n) end
		end
	end
end
-- light things all over the way between the two teams of the arena : they go through them and push them aside
function objects.litter()
	local models = { "box_wood_01", "stul_wood_01", "vedro_01", "bochka_close_1", "box_metall_01" }
	for i = 0, 14 do objects.crate(models[i % #models + 1], 146 + 2.4 * (i % 5) + (i % 2), 101 + 4 * math.floor(i / 5)) end
end
-- how many of them are left and where they are
function objects.where()
	for _, id in ipairs(fight.ids) do
		local o = level.object_by_id(id)
		if o and (string.find(o:section(), "explosive") or string.find(o:section(), "probe_")) then local p = o:position() log(string.format("OBJECTS %s %d at %.1f %.1f %.1f", o:section(), id, p.x, p.y, p.z)) end
	end
end
log("OBJECTS loaded")
