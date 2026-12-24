// What the passes at the end of the frame share: CPostProcess.
#define ROOT \
	"CBV(b0), " \
	"DescriptorTable(SRV(t0, numDescriptors=12, flags=DATA_VOLATILE), UAV(u0, numDescriptors=7)), " \
	"StaticSampler(s0, filter=FILTER_MIN_MAG_LINEAR_MIP_POINT, addressU=TEXTURE_ADDRESS_CLAMP, addressV=TEXTURE_ADDRESS_CLAMP), " \
	"StaticSampler(s1, filter=FILTER_MIN_MAG_MIP_POINT, addressU=TEXTURE_ADDRESS_CLAMP, addressV=TEXTURE_ADDRESS_CLAMP), " \
	"StaticSampler(s2, filter=FILTER_MIN_MAG_MIP_LINEAR)"

static const float	HDR			= 9;	// def_hdr in common_defines.h: what is bright is kept divided by it
static const uint	GLOW_SIZE	= 256;	// BLOOM_size_X and Y

cbuffer params : register(b0)	// CPostProcess::SParams
{
	float2	size;				// of the frame
	float	threshold;			// of what glows
	float	has_distortion;
	float4	weights[4];			// of the blur along x and along y: 1 to 4 steps away, 5 to 7 and the middle
	float4	focus;				// near, sharp, far, and where the sky is
	float	focus_kernel;		// 0: all is sharp
	float	adaptation;			// of the eye, for this frame
	float	middle_gray;
	float	adapts;				// how far the eye adapts at all
	float	low_luminance;
	float	noise_level;		// of its texture
	float	is_double;
	float	sharpness;			// 0 to 1: what the smoothing has taken away is given back
	float4	color;				// multiplies, and in w what is left without the noise
	float4	gray;				// what makes the brightness, and in w how much colour stays
	float4	brightness;			// is added
	float4	noise_place;		// where it begins and how far it goes over the frame
	float4	first_place;		// the same for the picture, and for the second one of a double view
	float4	second_place;
	float4x4	m_unproject;	// from the screen to the world, the shift of this frame is in it
	float4x4	m_previous;		// from the world to the screen of the last frame, without its shift
	float3	eye;
	uint	is_fresh;			// there is no last frame
	float2	jitter;				// how far the scene was shifted in this frame, in pixels
	float2	unused;
	float3	eye_previous;
};

Texture2D<float4>	image			: register(t0);	// smooth, if that is not off
Texture2D<float4>	bright			: register(t1);	// the same frame, divided by HDR
Texture2D<float4>	distortion		: register(t2);
Texture2D<float4>	position		: register(t3);	// the distance along the view is in z, 0 is the sky
Texture2D<float4>	noise			: register(t4);
Texture2D<float4>	glow			: register(t5);
Texture2D<float4>	glow_between	: register(t6);
Texture2D<float>	luminance		: register(t7);	// of 8 by 8 parts of the frame
Texture2D<float4>	rough			: register(t8);	// as DX11 has drawn it
Texture2D<float>	depth			: register(t9);
Texture2D<float4>	history			: register(t10);	// the smooth picture of the last frame; how many frames it was gathered
Texture2D<float>	history_distance	: register(t11);	// from the eye, in the last frame
RWTexture2D<float4>	glow_out		: register(u0);
RWTexture2D<float4>	glow_between_out	: register(u1);
RWTexture2D<float>	luminance_out	: register(u2);
RWTexture2D<float>	exposure		: register(u3);	// $user$tonemap
RWTexture2D<float4>	finished		: register(u4);
RWTexture2D<float4>	history_out		: register(u5);
RWTexture2D<float>	history_distance_out	: register(u6);

SamplerState	linear_clamp	: register(s0);
SamplerState	point_clamp		: register(s1);
SamplerState	linear_wrap		: register(s2);
