// GUI element base: a root with dimensions. Renders (unless hidden) over its world position + dimensions; contains a
// point inside that rect; passes whispers to its container parts until one handles them. Reads its dimensions after
// the root's data when its local chunk version is current.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Element_Base.h"
#include "Asura_Vector_2.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Element_Base::Asura_GUIMenu_Element_Base()
{
    m_xDims.height = 0.0f;
    m_xDims.width = 0.0f;
    m_uFlags = 0x443f;
}

Asura_GUIMenu_Element_Base::~Asura_GUIMenu_Element_Base()
{
}

void Asura_GUIMenu_Element_Base::Update(float fElapsedTime)
{
    Asura_GUIMenu_Root::Update(fElapsedTime);
}

void Asura_GUIMenu_Element_Base::Render(unsigned int uState)
{
    if (m_uFlags & 0x100)
        return;
    float fX0, fY0, fX1, fY1;
    GetWorldPos(&fX0, &fY0, 0);
    Asura_GUIMenu_Dims xDims = GetDims();
    fX1 = fX0 + xDims.width;
    fY1 = fY0 + xDims.height;
    Render(uState, fX0, fY0, fX1, fY1);
}

void Asura_GUIMenu_Element_Base::Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1)
{
}

void Asura_GUIMenu_Element_Base::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Root::Copy(pxSource);
    SetDims(((const Asura_GUIMenu_Element_Base *)pxSource)->GetDims());
}

Asura_GUIMenu_Dims Asura_GUIMenu_Element_Base::GetDims() const
{
    return m_xDims;
}

void Asura_GUIMenu_Element_Base::SetDims(float fWidth, float fHeight)
{
    m_xDims.width = fWidth;
    m_xDims.height = fHeight;
}

void Asura_GUIMenu_Element_Base::SetDims(const Asura_GUIMenu_Dims &xDims)
{
    SetDims(xDims.width, xDims.height);
}

void Asura_GUIMenu_Element_Base::SetDims(const Asura_GUIMenu_Dims *pxDims)
{
    SetDims(pxDims->width, pxDims->height);
}

bool Asura_GUIMenu_Element_Base::ContainsPos(const Asura_Vector_2 &xPos) const
{
    if (m_uFlags & 0x100)
        return false;
    float fX0, fY0;
    GetWorldPos(&fX0, &fY0, 0);
    Asura_GUIMenu_Dims xDims = GetDims();
    float fX1 = fX0 + xDims.width;
    float fY1 = fY0 + xDims.height;
    if (fX0 > xPos.x)
        return false;
    if (fX1 < xPos.x)
        return false;
    if (fY0 > xPos.y)
        return false;
    return !(fY1 < xPos.y);
}

bool Asura_GUIMenu_Element_Base::Whisper(const Asura_Message_GUIMenu_Notify *pxNotify)
{
    bool bProcessed = false;
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        bProcessed = m_ppxContainerParts[u]->Whisper(pxNotify);
        if (bProcessed == true)
            break;
    }
    return bProcessed;
}

void Asura_GUIMenu_Element_Base::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                     unsigned int uVersion)
{
    Asura_GUIMenu_Root::ReadFromChunkStream(xStream, pxParent, 0xffffffff);
    unsigned int uLocalChunkVersion = ReadVersionNumber(xStream);
    if (CheckVersionNumber(uLocalChunkVersion, ASURA_GUIMENU_CHUNK_TYPE_ELEMENT_BASE) == true) {
        xStream >> m_xDims.width;
        xStream >> m_xDims.height;
    }
}
