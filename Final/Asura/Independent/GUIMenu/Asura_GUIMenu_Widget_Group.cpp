// GUI group widget. Renders its children in order, flushing the display after each; non-widget children render with
// the default state. For a group flagged 0x4000 Render switches the widescreen offset off and restores it afterwards.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Widget_Group.h"
#include "Asura_Render.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static inline void SetGroupOffsetForWidescreen(bool bOffset)
{
    if (Asura_Render::s_bOffsetForWidescreen != (unsigned int)bOffset)
        Asura_Render::Platform_FlushDisplay();
    Asura_Render::s_bOffsetForWidescreen = bOffset;
}

Asura_GUIMenu_Widget_Group::Asura_GUIMenu_Widget_Group()
{
    m_uType = ASURA_GUIMENU_TYPEID_WIDGET_GROUP;
    m_bCanBeSelectable = false;
}

Asura_GUIMenu_Widget_Group::~Asura_GUIMenu_Widget_Group()
{
}

static inline bool GroupHidden(const Asura_GUIMenu_Root *pxRoot)
{
    return (pxRoot->m_uFlags & 0x100) != 0;
}

void Asura_GUIMenu_Widget_Group::Render(unsigned int uState)
{
    if (GroupHidden(this))
        return;
    bool bOffsetForWidescreen = Asura_Render::s_bOffsetForWidescreen;
    if ((m_uFlags & 0x4000) && bOffsetForWidescreen)
        SetGroupOffsetForWidescreen(false);
    for (unsigned int u = 0; u < m_uContainerPartsCount; u++) {
        if (m_ppxContainerParts[u]->IsWidget())
            m_ppxContainerParts[u]->Render(uState);
        else
            m_ppxContainerParts[u]->Render(uState | ASURA_GUIMENU_WIDGET_STATE_DEFAULT);
        Asura_Render::Platform_FlushDisplay();
    }
    SetGroupOffsetForWidescreen(bOffsetForWidescreen);
}

Asura_GUIMenu_Root *Asura_GUIMenu_Widget_Group::FindSelectableWidgetAtPos(const Asura_Vector_2 &xPos)
{
    return Asura_GUIMenu_Root::FindSelectableWidgetAtPos(xPos);
}

void Asura_GUIMenu_Widget_Group::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                     unsigned int uVersion)
{
    Asura_GUIMenu_Widget_Base::ReadFromChunkStream(xStream, pxParent, 0xffffffff);
    m_bCanBeSelectable = false;
    ReadAllChildObjects(xStream, this);
}

void Asura_GUIMenu_Widget_Group::SetupDefaultElements()
{
}
