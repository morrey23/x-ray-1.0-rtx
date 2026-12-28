-- chain.lua : one barrel goes off among others ; a crate and a barrel come down upon men ; the lamps swing. After fight.lua, arena.lua, objects.lua and polygon.lua
chain = { ids = {}, top = {}, speed = {}, gone = {} }
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("CHAIN " .. string.format(s, ...)) end
local function clear()
	for i = 1, 65534 do local o = alife():object(i) if o and i ~= db.actor:id() and o.group and o.squad and o.position:distance_to(V(152, -21, 100)) < 60 then alife():release(o, true) end end
end
function chain.barrels()
	clear() fight.ids = fight.ids or {}
	arena.watch()
	for i = 0, 4 do
		local x, z = 152 + 1.7 * math.cos(i * 1.257), 99 + 1.7 * math.sin(i * 1.257)
		local id = objects.item("explosive_barrel", x, z, 0.05) table.insert(chain.ids, id)
	end
	wait(1500)
	for i = 1, 65534 do local o = level.object_by_id(i) if o and o:clsid() == clsid.hanging_lamp and o:position():distance_to(V(152, -18, 99)) < 35 then chain.lamps = (chain.lamps or 0) + 1 if o:get_physics_shell() then chain.hang = chain.hang or {} table.insert(chain.hang, i) end end end
	say("lamps near %d, of them hang by the physics %d", chain.lamps or 0, #(chain.hang or {}))
	local start, till = time_global(), time_global() + 9000
	chain.swing = {}
	level.object_by_id(chain.ids[1]):explode(0)
	while time_global() < till do
		for k, id in ipairs(chain.ids) do local o = level.object_by_id(id) local s = o and o:get_physics_shell()
			if s then local v = V(0, 0, 0) s:get_linear_vel(v) chain.speed[k] = math.max(chain.speed[k] or 0, v:magnitude()) chain.top[k] = math.max(chain.top[k] or 0, o:center().y + 21) chain.at = chain.at or {} chain.at[k] = o:center().y + 21
			elseif not chain.gone[k] then chain.gone[k] = time_global() - start end end
		for _, id in ipairs(chain.hang or {}) do local o = level.object_by_id(id) local s = o and o:get_physics_shell() if s then local v = V(0, 0, 0) s:get_linear_vel(v) chain.swing[id] = math.max(chain.swing[id] or 0, v:magnitude()) end end
		wait(15)
	end
	do
		for k in ipairs(chain.ids) do say("barrel %d : the fastest %.1f, the highest %.1f m, went off after %.1f s at the height %.1f", k, chain.speed[k] or 0, chain.top[k] or 0, (chain.gone[k] or -1000) / 1000, chain.at and chain.at[k] or 0) end
		local n, best = 0, 0 for _, v in pairs(chain.swing) do if v > 0.1 then n = n + 1 end best = math.max(best, v) end say("lamps that swing %d, the fastest %.1f m/s", n, best)
		say("barrels end")
	end
end
function chain.falls()
	clear() wait(300)
	for i, what in ipairs({ "probe_stul_wood_01", "probe_box_wood_01", "probe_bochka_close_1" }) do
		local x = 148 + 2.5 * i
		local q = arena.place(x, 104)
		fight.start(q.x, q.y, q.z, level.vertex_id(q), 1, "wpn_ak74", "esc_soldier_respawn_1", 300)
		local man = fight.ids[#fight.ids] local n = level.object_by_id(man) if n then n:set_relation(game_object.neutral, db.actor) end
		wait(900) local at = level.object_by_id(man):position() local before = level.object_by_id(man).health
		local id = polygon.put_at(what, V(at.x, at.y + 4.4, at.z)) polygon.push(id, 0, -0.05, 0) wait(1600)
		n = level.object_by_id(man) say("%s from 2.6 m over his head : health %.2f -> %.2f, %s", what, before, n and n.health or 0, n and n:alive() and "alive" or "dead")
	end
	say("falls end")
end
log("CHAIN loaded")
