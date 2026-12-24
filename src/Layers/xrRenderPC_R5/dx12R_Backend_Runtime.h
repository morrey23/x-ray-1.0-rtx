#ifndef	dx12R_Backend_Runtime_included
#define	dx12R_Backend_Runtime_included
#pragma once

// HW12 draws in R5, and CBackend has only the matrices left. What the shared code still tells it goes nowhere: there is no device behind it.
IC void CBackend::set_xform(u32, const Fmatrix&)	{}
IC void CBackend::set_RT(ID3DRenderTargetView*, u32)	{}
IC void CBackend::set_ZB(ID3DDepthStencilView*)	{}
IC void CBackend::set_Format(SDeclaration*)	{}
IC void CBackend::set_PS(ID3DPixelShader*, LPCSTR)	{}
IC void CBackend::set_GS(ID3DGeometryShader*, LPCSTR)	{}
IC void CBackend::set_HS(ID3D11HullShader*, LPCSTR)	{}
IC void CBackend::set_DS(ID3D11DomainShader*, LPCSTR)	{}
IC void CBackend::set_CS(ID3D11ComputeShader*, LPCSTR)	{}
ICF bool CBackend::is_TessEnabled()	{ return false; }
IC void CBackend::set_VS(ID3DVertexShader*, LPCSTR)	{}
IC void CBackend::set_Vertices(ID3DVertexBuffer*, u32)	{}
IC void CBackend::set_Indices(ID3DIndexBuffer*)	{}
IC void CBackend::Render(D3DPRIMITIVETYPE, u32, u32, u32, u32, u32)	{}
IC void CBackend::Render(D3DPRIMITIVETYPE, u32, u32)	{}
IC void CBackend::set_Geometry(SGeometry*)	{}
IC void CBackend::set_Scissor(Irect*)	{}
IC void CBackend::set_Stencil(u32, u32, u32, u32, u32, u32, u32, u32)	{}
IC void CBackend::set_Z(u32)	{}
IC void CBackend::set_ZFunc(u32)	{}
IC void CBackend::set_AlphaRef(u32)	{}
IC void CBackend::set_ColorWriteEnable(u32)	{}
IC void CBackend::set_CullMode(u32)	{}
IC void CBackend::set_VS(ref_vs&)	{}
IC void CBackend::set_VS(SVS*)	{}
IC void CBackend::set_Constants(R_constant_table*)	{}

#endif
