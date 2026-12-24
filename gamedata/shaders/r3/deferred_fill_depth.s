-- R5: DX11 draws nothing of the surfaces, it only has to know how far away they are
function normal		(shader, t_base, t_second, t_detail)
	shader	: begin	("stub_notransform_t","deferred_fill_depth")
			: zb	(true,true)
			: blend	(false,blend.one,blend.zero)
			: fog	(false)
			: dx10stencil	( 	true, cmp_func.always,
								255 , 127, 
								stencil_op.keep, stencil_op.replace, stencil_op.keep)
			: dx10stencil_ref	(1)
			: dx10color_write_enable	(false, false, false, false)

	shader 	: dx10texture	("s_drawn_depth",		"$user$deferred_depth")
end
