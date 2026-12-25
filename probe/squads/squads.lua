-- squads.lua <data.lua> <days> <time factor> <gamedata>... : lives some days of the Zone without the game, tells how those do who have no camp of their own in the story.
-- The first gamedata that has a file wins. Ten objects in a frame, thirty frames a second as in the probe copy.
-- INFOS="a b" : the info portions the actor has, STORY=n : those of a game near its end from the hour n on. WHO=1 : list the people without a camp. SEED=n
-- SAVE=file : save at the end, LOAD=file : go on from a save
dofile((arg[0]:gsub("squads.lua$", "engine.lua")))
local days, factor = tonumber(arg[2]), tonumber(arg[3])
for i = 4, 20 do folders[#folders + 1] = arg[i] end
dofile(arg[1])
math.randomseed(tonumber(os.getenv("SEED") or 1))
local story = [[esc_kill_bandits_quest_kill esc_kill_bandits_quest_done esc_find_doctor_start escape_stalker_done garbage_meetstalker_done gar_hellcar_dialog_end gar_kill_boars_done
	agroprom_military_case agroprom_military_case_have agroprom_military_case_done escape_blockpost_case_done val_raid_start val_chase_start val_borov_dead val_x18_door_open
	bar_rescue_research_done yan_kill_brain_done yantar_tunnel_finish mil_leader_quest2_complete mil_miser_task_complete rad_start_svoboda_vs_dolg rad_start_monolith_vs_military bar_deactivate_radar_done]]
local function give(names) for name in names:gmatch("[%w_]+") do infos[name] = true end end
give(os.getenv("INFOS") or "")
local story_hour = tonumber(os.getenv("STORY"))
if story_hour == 0 then give(story) end
now = 5.5 * 3600000
if os.getenv("LOAD") then dofile(os.getenv("LOAD")) end
start()

local function free(o) return stalker_ids[o.class_id] and not o.smart_terrain_conditions and o.m_story_id == 4294967295 end

-- a move: from the registration in a camp to the arrival at the job
local moves, ways, hours, longest, back = 0, 0, 0, 0, 0
local register = smart_terrain.se_smart_terrain.register_npc
function smart_terrain.se_smart_terrain:register_npc(o)
	if free(o) then
		o.move = o.camp and { time = now, vertex = o.m_game_vertex_id, position = o.position }
		if o.camp == self.id then back = back + 1 o.move = nil end
		o.camp = self.id
	end
	o.registered = now
	register(self, o)
end
local begin = xr_gulag.gulag.beginJob
function xr_gulag.gulag:beginJob(id)
	local o = objects[id]
	if o.move then
		local way = find_path(o.move.vertex, o.m_game_vertex_id, o.terrain)
		moves, ways, hours = moves + 1, ways + (way and way.length or 0), hours + (now - o.move.time) / 3600000
		longest = math.max(longest, (now - o.move.time) / 3600000)
		o.move = nil
	end
	begin(self, id)
end
local fights, killed, worst = 0, 0, 0
local kill = alife().kill_entity
alife().kill_entity = function(...) killed = killed + 1 kill(...) end

-- how many go together, and how long they have stayed
local parties, party, stays, stay = 0, 0, 0, 0
if sim_squad and sim_squad.move then
	local move, move_npc = sim_squad.move, smart_terrain.se_smart_terrain.move_npc
	sim_squad.move = function(...) parties = parties + 1 move(...) end
	function smart_terrain.se_smart_terrain:move_npc(o, strn, relief)
		party = party + (strn and 1 or 0)
		for i, v in ipairs({ o, relief }) do stays, stay = stays + 1, stay + (now - (v.registered or now)) / 3600000 end
		move_npc(self, o, strn, relief)
	end
end

local function count()
	local r = { people = 0, homeless = 0, road = 0, squads = 0, men = 0, waiting = 0, lost = 0, road_hours = 0 }
	local seen = {}
	for id, o in pairs(objects) do
		if o.class_id and free(o) and o:alive() then
			local camp, c = objects[o:smart_terrain_id()], sim_squad.commander and sim_squad.commander(o)
			r.people = r.people + 1
			if not camp then
				r.homeless = r.homeless + 1
				if c then r.waiting = r.waiting + 1 end
			elseif not camp.gulag.Object_begin_job[id] then
				r.road = r.road + 1
				if o.move then r.road_hours = math.max(r.road_hours, (now - o.move.time) / 3600000) end
				if o.brain_object.lost then r.lost = r.lost + 1 end
			end
			if c then
				r.men = r.men + 1
				if not seen[c.id] then seen[c.id] = true r.squads = r.squads + 1 end
			end
		end
	end
	local places, taken = 0, 0
	for i, zone in ipairs(zones) do
		if not zone.disabled and zone:is_gulag_available() and zone.gulag.capacity_non_exclusive > 0 then
			local people = 0
			for id, info in pairs(zone.npc_info) do if free(info.se_obj) and not info.exclusive then people = people + 1 end end
			if people > 0 or zone.gparams.type == "general_lager" then
				places, taken = places + zone.gulag.capacity_non_exclusive, taken + people
			end
		end
	end
	r.places, r.taken = places, taken
	return r
end

local step = days > 3 and 24 or 6
print(string.format("%d objects in turn, %d camps, everyone is updated once in %.1f minutes of the game", #schedule.list, #zones, #schedule.list / 10 / 30 * factor / 60))
print(" hour people  born killed | no camp, of them in squads | places taken | on the road (no way, hours) | squads  men | moves back, metres hours")
local t, hour, wall = now, 0, os.clock()
repeat
	if now >= t + hour * 3600000 then
		if hour % step == 0 then
			local r = count()
			print(string.format("%5d %6d %5d %6d | %7d %19d | %6d %5d | %11d %8d %6.1f | %6d %4d | %5d %4d %7.0f %5.1f", hour, r.people, created or 0, killed, r.homeless, r.waiting, r.places, r.taken,
				r.road, r.lost, r.road_hours, r.squads, r.men, moves, back, ways / math.max(moves, 1), hours / math.max(moves, 1)))
		end
		if hour == story_hour then give(story) end
		hour = hour + 1
	end
	now = now + factor * 1000 / 30
	schedule.update(10)
until hour > days * 24
print(string.format("%d squads left, %.1f people in one, a stay lasts for %.1f hours", parties, party / math.max(parties, 1), stay / math.max(stays, 1)))
print(string.format("the longest way took %.1f hours, %.0f seconds of work", longest, os.clock() - wall))

if os.getenv("SAVE") then save(os.getenv("SAVE")) end

local ranks = { 0, 0, 0, 0 }
for id, o in pairs(objects) do if o.class_id and free(o) and o:alive() then local k = math.min(4, math.floor(o:rank() / 300) + 1) ranks[k] = ranks[k] + 1 end end
print(string.format("novices %d, experienced %d, veterans %d, masters %d", unpack(ranks)))

-- who has no camp, the camps that would take him if there were a place, and how full they are
if os.getenv("WHO") then
	local list = {}
	for id, o in pairs(objects) do
		if o.class_id and free(o) and o:alive() and o:smart_terrain_id() == 65535 then
			local names = {}
			for i, zone in ipairs(zones) do
				local g = zone.gulag
				if not zone.disabled and zone:is_gulag_available() and zone:obj_accepts_smart_terrain(o) == 1 then
					local capacity = g.capacity_non_exclusive
					g.capacity_non_exclusive = 1000
					if zone:smart_terrain_accepts_obj(o, 1) then table.insert(names, zone:name() .. " " .. g.population_non_exclusive .. "/" .. capacity) end
					g.capacity_non_exclusive = capacity
				end
			end
			table.insert(list, string.format("%-34s %-9s rank %4d %-13s : %s", o:name(), o:community(), o:rank(), zones[1].get_level_name(o), table.concat(names, ", "):sub(1, 160)))
		end
	end
	table.sort(list)
	print(table.concat(list, "\n"))
end
