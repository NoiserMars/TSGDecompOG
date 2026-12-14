// Server physical object. On top of the engine physical object: TSG flags, damage resistance, initial health,
// pending parent (linked once it exists), impact sound, waypoint blocking. Damage -> knockback (unless resisted),
// kill or health loss, then health events.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_PhysicalObject.h"
#include "Simp_ClientEntity_PhysicalObject.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_Msg_Damage.h"
#include "Simp_PhysicalObject_Message.h"
#include "Asura_ServerEntity_PhysicalObject.h"
#include "Asura_Physics_Object.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_CombinedList.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_CommandConsole.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Timers.h"
#include "Axon_Project_Route_Manager.h"
#include "Asura_AI_Navigation.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Simp_ServerEntity_PhysicalObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_PhysicalObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_PhysicalObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every server physical object, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_PhysicalObject> Simp_ServerEntity_PhysicalObject::s_xList(5);
float Simp_ServerEntity_PhysicalObject::s_fHoBFlickImpulseStrength = 0.6f;
float Simp_ServerEntity_PhysicalObject::s_fSoundHoBImpactRepeatDelay = 1.0f;

// New object: no flags, no resistance, the virtual base's health as initial health, no pending parent, no impact
// sound. Joins the list.
Simp_ServerEntity_PhysicalObject::Simp_ServerEntity_PhysicalObject()
    : Asura_Entity_Server(999), Asura_ServerEntity_PhysicalObject(-1), m_uAllSimpPhysicalObjectFlags(0), m_uResistance(0),
      m_uPendingParentGuid(ASURA_GUID_UNREGISTERED), m_uPendingParentMarkerHashID(0), m_uSoundEventImpactHashID(0)
{
    m_fInitialHealth = m_fHealth;
    m_fLastImpactSoundTime = Asura_Timers::s_fLocalScaledTime;

    s_xList.AddToList(this);
}

// Leaves the list, stops blocking links and frees the waypoints it blocked.
Simp_ServerEntity_PhysicalObject::~Simp_ServerEntity_PhysicalObject()
{
    s_xList.RemoveFromList(this);

    BlockLinks(false);

    for (unsigned char uc = 0; uc < m_ucNumLinksToBlock; uc++)
    {
        Axon_Project_Route_Manager::MarkWaypointAsBlocked(m_pxLinksToBlock[uc].m_usWaypointIndex);
    }
}

// Sends the physical object's client update to the clients.
void Simp_ServerEntity_PhysicalObject::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_Message_PhysicalObject_ClientUpdate),
                                                        GetClassification(), 0);
    if (pxMsg)
    {
        ((Simp_Message_PhysicalObject_ClientUpdate *)pxMsg->m_pData)->FillIn_PhysicalObject(this);
        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

// Saves chunk version (19), the engine object's record, flags, resistance, initial health and impact sound, then the
// parent with its marker and the physics type before the attachment.
void Simp_ServerEntity_PhysicalObject::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 19u;

    Asura_ServerEntity_PhysicalObject::WriteToChunkStream(xStream);

    xStream << m_uAllSimpPhysicalObjectFlags;
    xStream << m_uResistance;
    xStream << m_fInitialHealth;
    xStream << m_uSoundEventImpactHashID;
    xStream << m_uParentGuid;
    xStream << m_uParentMarkerHashID;
    xStream << (unsigned int)m_ePhysicsTypeBeforeAttach;
}

