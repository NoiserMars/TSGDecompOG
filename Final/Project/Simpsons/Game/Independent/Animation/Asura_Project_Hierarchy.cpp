// Project hierarchy rendering hooks. Skins draw with the animation's alpha and texture-animation ID, hierarchies
// with just the texture-animation ID. No animation-state hash conversion in this project.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_Hierarchy_Skin.h"
#include "Asura_Animation.h"
#include "Asura_AnimTable_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Hierarchy_System::Project_RenderSkin(const Asura_Animation *pxAnimation, unsigned int uCamVisFlags,
                                                unsigned int uRenderFlags, const Asura_Vector_3 &xLightDirection,
                                                float fAlpha)
{
    Platform_RenderSkin(pxAnimation, pxAnimation->m_xRGBA.m_fA, pxAnimation->m_iAnimTexID, uCamVisFlags, uRenderFlags,
                        xLightDirection, fAlpha, 0);
}

void Asura_Hierarchy_System::Project_Initialise()
{
}

void Asura_Hierarchy_System::Project_Shutdown()
{
}

void Asura_Hierarchy_System::Project_Reset()
{
}

void Asura_Hierarchy_System::Project_RenderHierarchy(const Asura_Animation *pxAnimation, unsigned int uCamVisFlags,
                                                     unsigned int uRenderFlags, const Asura_Vector_3 &xLightDirection,
                                                     float fAlpha)
{
    Platform_RenderHierarchy(pxAnimation, uCamVisFlags, uRenderFlags, xLightDirection, fAlpha, pxAnimation->m_iAnimTexID,
                             0);
}

Asura_Hierarchy_Skin *Asura_Hierarchy_System::Project_AllocateSkin()
{
    return new Asura_Hierarchy_Skin;
}

int Asura_AnimTable_System::Project_ConvertHashToAnimState(unsigned int uHash)
{
    return 0;
}
