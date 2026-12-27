-- gore.lua : on the road, after road.lua. gore.film(seconds) : again and again three men come and are shot to pieces, each time in another way, and then a dog comes to them. gore.shot(id, bone, power, count, every ms)
gore = { bodies = {}, most = 9 }
function gore.shot(id, bone, power, count, every, after)
	local left, nxt = count, time_global() + (after or 0)
	level.add_call(function()
		if time_global() < nxt then return false end
		nxt = time_global() + every
		local n = level.object_by_id(id)
		if not n then return true end
		local h = hit()
		h.draftsman, h.type, h.power, h.impulse, h.direction = n, hit.fire_wound, power, 60, vector():set(road.dx, 0.1, road.dz):normalize()
		h:bone(bone) n:hit(h)
		left = left - 1
		return left <= 0
	end, function() end)
end
local limbs = { "bip01_l_calf", "bip01_r_calf", "bip01_l_thigh", "bip01_r_thigh", "bip01_l_forearm", "bip01_l_upperarm" }
function gore.wave()
	for i = 1, 3 do
		local id = road.man(0.5 + math.random() * 1.5, (i - 2) * 1.7)
		table.insert(gore.bodies, id)
		if i == 1 then gore.shot(id, "bip01_head", 0.5, 4, 50, 1100)			-- a shotgun into the head
		elseif i == 2 then gore.shot(id, limbs[math.random(4)], 0.31, 9, 100, 1600)	-- a burst into a leg
		else gore.shot(id, "bip01_spine1", 2, 1, 10, 2600) local a = math.random(#limbs) gore.shot(id, limbs[a], 0.5, 6, 70, 4200) gore.shot(id, limbs[a % #limbs + 1], 0.5, 6, 70, 5200) end
	end
	while #gore.bodies > gore.most do
		local o = alife():object(table.remove(gore.bodies, 1))
		if o then alife():release(o, true) end
	end
	log(string.format("GORE a wave, %d bodies", #gore.bodies))
end
-- a hungry dog comes from behind the bodies, and the one before it goes away
function gore.hound()
	local old = gore.dog and alife():object(gore.dog)
	if old then alife():release(old, true) end
	local p, lv = road.at(9, 3)
	gore.dog = alife():create("dog_normal", p, lv, db.actor:game_vertex_id()).id
	log("GORE a dog")
end
-- two waves, then it is quiet : flies gather and a dog comes to eat ; and all of it again
function gore.film(seconds)
	local nxt, step = 0, 0
	level.add_call(function()
		if time_global() < nxt then return false end
		if gore.weather and level.get_weather() ~= gore.weather then level.set_weather(gore.weather, true) end
		step = step % 3 + 1
		if step < 3 then nxt = time_global() + seconds * 1000 gore.wave()
		else nxt = time_global() + (gore.quiet or 60) * 1000 gore.hound() end
		return false
	end, function() end)
end
log("GORE loaded")