// Reads the record. Older versions lack the later fields; no saved initial health -> current health is used.
// Saved parent becomes the pending parent, physics type applied immediately. After a load: never attached with
// physics; physics object ignores the special-object polygons only if it is one.
void Simp_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);

    unsigned int uVersion;
    xStream >> uVersion;

    Asura_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(pcChunkBfr);

    xStream >> m_uAllSimpPhysicalObjectFlags;

    if (uVersion >= 1)
        xStream >> m_uResistance;

    if (uVersion > 16)
        xStream >> m_fInitialHealth;
    else
        m_fInitialHealth = m_fHealth;

    if (uVersion > 17)
        xStream >> m_uSoundEventImpactHashID;

    if (uVersion > 18)
    {
        xStream >> m_uPendingParentGuid;
        xStream >> m_uPendingParentMarkerHashID;
        unsigned int uPhysicsType;
        xStream >> uPhysicsType;
        if (m_pxDynamicObject && m_uPendingParentGuid != ASURA_GUID_UNREGISTERED)
            m_pxDynamicObject->ChangeType((ASURA_PHYSICS_OBJECT_TYPE)uPhysicsType);
    }

    SetAttachedWithPhysicsFlag(false);
    SetIsSpecialObjectForCollisions(m_bIsSpecialObjectForCollisions);
}

bool Simp_ServerEntity_PhysicalObject::IsFilledFromChunkBuffer() const
{
    return false;
}

void Simp_ServerEntity_PhysicalObject::FillInChunkBuffer(char *&)
{
}

int Simp_ServerEntity_PhysicalObject::GetChunkBufferSize()
{
    return 0;
}

// Links to the pending parent once it exists, follows the client object's parent attachment. Impact sound when the
// physics object hits something (repeat delay between plays). Then the engine object update.
void Simp_ServerEntity_PhysicalObject::Update()
{
    if (m_uPendingParentGuid != m_uParentGuid && m_uPendingParentGuid != ASURA_GUID_UNREGISTERED)
    {
        if (!Asura_Entity_Client::FindEntity(m_uPendingParentGuid))
        {
            Asura_Entity_Server *pxParent = Asura_Entity_Server::FindEntity(m_uPendingParentGuid);
            if (pxParent)
                pxParent->MakeClientUpdateMessage();
        }

        LinkToParent(m_uPendingParentGuid, m_uPendingParentMarkerHashID, true);
    }

    if (m_uPhysicalObjectFlags & 0x4000)
    {
        Simp_ClientEntity_PhysicalObject *pxClient = Simp_ClientEntity_PhysicalObject::FindEntity(Guid);
        if (pxClient && pxClient->m_pxParentAttachment)
        {
            Asura_Vector_3 xPos;
            Asura_Matrix_3x3 xOri;
            if (pxClient->m_pxParentAttachment->GetWorldRelativePosition(&xPos, &xOri))
            {
                SetPosition(xPos);
                SetOrientation(xOri);
            }
        }
    }

    if (m_bSoundEventImpactEnabled)
    {
        if (m_bImpactSoundReady && m_pxDynamicObject->HasHitSomething())
        {
            m_bImpactSoundReady = false;
            PlaySoundEventOnClients(m_uSoundEventImpactHashID);
            m_fLastImpactSoundTime = Asura_Timers::s_fLocalScaledTime;
        }
        else if (!m_bImpactSoundReady && !m_pxDynamicObject->HasHitSomething() &&
                 m_fLastImpactSoundTime < Asura_Timers::GetLocalScaledTime() - s_fSoundHoBImpactRepeatDelay)
        {
            m_bImpactSoundReady = true;
        }
    }
    else
    {
        m_bImpactSoundReady = false;
    }

    Asura_ServerEntity_PhysicalObject::Update();
}

// Updates the engine object's link blocks and marks the waypoints it blocks.
void Simp_ServerEntity_PhysicalObject::UpdateWaypointLinkBlocks(bool bForceRemoval)
{
    Asura_ServerEntity_PhysicalObject::UpdateWaypointLinkBlocks(bForceRemoval);

    for (unsigned char uc = 0; uc < m_ucNumLinksToBlock; uc++)
    {
        Axon_Project_Route_Manager::MarkWaypointAsBlocked(m_pxLinksToBlock[uc].m_usWaypointIndex);
    }
}

