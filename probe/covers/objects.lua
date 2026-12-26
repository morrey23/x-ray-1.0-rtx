-- objects.lua : things for a fight on the arena of the Bar, after fight.lua and arena.lua. The log : PROBE_THING.
-- objects.item("explosive_barrel", x, z) : a thing that has a section of its own : explosive_barrel, explosive_barrel_low, explosive_fuelcan, explosive_mobiltank, explosive_tank
-- objects.crate("box_wood_01", x, z, solid, mass) : a thing of the level by its model, objects.models tells the folders. fight.stop() takes all of them away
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
-- how many of them are left and where they are
function objects.where()
	for _, id in ipairs(fight.ids) do
		local o = level.object_by_id(id)
		if o and (string.find(o:section(), "explosive") or string.find(o:section(), "physic")) then local p = o:position() log(string.format("OBJECTS %s %d at %.1f %.1f %.1f", o:section(), id, p.x, p.y, p.z)) end
	end
end
log("OBJECTS loaded")
