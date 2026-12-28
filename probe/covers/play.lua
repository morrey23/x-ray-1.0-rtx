-- play.lua : a playground of the physics on the arena, after fight.lua, arena.lua, objects.lua and polygon.lua. The player walks there himself, takes things and throws them.
-- play.go() : a pyramid of crates, barrels, chairs and small things ; play.event() : every time another one : a grenade into the heap, a crate flies into the pyramid, barrels roll, things fall from above, a man beside a grenade
play = { ids = {}, men = {}, turn = 0 }
local V = function(x, y, z) return vector():set(x, y, z) end
local floor = function(x, z) local p = arena.place(x, z) return p and p.y or -21.1 end
local function put(section, x, y, z) local id = polygon.put_at(section, V(x, y, z)) table.insert(play.ids, id) polygon.push(id, 0, -0.05, 0) return id end
local function crate(x, y, z) return put("probe_box_wood_01", x, y, z) end
function play.pyramid(x, z, base)
	for row = 0, base - 1 do for i = 0, base - 1 - row do crate(x + (i - (base - 1 - row) / 2) * 0.92, floor(x, z) + 0.06 + row * 0.84, z) wait(60) end end
end
function play.clear()
	for _, id in ipairs(play.ids) do local o = alife():object(id) if o then alife():release(o, true) end end
	for _, id in ipairs(play.men) do local o = alife():object(id) if o then alife():release(o, true) end end
	play.ids, play.men = {}, {}
	wait(500)
end
function play.build()
	play.clear()
	play.pyramid(152, 100, 4)
	for i = 0, 2 do put("probe_bochka_close_1", 147 + i * 1.0, floor(147, 104) + 0.05, 104) wait(60) end
	for i = 0, 1 do put("probe_bochka_close_1", 147.5 + i * 1.0, floor(147, 104) + 1.17, 104) wait(60) end
	for i = 1, 4 do put("probe_stul_wood_01", 156 + 0.9 * i, floor(157, 104) + 0.05, 104 + 0.4 * (i % 2)) wait(60) end
	for i = 0, 4 do put("probe_box_metall_01", 157.5, floor(157, 100) + 0.05 + i * 0.25, 100) wait(60) end
	for i = 0, 3 do put("probe_vedro_01", 153.5 + i * 0.6, floor(154, 106) + 0.05, 106.5) wait(60) end
	log("PLAY built " .. #play.ids)
end
function play.go()
	fight.ids = fight.ids or {}
	for i = 1, 65534 do local o = alife():object(i) if o and o.community and o:clsid() == clsid.script_stalker and o.position:distance_to(V(152, -21, 106)) < 60 then alife():release(o, true) end end
	local p = arena.place(152, 110)
	db.actor:set_actor_position(V(p.x, p.y + 0.1, p.z)) db.actor:set_actor_direction(math.pi)
	play.build()
end
local function grenade(x, z)
	local id = objects.item("grenade_f1", x, z, 0.4)
	for i = 1, 40 do wait(50) if level.object_by_id(id) then break end end
	wait(300) local o = level.object_by_id(id) if o then o:explode(0) end
end
-- somebody who comes at the player through the things
local function comes(section, community)
	local q = arena.place(152 + math.random(-4, 4), 92) if not q then return end
	local id
	if community then
		fight.start(q.x, q.y, q.z, level.vertex_id(q), 1, "wpn_ak74", "esc_soldier_respawn_1", 300) id = fight.ids[#fight.ids]
		local n = level.object_by_id(id) if n then n:set_character_community(community, 23, 23) n:set_relation(game_object.enemy, db.actor) end
	else id = alife():create(section, q, level.vertex_id(q), db.actor:game_vertex_id()).id end
	for i = 1, 40 do wait(50) if level.object_by_id(id) then break end end
	local b = level.object_by_id(id) if b then b:add_restrictions("bar_restrictor,bar_arena_restrictor", "") if not community then b:make_object_visible_somewhen(db.actor) end end
	table.insert(play.men, id)
end
function play.event()
	if play.busy then return end
	play.busy, play.turn = true, play.turn % 8 + 1
	local t = play.turn
	if t == 1 then log("PLAY barrels go off one after another")
		local ids = {} for i = 0, 4 do local id = objects.item("explosive_barrel", 145.5 + 1.6 * math.cos(i * 1.257), 99 + 1.6 * math.sin(i * 1.257), 0.05) table.insert(ids, id) table.insert(play.ids, id) end
		wait(2500) local o = level.object_by_id(ids[1]) if o then o:explode(0) end
	elseif t == 2 then log("PLAY zombies strike the crates") comes("zombie_normal") comes("zombie_strong")
	elseif t == 3 then log("PLAY a boar runs through them") comes("boar_normal") comes("boar_normal")
	elseif t == 4 then log("PLAY it comes down upon a man")
		local q = arena.place(148, 103) fight.start(q.x, q.y, q.z, level.vertex_id(q), 1, "wpn_ak74", "esc_soldier_respawn_1", 300) local id = fight.ids[#fight.ids] table.insert(play.men, id)
		wait(1800) local n = level.object_by_id(id) if n then local p = n:position() put("probe_box_wood_01", p.x, p.y + 4.2, p.z) end
	elseif t == 5 then log("PLAY a zombied man kicks them") comes(nil, "zombied")
	elseif t == 6 then log("PLAY a crate flies into the pyramid") local id = crate(152, floor(152, 108) + 1.6, 106.5) polygon.push(id, 0, 1.5, -13)
	elseif t == 7 then log("PLAY a grenade in the heap") grenade(152, 100.8)
	else log("PLAY everything anew") play.build() end
	play.busy = nil
end
log("PLAY loaded")
