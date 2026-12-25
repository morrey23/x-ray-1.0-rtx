-- checks of the other parts : check.death(), check.fire(), check.dogs(n), check.life() twice with some game time between
check = check or {}
local function say(s, ...) log("CHECK " .. string.format(s, ...)) end
function check.death()
	local n = level.object_by_id(fight.ids[1])
	local h = hit()
	h.power, h.type, h.impulse, h.direction, h.draftsman = 5, hit.fire_wound, 60, vector():set(0, 0, -1), db.actor
	h:bone("bip01_spine")
	n:hit(h)
	say("killed %s", n:name())
end
function check.fire(on)
	local best, dist
	for i = 1, 65534 do
		local o = level.object_by_id(i)
		if o and o.get_campfire and o:get_campfire() then
			local d = o:position():distance_to(db.actor:position())
			if not dist or d < dist then best, dist = o, d end
		end
	end
	if not best then say("no campfire") return end
	local f = best:get_campfire()
	if on == nil then say("campfire %s at %.1f m burns %s, place %.1f %.1f %.1f", best:name(), dist, tostring(f:is_on()), best:position().x, best:position().y, best:position().z) return end
	if on then f:turn_on() else f:turn_off() end
end
check.pack = {}
function check.dogs(x, y, z, lv, count)
	for i = 1, count do
		local o = alife():create("dog_normal", vector():set(x + i * 0.7, y, z), lv, db.actor:game_vertex_id())
		table.insert(check.pack, o.id)
	end
end
function check.dogs_where()
	local a, s = db.actor:position(), ""
	for _, id in ipairs(check.pack) do
		local d = level.object_by_id(id)
		if d then local p = d:position() s = s .. string.format(" %.0f@%.0f", math.deg(math.atan2(p.x - a.x, p.z - a.z)), p:distance_to(a)) .. (d:alive() and "" or "x") end
	end
	say("dogs, angle@distance :%s", s)
end
-- where every stalker belongs
function check.life()
	local sim, now, moved, dead, none, count = alife(), {}, 0, 0, 0, 0
	for i = 1, 65534 do
		local o = sim:object(i)
		if o and o:clsid() == clsid.script_stalker then
			if o:alive() then now[i] = o:smart_terrain_id() count = count + 1 if now[i] == 65535 then none = none + 1 end end
		end
	end
	if check.before then
		for i, s in pairs(check.before) do if not now[i] then dead = dead + 1 elseif now[i] ~= s then moved = moved + 1 end end
	end
	check.before = now
	say("day %d hour %d : %d stalkers alive, %d on the way without a camp, since the last look %d changed camp, %d gone", level.get_time_days(), level.get_time_hours(), count, none, moved, dead)
end
say("loaded")