bool Simp_ServerEntity_PhysicalObject::CalculateWaypointLinkBlocks(bool bForceUpdate)
{
    return Asura_ServerEntity_PhysicalObject::CalculateWaypointLinkBlocks(bForceUpdate);
}

void Simp_ServerEntity_PhysicalObject::ApplyImpulse(const Asura_Vector_3 &xImpulse)
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->ApplyImpulse(xImpulse, true);
}

void Simp_ServerEntity_PhysicalObject::WakePhysicsObject()
{
    if (m_pxDynamicObject)
        m_pxDynamicObject->WakeUp();
}

// Handles hide/unhide (collisions follow), waypoint blocking, linking to a parent, health reset, damage, impulses,
// projectiles and the PFX messages (forwarded to the clients).
bool Simp_ServerEntity_PhysicalObject::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID)
    {
    case SIMP_MSGID_APPLY_DAMAGE:
    {
        const Simp_Msg_ApplyDamage *pxData = (const Simp_Msg_ApplyDamage *)pxMessage->m_pData;
        Simp_Msg_Damage xDamage;
        xDamage.m_xDirection = Asura_Vector_3(0.0f, -1.0f, 0.0f);
        xDamage.m_fDamage = pxData->m_fDamage;
        xDamage.m_eType = (SIMP_DAMAGETYPE)pxData->m_iType;
        xDamage.m_uSourceEntity = pxMessage->From;
        xDamage.m_iHitLocation = 0;
        xDamage.m_uHitAttachment = 0;
        xDamage.m_xPosition = *GetPosition();
        if (pxData->m_bKill)
            xDamage.m_uFlags = 16;
        else
            xDamage.m_uFlags = 0;
        TakeDamageByMessage(&xDamage);
        return true;
    }

    case SIMP_MSGID_DAMAGE:
        TakeDamageByMessage((const Simp_Msg_Damage *)pxMessage->m_pData);
        return true;

    case SIMP_MSGID_IMPULSE:
    {
        const Simp_Msg_Impulse *pxImpulse = (const Simp_Msg_Impulse *)pxMessage->m_pData;
        if (!pxImpulse)
            return false;

        if (m_pxDynamicObject &&
            (m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_ACTOR || m_pxDynamicObject->GetType() == ASURA_PHYSICS_OBJECT_DYNAMIC))
        {
            if (pxImpulse->m_bKillMomentum)
                m_pxDynamicObject->ZeroMomentum();

            Asura_Vector_3 xImpulse = pxImpulse->m_xVector;
            if (pxImpulse->m_bIsForce)
                xImpulse *= m_pxDynamicObject->GetInvMass(true);

            if (xImpulse.MagnitudeSquared() > 10000.0f && pxImpulse->m_bLimitedImpulse)
            {
                xImpulse.Normalise();
                xImpulse *= 100.0f;
            }

            m_pxDynamicObject->ApplyImpulse(xImpulse, true);
        }
        return true;
    }

    case ASURA_MSG_HIDE:
        Asura_ServerEntity_PhysicalObject::HandleMessage(pxMessage);
        m_bResetNoCollFlagOnUnhide = !IsPhysicsObjectIgnored();
        SetNoCollisionsFlag(true);
        return true;

    case ASURA_MSG_UNHIDE:
        Asura_ServerEntity_PhysicalObject::HandleMessage(pxMessage);
        if (m_bResetNoCollFlagOnUnhide)
            SetNoCollisionsFlag(false);
        return true;

    case SIMP_MSGID_FIRE_PROJECTILE:
        Simp_ServerEntity_Projectile::CreateFromMessage(pxMessage, this);
        return true;

    case SIMP_MSGID_BLOCK_WAYPOINT_LINKS:
        SetBlockWaypointLinksFlag(true);
        if (!m_ucNumLinksToBlock)
        {
            bool bInitCalled = false;
            if (!s_pxLinksToBlock)
            {
                InitialiseWaypointLinkBlockCalculations(255);
                bInitCalled = true;
            }
            CalculateWaypointLinkBlocks(true);
            if (bInitCalled)
                ShutdownWaypointLinkBlockCalculations();
        }
        BlockLinks(true);
        return true;

    case SIMP_MSGID_UNBLOCK_WAYPOINT_LINKS:
        SetBlockWaypointLinksFlag(false);
        BlockLinks(false);
        return true;

    case SIMP_MSGID_LINK_TO_PARENT:
    {
        const Asura_Message_PhysicalObject_LinkToParent *pxData =
            (const Asura_Message_PhysicalObject_LinkToParent *)pxMessage->m_pData;
        if (pxData->GetMarkerHash())
            LinkToParent(pxData->GetParentGuid(), pxData->GetMarkerHash(), true);
        return true;
    }

    case SIMP_MSGID_UNLINK_FROM_PARENT:
        UnlinkFromParent();
        return true;

    case SIMP_MSGID_REVIVE:
    {
        float fInitialHealth = m_fInitialHealth;
        SetHealth(fInitialHealth);
        return true;
    }

    case SIMP_MSGID_PLAY_PFX:
    case SIMP_MSGID_PLAY_PFX_WITH_ID:
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), false);
        return true;

    case SIMP_MSGID_PLAY_DIALOGUE_EVENT:
        Asura_Network::Forward(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES, GetGuid(), false);
        return true;
    }

    return Asura_ServerEntity_PhysicalObject::HandleMessage(pxMessage);
}

