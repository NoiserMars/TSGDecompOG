// Client destructible object. Client update carries: targetable (hidden objects only if targeted while hidden), mob
// target type, initial health, on fire (a fire effect follows it), shows a health bar. Damaged objects, and objects a
// player is locked on to, queue a health bar per camera that sees them; RenderHealthBars draws the queue through the
// HUD system.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
// NOTE: defined before the HUD tables of Simp_Platform_HUD_IDs.h are included, so it gets constructed first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_Platform_HUD_IDs.h"
#include "Simp_ClientEntity_DestructibleObject.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_HUD_System.h"
#include "Simp_Player_HUD.h"
#include "Asura_Camera.h"
#include "Asura_Render.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Timers.h"
#include "Asura_Message.h"
#include "Asura_Classified_List.h"
#include "Asura_Mem.h"
#include "Simp_Entity_Classification.h"
#include "Asura_Guid.h"

Simp_ClientEntity_DestructibleObject::HealthBar Simp_ClientEntity_DestructibleObject::s_xHealthBar[2][8];
unsigned int Simp_ClientEntity_DestructibleObject::s_uNumberOfHealthBars[2];

// The destructible list uses its own ctor/dtor.
template <> inline Asura_Hashed_List<Simp_ClientEntity_DestructibleObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_DestructibleObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_DestructibleObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
Asura_Hashed_List<Simp_ClientEntity_DestructibleObject> Simp_ClientEntity_DestructibleObject::s_xList(5);

Simp_ClientEntity_DestructibleObject::Simp_ClientEntity_DestructibleObject()
{
    Classification = SIMP_ENTITYCLASS_DESTRUCTIBLEOBJECT;
    m_bIsTargetable = false;
    m_uMobTargetType = 999;
    m_fInitialHealth = 0.0f;
    m_bIsOnFire = false;
    m_bShowHealthBar = false;
    m_bTargetIfHidden = false;
    m_uFireEffectID = 0;
    m_fHealthBarTimeout = 0.0f;
    m_fHealthBarHealth = 0.0f;
    s_xList.AddToList(this);
}

Simp_ClientEntity_DestructibleObject::~Simp_ClientEntity_DestructibleObject()
{
    if (m_uFireEffectID)
    {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uFireEffectID);
        if (pxEffect)
            pxEffect->Stop(false);
        m_uFireEffectID = 0;
    }
    ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
    s_xList.RemoveFromList(this);
}

// Hiding or showing the object changes whether it's targetable (unless it's targeted while hidden).
bool Simp_ClientEntity_DestructibleObject::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->GetMsgID())
    {
    case ASURA_MSG_CLIENTUPDATE:
        ProcessDestructibleUpdate((const Simp_MsgData_Destructible_ClientUpdate *)pxMsg->m_pData, pxMsg->GetSentTime());
        return true;
    case ASURA_MSG_HIDE:
    case ASURA_MSG_UNHIDE:
        if (!m_bTargetIfHidden && m_bIsTargetable)
        {
            if (pxMsg->GetMsgID() == ASURA_MSG_UNHIDE && m_ucInvisibleFlags)
                SetTargetable(true);
            else if (pxMsg->GetMsgID() == ASURA_MSG_HIDE && !m_ucInvisibleFlags)
                SetTargetable(false);
        }
        break;
    }
    return Simp_ClientEntity_PhysicsObject::HandleMessage(pxMsg);
}

void Simp_ClientEntity_DestructibleObject::ProcessDestructibleUpdate(const Simp_MsgData_Destructible_ClientUpdate *pxMsgData,
                                                                     float fTime)
{
    ProcessPhysicsUpdate(pxMsgData, fTime);

    if (m_bIsTargetable != pxMsgData->m_bIsTargetable ||
        ((pxMsgData->m_uPhysicalObjectFlags & 0x40) != 0) != (m_ucInvisibleFlags != 0))
    {
        if (pxMsgData->m_bIsTargetable && (!(pxMsgData->m_uPhysicalObjectFlags & 0x40) || pxMsgData->m_bTargetIfHidden))
            SetTargetable(true);
        else
            SetTargetable(false);
    }
    m_bIsTargetable = pxMsgData->m_bIsTargetable;
    m_uMobTargetType = pxMsgData->m_uMobTargetType;
    m_fInitialHealth = pxMsgData->m_fInitialHealth;

    if (pxMsgData->m_bIsOnFire && !m_bIsOnFire)
    {
        if (!Asura_Entity_Client::s_xUpdateableList.FindEntity(((Asura_Entity_Client *)this)->GetGuid()))
            ((Asura_Entity_Client *)this)->AddToUpdateableList();
    }
    m_bIsOnFire = pxMsgData->m_bIsOnFire;
    m_bShowHealthBar = pxMsgData->m_bShowHealthBar;
    m_bTargetIfHidden = pxMsgData->m_bTargetIfHidden;

    if (m_ucInvisibleFlags && m_bTargetIfHidden)
    {
        if (m_bShowHealthBar)
        {
            if (!Asura_Entity_Client::s_xUpdateableList.FindEntity(((Asura_Entity_Client *)this)->GetGuid()))
                ((Asura_Entity_Client *)this)->AddToUpdateableList();
        }
        else
        {
            ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
        }
    }
}

