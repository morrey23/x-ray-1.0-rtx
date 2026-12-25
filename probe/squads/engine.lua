-- what the scripts of the camps ask of the engine : classes, ini files, time, the graph, alife(). Everybody is offline, the actor stands aside
string.gfind = string.gfind or string.gmatch
table.getn = table.getn or function(t) return #t end
math.mod = math.mod or math.fmod
local nothing = function() end

-------------------- files
folders = {}	-- of gamedata, the first one that has the file wins

function find_file(name)
	name = name:gsub("\\", "/")
	for i, folder in ipairs(folders) do
		local f = io.open(folder .. "/" .. name, "rb")
		if f then
			local text = f:read("*a")
			f:close()
			return text, folder .. "/" .. name
		end
	end
end

-------------------- classes of luabind
function class(name)
	local c = { __name = name }
	c.__index = c
	c.__lt = function(a, b) return a:less(b) end
	setmetatable(c, { __call = function(c, ...)
		local o = setmetatable({}, c)
		local function construct(c, ...)
			local old, base = super, getmetatable(c).__index
			super = function(...) if base then construct(base, ...) end end
			if rawget(c, "__init") then c.__init(o, ...) elseif base then construct(base, ...) end
			super = old
		end
		construct(c, ...)
		return o
	end })
	rawset(getfenv(2), name, c)
	return function(base) getmetatable(c).__index = base end
end

-------------------- scripts, one namespace for each
local absent = { profiler = true }
setmetatable(_G, { __index = function(t, name)
	if absent[name] or type(name) ~= "string" then return nil end
	local text, path = find_file("scripts/" .. name .. ".script")
	if not text then
		absent[name] = true
		return nil
	end
	local space = setmetatable({}, { __index = _G })
	space.this = space
	rawset(_G, name, space)
	setfenv(assert(loadstring(text, "@" .. path)), space)()
	return space
end })

-------------------- vectors, times
local V = {}
V.__index = V
function V:set(x, y, z) if type(x) == "table" then x, y, z = x.x, x.y, x.z end self.x, self.y, self.z = x, y, z return self end
function V:distance_to_sqr(v) return (self.x - v.x) ^ 2 + (self.y - v.y) ^ 2 + (self.z - v.z) ^ 2 end
function V:distance_to(v) return math.sqrt(self:distance_to_sqr(v)) end
function vector() return setmetatable({ x = 0, y = 0, z = 0 }, V) end
local function point(t) return setmetatable({ x = t[1], y = t[2], z = t[3] }, V) end

now = 0	-- milliseconds of the game since 01.05.2012 00:00
local T = {}
T.__index = T
local function ctime(ms) return setmetatable({ ms = ms }, T) end
local zero = -400 * 86400000	-- an empty CTime, long before the game
function T:setHMSms(h, m, s, ms) self.ms = ((h * 60 + m) * 60 + s) * 1000 + ms self.span = true end
function T:add(t) self.ms = self.ms + t.ms self.span = self.span and t.span end
function T:diffSec(t) return (self.ms - t.ms) / 1000 end
function T:get() local d = math.floor(self.ms / 86400000) local r = self.ms - d * 86400000 return 2012, 5, 1 + d, math.floor(r / 3600000), math.floor(r / 60000) % 60, math.floor(r / 1000) % 60, r % 1000 end
function T:set(Y, M, D, h, m, s, ms) self.ms = ((((D - 1) * 24 + h) * 60 + m) * 60 + s) * 1000 + ms end
T.__add = function(a, b) return ctime(a.ms + b.ms) end
T.__lt = function(a, b) return a.ms < b.ms end
T.__le = function(a, b) return a.ms <= b.ms end
T.__eq = function(a, b) return a.ms == b.ms end
game = { CTime = function() return ctime(zero) end, get_game_time = function() return ctime(now) end, time = function() return now end }

