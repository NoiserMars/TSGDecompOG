// Death volume. Each frame an active volume tests every active server actor (players only if it applies to them;
// only actors vulnerable to its type) and every destructible object.
// Actor inside -> respawned via the death-volume move at the chosen respawn point. A player also counts a death
// and may get its camera detached first. Water volume: splash where the actor fell in, picked by the material
// below. A dazed actor is only taken while its client is in a knockdown or heavy-flinch move.
// Destructible object inside -> killed.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_DeathVolume.h"
#include "Asura_OrientedVolume.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Maths.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_PFX_Effect.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ServerEntity_Respawn.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_Movement_System.h"
#include "Simp_Moves.h"
#include "Simp_Material_System.h"
#include "Simp_Game_Core.h"
#include "Simp_Settings.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The death volume list uses a specialised ctor and dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerEntity_DeathVolume>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_DeathVolume> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_DeathVolume>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Simp_ServerEntity_DeathVolume> Simp_ServerEntity_DeathVolume::s_xList;

// Respawn point meaning "where the actor last stood safely".
static const unsigned int SIMP_DEATHVOLUME_LAST_SAFE_POSITION = 2050;

// A fresh volume is inactive water at the origin. A default-box volume gets one 2 x 2 x 2 box.
Simp_ServerEntity_DeathVolume::Simp_ServerEntity_DeathVolume(unsigned int uGuid, bool bDefaultBox)
    : Asura_Entity_Server(uGuid)
{
    Classification = SIMP_ENTITYCLASS_DEATHVOLUME;
    m_uDeathVolumeFlags = 0;
    m_eType = SIMP_DEATHVOLUMETYPE_DROWN;
    m_xPosition.Zero();
    if (bDefaultBox) {
        m_uNumVolumes = 1;
        m_pxVolumes = new Asura_OrientedVolume[1];
        m_pxVolumes[0].m_xBox.Zero();
        m_pxVolumes[0].m_xBox.Grow(1.0f);
        m_pxVolumes[0].m_xOrient = Asura_Maths::IdentityQuat;
    } else {
        m_uNumVolumes = 0;
        m_pxVolumes = 0;
    }
    m_uNumRespawnPoints = 0;
    m_puRespawnPoints = 0;
    SetNeverUpdateClient();
    s_xList.AddToList(this);
}

Simp_ServerEntity_DeathVolume::~Simp_ServerEntity_DeathVolume()
{
    if (m_pxVolumes)
        delete[] m_pxVolumes;
    if (m_puRespawnPoints)
        delete[] m_puRespawnPoints;
    s_xList.RemoveFromList(this);
}

void Simp_ServerEntity_DeathVolume::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_DeathVolume *pxVolume = new Simp_ServerEntity_DeathVolume(uGUID, false);
    if (pxVolume)
        pxVolume->InitialiseFromChunkBuffer(pcChunkBfr);
}

// Activation switches the volume on and off.
bool Simp_ServerEntity_DeathVolume::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_ACTIVATE:
        m_bActive = true;
        return true;
    case ASURA_MSG_DEACTIVATE:
        m_bActive = false;
        return true;
    }
    return Asura_Entity_Server::HandleMessage(pxMessage);
}

inline bool Simp_ServerEntity_DeathVolume::IsPositionInVolume(Asura_Vector_3 xPos) const
{
    if (m_bUseCylindricalVolumes)
        return m_xCylindricalVolume.Contains(m_xPosition - xPos);
    for (unsigned int u = 0; u < m_uNumVolumes; u++) {
        if (m_pxVolumes[u].Contains(xPos - m_xPosition))
            return true;
    }
    return false;
}

