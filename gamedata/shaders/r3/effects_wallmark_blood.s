-- blood of R5: as effects_wallmark, but it covers what lies under it and is wet: the gloss of the frame lies in alpha
function normal(shader, t_base, t_second, t_detail)
	shader:begin("effects_wallmark","wallmark_blood")
		: blend		(true,blend.one,blend.srccolor2)
		: zb 		(true,false)
	shader:dx10texture	("s_base", t_base)
	shader:dx10sampler	("smp_base")
	shader:dx10color_write_enable( true, true, true, true)
end
