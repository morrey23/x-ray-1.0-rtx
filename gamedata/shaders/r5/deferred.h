// What the shaders of CDeferred share: the bindings and what goes from the corners to the pixels.
#define ROOT "RootConstants(num32BitConstants=24, b0), CBV(b1), SRV(t0, visibility=SHADER_VISIBILITY_VERTEX), " \
	"DescriptorTable(SRV(t0, space=1, numDescriptors=unbounded, flags=DESCRIPTORS_VOLATILE)), " \
	"StaticSampler(s0, filter=FILTER_ANISOTROPIC, maxAnisotropy=16), " \
	"StaticSampler(s1, filter=FILTER_MIN_MAG_MIP_LINEAR, addressU=TEXTURE_ADDRESS_CLAMP, addressV=TEXTURE_ADDRESS_CLAMP)"

cbuffer draw : register(b0)		// CDeferred::SDraw
{
	uint	first;				// byte of the first corner
	uint	stride;
	uint	place_offset;		// of the texture, from the start of a corner
	uint	light_offset;		// and of the light map
	uint	base;				// textures
	uint	bump;
	uint	bump_rest;			// what the packing of the first one has lost: name#
	uint	detail;				// of the ground: how much there is of each of the four
	uint	detail_bump;
	uint	detail_bump_rest;
	uint	light_map;
	uint	mode;
	float	material;
	float	detail_scale;
	float2	unused;
	uint4	grounds;			// four that the ground is mixed of, and their bumps
	uint4	ground_bumps;
};
static const uint	BUMP		= 1;	// in mode
static const uint	DETAIL		= 2;
static const uint	DETAIL_BUMP	= 4;
static const uint	LIGHT_MAP	= 8;	// it tells how much of the sky there is, not the corners
static const uint	PARALLAX	= 16;	// near: what is higher hides what lies behind it

cbuffer frame : register(b1)	// CDeferred::SParams
{
	float4x4	m_view_project;	// shifted as the scene of this frame
	float4x4	m_view;
	float		mip_bias;
	float		height;			// that the bumps have in the texture: r2_parallax_h
};

Texture2D<float4>	textures[]	: register(t0, space1);
SamplerState	smooth_wrap		: register(s0);
SamplerState	linear_clamp	: register(s1);

struct surface_point
{
	float2	place		: TEXCOORD0;
	float2	light_place	: TEXCOORD1;
	float4	to_eye		: TEXCOORD2;	// where it is as the eye sees it; in w how much of the sky there is
	float3	right		: TEXCOORD3;	// lines of the matrix from the bumps to the view
	float3	up			: TEXCOORD4;
	float3	ahead		: TEXCOORD5;
	float4	position	: SV_Position;
};
