-- duels.lua : a series of fights without the actor that says who wins, after fight.lua and arena.lua, see duels.sh.
-- duels.start("900:100 900:100x4 450x3:bloodsucker_normal", rounds, limit) : every pair fights in its turn, so many times, not longer than limit seconds.
-- A side is <rank>[x<count>][@<weapon>][+<section of the profile>] or <section of a beast>[x<count>]. The two sides change their ends after every
-- series. Both are of the same faction, or the plan of a squad and its courage would decide and not the rank.
-- The log : DUEL round, DUEL man, DUEL score. duels.js makes a table of them, of several logs too.
duels = duels or {}
duels.gun = duels.gun or "wpn_ak74"
duels.section = duels.section or "esc_stalker_respawn_1"
duels.community = duels.community or "stalker"
-- where they fight at the same time : two ends of every place, the step from one man to another and the height of the floor
duels.places = {
	{ name = "arena", y = -21, a = { 142, 4, 90, 4 }, b = { 163, -4, 122, -4 }, restrictors = true },
	{ name = "yard", y = -1.7, a = { 120, 2, 84, 2 }, b = { 120, -2, 114, -2 } },
	{ name = "road", y = 0, a = { 156, 2, 60, 2 }, b = { 180, -2, 66, -2 } },
	{ name = "waste", y = 0, a = { 72, -2, 138, 2 }, b = { 54, 2, 162, -2 } },
	{ name = "lane", y = 0, a = { 174, 2, 108, 2 }, b = { 198, -2, 108, -2 } },
	{ name = "field", y = 0, a = { 222, 2, 18, 2 }, b = { 222, -2, 42, -2 } },
}
local radius = 30				-- of a place
local quiet_time = 8000		-- they all lie and nobody gets up
local function say(s, ...) log("DUEL " .. string.format(s, ...)) end
local function object(id) return id and level.object_by_id(id) end
local function living(id) local o = object(id) return o and o:alive() and o end
local function distance(p, place) return p:distance_to(vector():set((place.a[1] + place.b[1]) / 2, place.y, (place.a[3] + place.b[3]) / 2)) end

local function parse_side(text)
	local side = { text = text, gun = string.match(text, "@([%w_%-]+)") or duels.gun, section = string.match(text, "%+([%w_%-]+)") or duels.section }
	local name = string.match(text, "^[^@%+]+")
	local head, count = string.match(name, "^(.-)x(%d+)$")
	head = head or name
	side.count, side.rank = tonumber(count) or 1, tonumber(head)
	if not side.rank then side.beast = head end
	return side
end

-- his own hits come to him as before, we only write down who has hit whom, from where and how strongly
local function hook()
	local binder = xr_motivator.motivator_binder
	duels.hit_callback = duels.hit_callback or binder.hit_callback
	binder.hit_callback = function(self, obj, amount, direction, who, bone) duels.on_hit(obj, amount, who) return duels.hit_callback(self, obj, amount, direction, who, bone) end
end
function duels.on_hit(obj, amount, who)
	local man = duels.men and duels.men[obj:id()]
	if not man or amount < 1.1 then return end		-- a scratch is no hit
	man.taken, man.damage_taken = man.taken + 1, man.damage_taken + amount / 100
	local by = who and duels.men[who:id()]
	if not by or by == man then return end
	if by.side == man.side then by.friendly = by.friendly + 1 return end
	by.hits, by.damage, by.hit_distance = by.hits + 1, by.damage + amount / 100, by.hit_distance + who:position():distance_to(obj:position())
	by.first_hit = by.first_hit or (time_global() - man.round.start_time) / 1000
end

-- a thing that has appeared since the beginning and lies about here
local function litter(place)
	local ini, result = system_ini(), {}
	for i = 1, 65534 do
		local o = level.object_by_id(i)
		if o and not o:parent() and not duels.known[i] and distance(o:position(), place) < radius then
			local s = o:section()
			if string.find(s, "fake_missile") then o:explode(0) elseif ini:line_exist(s, "inv_weight") then table.insert(result, i) end
		end
	end
	return result