-------------------- ini files
local function parse(ini, text, folder)
	local section
	for line in (text .. "\n"):gmatch("(.-)\r?\n") do
		line = line:gsub("%s*;.*$", ""):gsub("%s*//.*$", ""):gsub("^%s+", ""):gsub("%s+$", "")
		local include = line:match('^#include%s+"([^"]+)"')
		local name, bases = line:match("^%[([^%]]+)%]%s*:?%s*(.*)$")
		if include then
			local path = folder .. include:gsub("\\", "/")
			parse(ini, find_file(path) or "", path:match("^(.*/)") or "")
		elseif name then
			section = {}
			ini[name:lower()] = section
			for base in bases:gmatch("[^,%s]+") do
				for k, v in pairs(ini[base:lower()] or {}) do section[k] = v end
			end
		elseif section and line ~= "" then
			local k, v = line:match("^(.-)%s*=%s*(.*)$")
			section[k or line] = v and v:gsub('^"(.*)"$', "%1") or ""
		end
	end
	return ini
end
local I = {}
I.__index = I
local function open(text, folder) return setmetatable({ sections = parse({}, text, folder or "config/") }, I) end
function I:section_exist(s) return self.sections[s:lower()] ~= nil end
function I:line_exist(s, l) s = self.sections[s:lower()] return s ~= nil and s[l] ~= nil end
function I:r_string(s, l) return (assert(assert(self.sections[s:lower()], "no section " .. s)[l], "no line " .. s .. "." .. l)) end
function I:r_float(s, l) return tonumber(self:r_string(s, l):match("^%s*([%-%d%.]+)")) end
I.r_u32, I.r_s32 = I.r_float, I.r_float
function I:r_bool(s, l) local v = self:r_string(s, l):lower() return v == "on" or v == "true" or v == "yes" or v == "1" end
function I:r_string_wq(s, l) return self:r_string(s, l) end
function I:lines(s)
	self.sorted = self.sorted or {}
	local r = self.sorted[s]
	if not r then
		r = {}
		for k in pairs(assert(self.sections[s:lower()], "no section " .. s)) do table.insert(r, k) end
		table.sort(r)
		self.sorted[s] = r
	end
	return r
end
function I:line_count(s) return #self:lines(s) end
function I:r_line(s, i) local k = self:lines(s)[i + 1] return k ~= nil, k, self.sections[s:lower()][k] end
local files, system = {}, nil
function ini_file(name)
	local path = "config/" .. name:gsub("\\", "/")
	if files[path] == nil then
		local text = find_file(path)
		files[path] = text and open(text, path:match("^(.*/)")) or false
	end
	return files[path] or open("")
end
function system_ini() system = system or ini_file("system.ltx") return system end
create_ini_file = open

-------------------- the graph and the ways
local graph = { cache = {} }
function graph:vertex(id)
	local v = self.cache[id]
	if not v then
		local d = assert(data.vertices[id], "no vertex " .. tostring(id))
		local level_point, game_point = point(d.level_point), point(d.game_point)
		v = { level_point = function() return level_point end, game_point = function() return game_point end, level_id = function() return d.level_id end, level_vertex_id = function() return d.node end }
		self.cache[id] = v
	end
	return v
end
function game_graph() return graph end
function patrol(name)
	local w = assert(data.ways[name], "no way " .. tostring(name))
	return { game_vertex_id = function() return w[1] end, level_vertex_id = function() return w[2] end, point = function() return point({ w[3], w[4], w[5] }) end,
		name = function() return w[6] end, flags = function() return w[7] end }
end
function CALifeSmartTerrainTask(way) return data.ways[way] or data.ways[next(data.ways)] end

-- CALifeMonsterDetailPathManager::actualize : a way over the points that the terrain of the person lets in, at most 6000 metres
local function lets(terrain, vertex)
	local t = data.vertices[vertex].type
	for i, m in ipairs(terrain) do
		if (m[1] == 255 or m[1] == t[1]) and (m[2] == 255 or m[2] == t[2]) and (m[3] == 255 or m[3] == t[3]) and (m[4] == 255 or m[4] == t[4]) then return true end
	end
	return false