// Hand of Buddha console variables: smash impulse and the impact sound's repeat delay.
void Simp_ServerEntity_PhysicalObject::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"HandOfBuddha.FlickActorDeathImpulseStrength", &s_fHoBFlickImpulseStrength,
                                 1.17549435e-38f, 3.40282347e+38f, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"HandOfBuddha.PhysicalObjectImpactSoundRepeatDelay", &s_fSoundHoBImpactRepeatDelay,
                                 1.17549435e-38f, 3.40282347e+38f, Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

bool Simp_ServerEntity_PhysicalObject::CanKnockBack(const Simp_Msg_Damage *) const
{
    return true;
}

// Health events a physical object fires. The percentage events run 10020 to 10119.
#pragma enumsalwaysint off
enum SIMP_PHYSICALOBJECT_EVENT {
    SIMP_PHYSICALOBJECT_EVENT_DAMAGED = 10000,
    SIMP_PHYSICALOBJECT_EVENT_HEALTH_LOST = 10001,
    SIMP_PHYSICALOBJECT_EVENT_HEALTH_PERCENT_FIRST = 10020,
    SIMP_PHYSICALOBJECT_EVENT_HEALTH_PERCENT_LAST = 10119,
    SIMP_PHYSICALOBJECT_EVENT_PLAYER_HIT = 10145
};
#pragma enumsalwaysint reset

