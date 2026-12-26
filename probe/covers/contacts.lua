-- puts the actor beside the nearest man and tells who has a PDA and whether it lies in the slot : 7 is PDA_SLOT
local all, has, slot, near, best, bd = 0, 0, 0, 0
local a = db.actor:position()
for i = 1, 65534 do
	local n = level.object_by_id(i)
	if n and IsStalker(n) and n:alive() and n:id() ~= db.actor:id() then
		all = all + 1
		if n:object("device_pda") then has = has + 1 end
		if n:item_in_slot(7) then slot = slot + 1 end
		local d = n:position():distance_to(a)
		if d > 15 and (not bd or d < bd) then best, bd = n, d end
	end
end
if best then
	local p = best:position()
	for i = 1, 65534 do
		local n = level.object_by_id(i)
		if n and IsStalker(n) and n:alive() and n:id() ~= db.actor:id() and n:position():distance_to(p) < 60 then near = near + 1 end
	end
	db.actor:set_actor_position(vector():set(p.x + 1, p.y, p.z + 1))
end
log(string.format("PDA_CHECK men %d, with a PDA %d, in the slot %d, near the new place of the actor %d", all, has, slot, near))
