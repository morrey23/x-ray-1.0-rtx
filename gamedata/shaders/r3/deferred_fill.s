-- R5: what CDeferred has drawn goes into the buffers of DX11, with its depth and with the mark that something is there
function normal		(shader, t_base, t_second, t_detail)
	shader	: begin	("stub_notransform_t","deferred_fill")
			: zb	(true,true)
			: blend	(false,blend.one,blend.zero)
			: fog	(false)
			: dx10stencil	( 	true, cmp_func.always,
								255 , 127, 
								stencil_op.keep, stencil_op.replace, stencil_op.keep)
			: dx10stencil_ref	(1)

	shader 	: dx10texture	("s_drawn_position",	"$user$deferred_position")
	shader 	: dx10texture	("s_drawn_color",		"$user$deferred_color")
	shader 	: dx10texture	("s_drawn_depth",		"$user$deferred_depth")
end
