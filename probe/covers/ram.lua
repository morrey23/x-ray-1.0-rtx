-- ram.lua : a beast runs at the player, crates, barrels and chairs are in its way. After fight.lua, arena.lua, objects.lua and polygon.lua
beasts = { ids = {}, top = {}, near = {} }
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("BEAST " .. string.format(s, ...)) end
function beasts.clear()
	for i = 1, 65534 do local o = alife():object(i) if o and i ~= db.actor:id() and o.group and o.squad and o.position:distance_to(V(152, -21, 100)) < 60 then alife():release(o, true) end end
end
function beasts.row(z)	-- things across the way
	for i, s in ipairs({ "probe_box_wood_01", "probe_bochka_close_1", "probe_stul_wood_01", "probe_box_wood_01", "probe_vedro_01" }) do
		local x = 149.4 + i * 1.05
		local id = polygon.put_at(s, V(x, arena.place(x, z).y + 0.05, z)) polygon.push(id, 0, -0.05, 0) table.insert(beasts.ids, id)
	end
end
function beasts.go(section, z)
	beasts.clear() for _, id in ipairs(beasts.ids) do local o = alife():object(id) if o then alife():release(o, true) end end
	beasts.ids, beasts.top, beasts.near = {}, {}, {} fight.ids = fight.ids or {} wait(300)
	local p = arena.place(152, 109) db.actor:set_actor_position(V(p.x, p.y + 0.1, p.z)) db.actor:set_actor_direction(math.pi)
	beasts.row(z or 101) beasts.row((z or 101) + 2.2) wait(1200)
	local q = arena.place(152, section == "zombied" and 98.5 or 90)
	if section == "zombied" then	-- a man without a mind, with a rifle
		fight.start(q.x, q.y, q.z, level.vertex_id(q), 1, "wpn_ak74", "esc_soldier_respawn_1", 300) beasts.one = fight.ids[#fight.ids]
		local n = level.object_by_id(beasts.one) if n then n:set_character_community("zombied", 23, 23) n:set_relation(game_object.enemy, db.actor) end
	else beasts.one = alife():create(section, q, level.vertex_id(q), db.actor:game_vertex_id()).id end
	-- the arena is closed for whoever has no leave to walk there
	for i = 1, 40 do wait(50) if level.object_by_id(beasts.one) then break end end
	local b = level.object_by_id(beasts.one) if b then b:add_restrictions("bar_restrictor,bar_arena_restrictor", "") if section ~= "zombied" then b:make_object_visible_somewhen(db.actor) end end
	beasts.section = section
	local till = time_global() + (string.find(section, "zombie") and 20000 or 11000)
	while time_global() < till do
		for _, id in ipairs(beasts.ids) do local o = level.object_by_id(id) local s = o and o:get_physics_shell()
			if s then local v = V(0, 0, 0) s:get_linear_vel(v) beasts.top[id] = math.max(beasts.top[id] or 0, v:magnitude()) beasts.near[id] = math.min(beasts.near[id] or 99, o:center():distance_to(db.actor:center())) end end
		wait(15)
	end
	do
		local flew, came, whole, best = 0, 0, 0, 0
		for _, id in ipairs(beasts.ids) do if (beasts.top[id] or 0) > 4 then flew = flew + 1 end if (beasts.near[id] or 99) < 1.6 then came = came + 1 end if level.object_by_id(id) then whole = whole + 1 end best = math.max(best, beasts.top[id] or 0) end
		local m = level.object_by_id(beasts.one)
		say("%s : flew %d of %d, the fastest %.1f, came to the player %d, still whole %d, the beast is %s", section, flew, #beasts.ids, best, came, whole, m and string.format("%.1f m away", m:position():distance_to(db.actor:position())) or "gone")
	end
end
log("BEAST loaded")