end
local function clean(round)
	for _, id in ipairs(round.ids or {}) do
		-- he may be dying in this very moment, the script of deaths would look for him in vain
		local o, n = alife():object(id), level.object_by_id(id)
		if n then n:set_callback(callback.death, nil) end
		if o then alife():release(o, true) end
		duels.men[id] = nil
		for k, v in ipairs(fight.ids) do if v == id then table.remove(fight.ids, k) break end end
	end
	round.ids = {}
	wait(300)		-- what the dead have dropped is nobody's a moment later
	for _, id in ipairs(litter(round.place)) do local o = alife():object(id) if o then alife():release(o, true) end end
end
-- a creature that is no fighter of ours would take part in it, it goes offline and does not come back. The probe copy is never saved
local function send_away(place)
	local count = 0
	for i = 1, 65534 do
		local o = level.object_by_id(i)
		if o and i ~= db.actor:id() and not duels.men[i] and (IsStalker(o) or IsMonster(o)) and distance(o:position(), place) < 45 and math.abs(o:position().y - place.y) < 8 then
			count = count + 1
			alife():set_switch_online(i, false)
			alife():set_switch_offline(i, true)
		end
	end
	return count
end

local function add(round, side, id, rank)
	duels.men[id] = { id = id, side = side, round = round, rank = rank, shots = 0, hits = 0, damage = 0, hit_distance = 0, taken = 0, damage_taken = 0, friendly = 0,
		sees = 0, idle = 0, seen = 0, moves = 0, stands = 0, weak = 0, down = 0, time = 0, acts = {} }
	table.insert(round.ids, id)
	table.insert(round[side], id)
end
local function spawn(round, side, what, at)
	local place = round.place
	if what.beast then
		for i = 1, what.count do
			local p, lv = arena.place(at[1] + at[2] * ((i - 1) % 4), at[3] + at[4] * math.floor((i - 1) / 4), place.y)
			if p then
				local id = alife():create(what.beast, p, lv, db.actor:game_vertex_id()).id
				for k = 1, 100 do if level.object_by_id(id) then break end wait(50) end
				local o = level.object_by_id(id)
				if o and place.restrictors then o:add_restrictions("bar_restrictor,bar_arena_restrictor", "") end
				add(round, side, id, 0)
			end
		end
		return
	end
	-- every pair fights by itself, men of one squad would share their enemies and the plan
	local team, squad = {}, side == "a" and 10 or 11
	for i, p in ipairs(duels.places) do if p == place then squad = squad + 2 * i end end
	arena.join(team, duels.community, squad, what.section, at[1], at[2], at[3], at[4], what.count, what.rank, what.gun, nil, place.y, not place.restrictors)
	arena.look_away(team)
	for _, id in ipairs(team) do add(round, side, id, what.rank) end
end

local function begin(round)
	local place, pair = round.place, round.pair
	round.ids, round.a, round.b = {}, {}, {}
	clean(round)
	if not place.restrictors then send_away(place) end
	local swap = round.swap
	spawn(round, "a", pair.a, swap and place.b or place.a)
	spawn(round, "b", pair.b, swap and place.a or place.b)
	if #round.a < pair.a.count or #round.b < pair.b.count then say("place %s has no room : %d and %d", place.name, #round.a, #round.b) clean(round) return false end
	-- till now they were of one faction
	for _, id in ipairs(round.a) do for _, id2 in ipairs(round.b) do
		local n, n2 = object(id), object(id2)
		if n and n2 then
			if not pair.a.beast and not pair.b.beast then n:set_relation(game_object.enemy, n2) n2:set_relation(game_object.enemy, n) end
		end
	end end
	round.start_time, round.last_time, round.wake_time = time_global(), time_global(), 0
	return true
end

-- which of the actions of a fight he is busy with
local function current_action(n)
	local manager = n:motivation_action_manager()
	if not manager or not manager:initialized() then return -1 end
	local id = manager:current_action_id()
	if id ~= stalker_ids.action_combat_planner then return 1000 + id end
	local planner = cast_planner(manager:action(id))
	return planner and planner:initialized() and planner:current_action_id() or -1