// Unresisted damage knocks it back. Killing hit kills; other hits take health off a destructible (kill at zero).
// Health events: crossing a health percentage (10020..10119), every hit (10000), health lost (10001), player hit
// of type 9 (10145).
void Simp_ServerEntity_PhysicalObject::TakeDamageByMessage(const Simp_Msg_Damage *pxMessage)
{
    float fOldHealth = GetHealth();
    bool bResistant = false;
    if (m_uResistance & (1 << pxMessage->m_eType))
        bResistant = true;

    if (!bResistant && (pxMessage->m_uFlags & 1) && CanKnockBack(pxMessage))
    {
        Asura_Vector_3 xKnockbackImpulse = pxMessage->m_xDirection;
        xKnockbackImpulse.Normalise();
        if (pxMessage->m_fDamage > 10.0f)
            xKnockbackImpulse *= 10.0f;
        xKnockbackImpulse.y = -4.0f;

        Asura_Message *pxImpulseMessage = Asura_Network::CreateMessage(SIMP_MSGID_IMPULSE, sizeof(Simp_Msg_Impulse), 0, 0);
        if (pxImpulseMessage)
        {
            Simp_Msg_Impulse *pxImpulse = (Simp_Msg_Impulse *)pxImpulseMessage->m_pData;
            if (pxImpulse)
            {
                pxImpulse->m_xVector = xKnockbackImpulse;
                pxImpulse->m_bKillMomentum = true;
                pxImpulse->m_bLimitedImpulse = pxMessage->m_eType != 6;
                pxImpulse->m_bIsForce = !Simp_ServerEntity_Actor::FindEntity(GetGuid());
            }
            Send(pxImpulseMessage, GetGuid());
        }
    }

    if (pxMessage->m_eType != 13)
    {
        if (pxMessage->m_uFlags & 0x10)
        {
            MakeDeadByMessage(pxMessage);
        }
        else if (!bResistant)
        {
            float fDamage = pxMessage->m_fDamage;
            if (fDamage > GetHealth())
                fDamage = GetHealth();
            if (IsDestructible() && !IsDead())
            {
                float fNewHealth = GetHealth() - pxMessage->m_fDamage;
                if (fNewHealth <= 0.0f)
                    MakeDeadByMessage(pxMessage);
                else
                    SetHealth(fNewHealth);
            }
        }
    }

    float fNewHealth = GetHealth();
    const Asura_EventAndMessage *pxNextEvent = GetEvents();
    for (int i = GetNumEvents(); i; pxNextEvent++, i--)
    {
        unsigned int uMsgBlockID = pxNextEvent->m_usMessageBlockID;
        if (uMsgBlockID == 0xffff)
            continue;

        unsigned short usEventID = pxNextEvent->m_usEventID;
        bool bShouldSend = false;
        switch ((SIMP_PHYSICALOBJECT_EVENT)pxNextEvent->m_usEventID)
        {
        case SIMP_PHYSICALOBJECT_EVENT_DAMAGED:
            bShouldSend = true;
            break;
        case SIMP_PHYSICALOBJECT_EVENT_HEALTH_LOST:
            bShouldSend = fNewHealth < fOldHealth;
            break;
        case 10020:
        case 10021:
        case 10022:
        case 10023:
        case 10024:
        case 10025:
        case 10026:
        case 10027:
        case 10028:
        case 10029:
        case 10030:
        case 10031:
        case 10032:
        case 10033:
        case 10034:
        case 10035:
        case 10036:
        case 10037:
        case 10038:
        case 10039:
        case 10040:
        case 10041:
        case 10042:
        case 10043:
        case 10044:
        case 10045:
        case 10046:
        case 10047:
        case 10048:
        case 10049:
        case 10050:
        case 10051:
        case 10052:
        case 10053:
        case 10054:
        case 10055:
        case 10056:
        case 10057:
        case 10058:
        case 10059:
        case 10060:
        case 10061:
        case 10062:
        case 10063:
        case 10064:
        case 10065:
        case 10066:
        case 10067:
        case 10068:
        case 10069:
        case 10070:
        case 10071:
        case 10072:
        case 10073:
        case 10074:
        case 10075:
        case 10076:
        case 10077:
        case 10078:
        case 10079:
        case 10080:
        case 10081:
        case 10082:
        case 10083:
        case 10084:
        case 10085:
        case 10086:
        case 10087:
        case 10088:
        case 10089:
        case 10090:
        case 10091:
        case 10092:
        case 10093:
        case 10094:
        case 10095:
        case 10096:
        case 10097:
        case 10098:
        case 10099:
        case 10100:
        case 10101:
        case 10102:
        case 10103:
        case 10104:
        case 10105:
        case 10106:
        case 10107:
        case 10108:
        case 10109:
        case 10110:
        case 10111:
        case 10112:
        case 10113:
        case 10114:
        case 10115:
        case 10116:
        case 10117:
        case 10118:
        case 10119:
        {
            float fThreshold = 0.01f * (m_fInitialHealth * (float)(int)(usEventID - 10020));
            bShouldSend = fOldHealth > fThreshold && fNewHealth <= fThreshold;
            break;
        }
        case SIMP_PHYSICALOBJECT_EVENT_PLAYER_HIT:
            if (pxMessage->m_eType == 9)
            {
                Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxMessage->m_uSourceEntity);
                if (pxActor && Simp_ClientEntity_Actor::IsPlayerCharacter(pxActor->m_eCharacterType))
                    bShouldSend = true;
            }
            break;
        }

        if (bShouldSend)
            Asura_StaticMessage_System::s_xHandler.SendMessages(uMsgBlockID, GetGuid(), 0.0f);
    }
}

