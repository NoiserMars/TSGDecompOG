// Trampoline: physics object that reports collisions. Each frame, any server actor that touched it and stands no
// higher than just above the box bottom gets flung, unless it's moving down or Homer is in a ball state.
// Fling: event 2, hit sound, impulse to the actor = bounce vel (vertical speed to reach bounce height under the
// actor's gravity, plus horizontal speed to land on the target if there is one). Not dazed -> starts its flung
// move. Player characters also trigger the trampoline interaction.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_Trampoline.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_ClientEntity_Homer.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Simp_PhysicalObject_Message.h"
#include "Simp_Moves.h"
#include "Asura_OBB.h"
#include "Asura_Maths.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Collision_Object.h"
#include "Asura_Physics_Object.h"
#include "Asura_Physics_System.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Simp_ServerEntity_Trampoline>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Trampoline> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Trampoline>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every trampoline, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_Trampoline> Simp_ServerEntity_Trampoline::s_xList(5);

Simp_ServerEntity_Trampoline::Simp_ServerEntity_Trampoline(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_PhysicsObject(999, true), m_uSoundEventOnHitHash(0), m_xBounce(0.0f, 5.0f, 0.0f),
      m_xTarget(0.0f, 0.0f, 0.0f), m_uTrampolineFlags(0)
{
    Classification = SIMP_ENTITYCLASS_TRAMPOLINE;

    s_xList.AddToList(this);
}

Simp_ServerEntity_Trampoline::~Simp_ServerEntity_Trampoline()
{
    s_xList.RemoveFromList(this);
}

void Simp_ServerEntity_Trampoline::Update()
{
    Asura_AVector3 xAPos(*GetPosition());
    Asura_AMatrix3x3 xAOri;
    xAOri.FromMat3(*GetOrientation());
    Asura_OBB xOBB(m_pxDynamicObject->GetCollisionObject()->GetBoundingBox(), xAPos, xAOri);
    Asura_Bounding_Box xAABB;
    xOBB.CalculateEnclosingAABB(xAABB);
    float fTop = xAABB.MinY + 0.1f;
    Asura_Physics_ObjectCollisionReport *pxCollisionReport = m_pxDynamicObject->GetObjectCollisionReportList();

    while (pxCollisionReport)
    {
        Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(pxCollisionReport->GetEntityGuid());
        if (pxActor)
        {
            if (pxActor->GetPosition()->y <= fTop)
            {
                const Asura_Physics_Object *pxPhysicsObject;
                const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(pxCollisionReport->GetEntityGuid());

                // A player's own (client) physics object knows his jump velocity.
                if (pxPlayer)
                {
                    pxPhysicsObject = pxPlayer->GetPhysicsObject();
                }
                else
                {
                    pxPhysicsObject = pxActor->GetPhysicsObject();
                }

                bool bFling = true;
                if (pxPhysicsObject)
                {
                    Asura_Vector_3 xLinVelocity;
                    if (pxPhysicsObject->GetType() == ASURA_PHYSICS_OBJECT_ACTOR)
                    {
                        pxPhysicsObject->GetActorJumpVelocity(xLinVelocity);
                    }
                    else
                    {
                        Asura_Vector_3 xRotVelocity;
                        pxPhysicsObject->GetVelocities(xLinVelocity, xRotVelocity);
                    }

                    if (xLinVelocity.y < 0.0f)
                    {
                        bFling = false;
                    }
                }

                const Simp_ClientEntity_Homer *pxHomer = Simp_ClientEntity_Homer::FindEntity(pxActor->GetGuid());
                if (pxHomer && pxHomer->m_eBallState)
                {
                    bFling = false;
                }

                if (bFling)
                {
                    SendMessagesForEvent(2);

                    PlaySoundEventOnClients(m_uSoundEventOnHitHash);

                    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_IMPULSE, sizeof(Simp_Msg_Impulse), 0, 0);
                    if (pxMessage)
                    {
                        Simp_Msg_Impulse *pxData = (Simp_Msg_Impulse *)pxMessage->GetData();
                        if (pxData)
                        {
                            pxData->m_xVector = m_xBounce;
                            float fG = Asura_Physics_System::GetGravityScalar() * pxPhysicsObject->GetGravityScale();
                            if (pxActor->m_eCharacterType == SIMP_CHARACTER_TYPE_BART)
                            {
                                fG = 3.0f * Asura_Physics_System::GetGravityScalar();
                            }
                            pxData->m_xVector.y = -AsuraPlatformSqrt(2.0f * m_xBounce.y * fG);
                            if (m_bHasTarget)
                            {
                                float fValueToSqrt = pxData->m_xVector.y * pxData->m_xVector.y +
                                                     2.0f * fG * (m_xTarget.y - pxActor->GetPosition()->y);

                                if (fValueToSqrt >= 0.0f)
                                {
                                    float fTimeToTarget = (AsuraPlatformSqrt(fValueToSqrt) - pxData->m_xVector.y) / fG;
                                    pxData->m_xVector.x = (m_xTarget.x - pxActor->GetPosition()->x) / fTimeToTarget;
                                    pxData->m_xVector.z = (m_xTarget.z - pxActor->GetPosition()->z) / fTimeToTarget;
                                }
                            }
                            else if (pxData->m_xVector.y)
                            {
                                pxData->m_xVector.x /= (-2.0f * pxData->m_xVector.y / fG);
                                pxData->m_xVector.z /= (-2.0f * pxData->m_xVector.y / fG);
                            }
                            pxData->m_bKillMomentum = true;
                            pxData->m_bIsForce = false;
                            pxData->m_bLimitedImpulse = true;
                            pxMessage->UseGuaranteedDelivery();
                        }

                        Send(pxMessage, pxActor->GetGuid());
                    }

                    if (!pxActor->IsDazed())
                    {
                        pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Flung_Start), 0, 0);
                        if (pxMessage)
                        {
                            Simp_Msg_Move_Flung_Start *pxFlung = (Simp_Msg_Move_Flung_Start *)pxMessage->GetData();
                            if (pxFlung)
                            {
                                pxFlung->m_uID = Simp_Move_Flung::GetClassHash();
                                pxFlung->m_bTarget = m_bHasTarget;
                                pxFlung->m_bCanStartFalling = true;
                                pxFlung->m_xTarget = m_bHasTarget ? m_xTarget : Asura_Maths::ZeroVector3;
                                pxFlung->m_bFromPlayerSystem = false;
                                pxFlung->m_bForceAbort = true;

                                pxMessage->UseGuaranteedDelivery();
                            }

                            Send(pxMessage, pxActor->GetGuid());
                        }
                    }

                    if (pxActor->Classification >= SIMP_ENTITYCLASS_BART && pxActor->Classification <= SIMP_ENTITYCLASS_MARGE)
                    {
                        Simp_ServerEntity_InteractionTrigger::ClientTrigger(SIMP_INTERACTION_PLAYER_TRAMPOLINE);
                    }
                }
            }
        }

        pxCollisionReport = pxCollisionReport->GetNextReport();
    }

    Simp_ServerEntity_PhysicsObject::Update();
}

