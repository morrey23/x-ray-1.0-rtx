-- the menu, as distort.s, but as big as the window: CRender::render_menu of R5
function normal		(shader, t_base, t_second, t_detail)
	shader:begin	("stub_notransform_t","distort")
			: fog	(false)
			: zb 	(false,false)
	shader:dx10texture	("s_base", "$user$window0")
	shader:dx10texture	("s_distort", "$user$window1")

	shader:dx10sampler	("smp_rtlinear");
end
