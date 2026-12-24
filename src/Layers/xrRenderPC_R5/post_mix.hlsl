// DX12: the finished picture. What combine_2_naa.ps and postprocess.ps did one after the other: the hot air that bends the
// view, the focus, the glow, then the effects that the game lays over all of it.
#include "post.hlsli"

static const float	SKY	= 0.0001;	// a distance below it

float get_blur(float distance)
{
	if (distance <= SKY)
		distance	= focus.w;
	const float away	= distance - focus.y;
	const float blur	= saturate(away / (focus.z - focus.y)) + saturate(away / (focus.x - focus.y));
	return blur * blur;
}

float3 get_focused(float2 place)
{
	const float3 sharp	= image.SampleLevel(linear_clamp, place, 0).rgb;
	const float2 scale	= 0.5 / float2(1024, 768) * focus_kernel * get_blur(position.SampleLevel(point_clamp, place, 0).z);
	if (all(scale * size < 0.5))	// every sample would fall into the same pixel
		return sharp;

	static const float2 disk[12]	= {
		float2(-0.326212, -0.405810), float2(-0.840144, -0.073580), float2(-0.695914, 0.457137), float2(-0.203345, 0.620716),
		float2(0.962340, -0.194983), float2(0.473434, -0.480026), float2(0.519456, 0.767022), float2(0.185461, -0.893124),
		float2(0.507431, 0.064425), float2(0.896420, 0.412458), float2(-0.321940, -0.932615), float2(-0.791559, -0.597710)
	};
	float3 sum	= sharp;
	float count	= 1;
	for (uint i = 0; i < 12; ++i)
	{
		const float2 other	= place + disk[i] * scale;
		const float share	= get_blur(position.SampleLevel(point_clamp, other, 0).z);	// what is sharp does not flow into it
		sum		+= image.SampleLevel(point_clamp, other, 0).rgb * share;
		count	+= share;
	}
	return sum / count;
}

float3 get_picture(float2 place)
{
	float hazy	= 0;
	if (has_distortion > 0)
	{
		const float3 bent	= distortion.SampleLevel(point_clamp, place, 0).xyz;
		const float2 other	= place + (bent.xy - 127.0 / 255) * 0.05;	// def_distort in common_defines.h
		hazy	= bent.z;
		// not from what stands in front of the hot air
		if (position.SampleLevel(point_clamp, other, 0).z + 0.001 >= position.SampleLevel(point_clamp, place, 0).z)
			place	= other;
	}
	const float4 light	= glow.SampleLevel(linear_clamp, place, 0);
	return saturate(lerp(get_focused(place), light.rgb * HDR, hazy) + light.rgb * light.a);
}

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	if (any(id.xy >= uint2(size)))
		return;
	const float2 part	= id.xy / size;		// of the frame
	float3 picture		= get_picture(first_place.xy + part * first_place.zw);
	if (is_double > 0)
		picture	= (picture + get_picture(second_place.xy + part * second_place.zw)) * 0.5;

	picture	= lerp(dot(picture, gray.rgb), picture, gray.w);
	if (color.w < 1)
		picture	= lerp(picture * noise.SampleLevel(linear_wrap, noise_place.xy + part * noise_place.zw, noise_level).rgb * 2, picture, color.w);
	finished[id.xy]	= float4(saturate((picture * color.rgb + brightness.rgb) * 2), 1);
}
