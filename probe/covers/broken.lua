-- broken.lua : what a crate stands and what it breaks from, after fight.lua, arena.lua, objects.lua and polygon.lua
broken = {}
local V = function(x, y, z) return vector():set(x, y, z) end
local function say(s, ...) log("BROKEN " .. string.format(s, ...)) end
local function pieces() local c, one = 0 for i = 1, 65534 do local o = level.object_by_id(i) if o and o:section() == "physic_destroyable_object" and string.find(o:name(), "destroyable") then c = c + 1 one = one or i end end return c, one end
-- it is whole as long as it is seen and nobody has made pieces of it
local function try(what, section, x, y, z, vx, vy, vz)
	local before = pieces()
	local id = polygon.put_at(section, V(x, y, z)) polygon.push(id, vx, vy, vz) wait(2500)
	local n, one = pieces()
	local s = one and level.object_by_id(one):get_physics_shell()
	say("%s : %s, pieces %d, one of them weighs %.1f", what, n > before and "BROKEN" or "whole", n - before, s and s:get_element_by_order(0):get_mass() or 0)
	return id
end
broken.pieces = pieces
function broken.all()
	local f = arena.place(152, 100).y
	try("wood falls from 0.8 m", "probe_box_wood_01", 152, f + 0.8, 100, 0, -0.05, 0)
	try("wood falls from 2.4 m", "probe_box_wood_01", 154, f + 2.4, 100, 0, -0.05, 0)
	try("metal falls from 2.4 m", "probe_box_metall_01", 150, f + 2.4, 100, 0, -0.05, 0)
	try("wood is thrown at 7 m/s", "probe_box_wood_01", 152, f + 1.4, 104, 0, 0.7, 7)
	try("wood is thrown at 12 m/s", "probe_box_wood_01", 152, f + 1.4, 104, 0, 0.7, 12)
	try("barrel is thrown at 12 m/s", "probe_bochka_close_1", 150, f + 1.4, 104, 0, 0.7, 12)
	say("done")
end
log("BROKEN loaded")
