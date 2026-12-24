// DX12: what is bright in the frame, small, for the glow. In alpha how much of it will glow. As bloom_build.ps.
#include "post.hlsli"

[RootSignature(ROOT)]
[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	const float2 place	= float2(id.xy) / GLOW_SIZE + 0.5 / size;
	const float step	= 0.5 / GLOW_SIZE;
	float3 sum = 0;
	for (uint i = 0; i < 4; ++i)
		sum	+= bright.SampleLevel(linear_clamp, place + step * float2(i & 1, i >> 1), 0).rgb;
	sum		/= 8;
	glow_out[id.xy]	= saturate(float4(sum, dot(sum, 1) - threshold));
}
