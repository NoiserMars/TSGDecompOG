// GUI animation element: skinned model drawn inside its screen rect. Creates the animation from its skin on first
// update and turns it by its rotation speed. Renders through a temporary camera (viewing area = the rect, FOV =
// FOV / zoom, looking down +z from the camera offset), then restores the previous camera. SetupAnimation sits between
// Copy and Render; Update inlines it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Element_Animation.h"
#include "Asura_Animation.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Hierarchy_Skin.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_Camera.h"
#include "Asura_Viewport.h"
#include "Asura_Render.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Defaults: no animation or skin, FOV 0.654, zoom 1.
Asura_GUIMenu_Element_Animation::Asura_GUIMenu_Element_Animation()
    : m_pxAnimation(0),
      m_uSkinID(0),
      m_uAnimID(0),
      m_uAnimFlags(1),
      m_fFOVAngle(0.654f),
      m_fZoomLevel(1.0f),
      m_xCameraOffset(0.0f, 0.0f, -1.0f),
      m_xRenderOrient(0.0f, 0.0f, 0.0f),
      m_xRotationSpeed(0.0f, 0.0f, 0.0f)
{
    m_uType = ASURA_GUIMENU_TYPEID_ELEMENT_ANIMATION;
}

Asura_GUIMenu_Element_Animation::~Asura_GUIMenu_Element_Animation()
{
    delete m_pxAnimation;
}

// Sets the animation up from the skin if there isn't one yet, then turns it by the rotation speed.
void Asura_GUIMenu_Element_Animation::Update(float fElapsedTime)
{
    Asura_GUIMenu_Element_Base::Update(fElapsedTime);

    if (!m_pxAnimation)
        SetupAnimation();

    m_xRenderOrient += m_xRotationSpeed * fElapsedTime;
}

// Copies the settings member by member; the animation pointer isn't copied.
void Asura_GUIMenu_Element_Animation::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Element_Base::Copy(pxSource);

    const Asura_GUIMenu_Element_Animation *pxSourceAnim = (const Asura_GUIMenu_Element_Animation *)pxSource;

    m_uSkinID = pxSourceAnim->m_uSkinID;
    m_uAnimID = pxSourceAnim->m_uAnimID;
    m_uAnimFlags = pxSourceAnim->m_uAnimFlags;
    m_fFOVAngle = pxSourceAnim->m_fFOVAngle;
    m_fZoomLevel = pxSourceAnim->m_fZoomLevel;
    m_xCameraOffset = pxSourceAnim->m_xCameraOffset;
    m_xRenderOrient = pxSourceAnim->m_xRenderOrient;
    m_xRotationSpeed = pxSourceAnim->m_xRotationSpeed;
}

void Asura_GUIMenu_Element_Animation::SetupAnimation()
{
    delete m_pxAnimation;
    m_pxAnimation = 0;
    if (m_uSkinID) {
        m_pxAnimation = new Asura_Animation(m_uSkinID);
        if (m_uAnimID)
            PlayAnim(m_uAnimID, m_uAnimFlags);
    }
}

// Renders with culling off and z writes on through a camera looking down +z at the element's rect, then restores the
// previous camera, FOV and culling.
void Asura_GUIMenu_Element_Animation::Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1)
{
    Asura_GUIMenu_Element_Base::Render(uState, fX0, fY0, fX1, fY1);

    if (!m_pxAnimation || (m_uFlags & 0x100))
        return;

    Asura_Matrix_3x3 xOriMat;

    Asura_Render::Platform_FlushDisplay();

    Asura_Render::Platform_AllowFullScreenRendering();
    Asura_Render::Platform_ClearZBuffer();

    float fHeight = fY1 - fY0;
    float fWidth = fX1 - fX0;

    Asura_Vector_2 xExtent(fWidth / Asura_Viewport::Width, fHeight / Asura_Viewport::Height);
    Asura_Vector_2 xCentrePos(fX0 / Asura_Viewport::Width, fY0 / Asura_Viewport::Height);
    xCentrePos.x += xExtent.x * 0.5f;
    xCentrePos.y += xExtent.y * 0.5f;

    Asura_ViewingArea xView(xExtent.x, xExtent.y, xCentrePos.x - xExtent.x * 0.5f, xCentrePos.y - xExtent.y * 0.5f);
    Asura_ViewingArea xViewBackup = Asura_Camera::s_pxCurrentCamera->ViewingArea;
    Asura_Vector_3 xPositionBackup = Asura_Camera::s_pxCurrentCamera->Position;
    Asura_Matrix_3x3 xOrientationBackup = Asura_Camera::s_pxCurrentCamera->Orientation;

    float fOldFOV = Asura_Camera::s_pxCurrentCamera->HalfFieldOfViewX * 2.0f;
    Asura_Camera::SetHorizontalFieldOfView(m_fFOVAngle / m_fZoomLevel, xExtent.x / xExtent.y);

    Asura_Vector_3 xDirection(0.0f, 0.0f, 1.0f);

    Asura_Camera::SetPosition(m_xCameraOffset);
    Asura_Maths::OrientationFromDirection(xOriMat, xDirection);
    Asura_Camera::SetOrientation(xOriMat);
    Asura_Camera::SetViewingArea(xView);

    Asura_Render::Platform_ApplyCameraSettings();

    Asura_Vector_3 xSkinDirection = -xDirection;
    Asura_Maths::OrientationFromDirection(xOriMat, xSkinDirection);

    Asura_Matrix_3x3 xRotateMatrix;
    m_xRenderOrient.ToMatrix(xRotateMatrix);
    xOriMat = xOriMat * xRotateMatrix;

    bool bCullingWasEnabled = !Asura_Hierarchy_System::s_bNoCulling;
    Asura_Hierarchy_System::s_bNoCulling = true;
    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(true);

    m_pxAnimation->Update(Asura_Vector_3(0.0f, 0.0f, 0.0f), xOriMat, Asura_Timers::GetFrameTime(), 0x70000000);

    Asura_Render::CurrentStates.RequestZBufferWriteEnabled(false);
    Asura_Hierarchy_System::s_bNoCulling = bCullingWasEnabled;
    Asura_Camera::SetViewingArea(xViewBackup);
    Asura_Camera::SetHorizontalFieldOfView(fOldFOV, 1.0f);
    Asura_Camera::SetPosition(xPositionBackup);
    Asura_Camera::SetOrientation(xOrientationBackup);

    Asura_Render::Platform_ApplyCameraSettings();
    Asura_Render::Platform_FlushDisplay();

    Asura_Render::Platform_AllowFullScreenRendering();
}

