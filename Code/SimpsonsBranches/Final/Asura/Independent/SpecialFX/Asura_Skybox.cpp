// Engine skybox. Six faces and two cloud layers named by the skybox chunk; orientation and colours go to the platform
// through a deferred render setup. Plus a list of skybox objects (shapes or skinned anims) drawn around the camera
// with the fog pulled back.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Skybox.h"
#include "Asura_StringView.h"
#include "Asura_List.h"
#include "Asura_Shape_Instance.h"
#include "Asura_Render.h"
#include "Asura_Fog.h"
#include "Asura_Camera.h"
#include "Asura_RoundToInt.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_String Asura_Skybox::s_axTextureName[8];
float Asura_Skybox::s_fOrientationAroundYAxis;
float Asura_Skybox::s_fRed;
float Asura_Skybox::s_fGreen;
float Asura_Skybox::s_fBlue;
float Asura_Skybox::s_fObjectRed;
float Asura_Skybox::s_fObjectGreen;
float Asura_Skybox::s_fObjectBlue;
bool Asura_Skybox::s_bDrawClouds;
bool Asura_Skybox::s_bUseSecondClouds;
bool Asura_Skybox::s_bBackTextureIsFrontUpsideDown;
bool Asura_Skybox::s_bRightTextureIsLeftUpsideDown;
Asura_List<Asura_Skybox::SkyboxObject> Asura_Skybox::s_xSkyboxObjects;
bool Asura_Skybox::s_bShouldRenderSkyboxObjects = true;

// Set when a texture, the orientation or the colours change; the next render passes them to the platform.
static bool g_bNeedToDoRenderSetup;

void Asura_Skybox::Initialise()
{
    SetColours(40.0f, 40.0f, 40.0f);
    SetObjectColours(255.0f, 255.0f, 255.0f);
    SetOrientationAroundYAxis(0.0f);
    s_bDrawClouds = true;
    s_bUseSecondClouds = false;
    s_bBackTextureIsFrontUpsideDown = false;
    s_bRightTextureIsLeftUpsideDown = false;

    ResetInternal(false);

    Platform_Initialise();
}

void Asura_Skybox::Reset()
{
    ResetInternal(true);
}

// NOTE: always expanded at its call sites. ClearSkyboxObjectList clears the object list and is expanded here too,
// although it's defined last.
inline void Asura_Skybox::ResetInternal(bool bCallPlatformReset)
{
    for (int i = 0; i < ASURA_SKYBOX_NUM_TEXTURES; i++)
    {
        s_axTextureName[i].Clear();
    }

    if (bCallPlatformReset)
    {
        Platform_Reset();
    }

    ClearSkyboxObjectList();
    g_bNeedToDoRenderSetup = true;
}

void Asura_Skybox::Shutdown()
{
    ResetInternal(false);
    Platform_Shutdown();
}

