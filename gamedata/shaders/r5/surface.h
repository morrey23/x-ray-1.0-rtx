// What a surface is made of and how it answers to light: for all that lights the pixels of the frame.

// How a material answers, as in the table $user$material: r4_rendertarget.cpp. x is the light on it, y its shine.
float2 get_answer(uint kind, float along, float half_way)
{
	const float s	= (half_way + 0.0001) * pow(along, 1 / 32.0);
	if (kind == 0)
		return float2(pow(along, 0.75), pow(s, 16) * 0.5);
	if (kind == 1)
		return float2(pow(along, 0.9), pow(s, 24));
	if (kind == 2)
		return float2(along, pow(s * 1.01, 128));
	const float a	= abs(1 - abs(0.05 * sin(33 * along) + along - s));
	const float b	= abs(1 - abs(0.05 * cos(33 * along * s) + along - s));
	const float c	= abs(1 - abs(along - s));
	return float2(along, pow(max(max(a, b), c), 24) * pow(along, 1 / 7.0));
}

float2 get_answer(float material, float along, float half_way)
{
	const float at	= clamp(material * 4 - 0.5, 0, 3);
	along		= saturate(along);
	half_way	= saturate(half_way);
	return saturate(lerp(get_answer(uint(at), along, half_way), get_answer(min(uint(at) + 1, 3), along, half_way), frac(at)));
}

// gbuf_unpack_hemi and gbuf_unpack_mtl in common_functions.h
void unpack(float both, out float hemi, out float material)
{
	const uint bits	= asuint(both);
	hemi		= ((bits >> 13) & 255) / 254.8;
	material	= (((bits >> 21) & 15) + (bits & 0x8000 ? 16 : 0)) / 31.0 * 1.333333333;
}
