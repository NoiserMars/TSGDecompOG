// TSG damage volume. Each frame checks players and NPCs (per its object-type flags) whose pos, lowered a little,
// is inside the box. Damage: entry damage once on the first frame seen, plus per-second damage x frame time, or an
// instant kill. Dazed player isn't damaged again; instead the camera stops (if the volume asks), then the player
// is respawned through the volume's death volume, or put back at its own respawn pos once the dazed move plays.
// NPCs can be deactivated instead of damaged.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_DamageVolume.h"
#include "Simp_ServerEntity_DeathVolume.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_Homer.h"
#include "Simp_Moves.h"
#include "Simp_Msg_Damage.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Added to an actor's position before testing it against the box.
static const Asura_Vector_3 xENTITY_OFFSET(0.0f, -0.1f, 0.0f);

template <> inline Asura_Hashed_List<Simp_ServerEntity_DamageVolume>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_DamageVolume> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_DamageVolume>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every game damage volume, in four buckets.
Asura_Hashed_List<Simp_ServerEntity_DamageVolume> Simp_ServerEntity_DamageVolume::s_xList(2);

// Homer's rolling ball forms, and the same set plus Helium Homer.
static inline bool IsRollingBall(const Simp_ClientEntity_Homer *pxHomer)
{
    return pxHomer->m_eBallState == SIMP_HOMER_FAT_BALL || pxHomer->m_eBallState == SIMP_HOMER_FIRE_BALL;
}
static inline bool IsBall(const Simp_ClientEntity_Homer *pxHomer)
{
    return IsRollingBall(pxHomer) || pxHomer->m_eBallState == SIMP_HOMER_HELIUM_BALL;
}

// Death volume lookup, same as in the damager object.
inline Simp_ServerEntity_DeathVolume *Simp_ServerEntity_DeathVolume::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}

inline void Simp_ServerEntity_DamageVolume::SendMessageTo(unsigned short usMsgID, unsigned int uTo) const
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(usMsgID, 0, 0, 0);
    if (pxMessage)
    {
        pxMessage->To = uTo;
        pxMessage->From = GetGuid();
        pxMessage->UseGuaranteedDelivery();
        Asura_Network::Send(pxMessage, true, true);
    }
}

Simp_ServerEntity_DamageVolume::~Simp_ServerEntity_DamageVolume()
{
    s_xList.RemoveFromList(this);
}