// A killing hit on a living object unlinks it from its parent, sends its destruction messages and zeroes its health.
void Simp_ServerEntity_PhysicalObject::MakeDeadByMessage(const Simp_Msg_Damage *)
{
    if (!IsDead())
    {
        if (m_uPhysicalObjectFlags & 0x4000)
            UnlinkFromParent();
        SendOnDestructionMessages();
        SetHealth(0.0f);
    }
}

void Simp_ServerEntity_PhysicalObject::MakeDead()
{
    MakeDeadByMessage(0);
}

void Simp_ServerEntity_PhysicalObject::SetHUDHealth(float)
{
}

// Bounding box centre, rotated by the orientation and moved to the position.
void Simp_ServerEntity_PhysicalObject::GetTargetPoint(Asura_Vector_3 &xPoint) const
{
    const Asura_Bounding_Box *pxBox = GetBB();
    xPoint = pxBox->CalculateCentre();
    xPoint = xPoint * *GetOrientation();
    xPoint += *GetPosition();
}

// Plays a sound event on every client, at a position if one is given.
void Simp_ServerEntity_PhysicalObject::PlaySoundEventOnClients(unsigned int uHashID, const Asura_Vector_3 *pxPosition) const
{
    if (uHashID)
    {
        Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_SOUND_EVENT, sizeof(Simp_MsgData_PlaySoundEvent), GetClassification(), 0);
        if (pxMsg)
        {
            Simp_MsgData_PlaySoundEvent *pxData = (Simp_MsgData_PlaySoundEvent *)pxMsg->m_pData;
            pxData->m_uSoundEventHash = uHashID;
            if (pxPosition)
            {
                pxData->m_xPosition = *pxPosition;
                pxData->m_bUsePosition = true;
            }
            Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
        }
    }
}

// Plays an effect on every client (attached at a marker if asked), at a position and direction if given.
void Simp_ServerEntity_PhysicalObject::PlayPFXOnClients(unsigned int uHashID, unsigned int uMarkerHashID, bool bAttach,
                                                        const Asura_Vector_3 *pxPosition,
                                                        const Asura_Vector_3 *pxDirection) const
{
    if (uHashID)
    {
        Asura_Message *pxMsg = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_PFX, sizeof(Simp_MsgData_PlayPFX), GetClassification(), 0);
        if (pxMsg)
        {
            Simp_MsgData_PlayPFX *pxData = (Simp_MsgData_PlayPFX *)pxMsg->m_pData;
            pxData->m_uPFXEffectHash = uHashID;
            pxData->m_uMarkerHash = uMarkerHashID;
            pxData->m_bAttach = bAttach;
            pxData->m_bUsePosition = false;
            pxData->m_bUseDirection = false;
            if (pxPosition)
            {
                pxData->m_xPosition = *pxPosition;
                pxData->m_bUsePosition = true;
            }
            if (pxDirection)
            {
                pxData->m_xDirection = *pxDirection;
                pxData->m_bUseDirection = true;
            }
            Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
        }
    }
}
