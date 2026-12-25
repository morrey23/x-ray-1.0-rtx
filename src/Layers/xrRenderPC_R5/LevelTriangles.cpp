#include "stdafx.h"
#include "LevelTriangles.h"
#include "Layers/xrRender/FVisual.h"
#include "Layers/xrRender/FProgressive.h"
#include "Layers/xrRender/FTreeVisual.h"

bool SLevelTriangles::Find(const dxRender_Visual* visual)
{
    const FTreeVisual* tree = dynamic_cast<const FTreeVisual*>(visual);
    const Fvisual* usual = dynamic_cast<const Fvisual*>(visual);
    const IRender_Mesh* source = tree;
    if (usual)
        source = usual;
    if (!source)
        return false;

    vb = source->vb;
    ib = source->ib;
    if (vb >= RImplementation.nDC.size())
        return false;

    first_vertex = source->vBase;
    vertex_count = source->vCount;
    first = source->iBase;
    count = source->iCount;
    details = nullptr;
    if (const FProgressive* progressive = dynamic_cast<const FProgressive*>(visual))
        details = &progressive->nSWI;
    else if (const FTreeVisual_PM* progressive = dynamic_cast<const FTreeVisual_PM*>(visual))
        details = progressive->pSWI;
    if (details)
    {
        first += details->sw[0].offset;
        count = details->sw[0].num_tris * 3;
    }
    format = RImplementation.getVB_Format(vb);
    stride = (u32)FVF::ComputeVertexSize(format, 0);
    return true;
}