// Keeps the fire effect going while the object burns (except on the three shapes that burn on their own), and
// queues the health bar of a hidden object that shows one.
void Simp_ClientEntity_DestructibleObject::Update()
{
    if (m_bIsOnFire)
    {
        unsigned int uShapeHash = m_xShapeInstance.GetShapeOrSkinHashID();
        if ((uShapeHash < 0x170a423 || uShapeHash > 0x170a425) && !m_uFireEffectID)
            m_uFireEffectID = Asura_PFX_Entity_Effect::Create(*GetCurrentPosition(), *GetCurrentOrientation(), 0x8ad419a6, 0, 15);    // "Burning_Building_E"
    }
    else if (m_uFireEffectID)
    {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uFireEffectID);
        if (pxEffect)
            pxEffect->Stop(false);
        m_uFireEffectID = 0;
    }

    if (m_ucInvisibleFlags && m_bTargetIfHidden && m_bShowHealthBar)
        PreRenderHealthBar();

    Asura_ClientEntity_PhysicsObject::Update();
}

void Simp_ClientEntity_DestructibleObject::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_DestructibleObject *pxObject = new Simp_ClientEntity_DestructibleObject;
    pxObject->HandleMessage(pxMsg);
}

void Simp_ClientEntity_DestructibleObject::Render()
{
    Asura_ClientEntity_PhysicalObject::Render();
    if (m_bShowHealthBar)
        PreRenderHealthBar();
}

// Queues the health bar for every camera that sees the object. Always while a player is locked on to it, or while
// it's a mob target with occupied attractors. Otherwise for 1.5s after its health last changed.
void Simp_ClientEntity_DestructibleObject::PreRenderHealthBar()
{
    bool bLockedOn = false;
    bool bMobAttacking = false;
    bool bMobTarget = false;
    for (unsigned int uIndex = 0; uIndex < 4; ++uIndex)
    {
        Simp_Player_HUD *pxHUD = Simp_HUD_System::GetHUDByIndex(uIndex);
        if (pxHUD)
        {
            Simp_ClientEntity_Player *pxPlayer = (Simp_ClientEntity_Player *)pxHUD->GetActor();
            if (pxPlayer && pxPlayer->m_uTargetGuid == Guid && pxPlayer->m_uLockedGuid != ASURA_GUID_UNREGISTERED)
                bLockedOn = true;
        }
    }

    float fInitialHealth = m_fInitialHealth;
    float fHealth = GetHealth();
    bool bDamaged = fHealth != fInitialHealth;
    switch (m_uMobTargetType)
    {
    case 2:
    {
        Simp_ServerEntity_DestructibleObject *pxServerObject = Simp_ServerEntity_DestructibleObject::FindEntity(Guid);
        if (pxServerObject)
            bMobAttacking = pxServerObject->m_uNumberOfOccupiedMobAttractors != 0;
        break;
    }
    case 1:
        bMobTarget = true;
        break;
    }

    if (!bLockedOn && !bDamaged && !bMobAttacking)
    {
        m_fHealthBarTimeout = 0.0f;
        return;
    }
    if (!bLockedOn)
    {
        if (0.0f == m_fHealthBarTimeout || m_fHealthBarHealth != GetHealth())
            m_fHealthBarTimeout = 1.5f + Asura_Timers::GetLocalScaledTime();
        else if (Asura_Timers::GetLocalScaledTime() > m_fHealthBarTimeout)
            return;
    }
    m_fHealthBarHealth = m_fHealth;

    for (int iCameraIndex = 0; iCameraIndex < Asura_Camera::GetNumberOfCameras() && iCameraIndex < 2; iCameraIndex++)
    {
        Asura_Camera::SetCameraIndex(iCameraIndex);
        Asura_Render::Platform_ApplyCameraSettings();
        Asura_Vector_3 xBarPosition = *GetCurrentPosition();
        xBarPosition.y -= 2.0f;
        if (Asura_Camera::ProjectWorldCoordsToScreenSpace(xBarPosition, false) == true && xBarPosition.z > 0.0f)
        {
            if (!Asura_Camera::IsSphereInFrustum(*GetCurrentPosition(), 1.0f))
                return;
            unsigned int uIndex;
            for (uIndex = 0; uIndex < s_uNumberOfHealthBars[iCameraIndex]; uIndex++)
            {
                if (uIndex != s_uNumberOfHealthBars[iCameraIndex])
                {
                    memcpy(&s_xHealthBar[iCameraIndex][uIndex + 1], &s_xHealthBar[iCameraIndex][uIndex],
                           (7 - uIndex) * sizeof(HealthBar));
                    break;
                }
            }
            if (uIndex < 8)
            {
                s_xHealthBar[iCameraIndex][uIndex].m_bMobTarget = bMobTarget;
                s_xHealthBar[iCameraIndex][uIndex].m_uGuid = Guid;
                if (s_uNumberOfHealthBars[iCameraIndex] < 8)
                    s_uNumberOfHealthBars[iCameraIndex]++;
            }
        }
    }
}

// Draws every camera's queued health bars, newest last, and empties the queues.
void Simp_ClientEntity_DestructibleObject::RenderHealthBars()
{
    for (int iCameraIndex = 0; iCameraIndex < Asura_Camera::GetNumberOfCameras() && iCameraIndex < 2; iCameraIndex++)
    {
        Asura_Camera::SetCameraIndex(iCameraIndex);
        Asura_Render::Platform_ApplyCameraSettings();
        for (int iIndex = s_uNumberOfHealthBars[iCameraIndex] - 1; iIndex >= 0; iIndex--)
        {
            Simp_ClientEntity_PhysicalObject *pxObject =
                Simp_ClientEntity_PhysicalObject::FindEntity(s_xHealthBar[iCameraIndex][iIndex].m_uGuid);
            if (pxObject)
                Simp_HUD_System::RenderHUDForDestructible(pxObject, s_xHealthBar[iCameraIndex][iIndex].m_bMobTarget);
        }
        s_uNumberOfHealthBars[iCameraIndex] = 0;
    }
}