void Simp_ServerEntity_DamageVolume::Update()
{
    if (IsDestroyed())
    {
        return;
    }

    for (unsigned int u = 0; u < 4; ++u)
    {
        m_auActorsInVolume[u] = 999;
    }

    if (m_uObjectTypeFlags & 1)
    {
        for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xPlayerIt(&Simp_ServerEntity_Player::s_xList); !xPlayerIt.Done();
             xPlayerIt.Next())
        {
            Simp_ServerEntity_Player *pxPlayer = xPlayerIt.GetCurrent();
            if (pxPlayer)
            {
                if (m_xVolume.Contains(*pxPlayer->GetPosition() + xENTITY_OFFSET))
                {
                    if (!pxPlayer->IsDazed())
                    {
                        ApplyDamageToActor(pxPlayer);
                    }
                    else
                    {
                        if (m_bStopCamera)
                        {
                            SendMessageTo(0x805b, pxPlayer->GetGuid());
                        }

                        if (m_uDeathVolumeGuid != ASURA_GUID_UNREGISTERED)
                        {
                            Simp_ServerEntity_DeathVolume *pxDeathVolume =
                                Simp_ServerEntity_DeathVolume::FindEntity(GetDeathVolumeGuid());
                            if (pxDeathVolume)
                            {
                                unsigned int uRespawnPoint = pxDeathVolume->ChooseRespawnPoint(pxPlayer);
                                pxDeathVolume->RespawnActor(pxPlayer, uRespawnPoint);
                                continue;
                            }
                        }

                        const Simp_ClientEntity_Player *pxClientPlayer =
                            Simp_ClientEntity_Player::FindEntity(pxPlayer->GetGuid());
                        if (pxClientPlayer)
                        {
                            if (pxClientPlayer->GetCharacterType() == SIMP_CHARACTER_TYPE_HOMER)
                            {
                                const Simp_ClientEntity_Homer *pxHomer = (const Simp_ClientEntity_Homer *)pxClientPlayer;
                                if (IsBall(pxHomer) || pxHomer->m_eBallState == SIMP_HOMER_GUMMI)
                                {
                                    continue;
                                }
                            }

                            Simp_Movement_System *pxMovementSystem = pxClientPlayer->m_pxMovementSystem;
                            if (pxMovementSystem)
                            {
                                Simp_Move *pxCurrentMove = pxMovementSystem->m_pxCurrentMove;
                                if (!pxCurrentMove || pxCurrentMove->m_uHash == Simp_Move_KnockdownDazed::GetClassHash())
                                {
                                    // The player is put back at its own respawn position if it has one. The default position and orientation get
                                    // copied but never used.
                                    bool bValid = pxPlayer->m_bRespawnPositionValid;
                                    Asura_Vector_3 xDefaultPosition = Asura_Maths::ZeroVector3;
                                    Asura_Matrix_3x3 xDefaultOrientation = Asura_Maths::IdentityMatrix3x3;
                                    if (bValid)
                                    {
                                        Asura_Vector_3 xRespawnPosition = pxPlayer->GetRespawnPosition();
                                        Asura_Euler_3 xEuler(0.0f, pxPlayer->GetRespawnOri(), 0.0f);
                                        Asura_Matrix_3x3 xRespawnOrientation;
                                        xEuler.ToMatrix(xRespawnOrientation);
                                        pxPlayer->TeleportTo(xRespawnPosition, xRespawnOrientation, true);
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    if (m_uObjectTypeFlags & 2)
    {
        for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xList); !xIt.Done(); xIt.Next())
        {
            Simp_ServerActor_NPC *pxNPC = xIt.GetCurrent();
            if (pxNPC && !pxNPC->IsDead() && pxNPC->IsActive())
            {
                if (m_xVolume.Contains(*pxNPC->GetPosition() + xENTITY_OFFSET))
                {
                    if (m_bDeactivateActor && !Simp_ClientEntity_Actor::IsPlayerCharacter(pxNPC->m_eCharacterType))
                    {
                        SendMessageTo(ASURA_MSG_DEACTIVATE, pxNPC->GetGuid());
                    }
                    else
                    {
                        ApplyDamageToActor(pxNPC);
                    }
                }
            }
        }
    }

    for (unsigned int u = 0; u < 4; ++u)
    {
        m_auActorsInVolumeLastFrame[u] = m_auActorsInVolume[u];
    }
}

// Damages or kills one actor in the volume. Marks it seen this frame; not seen last frame -> entry damage too.
// Damage type = lowest one the volume deals that the actor doesn't resist.
void Simp_ServerEntity_DamageVolume::ApplyDamageToActor(const Simp_ServerEntity_Actor *pxActor)
{
    if (!m_bInstantKill && m_fDamagePerSec == 0.0f && m_fEntryDamage == 0.0f)
    {
        return;
    }

    bool bJustEntered = true;
    for (unsigned int u = 0; u < 4; ++u)
    {
        if (m_auActorsInVolumeLastFrame[u] == pxActor->GetGuid())
        {
            bJustEntered = false;
        }
    }

    for (unsigned int u = 0; u < 4; ++u)
    {
        if (m_auActorsInVolume[u] == 999)
        {
            m_auActorsInVolume[u] = pxActor->GetGuid();
            break;
        }
    }

    if (!m_bInstantKill && m_fDamagePerSec == 0.0f && !bJustEntered)
    {
        return;
    }

    Asura_Message *pxDamageMsg = Asura_Network::CreateMessage(SIMP_MSGID_DAMAGE, sizeof(Simp_Msg_Damage), 0, 0);
    if (!pxDamageMsg)
    {
        return;
    }

    SIMP_DAMAGETYPE eDamageType = SIMP_DT_NORMAL;

    if (!m_bInstantKill)
    {
        unsigned int uApplicableDamageTypes = m_uDamageTypeFlags & ~pxActor->m_uResistance;

        if (!uApplicableDamageTypes)
        {
            Asura_Network::DestroyMessage(pxDamageMsg);
            return;
        }

        for (unsigned int u = 0; u < 14; ++u)
        {
            if (uApplicableDamageTypes & (1 << u))
            {
                eDamageType = (SIMP_DAMAGETYPE)u;
                break;
            }
        }
    }

    Simp_Msg_Damage *pxDamageData = (Simp_Msg_Damage *)pxDamageMsg->m_pData;

    pxDamageData->m_fDamage = (bJustEntered ? m_fEntryDamage : 0.0f) + m_fDamagePerSec * Asura_Timers::GetGameTimeSlice();
    pxDamageData->m_eType = eDamageType;
    pxDamageData->m_uSourceEntity = GetGuid();
    pxDamageData->m_iHitLocation = 0;
    pxDamageData->m_uHitAttachment = 0;

    pxDamageData->m_xDirection = *pxActor->GetPosition() - m_xVolume.CalculateCentre();
    pxDamageData->m_xDirection.Normalise();

    unsigned int uFlags = 0;

    if (m_bInstantKill)
    {
        uFlags |= 0x10;

        if (Simp_ClientEntity_Actor::IsPlayerCharacter(pxActor->m_eCharacterType) && m_bStopCamera)
        {
            SendMessageTo(0x805b, pxActor->GetGuid());
        }
    }

    if (m_bKnockBack)
    {
        uFlags |= 1;
    }

    pxDamageData->m_uFlags = uFlags;

    pxDamageMsg->To = pxActor->GetGuid();
    pxDamageMsg->From = GetGuid();
    pxDamageMsg->UseGuaranteedDelivery();

    Asura_Network::Send(pxDamageMsg, true, true);
}

// Reads the chunk version, the engine volume's record and the game flags, then the entry damage (from version 1) and
// the death volume (from version 2). An inactive volume never updates.
void Simp_ServerEntity_DamageVolume::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    int iVersion;

    xStream >> iVersion;

    Asura_ServerEntity_DamageVolume::InitialiseFromChunkBuffer(pcChunkBuffer);

    xStream >> m_uAllSimpDVFlags;

    if (iVersion >= 1)
    {
        xStream >> m_fEntryDamage;
    }

    if (iVersion >= 2)
    {
        xStream >> m_uDeathVolumeGuid;
    }

    SetNeverUpdates(!m_bActive);
}

void Simp_ServerEntity_DamageVolume::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 2;

    Asura_ServerEntity_DamageVolume::WriteToChunkStream(xStream);

    xStream << m_uAllSimpDVFlags;
    xStream << m_fEntryDamage;
    xStream << m_uDeathVolumeGuid;
}

// Creates a damage volume for the GUID and fills it from the level chunk.
void Simp_ServerEntity_DamageVolume::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Simp_ServerEntity_DamageVolume *pxDV = new Simp_ServerEntity_DamageVolume(uGuid);
    if (pxDV)
    {
        pxDV->InitialiseFromChunkBuffer(pcChunkBuffer);
    }
}

// The engine volume handles the message. Activating or deactivating the volume also starts or stops its updates.
bool Simp_ServerEntity_DamageVolume::HandleMessage(const Asura_Message *pxMessage)
{
    bool bHandled = Asura_ServerEntity_DamageVolume::HandleMessage(pxMessage);

    if (pxMessage->m_usMsgID == ASURA_MSG_ACTIVATE || pxMessage->m_usMsgID == ASURA_MSG_DEACTIVATE)
    {
        SetNeverUpdates(!m_bActive);
        return true;
    }

    return bHandled;
}

bool Simp_ServerEntity_DamageVolume::IsPositionInAnyDamageVolume(Asura_Vector_3 xPosition)
{
    for (Asura_Hashed_List_It<Simp_ServerEntity_DamageVolume> xIt(&s_xList); !xIt.Done(); xIt.Next())
    {
        Simp_ServerEntity_DamageVolume *pxDV = xIt.GetCurrent();
        if (pxDV->m_xVolume.Contains(xPosition))
        {
            return true;
        }
    }

    return false;
}
