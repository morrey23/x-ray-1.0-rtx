-- the surface of water for the rays of R5: its normal with the waves, and the distance from the eye
function normal                (shader, t_base, t_second, t_detail)
	shader	:begin		("water_soft","water_mirror")
			:sorting	(2, false)
			:blend		(false,blend.one,blend.zero)
			:zb			(true,false)
			:fog		(false)

	shader:dx10texture	("s_nmap",		"water\\water_normal")

	shader:dx10sampler	("smp_base")
end
