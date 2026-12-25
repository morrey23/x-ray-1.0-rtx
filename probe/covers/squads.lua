local sim, homeless, men, wait_c, alone = alife(), 0, 0, 0, 0
local by = {}
for i = 1, 65534 do
	local o = sim:object(i)
	if o and o:clsid() == clsid.script_stalker and o:alive() then
		local c = sim_squad.commander(o)
		if c then
			men = men + 1
			if o:smart_terrain_id() == 65535 then
				homeless = homeless + 1
				if c.id ~= o.id then wait_c = wait_c + 1 end
				if c.id == o.id then
					local n = 0
					for j = 1, 65534 do local s = sim:object(j) if s and s.gulag and s.enabled and s:enabled(o) then n = n + 1 end end
					local k = o:community() .. " can go to " .. (n > 3 and "many" or n)
					by[k] = (by[k] or 0) + 1
				end
			end
		end
	end
	if i > 65533 then log(string.format("CHECK squad men %d, without a camp %d, of them wait for the commander %d", men, homeless, wait_c)) end
end
for k, v in pairs(by) do log("CHECK commanders : " .. k .. " : " .. v) end