end
local function look(round, dt)
	for _, id in ipairs(round.ids) do
		local n, man = living(id), duels.men[id]
		if n then
			local now = (time_global() - round.start_time) / 1000
			man.time, man.health = man.time + dt, n.health
			local sees, seen = false, false
			for _, e in ipairs(round[man.side == "a" and "b" or "a"]) do
				local enemy = living(e)
				if enemy then sees = sees or n:see(enemy) seen = seen or enemy:see(n) end
			end
			local p = n:position()
			if man.position and man.position:distance_to(p) > 0.5 * dt then man.moves = man.moves + dt end
			man.position = vector():set(p)
			if seen then man.seen = man.seen + dt man.first_seen = man.first_seen or now end
			if IsStalker(n) then
				local down = n:wounded() and not n:fights_on()
				local w = n:active_item()
				local ammo = w and system_ini():line_exist(w:section(), "ammo_class") and w:get_ammo_in_magazine()
				if ammo and man.gun == w:id() and ammo < man.ammo then
					man.shots, man.shot_time = man.shots + man.ammo - ammo, now
					man.first_shot = man.first_shot or now
				end
				man.gun, man.ammo = w and w:id(), ammo or 0
				if down then man.down = man.down + dt elseif n.health < 0.4 then man.weak = man.weak + dt end
				if n:body_state() == move.standing then man.stands = man.stands + dt end
				if sees and not down then
					man.sees, man.first_sight = man.sees + dt, man.first_sight or now
					if now > (man.shot_time or man.first_sight) + 1.5 then man.idle = man.idle + dt end
				end
				local act = current_action(n)
				man.acts[act] = (man.acts[act] or 0) + dt
			elseif sees then
				man.sees, man.first_sight = man.sees + dt, man.first_sight or now
			end
		elseif not man.death_time then
			man.death_time, man.health = (time_global() - round.start_time) / 1000, 0
		end
	end
end
-- those who are alive, and those of them who can fight
local function count(ids)
	local alive, able = 0, 0
	for _, id in ipairs(ids) do
		local n = living(id)
		if n then alive = alive + 1 if not IsStalker(n) or not n:wounded() or n:fights_on() then able = able + 1 end end
	end
	return alive, able
end
-- a and b : those who can fight
local function finish(round, winner, a, b)
	local pair, time = round.pair, (time_global() - round.start_time) / 1000
	pair.rounds, pair.time = pair.rounds + 1, pair.time + time
	pair[winner] = pair[winner] + 1
	pair.lost_a, pair.lost_b = pair.lost_a + pair.a.count - a, pair.lost_b + pair.b.count - b
	say("round %d of %s at %s swap %d : winner %s in %.0f s, left %d of %d and %d of %d", round.number, pair.text, round.place.name, round.swap and 1 or 0, winner, time, a, pair.a.count, b, pair.b.count)
	for _, id in ipairs(round.ids) do
		local m = duels.men[id]
		local acts = {}
		for act, t in pairs(m.acts) do table.insert(acts, string.format("%d=%.1f", act, t)) end
		say("man %d of %s round %d side %s rank %d : health %.2f death %.1f time %.1f first_sight %.1f first_seen %.1f first_shot %.1f first_hit %.1f shots %d hits %d damage %.2f hit_distance %.1f taken %d damage_taken %.2f friendly %d sees %.1f idle %.1f seen %.1f moves %.1f stands %.1f weak %.1f down %.1f acts %s",
			id, pair.text, round.number, m.side, m.rank, m.health or 1, m.death_time or -1, m.time, m.first_sight or -1, m.first_seen or -1, m.first_shot or -1, m.first_hit or -1, m.shots, m.hits, m.damage,
			m.hits > 0 and m.hit_distance / m.hits or -1, m.taken, m.damage_taken, m.friendly, m.sees, m.idle, m.seen, m.moves, m.stands, m.weak, m.down, table.concat(acts, ","))
	end
	duels.score()
	clean(round)
	round.start_time = nil
end
function duels.score()
	for _, pair in ipairs(duels.pairs) do
		if pair.rounds > 0 then say("score %s : rounds %d, first %d, second %d, nobody %d, lost %.2f and %.2f in a round, %.0f s", pair.text, pair.rounds, pair.a_wins, pair.b_wins, pair.nobody, pair.lost_a / pair.rounds, pair.lost_b / pair.rounds, pair.time / pair.rounds) end
	end
	get_console():execute("flush")
end