// Saves chunk version (3), the physics object's record, hit sound, bounce velocity, target and flags.
void Simp_ServerEntity_Trampoline::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 3u;

    Simp_ServerEntity_PhysicsObject::WriteToChunkStream(xStream);

    xStream << m_uSoundEventOnHitHash;
    xStream << m_xBounce;
    xStream << m_xTarget;
    xStream << m_uTrampolineFlags;
}

// Version 0 only has the bounce height. Target and flags arrive in version 3. Before version 2 the physics object
// wasn't saved as externally controlled.
void Simp_ServerEntity_Trampoline::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);

    unsigned int uVersion;
    xStream >> uVersion;

    Simp_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(pcChunkBfr);

    xStream >> m_uSoundEventOnHitHash;

    if (uVersion >= 1)
    {
        xStream >> m_xBounce;
    }
    else
    {
        xStream >> m_xBounce.y;
    }

    if (uVersion >= 3)
    {
        xStream >> m_xTarget;
        xStream >> m_uTrampolineFlags;
    }

    if (uVersion < 2)
    {
        SetupPhysicsObject(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL, false);
    }
}

// Creates a trampoline for the GUID, fills it from the level chunk and makes its physics object report collisions.
void Simp_ServerEntity_Trampoline::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_Trampoline *pxTrampoline = new Simp_ServerEntity_Trampoline(uGUID);

    pxTrampoline->InitialiseFromChunkBuffer(pcChunkBfr);

    pxTrampoline->m_pxDynamicObject->SetReportObjectCollisions(true);
    pxTrampoline->m_pxDynamicObject->TeleportTo(*pxTrampoline->GetPosition());
}
