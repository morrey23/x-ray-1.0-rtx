-- who has a PDA and whether it lies in the slot : 7 is PDA_SLOT
local all, has, slot = 0, 0, 0
for i = 1, 65534 do
	local n = level.object_by_id(i)
	if n and IsStalker(n) and n:alive() and n:id() ~= db.actor:id() then
		all = all + 1
		if n:object("device_pda") then has = has + 1 end
		if n:item_in_slot(7) then slot = slot + 1 end
	end
end
log(string.format("PDA_CHECK men %d, with a PDA %d, in the slot %d; actor : pda %s, in the slot %s", all, has, slot,
	tostring(db.actor:object("device_pda") ~= nil), tostring(db.actor:item_in_slot(7) ~= nil)))