-- who knows of no enemy hears where the nearest one is : behind a wall they would look for each other half of the time. A scratch would only
-- frighten a man, a beast feels one
local function tell(ids, foes)
	for _, id in ipairs(ids) do
		local n, near, best = living(id), nil, nil
		for _, e in ipairs(foes) do
			local enemy = n and living(e)
			local d = enemy and enemy:position():distance_to(n:position())
			if d and (not best or d < best) then near, best = enemy, d end
		end
		if near and not n:best_enemy() then
			if IsStalker(n) then
				n:make_object_visible_somewhen(near)
			else
				local h = hit()
				h.draftsman, h.type, h.power, h.impulse, h.direction = near, hit.strike, 0.001, 0, n:position():sub(near:position()):normalize()
				n:hit(h)
			end
		end
	end
end
local function step(round)
	local now = time_global()
	local dt = math.min(now - round.last_time, 1000) / 1000
	round.last_time = now
	look(round, dt)
	if now > round.wake_time then
		round.wake_time = now + 5000
		tell(round.a, round.b)
		tell(round.b, round.a)
	end
	local a, able_a = count(round.a)
	local b, able_b = count(round.b)
	if able_a > 0 and able_b > 0 then
		round.quiet_since = nil
		if now > round.start_time + duels.limit * 1000 then finish(round, "nobody", able_a, able_b) end
		return
	end
	round.quiet_since = round.quiet_since or now
	if (able_a == 0 and a > 0) or (able_b == 0 and b > 0) then
		-- somebody lies, his enemies may finish him, and he may get up
		if now < round.quiet_since + quiet_time then return end
	end
	finish(round, (able_a > 0 and "a_wins") or (able_b > 0 and "b_wins") or "nobody", able_a, able_b)
end

-- text : see above, places : how many of duels.places are used at once
function duels.start(text, rounds, limit, places)
	duels.pairs, duels.men, duels.known, duels.limit = {}, {}, {}, limit or 120
	duels.run_id = (duels.run_id or 0) + 1		-- an older series stops
	local run_id = duels.run_id
	for word in string.gmatch(text, "%S+") do
		local a, b = string.match(word, "^([^:]+):([^:]+)$")
		if a then table.insert(duels.pairs, { text = word, a = parse_side(a), b = parse_side(b), rounds = 0, a_wins = 0, b_wins = 0, nobody = 0, lost_a = 0, lost_b = 0, time = 0 }) end
	end
	arena.spectator = true
	fight.stop()
	arena.watch()
	hook()
	for i = 1, 65534 do if level.object_by_id(i) then duels.known[i] = true end end
	local numbers = {}
	for _, k in ipairs({ "contrast", "dispersion", "clumsiness", "delay", "burst", "cover", "visibility" }) do
		for _, w in ipairs({ k, k .. "_novice_k", k .. "_experienced_k" }) do if system_ini():line_exist("ranks_properties", w) then table.insert(numbers, w .. " " .. system_ini():r_string("ranks_properties", w)) end end
	end
	say("series of %d pairs, %d rounds each, limit %d s, weapon %s, %s of %s, %s", #duels.pairs, rounds, duels.limit, duels.gun, duels.section, duels.community, table.concat(numbers, ", "))
	local slots, total, number, dud_time = {}, rounds * #duels.pairs, 0, 0
	for i = 1, math.min(places or 1, #duels.places) do
		table.insert(slots, { place = duels.places[i] })
		if i > 1 then say("place %s : %d of others are sent away", duels.places[i].name, send_away(duels.places[i])) end
	end
	wait(3000)
	while duels.run_id == run_id do
		local busy = 0
		if time_global() > dud_time then dud_time = time_global() + 5000 arena.duds() end
		for _, round in ipairs(slots) do
			if round.start_time then
				step(round)
			elseif number < total and not round.closed then
				number = number + 1
				round.number, round.pair = number, duels.pairs[(number - 1) % #duels.pairs + 1]
				round.swap = math.floor((number - 1) / #duels.pairs) % 2 == 1
				if not begin(round) then round.closed, number = true, number - 1 end
			end
			if round.start_time then busy = busy + 1 end
		end
		if busy == 0 then break end
		wait(150)
	end
	if duels.run_id == run_id then say("series is over") duels.score() end
end
say("loaded")
