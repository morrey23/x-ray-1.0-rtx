// DX11: the depth buffer cannot be shared with DX12, a plain texture can.
Texture2D<float>	depth	: register(t0);
RWTexture2D<float>	copy	: register(u0);

[numthreads(8, 8, 1)]
void main(uint3 id : SV_DispatchThreadID)
{
	copy[id.xy] = depth[id.xy];
}
