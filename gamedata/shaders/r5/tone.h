// How light becomes colours of the picture, the same for all that is drawn into it.
static const float	WHITE	= 1.7 * 1.7;	// fWhiteIntensitySQR of tonemap() in common_functions.h

float3 get_pressed(float3 light)	// under white, as tonemap() does it
{
	return light * (1 + light / WHITE) / (1 + light);
}

float3 get_unpressed(float3 color)	// and back
{
	return WHITE * 0.5 * (sqrt((1 - color) * (1 - color) + 4 * color / WHITE) - (1 - color));
}

// The share of what is seen in water, by the cosine of the angle to its normal: the flatter one looks, the more it reflects.
float get_reflected(float cosine)
{
	return pow(0.04 + 0.96 * pow(1 - saturate(cosine), 5), 1 / 2.2);
}
