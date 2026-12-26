-- objects.lua : things for a fight on the arena of the Bar, after fight.lua and arena.lua. The log : PROBE_THING.
-- objects.item("explosive_barrel", x, z) : a thing that has a section of its own : explosive_barrel, explosive_barrel_low, explosive_fuelcan, explosive_mobiltank, explosive_tank
-- objects.crate("box_wood_01", x, z, solid, mass) : a thing of the level by its model, objects.models tells the folders. fight.stop() takes all of them away
-- objects.before(ids, { x, z }) : light things before these men
-- objects.pack("dog_normal", 4, { x, z }), then objects.hunt(beast.ids) : a pack of beasts
-- objects.litter() : light things on the way of both teams
-- objects.barrels() : barrels beside the places of both teams, call it after arena.start
objects = objects or {}
objects.models = { box_wood_01 = "box", box_1a = "box", box_metall_01 = "box", konteyner_01 = "box", bochka_close_1 = "balon", bochka_close_3 = "balon", vedro_01 = "decor", stul_wood_01 = "stul" }
local function put(section, x, z)
	local p, lv = arena.place(x, z)
	if not p then log("OBJECTS no place for " .. section) return end
	p.y = p.y + 0.15
	local o = alife():create(section, p, lv, db.actor:game_vertex_id())
	table.insert(fight.ids, o.id)
	return o, p
end
function objects.item(section, x, z)
	local o, p = put(section, x, z)
	if o then log(string.format("OBJECTS %s %d at %.1f %.1f", section, o.id, p.x, p.z)) return o.id end
end
-- its record has no model till it is written there, that has to be done before it comes to the level
function objects.crate(model, x, z, solid, mass)
	local o, p = put(solid and "physic_object" or "physic_destroyable_object", x, z)
	if not o then return end
	local old, new = net_packet(), net_packet()
	o:STATE_Write(old)
	new:w_u16(old:r_u16()) new:w_float(old:r_float()) new:w_u32(old:r_u32()) new:w_u32(old:r_u32()) new:w_u32(old:r_u32()) new:w_stringZ(old:r_stringZ()) new:w_u32(old:r_u32()) new:w_u32(old:r_u32())
	new:w_stringZ("physics\\" .. objects.models[model] .. "\\" .. model) new:w_u8(0)
	new:w_stringZ("$editor") new:w_u8(0) new:w_u16(65535)
	new:w_u32(3) new:w_float(mass or 10) new:w_stringZ("")
	o:STATE_Read(new, new:w_tell())
	log(string.format("OBJECTS %s %d at %.1f %.1f", model, o.id, p.x, p.z))
	return o.id
end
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
		if o and (string.find(o:section(), "explosive") or string.find(o:section(), "physic")) then local p = o:position() log(string.format("OBJECTS %s %d at %.1f %.1f %.1f", o:section(), id, p.x, p.y, p.z)) end
	end
end
log("OBJECTS loaded")
