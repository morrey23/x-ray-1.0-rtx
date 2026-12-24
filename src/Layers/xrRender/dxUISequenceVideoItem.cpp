#include "stdafx.h"
#include "dxUISequenceVideoItem.h"
#include "dxUIRender.h"

dxUISequenceVideoItem::dxUISequenceVideoItem()
{
	m_texture = 0;
}

void dxUISequenceVideoItem::Copy(IUISequenceVideoItem&_in)
{
	*this = *((dxUISequenceVideoItem*)&_in);
}

void dxUISequenceVideoItem::CaptureTexture()
{
	m_texture = UIRenderImpl.GetActiveTexture();
}