end
local ways = {}
function find_path(from, to, terrain)
	local key = from .. ">" .. to .. terrain.name
	if ways[key] ~= nil then return ways[key] end
	local anywhere, best, previous, open, done = not lets(terrain, from), { [from] = 0 }, {}, { from }, {}
	local found = false
	while #open > 0 do
		local k = 1
		for i = 2, #open do if best[open[i]] < best[open[k]] then k = i end end
		local id = table.remove(open, k)
		if id == to then found = true break end
		done[id] = true
		local e = data.vertices[id].edges
		for i = 1, #e, 2 do
			local d = best[id] + e[i + 1]
			if not done[e[i]] and d < 6000 and (not best[e[i]] or d < best[e[i]]) and (anywhere or lets(terrain, e[i])) then
				if not best[e[i]] then table.insert(open, e[i]) end
				best[e[i]], previous[e[i]] = d, id
			end
		end
	end
	local path = false
	if found then
		path = { length = best[to] }
		while to do table.insert(path, 1, to) to = previous[to] end
	end
	ways[key] = path
	return path
end
local function edge(a, b)
	local e = data.vertices[a].edges
	for i = 1, #e, 2 do if e[i] == b then return e[i + 1] end end
end

-------------------- the server objects
objects, zones = {}, {}
normal_time_factor = 10
actor_level = 1	-- where people walk with current_level_going_speed

class "cse_alife_smart_zone"
local O = cse_alife_smart_zone
function O:name() return self.d.name end
function O:section_name() return self.d.section end
function O:spawn_ini() self.ini_cache = self.ini_cache or open(self.d.ini) return self.ini_cache end
function O:clsid() return self.class_id end
O.STATE_Write, O.STATE_Read, O.update, O.on_register, O.on_unregister = nothing, nothing, nothing, nothing, nothing

class "cse_alife_human_stalker" (O)
cse_alife_monster_base = cse_alife_human_stalker
local H = cse_alife_human_stalker
function H:alive() return self.health > 0 end
function H:rank() return self.rank_value end
function H:set_rank(r) self.rank_value = r end
function H:reputation() return 0 end
function H:community() return self.community_name end
function H:profile_name() return self.profile end
function H:g_team() return self.team end
function H:g_squad() return self.squad end
function H:g_group() return self.group end
function H:smart_terrain_id() return self.m_smart_terrain_id end
function H:clear_smart_terrain() self.m_smart_terrain_id = 65535 end
function H:smart_terrain_task_activate() end
function H:smart_terrain_task_deactivate() end
function H:can_switch_online() return true end
function H:can_switch_offline() return true end
function H:on_death() end
function H:on_spawn() end
function H:brain() return self.brain_object end

-- CALifeMonsterBrain
local B = {}
B.__index = B
function B:update()
	local o = self.object
	if o.m_smart_terrain_id == 65535 and self.last_search_time + 15 * 60000 <= now then
		self.last_search_time = now
		local best = 1e-30
		for i, zone in ipairs(zones) do
			if zone:enabled(o) then
				local value = zone:suitable(o)
				if value > best then best, o.m_smart_terrain_id = value, zone.id end
			end
		end
		if o.m_smart_terrain_id ~= 65535 then
			objects[o.m_smart_terrain_id]:register_npc(o)
			self.last_search_time = -1e12
		end
	end
	if o.m_smart_terrain_id ~= 65535 then
		self:walk(objects[o.m_smart_terrain_id]:task(o))
	end