void Simp_ServerEntity_DeathVolume::Update()
{
    Asura_Entity::Update();
    if (!m_bActive)
        return;

    {
        Asura_Hashed_List_It<Simp_ServerEntity_Actor> xIt(&Simp_ServerEntity_Actor::s_xList);
        while (!xIt.Done()) {
            Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();
            if (pxActor && pxActor->IsActive()) {
                bool bVulnerableToThisVolume = true;
                bool bIsPlayer = false;
                unsigned int uActorGuid = pxActor->GetGuid();
                if (uActorGuid - 2000 <= 3) {
                    bIsPlayer = true;
                    if (!m_bAppliesToPlayers)
                        bVulnerableToThisVolume = false;
                }
                if (bVulnerableToThisVolume && !pxActor->IsVulnerableTo(m_eType))
                    bVulnerableToThisVolume = false;
                if (bVulnerableToThisVolume && IsPositionInVolume(pxActor->GetVTPosition())) {
                    bool bSendMessage = true;
                    if (pxActor->IsDazed()) {
                        Simp_ClientEntity_Actor *pxClientActor = Simp_ClientEntity_Actor::FindEntity(pxActor->GetGuid());
                        if (pxClientActor) {
                            Simp_Move *pxMove = pxClientActor->m_pxMovementSystem ?
                                pxClientActor->m_pxMovementSystem->m_pxCurrentMove : 0;
                            if (pxMove) {
                                unsigned int uMove = pxMove->m_uHash;
                                bSendMessage = uMove == 0xc58789f9 ||   // Simp_Move_KnockdownLand
                                               uMove == 0xeaf926ae ||   // Simp_Move_KnockdownDazed
                                               uMove == 0xeb252a23 ||   // Simp_Move_KnockdownGetUp
                                               uMove == 0xdf352b2f;     // Simp_Move_HeavyFlinch
                            }
                        }
                    }
                    if (bSendMessage) {
                        if (bIsPlayer && m_bDetachCameraOnDeath) {
                            Asura_Message *pxStopCamMsg = Asura_Network::CreateMessage(SIMP_MSGID_DETACH_CAMERA, 0, 0, 0);
                            if (pxStopCamMsg) {
                                pxStopCamMsg->To = pxActor->GetGuid();
                                pxStopCamMsg->From = GetGuid();
                                pxStopCamMsg->m_bGuaranteed = true;
                                Send(pxStopCamMsg, pxActor->GetGuid());
                            }
                        }
                        if (bIsPlayer)
                            Simp_Game_Core::IncrementDeaths();
                        unsigned int uRespawnPoint = ChooseRespawnPoint(pxActor);
                        RespawnActor(pxActor, uRespawnPoint);
                        if (m_eType == SIMP_DEATHVOLUMETYPE_DROWN) {
                            Asura_Vector_3 xStart = *pxActor->GetPosition() + Asura_Vector_3(0.0f, -0.15f, 0.0f);
                            Asura_Vector_3 xUp(0.0f, 1.0f, 0.0f);
                            Asura_LOS_InputData xInput;
                            xInput.Initialise(xStart, xUp, GetGuid(), 10.0f);
                            Asura_LOS_OutputData *pxOutput = Asura_LOS::TestAgainstEnvironment(&xInput);
                            int iMaterialType = Simp_Material_System::GetMaterialTypeFromMaterialID(pxOutput->m_sMaterialID);
                            unsigned int uSplash = 0x157f4bf5;   // Gen_WaterSplash_E
                            switch (iMaterialType) {
                            case SIMP_MATERIAL_TYPE_PUDDLE:
                                uSplash = 0x157f4bf5;   // Gen_WaterSplash_E
                                break;
                            case SIMP_MATERIAL_TYPE_BLOOD:
                                uSplash = 0x28fd1201;   // Gen_Blood_splash_E
                                break;
                            case SIMP_MATERIAL_TYPE_LAVA:
                                uSplash = 0xc34827fc;   // Gen_Lavasplash_E
                                break;
                            case SIMP_MATERIAL_TYPE_GOO:
                                uSplash = 0x4542c7a5;   // Gen_GooSplash_E
                                break;
                            case SIMP_MATERIAL_TYPE_CHOCOLATE:
                                uSplash = 0x0ad10115;   // Gen_Chocsplash_E
                                break;
                            }
                            Asura_Vector_3 xDown(0.0f, -1.0f, 0.0f);
                            Asura_Vector_3 xSplashPos = xStart + xUp * (pxOutput->m_fDistanceToIntersection - 0.05f);
                            Asura_PFX_Entity_Effect::Create(xSplashPos, xDown, uSplash, 0, 15);
                        }
                    }
                }
            }
            xIt.Next();
        }
    }

    {
        Asura_Hashed_List_It<Simp_ServerEntity_DestructibleObject> xIt(&Simp_ServerEntity_DestructibleObject::s_xList);
        while (!xIt.Done()) {
            Simp_ServerEntity_DestructibleObject *pxObject = xIt.GetCurrent();
            if (pxObject && IsPositionInVolume(pxObject->GetVTPosition()) && pxObject->m_bDestroyedByDeathVolume)
                pxObject->MakeDeadByMessage(0);
            xIt.Next();
        }
    }
}

