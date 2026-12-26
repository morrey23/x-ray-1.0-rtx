-- a make-believe game, enough for duels.lua : men stand, fire and die by chance
local T = 0
local out = {}
function log(s) print(s) end
function time_global() return T end
function wait(t) local e = T + (t or 0) repeat coroutine.yield() until T >= e end
local V = {} V.__index = V
function V:set(x, y, z) if type(x) == "table" then self.x, self.y, self.z = x.x, x.y, x.z else self.x, self.y, self.z = x, y, z end return self end
function V:distance_to(o) return math.sqrt((self.x-o.x)^2 + (self.y-o.y)^2 + (self.z-o.z)^2) end
function V:sub(o) self.x, self.y, self.z = self.x-o.x, self.y-o.y, self.z-o.z return self end
function V:normalize() return self end
function vector() return setmetatable({x=0,y=0,z=0}, V) end
local objects, nextid = {}, 100
clsid = { script_stalker = 1, actor = 2, beast = 3, item = 4 }
game_object = { enemy = 2, friend = 0 }
hit = setmetatable({ fire_wound = 6 }, { __call = function() return { bone = function() end } end })
move = { standing = 1, crouch = 0 }
stalker_ids = { action_combat_planner = 88 }
local O = {} O.__index = O
local function new(id, section, p, cls) local o = setmetatable({ i = id, s = section, p = p, c = cls, health = 1, ammo = 30 }, O) objects[id] = o return o end
function O:id() return self.i end function O:section() return self.s end function O:position() return vector():set(self.p) end function O:clsid() return self.c end
function O:alive() return self.health > 0 end function O:parent() return self.owner end function O:name() return self.s .. self.i end
function O:see(o) return (T + self.i * 700) % 9000 < 3000 end
function O:wounded() return self.health < 0.1 and self.health > 0 end function O:fights_on() return false end
function O:active_item() return self.w end function O:get_ammo_in_magazine() return self.ammo end function O:body_state() return self.i % 2 end
function O:level_vertex_id() return 5 end function O:game_vertex_id() return 7 end function O:direction() return self.p end
function O:team() return 5 end function O:change_team() end function O:set_relation(r, o) assert(o) end function O:set_character_community(c, a, b) assert(a) end
function O:add_restrictions() self.restricted = true end function O:set_enemy_callback() end function O:enable_memory_object() end
function O:best_enemy() return nil end function O:hit(h) xr_motivator.motivator_binder.hit_callback({}, self, 1, nil, h.draftsman, 3) end
function O:make_object_visible_somewhen(o) assert(o) end function O:explode() objects[self.i] = nil end
function O:set_actor_position() end function O:set_actor_direction() end
function O:motivation_action_manager() local m = {} function m:initialized() return true end function m:current_action_id() return 88 end function m:action(id) return m end return m end
function cast_planner(m) return { initialized = function() return true end, current_action_id = function() return 17 + math.floor(T / 3000) % 5 end } end
function IsStalker(o) return o.c == 1 or o.c == 2 end function IsMonster(o) return o.c == 3 end
local actor = new(0, "actor", vector():set(152, -17, 112), 2)
db = { actor = actor }
local sim = {}
function sim:create(section, p, lv, gv, owner) nextid = nextid + 1 local id = nextid
	local isgun = string.find(section, "wpn") local cls = (string.find(section, "respawn") and 1) or (owner and 4) or 3
	local e = { id = id, rank = 0 } function e:set_rank(r) self.rank = r objects_rank = r if objects[id] then objects[id].rank = r end end
	local o = new(id, section, vector():set(p), cls) if owner then o.owner = objects[owner] if isgun then objects[owner].w = o end end
	return e end
function sim:create_ammo() end function sim:set_switch_online(i, v) if not v then objects[i] = nil end end function sim:set_switch_offline() end
function sim:object(id) return objects[id] and { id = id } end
function sim:release(o) objects[o.id] = nil end
function alife() return sim end
level = { object_by_id = function(i) return objects[i] end, vertex_id = function(p) return math.abs(p.x) < 400 and 5000 + math.floor(p.x) or 4294967295 end }
local last level.vertex_position = function(lv) return vector():set(last) end
local real = level.vertex_id level.vertex_id = function(p) last = vector():set(p) return real(p) end
local ini = {} function ini:line_exist(s, k) if s == "ranks_properties" then return k == "delay_novice_k" end if k == "ammo_class" then return string.find(s, "wpn") ~= nil end return k == "inv_weight" and (string.find(s, "wpn") or string.find(s, "ammo")) ~= nil end
function ini:r_string(s, k) return k == "ammo_class" and "ammo_5.45x39_fmj, x" or "1.4" end function ini:r_u32() return 30 end
function system_ini() return ini end
function get_console() return { execute = function(self, s) end } end
local hits = 0
xr_motivator = { motivator_binder = { hit_callback = function(self, obj, amount, dir, who, bone) assert(obj and amount) hits = hits + 1 end } }
-- the battle
local function battle()
	for id, o in pairs(objects) do if (o.c == 1 or o.c == 3) and o:alive() and duels and duels.men and duels.men[id] and duels.men[id].round.start_time and math.random() < 0.02 then
		if o.w then o.w.ammo = o.w.ammo > 0 and o.w.ammo - 1 or 30 end
		local r, side = duels.men[id].round, duels.men[id].side
		for _, e in ipairs(r[side == "a" and "b" or "a"]) do local v = objects[e] if v and v:alive() and math.random() < (duels.men[id].rank > 500 and 0.5 or 0.2) then
			xr_motivator.motivator_binder.hit_callback({}, v, 20, nil, o, 3) v.health = v.health - 0.2 if v.health < 0.01 then v.health = 0 if v.w then v.w.owner = nil end end break end end
	end end
end
function run(dir, text, rounds, limit, places)
	local co = coroutine.create(function() dofile(dir .. "/fight.lua") dofile(dir .. "/arena.lua") dofile(dir .. "/duels.lua") duels.start(text, rounds, limit, places) end)
	for i = 1, 400000 do T = T + 33 battle() local ok, e = coroutine.resume(co) if not ok then print("ERROR " .. debug.traceback(co, e)) return end if coroutine.status(co) == "dead" then local n = 0 for _ in pairs(objects) do n = n + 1 end print("the end, objects left " .. n .. ", hits to the game " .. hits) return end end
	print("ERROR it goes on for ever")
end