end
-- CALifeMonsterDetailPathManager
function B:walk(task)
	local o, last = self.object, self.last_walk_time
	self.last_walk_time = now
	local to = task[1]
	if not last or now <= last or (o.m_game_vertex_id == to and o.m_level_vertex_id == task[2]) then return end
	if not self.path or self.path[#self.path] ~= to or self.path[self.step] ~= o.m_game_vertex_id then
		self.path, self.step, self.walked = find_path(o.m_game_vertex_id, to, o.terrain), 1, 0
		self.lost = not self.path
		if self.lost then return end
	end
	local seconds = (now - last) / 1000 / normal_time_factor
	while self.step < #self.path do
		local speed = data.vertices[o.m_game_vertex_id].level_id == actor_level and o.level_speed or o.speed
		local way, distance = seconds * speed + self.walked, edge(self.path[self.step], self.path[self.step + 1])
		if distance > way then self.walked = way return end
		seconds, self.walked, self.step = (way - distance) / speed, 0, self.step + 1
		o.m_game_vertex_id = self.path[self.step]
		o.m_level_vertex_id, o.position = data.vertices[o.m_game_vertex_id].node, graph:vertex(o.m_game_vertex_id):level_point()
	end
	o.m_level_vertex_id, o.position = task[2], point({ task[3], task[4], task[5] })
end

local terrains, server_classes = {}, {}
local function terrain(name)
	if not terrains[name] then
		local t = { name = name }
		for k in pairs(system_ini().sections[name:lower()] or { [name] = "" }) do
			local a, b, c, d = k:match("^(%d+)%s*,%s*(%d+)%s*,%s*(%d+)%s*,%s*(%d+)$")
			if a then table.insert(t, { tonumber(a), tonumber(b), tonumber(c), tonumber(d) }) end
		end
		if #t == 0 then t[1] = { 255, 255, 255, 255 } end
		terrains[name] = t
	end
	return terrains[name]
end

local relations = { goodwill = {} }
function team(community) return relations.team[community] or 0 end
local function init_relations()
	local ini, names, teams = system_ini(), {}, {}
	for name, t in ini:r_string("game_relations", "communities"):gmatch("([%w_]+)%s*,%s*(%d+)") do
		table.insert(names, name)
		teams[name] = tonumber(t)
	end
	relations.team = teams
	for i, from in ipairs(names) do
		relations.goodwill[from] = {}
		local n = 0
		for v in ini:r_string("communities_relations", from):gmatch("%-?%d+") do
			n = n + 1
			if names[n] then relations.goodwill[from][names[n]] = tonumber(v) end
		end
	end
end
relation_registry = {
	community_relation = function(a, b) return relations.goodwill[a][b] end,
	set_community_relation = function(a, b, v) relations.goodwill[a][b] = v end }
relations_table = relations

-- CSE_ALifeTraderAbstract::specific_character
local by_class
local function character(profile)
	local p = assert(data.profiles[profile], "no profile " .. profile)
	if p.character ~= "" then return data.characters[p.character] end
	if not by_class then
		by_class = {}
		for id, c in pairs(data.characters) do
			if c.random then
				by_class[c.class] = by_class[c.class] or {}
				table.insert(by_class[c.class], c)
			end
		end
	end
	local list = assert(by_class[p.class], "no character of " .. p.class)
	return list[math.random(#list)]
end

local last_id = 0
function create(d)
	local ini, s = system_ini(), d.section
	local server = assert(server_classes[ini:r_string(s, "class")], s)
	local o = _G[server.space][server.name](s)
	last_id = last_id + 1
	o.d, o.id, o.class_id, o.online, o.parent_id = d, last_id, server.class_id, false, 65535
	o.script_version = 6
	o.m_story_id, o.m_game_vertex_id, o.m_level_vertex_id, o.position = d.story, d.vertex, d.node, point(d.position)
	if server.name == "se_stalker" or server.name == "se_monster" then
		local c = server.name == "se_stalker" and character(d.profile and d.profile ~= "" and d.profile or ini:r_string(s, "character_profile"))
		o.health = d.health or 1
		o.m_smart_terrain_id = 65535
		o.profile = c and (d.profile or ini:r_string(s, "character_profile")) or nil
		o.community_name = c and c.community or nil
		o.rank_value = c and c.rank or ini:line_exist(s, "rank") and ini:r_float(s, "rank") or 0
		o.terrain = terrain(c and c.terrain ~= "" and c.terrain or ini:r_string(s, "terrain"))
		o.speed = ini:r_float(s, "going_speed")
		o.level_speed = ini:line_exist(s, "current_level_going_speed") and ini:r_float(s, "current_level_going_speed") or o.speed
		o.team, o.squad, o.group = c and team(c.community) or 0, 0, 0
		o.brain_object = setmetatable({ object = o, last_search_time = -1e12 }, B)
		if c then rawset(o, "profile_name", H.profile_name) else rawset(o, "profile_name", false) end
	end
	objects[o.id] = o
	if server.name == "se_smart_terrain" then table.insert(zones, o) end
	return o
end

local simulator = {}

function alife() return simulator end
function simulator:object(id) return objects[id] end
function simulator:actor() return actor_object end
function simulator:has_info(id, name) return infos[name] == true end
function simulator:level_name(id) return data.levels[id] end
function simulator:level_id() return actor_level end
function simulator:story_object(id) return { id = 1 } end	-- only the boxes of the camps are asked for
function simulator:kill_entity(o) o.health = 0 schedule.remove(o) end
function simulator:create(section, position, node, vertex, parent)
	local ini = system_ini()
	if parent or not server_classes[ini:r_string(section, "class")] then	-- a thing for a box
		last_id = last_id + 1
		objects[last_id] = { id = last_id, name = function() return section end, clsid = function() return 0 end }
		return objects[last_id]
	end
	local custom = ini:line_exist(section, "custom_data") and find_file("config/" .. ini:r_string(section, "custom_data")) or ""
	local o = create({ section = section, name = section .. "_" .. (last_id + 1), position = { position.x, position.y, position.z }, node = node, vertex = vertex, ini = custom, story = 4294967295 })
	created = (created or 0) + 1
	o:on_before_register()
	o:on_register()
	schedule.add(o)
	return o
end
function simulator:release(o)
	created = created - 1
	o:on_unregister()
	schedule.remove(o)
	objects[o.id] = nil
end

-- CALifeScheduleRegistry : ten objects in a frame, one after another
schedule = { list = {}, next = 1 }
function schedule.add(o) table.insert(schedule.list, o) end	-- the ids only grow
function schedule.remove(o)
	for i, v in ipairs(schedule.list) do
		if v == o then
			table.remove(schedule.list, i)
			if i < schedule.next then schedule.next = schedule.next - 1 end
			return
		end
	end
end
function schedule.update(count)
	for i = 1, math.min(count, #schedule.list) do
		if schedule.next > #schedule.list then schedule.next = 1 end
		local o = schedule.list[schedule.next]
		schedule.next = schedule.next + 1
		if o.brain_object then o.brain_object:update() else o:update() end
	end
end

-------------------- the rest
infos = {}	-- the info portions that the actor has
dummy = setmetatable({}, { __index = function(t, k) return nothing end })
level = setmetatable({ object_by_id = nothing, rain_factor = function() return 0 end, patrol_path_exists = function(name) return data.ways[name] ~= nil end, name = function() return data.levels[actor_level] end,
	get_time_hours = function() return math.floor(now / 3600000) % 24 end, get_time_days = function() return 1 + math.floor(now / 86400000) % 31 end, get_time_minutes = function() return math.floor(now / 60000) % 60 end }, { __index = dummy })
function editor() return false end
function time_global() return now / normal_time_factor end
function user_name() return "" end
function log() end
function prefetch(name) local space = _G[name] end
function device() return dummy end
game_object, clsid, stalker_ids, monster_ids = {}, {}, {}, {}
task_manager = { get_random_task = function() return dummy end }
actor_stats = {}
actor_object = setmetatable({ id = 0, position = vector() }, { __index = dummy })

function start()
	local n = 0
	setmetatable(clsid, { __index = function(t, k) n = n + 1 t[k] = n return n end })
	find_script_g()
	class_registrator.register({ register = function(self, client, server, text, name)
		if not name then server, text, name = client, server, text end
		server_classes[text] = { name = server:match("[^%.]*$"), space = server:match("^[^%.]*"), class_id = clsid[name] }
	end })
	init_relations()
	printf, print_table = nothing, nothing
	function abort(fmt, ...) error(string.format(fmt, ...), 2) end
	for text, c in pairs(server_classes) do
		if c.name == "se_stalker" or c.name == "se_monster" or c.name == "se_smart_terrain" or c.name == "se_respawn" then
			local load = _G[c.space]
			if c.name == "se_stalker" then stalker_ids[c.class_id] = true elseif c.name == "se_monster" then monster_ids[c.class_id] = true end
		else
			server_classes[text] = nil
		end
	end
	function IsStalker(o, id) return stalker_ids[id or o:clsid()] == true end
	function IsMonster(o, id) return monster_ids[id or o:clsid()] == true end
	db.actor = setmetatable({ has_info = function(self, name) return infos[name] == true end, dont_has_info = function(self, name) return infos[name] ~= true end,
		position = function() return actor_object.position end, id = function() return 0 end, alive = function() return true end }, { __index = dummy })
	local first = {}
	if saved then
		now, infos = saved.now, saved.infos
		for i, v in ipairs(saved.objects) do
			last_id = v.id - 1
			local o = create(v.d)
			for k, value in pairs(v.state) do o[k] = value end
			o.position = point(v.position)
			o:STATE_Read(packet(v.packet), 0)
			table.insert(first, o)
		end
	else
		for i, d in ipairs(data.objects) do
			local ini = system_ini()
			local c = ini:section_exist(d.section) and ini:line_exist(d.section, "class") and server_classes[ini:r_string(d.section, "class")]
			if c then table.insert(first, create(d)) end
		end
		for i, o in ipairs(first) do if o:clsid() == clsid.smart_terrain then o:STATE_Read(nothing_to_read, 0) end end
	end
	for i, o in ipairs(first) do if o.on_before_register then o:on_before_register() end end
	for i, o in ipairs(first) do o:on_register() if not o.brain_object or o:alive() then schedule.add(o) end end
end
nothing_to_read = { r_u8 = function() return 0 end, r_bool = function() return false end }

-------------------- saves, a value has to be read as what it was written
function packet(values)
	local n = 0
	return setmetatable({ values = values }, { __index = function(p, name)
		local mode, kind = name:match("^([wr])_(%w+)$")
		if mode == "w" then return function(p, v) assert(v ~= nil, "nothing to write as " .. kind) table.insert(values, { kind, v }) end end
		return function(p)
			n = n + 1
			local v = assert(values[n], "the packet is over")
			assert(v[1] == kind, "written as " .. v[1] .. ", read as " .. kind)
			return v[2]
		end
	end })
end
local function dump(v)
	if type(v) == "string" then return string.format("%q", v) end
	if type(v) ~= "table" then return tostring(v) end
	local r = {}
	for k, value in pairs(v) do table.insert(r, "[" .. dump(k) .. "]=" .. dump(value)) end
	return "{" .. table.concat(r, ",") .. "}"
end
function save(path)
	local list = {}
	for id, o in pairs(objects) do
		if o.d then
			local p = packet({})
			o:STATE_Write(p)
			local state = { m_game_vertex_id = o.m_game_vertex_id, m_level_vertex_id = o.m_level_vertex_id }
			for i, k in ipairs({ "health", "m_smart_terrain_id", "community_name", "rank_value", "squad", "group", "team" }) do state[k] = o[k] end
			table.insert(list, { id = id, d = o.d, state = state, position = { o.position.x, o.position.y, o.position.z }, packet = p.values })
		end
	end
	table.sort(list, function(a, b) return a.id < b.id end)
	local f = io.open(path, "wb")
	f:write("saved = { now = ", now, ", infos = ", dump(infos), ", objects = {\n")
	for i, v in ipairs(list) do f:write(dump(v), ",\n") end
	f:write("} }\n")
	f:close()
end
function find_script_g() setfenv(assert(loadstring(find_file("scripts/_g.script"), "@_g.script")), _G)() end
