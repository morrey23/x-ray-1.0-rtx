-- a walk through the levels to see whether anything falls : the actor stands in the thickest crowd of the level, whoever lives there does what he does. After military.lua
soak = soak or {}
function soak.go()
	local best, near, place = nil, 0, nil
	local seen = {}
	local sim, here = alife(), game_graph():vertex(db.actor:game_vertex_id()):level_id()
	for i = 1, 65534 do local o = sim:object(i) if o and o.community and o:clsid() == clsid.script_stalker and game_graph():vertex(o.m_game_vertex_id):level_id() == here then seen[o:community()] = (seen[o:community()] or 0) + 1 end end
	for c, n in pairs(seen) do if n > near then best, near = c, n end end
	if best then place = military.crowd(best, 40) end
	if place then
		local o = military.outside(place, 18) or { p = place }
		db.actor:set_actor_position(vector():set(o.p.x, o.p.y + 0.2, o.p.z))
	end
	log(string.format("SOAK %s : most of them %s, %d men", level.name(), tostring(best), near))
end
-- everybody near fights everybody of another faction, so that all that is new gets its turn
function soak.fight()
	local men, beasts = {}, {}
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and i ~= db.actor:id() and n:position():distance_to(db.actor:position()) < 90 then
			if n:clsid() == clsid.script_stalker and n:alive() then table.insert(men, n) elseif IsMonster(n) and n:alive() then table.insert(beasts, n) end
		end
	end
	for k, n in ipairs(men) do
		if n:story_id() > 65000 or n:story_id() == 4294967295 then
			n:set_character_community(k % 2 == 0 and "dolg" or "freedom", 1, k % 2 == 0 and 11 or 12)
			for j, m in ipairs(men) do if (j % 2) ~= (k % 2) then n:make_object_visible_somewhen(m) end end
		end
	end
	log(string.format("SOAK %s : %d men and %d beasts near", level.name(), #men, #beasts))
end
log("SOAK loaded")
