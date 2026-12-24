-- what flies in the wind, as a part of the scene: CEffect_Wind
function normal		(shader, t_base, t_second, t_detail)
	shader	: begin	("deffer_wind","deffer_wind")
			: zb	(true,true)
			: blend	(false,blend.one,blend.zero)
			: fog	(false)
-- without the mark in the stencil the light leaves these pixels to the sky
			: dx10stencil	( 	true, cmp_func.always,
								255 , 127, 
								stencil_op.keep, stencil_op.replace, stencil_op.keep)
			: dx10stencil_ref	(1)

	shader 	: dx10texture	("s_base", t_base)
	shader 	: dx10sampler	("smp_base")
end