void Asura_Skybox::Render()
{
    if (Asura_Render::s_abSystemEnabled[ASURA_RENDER_SYSTEM_SKYBOX])
    {
        if (g_bNeedToDoRenderSetup)
        {
            Platform_DoRenderSetup();
            g_bNeedToDoRenderSetup = false;
        }

        Platform_Render();

        if (s_bShouldRenderSkyboxObjects)
        {
            bool bModifyFog = Platform_ShouldModifyFogForSkyboxObjects();

            // The fog settings in force, restored after the objects are drawn.
            bool bOldFogEnabled = Asura_Fog::IsFogEnabled(), bOldGraphFogEnabled = Asura_Fog::IsGraphFogEnabled();
            float fOldFarPlane = Asura_Fog::GetFogFarPlane();
            float fOldFarPlaneValue = Asura_Fog::GetFogValueAtFarPlane();

            if (bModifyFog)
            {
                if (bOldFogEnabled)
                {
                    // Object fog = skybox blend factor only, from the camera outwards.
                    Asura_Fog::EnableFog(true);
                    Asura_Fog::EnableGraphFog(false);
                    Asura_Fog::SetFogFarPlane(0.0f);
                    Asura_Fog::SetFogValueAtFarPlane(Asura_Fog::GetSkyboxFogBlendFactor());
                }
            }

            Asura_List_It<SkyboxObject> xIt(s_xSkyboxObjects);
            while (!xIt.Done())
            {
                SkyboxObject *pxObject = xIt.GetCurrent();
                if (!pxObject->m_pxShapeInst)
                {
                    // The shape instance is made the first time the object is drawn.
                    pxObject->m_pxShapeInst = new Asura_Shape_Instance;
                    const unsigned int &uAnimID = pxObject->m_uAnimID;
                    if (!uAnimID)
                    {
                        pxObject->m_pxShapeInst->SetShape(pxObject->m_uShapeOrSkinID);
                    }
                    else
                    {
                        pxObject->m_pxShapeInst->SetSkinAndAnimID(pxObject->m_uShapeOrSkinID, pxObject->m_uAnimID,
                                                                  pxObject->m_iAnimFlags, 0.0f);
                    }

                    unsigned int uShapeFlags = 67;
                    if (pxObject->m_bFullBright) uShapeFlags |= 128;
                    pxObject->m_pxShapeInst->m_uFlags = uShapeFlags;
                    pxObject->m_pxShapeInst->Platform_SetAmbientRGB(RoundToInt(s_fObjectRed / 2.0f), RoundToInt(s_fObjectGreen / 2.0f), RoundToInt(s_fObjectBlue / 2.0f), 255);
                }

                // Placed relative to the camera, so they never get closer.
                Asura_Vector_3 xPosition = pxObject->m_xPosition;
                xPosition += Asura_Camera::GetPosition();
                pxObject->m_pxShapeInst->SetNewPosAndOri(xPosition, pxObject->m_xOrientation);
                pxObject->m_pxShapeInst->Render(0);
                xIt.Next();
            }

            if (bModifyFog)
            {
                Asura_Fog::SetFogFarPlane(fOldFarPlane);
                Asura_Fog::SetFogValueAtFarPlane(fOldFarPlaneValue);
                Asura_Fog::EnableFog(bOldFogEnabled);
                Asura_Fog::EnableGraphFog(bOldGraphFogEnabled);
            }
        }
    }
}

void Asura_Skybox::SetTexture(const char *szName, int iFace)
{
    s_axTextureName[iFace] = szName;
    g_bNeedToDoRenderSetup = true;
}

void Asura_Skybox::SetOrientationAroundYAxis(float fAngle)
{
    s_fOrientationAroundYAxis = fAngle;
    g_bNeedToDoRenderSetup = true;
}

void Asura_Skybox::SetColours(float fRed, float fGreen, float fBlue)
{
    s_fRed = fRed;
    s_fGreen = fGreen;
    s_fBlue = fBlue;
    g_bNeedToDoRenderSetup = true;
}

// The objects' ambient light is half the object colour.
void Asura_Skybox::SetObjectColours(float fRed, float fGreen, float fBlue)
{
    s_fObjectRed = fRed;
    s_fObjectGreen = fGreen;
    s_fObjectBlue = fBlue;

    Asura_List_It<SkyboxObject> xIt(s_xSkyboxObjects);
    while (!xIt.Done())
    {
        if (xIt.GetCurrent()->m_pxShapeInst)
        {
            xIt.GetCurrent()->m_pxShapeInst->Platform_SetAmbientRGB(RoundToInt(s_fObjectRed / 2.0f), RoundToInt(s_fObjectGreen / 2.0f), RoundToInt(s_fObjectBlue / 2.0f), 255);
        }
        xIt.Next();
    }
}

void Asura_Skybox::SetBackTextureIsFrontUpsideDown(bool bUpsideDown)
{
    s_bBackTextureIsFrontUpsideDown = bUpsideDown;
    g_bNeedToDoRenderSetup = true;
}

void Asura_Skybox::SetRightTextureIsLeftUpsideDown(bool bUpsideDown)
{
    s_bRightTextureIsLeftUpsideDown = bUpsideDown;
    g_bNeedToDoRenderSetup = true;
}

// Deletes every skybox object (and its shape instance) and empties the list.
void Asura_Skybox::ClearSkyboxObjectList()
{
    Asura_List_It<SkyboxObject> xIt(s_xSkyboxObjects);
    while (!xIt.Done())
    {
        delete xIt.GetCurrent();
        xIt.DeleteCurrent();
    }
}