// First usable respawn point: the actor's last safe position if it has one, else an active, unblocked respawn
// point. For a player, a point the other player (or, alone, the first active buddy) already stands on is only a
// fallback. None at all -> last safe position.
unsigned int Simp_ServerEntity_DeathVolume::ChooseRespawnPoint(Simp_ServerEntity_Actor *pxActor)
{
    int iRespawnPoint = -1;
    int iFallbackPoint = -1;
    for (unsigned int u = 0; u < m_uNumRespawnPoints && iRespawnPoint == -1; u++) {
        if (m_puRespawnPoints[u] == SIMP_DEATHVOLUME_LAST_SAFE_POSITION) {
            if (pxActor->m_bRespawnPositionValid)
                iRespawnPoint = u;
            continue;
        }
        Simp_ServerEntity_Respawn *pxRespawn = Simp_ServerEntity_Respawn::FindEntity(m_puRespawnPoints[u]);
        if (!pxRespawn || !pxRespawn->m_bActive || pxRespawn->IsRespawnPointBlocked())
            continue;
        Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindEntity(pxActor->GetGuid());
        if (pxPlayer) {
            Simp_ServerEntity_Actor *pxOther = 0;
            if (Simp_Settings::s_uNumberOfLocalPlayers == 2) {
                unsigned int uOtherGuid = 2000;
                if (pxPlayer->GetGuid() == 2000)
                    uOtherGuid = 2001;
                pxOther = Simp_ServerEntity_Player::FindEntity(uOtherGuid);
            } else {
                Asura_Hashed_List_It<Simp_ServerActor_NPC> xBuddy(&Simp_ServerActor_NPC::s_xBuddies);
                while (!xBuddy.Done()) {
                    if (xBuddy.GetCurrent()->IsActive()) {
                        pxOther = xBuddy.GetCurrent();
                        break;
                    }
                    xBuddy.Next();
                }
            }
            if (pxOther && pxOther->GetRespawnPosition().ApproximatelyEquals(pxRespawn->GetPosition(), 1e-06f))
                iFallbackPoint = u;
            else
                iRespawnPoint = u;
        } else {
            iRespawnPoint = u;
        }
    }
    if (iRespawnPoint == -1)
        iRespawnPoint = iFallbackPoint;
    if (iRespawnPoint == -1)
        return SIMP_DEATHVOLUME_LAST_SAFE_POSITION;
    return m_puRespawnPoints[iRespawnPoint];
}

void Simp_ServerEntity_DeathVolume::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 4u;
    Asura_Entity_Server::WriteToChunkStream(xStream);
    xStream << m_uDeathVolumeFlags;
    xStream << m_uNumRespawnPoints;
    for (unsigned int u = 0; u < m_uNumRespawnPoints; u++)
        xStream << m_puRespawnPoints[u];
    xStream << m_xPosition;
    xStream << m_uNumVolumes;
    for (unsigned int u = 0; u < m_uNumVolumes; u++) {
        xStream << m_pxVolumes[u].m_xBox;
        xStream << m_pxVolumes[u].m_xOrient;
    }
    xStream << (unsigned int)m_eType;
    xStream << m_xCylindricalVolume.m_fRadius;
    xStream << m_xCylindricalVolume.m_xEnd0;
    xStream << m_xCylindricalVolume.m_xEnd1;
}

