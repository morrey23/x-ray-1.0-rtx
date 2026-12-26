-- who has grenades : of all the people around, and three for each of fight.lua's
local all, with = 0, 0
for i = 1, 65534 do
	local o = level.object_by_id(i)
	if o and o:clsid() == clsid.script_stalker and o:alive() then
		all = all + 1
		if o:object("grenade_f1") or o:object("grenade_rgd5") then with = with + 1 end
	end
end
log(string.format("GREN people %d, with grenades %d", all, with))
for _, id in ipairs(fight.ids) do
	local n = level.object_by_id(id)
	if n and not n:object("grenade_f1") then for i = 1, 3 do alife():create("grenade_f1", n:position(), n:level_vertex_id(), n:game_vertex_id(), id) end end
end