// Reads skin and animation by version, the camera, the rotation speed (version 2) and the export flag (version 3; read
// and discarded), then the children.
void Asura_GUIMenu_Element_Animation::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                                          unsigned int uChunkVersion)
{
    Asura_GUIMenu_Element_Base::ReadFromChunkStream(xStream, pxParentObject, 0xFFFFFFFF);

    delete m_pxAnimation;
    m_pxAnimation = 0;

    if (uChunkVersion == 0) {
        xStream >> m_uSkinID;
        if (m_uSkinID) {
            xStream >> m_uAnimID;
            xStream >> m_uAnimFlags;
        }
    } else {
        xStream >> m_uSkinID;
        xStream >> m_uAnimID;
        xStream >> m_uAnimFlags;
    }

    xStream >> m_fFOVAngle;
    xStream >> m_fZoomLevel;
    xStream >> m_xCameraOffset;
    xStream >> m_xRenderOrient;

    if (uChunkVersion >= 2)
        xStream >> m_xRotationSpeed;

    if (uChunkVersion >= 3) {
        bool bExportData = false;
        xStream >> bExportData;
    }

    ReadAllChildObjects(xStream, this);
}

// Controller keyed by the element's hash ID (m_uHashID). Playing another animation -> destroyed; playing this one with
// other flags -> restarted with the new flags; otherwise a new controller is created and started.
void Asura_GUIMenu_Element_Animation::PlayAnim(unsigned int uAnimID, unsigned int uAnimFlags)
{
    if (m_pxAnimation) {
        Asura_AnimationController_Animation *pxAnimCtrl = m_pxAnimation->GetControllerAnimationFromHash(m_uHashID);
        if (pxAnimCtrl && uAnimID != pxAnimCtrl->m_uAnimationHash) {
            m_pxAnimation->DestroyController(m_uHashID);
            pxAnimCtrl = 0;
        }

        if (pxAnimCtrl) {
            if (uAnimFlags != pxAnimCtrl->m_uFlags) {
                pxAnimCtrl->ChangeState(Asura_AnimationController_Animation::FINISHED);
                pxAnimCtrl->m_uFlags = uAnimFlags;
                pxAnimCtrl->ChangeState(Asura_AnimationController_Animation::PLAYING);
            }
        } else {
            pxAnimCtrl = m_pxAnimation->CreateControllerAnimation(m_uHashID, uAnimFlags, 0, uAnimID, 0, 0);
            if (pxAnimCtrl)
                pxAnimCtrl->ChangeState(Asura_AnimationController_Animation::PLAYING);
        }
    }
}

// Stores the skin and compares it with the animation's current skin hash (zero without a skin).
void Asura_GUIMenu_Element_Animation::SetSkin(unsigned int uSkinID)
{
    m_uSkinID = uSkinID;

    if (m_pxAnimation && uSkinID != (m_pxAnimation->Skin ? m_pxAnimation->Skin->m_uNameHashID : 0))
        m_pxAnimation->SetSkin(uSkinID, false);
}

void Asura_GUIMenu_Element_Animation::SetAnim(unsigned int uAnimID, unsigned int uAnimFlags)
{
    m_uAnimID = uAnimID;
    m_uAnimFlags = uAnimFlags;

    if (m_pxAnimation)
        PlayAnim(uAnimID, uAnimFlags);
}