// Version 1 had one respawn point and applied to players. Version 2 had the flags but always applied to players.
// The type came in with version 1 and the cylinder with version 4.
void Simp_ServerEntity_DeathVolume::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    unsigned int uVersion;
    xStream >> uVersion;
    Asura_Entity_Server::ReadFromChunkStream(xStream);
    if (uVersion > 1) {
        xStream >> m_uDeathVolumeFlags;
        if (uVersion == 2)
            m_bAppliesToPlayers = true;
        unsigned int uOldNumRespawnPoints = m_uNumRespawnPoints;
        xStream >> m_uNumRespawnPoints;
        if (m_uNumRespawnPoints != uOldNumRespawnPoints) {
            delete[] m_puRespawnPoints;
            m_puRespawnPoints = new unsigned int[m_uNumRespawnPoints];
        }
        for (unsigned int u = 0; u < m_uNumRespawnPoints; u++)
            xStream >> m_puRespawnPoints[u];
        xStream >> m_xPosition;
        unsigned int uOldNumVolumes = m_uNumVolumes;
        xStream >> m_uNumVolumes;
        if (m_uNumVolumes != uOldNumVolumes) {
            delete[] m_pxVolumes;
            m_pxVolumes = new Asura_OrientedVolume[m_uNumVolumes];
        }
        for (unsigned int u = 0; u < m_uNumVolumes; u++) {
            xStream >> m_pxVolumes[u].m_xBox;
            xStream >> m_pxVolumes[u].m_xOrient;
        }
        unsigned int uType;
        xStream >> uType;
        m_eType = (SIMP_DEATHVOLUMETYPE)uType;
    } else {
        xStream >> m_uDeathVolumeFlags;
        m_bAppliesToPlayers = true;
        if (m_uNumRespawnPoints != 1) {
            delete[] m_puRespawnPoints;
            m_puRespawnPoints = new unsigned int[1];
            m_uNumRespawnPoints = 1;
        }
        xStream >> m_puRespawnPoints[0];
        xStream >> m_xPosition;
        unsigned int uOldNumVolumes = m_uNumVolumes;
        xStream >> m_uNumVolumes;
        if (m_uNumVolumes != uOldNumVolumes) {
            delete[] m_pxVolumes;
            m_pxVolumes = new Asura_OrientedVolume[m_uNumVolumes];
        }
        for (unsigned int u = 0; u < m_uNumVolumes; u++) {
            xStream >> m_pxVolumes[u].m_xBox;
            xStream >> m_pxVolumes[u].m_xOrient;
        }
        if (uVersion >= 1) {
            unsigned int uType;
            xStream >> uType;
            m_eType = (SIMP_DEATHVOLUMETYPE)uType;
        }
    }
    if (uVersion >= 4) {
        xStream >> m_xCylindricalVolume.m_fRadius;
        xStream >> m_xCylindricalVolume.m_xEnd0;
        xStream >> m_xCylindricalVolume.m_xEnd1;
    }
}

bool Simp_ServerEntity_DeathVolume::IsPositionInAnyDeathVolume(Asura_Vector_3 xPos)
{
    Asura_Hashed_List_It<Simp_ServerEntity_DeathVolume> xIterator(&s_xList);
    while (!xIterator.Done()) {
        Simp_ServerEntity_DeathVolume *pxVolume = xIterator.GetCurrent();
        if (pxVolume->IsPositionInVolume(xPos))
            return true;
        xIterator.Next();
    }
    return false;
}

// Starts the actor's death-volume move towards the respawn point (unless it's already in one). A respawn point
// entity first becomes the actor's respawn position and heading.
void Simp_ServerEntity_DeathVolume::RespawnActor(Simp_ServerEntity_Actor *pxActor, const unsigned int uRespawnPoint)
{
    Simp_Movement_System *pxMovementSystem = pxActor->GetMovementSystem();
    if (pxMovementSystem && pxMovementSystem->m_pxCurrentMove &&
        pxMovementSystem->m_pxCurrentMove->m_uHash == 0x540f6026)   // Simp_Move_DeathVolume
        return;
    if (uRespawnPoint != SIMP_DEATHVOLUME_LAST_SAFE_POSITION) {
        Simp_ServerEntity_Respawn *pxRespawn = Simp_ServerEntity_Respawn::FindEntity(uRespawnPoint);
        if (pxRespawn) {
            pxActor->SetRespawnPosition(pxRespawn->GetPosition());
            pxActor->SetRespawnOri(pxRespawn->GetOrientation().Heading());
        }
    }
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_DeathVolume_Start), 0, 0);
    if (pxMessage) {
        Simp_Msg_Move_DeathVolume_Start *pxData = (Simp_Msg_Move_DeathVolume_Start *)pxMessage->m_pData;
        if (pxData) {
            pxData->m_uID = 0x540f6026;   // Simp_Move_DeathVolume
            pxData->m_eType = m_eType;
            pxData->m_xRespawn = pxActor->GetRespawnPosition();
            pxData->m_fRespawnOri = pxActor->GetRespawnOri();
            pxData->m_bFromPlayerSystem = false;
            pxData->m_bForceAbort = true;
            pxMessage->m_bGuaranteed = true;
        }
        Send(pxMessage, pxActor->GetGuid());
    }
}
