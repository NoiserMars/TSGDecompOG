// Shover: static TSG physical object with a box that pushes actors away. Never updates its clients.
// While active, any server actor within 2x the box radius whose box intersects the shover's oriented box gets an
// impulse message: lateral force along heading + angle, vertical force downwards, scaled by frame time when the
// impulse is added. Each push fires event 10019. If the actor isn't dazed (and isn't already knocked down,
// flinching or flung, the last unless flung moves are ignored) it starts a heavy flinch along the impulse or a
// flung move. One actor GUID can be skipped. Activate/deactivate work like the updraft's.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_Shover.h"
#include "Simp_ServerEntity_Actor.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_Movement_System.h"
#include "Simp_Moves.h"
#include "Simp_PhysicalObject_Message.h"
#include "Asura_OBB.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Trig.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Timers.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the updraft's.
template <> inline Asura_Hashed_List<Simp_ServerEntity_Shover>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Shover> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Shover>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every shover, in four buckets.
Asura_Hashed_List<Simp_ServerEntity_Shover> Simp_ServerEntity_Shover::s_xList;

// Most-derived ctor builds the virtual bases (server entity w/ GUID, physical object w/o bounding-box index), then
// the TSG physical object. Starts active, joins the list. Defaults: unit box around origin, static physics object
// ignored by the simulation, lateral force 10, vertical 5, angle 0, no actor to skip (999). Never updates clients.
Simp_ServerEntity_Shover::Simp_ServerEntity_Shover(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), Asura_ServerEntity_PhysicalObject(-1)
{
    m_bIsActive = true;

    Classification = SIMP_ENTITYCLASS_SHOVER;

    s_xList.AddToList(this);

    m_xBB.Zero();
    m_xBB.Grow(0.5f);

    m_pxDynamicObject = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_STATIC);
    m_pxDynamicObject->SetIgnore(true);

    m_fLateral = 10.0f;
    m_fVertical = 5.0f;
    m_fAngle = 0.0f;
    m_uIgnoreGuid = ASURA_GUID_UNREGISTERED;

    SetNeverUpdateClient();
}

// Removes the shover from the list.
Simp_ServerEntity_Shover::~Simp_ServerEntity_Shover()
{
    s_xList.RemoveFromList(this);
}

// Saves chunk version (1), the TSG physical object's record, the flag word, the box's six floats, the three forces
// and the GUID to skip.
void Simp_ServerEntity_Shover::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1u;

    Simp_ServerEntity_PhysicalObject::WriteToChunkStream(xStream);

    xStream << m_uShoverFlags;

    for (unsigned int u = 0; u < 6; u++)
    {
        xStream << m_xBB.m_fElement[u];
    }

    xStream << m_fLateral;
    xStream << m_fVertical;
    xStream << m_fAngle;
    xStream << m_uIgnoreGuid;
}

// Reads the chunk version and the TSG physical object's record. Versions 0 and 1 have the shover's fields; version 1
// also has the GUID to skip.
void Simp_ServerEntity_Shover::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    unsigned int uVersion;
    uVersion = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);

    Simp_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(pcChunkBfr);

    if (uVersion <= 1)
    {
        m_uShoverFlags = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);

        for (unsigned int u = 0; u < 6; u++)
        {
            m_xBB.m_fElement[u] = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        }

        m_fLateral = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fVertical = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fAngle = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);

        if (uVersion >= 1)
        {
            m_uIgnoreGuid = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        }
    }
}

// Creates a shover for the GUID and fills it from the level chunk.
void Simp_ServerEntity_Shover::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_Shover *pxShover = new Simp_ServerEntity_Shover(uGUID);
    if (pxShover)
    {
        pxShover->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Pushes every actor in range, then updates the TSG physical object.
// NOTE: the original calls every header inline out of line in this one function, so inlining is off around it.
#pragma dont_inline on
void Simp_ServerEntity_Shover::Update()
{
    if (IsActive())
    {
        float fDoubleRadSq = 2.0f * m_xBB.CalculateRadius();
        fDoubleRadSq *= fDoubleRadSq;

        Asura_AVector3 xPos(*GetPosition());
        Asura_AMatrix3x3 xOri;
        xOri.FromMat3(*GetOrientation());

        Asura_OBB xOBB(m_xBB, xPos, xOri);

        for (Asura_Hashed_List_It<Simp_ServerEntity_Actor> xIt(Simp_ServerEntity_Actor::GetList(), true); !xIt.Done(); xIt.Next(true))
        {
            Simp_ServerEntity_Actor *pxActor = xIt.GetCurrent();

            if (pxActor && pxActor->GetGuid() != m_uIgnoreGuid)
            {
                Asura_Vector_3 xDisplacment(*GetPosition());
                xDisplacment -= *pxActor->GetPosition();

                if (xDisplacment.MagnitudeSquared() < fDoubleRadSq)
                {
                    Asura_AVector3 xActPos(*pxActor->GetPosition());
                    Asura_Bounding_Box *pxActBB = pxActor->GetBB();
                    Asura_Bounding_Box xZeroBB;
                    xZeroBB.Zero();
                    Asura_OBB xActorOBB(xZeroBB, xActPos);

                    if (pxActBB)
                    {
                        xActorOBB = Asura_OBB(*pxActBB, xActPos);
                    }

                    Asura_Vector_3 xImpulse(Asura_Maths::ZeroVector3);

                    if (xOBB.Intersects(xActorOBB))
                    {
                        Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_IMPULSE, sizeof(Simp_Msg_Impulse), 0, 0);

                        if (pxMessage)
                        {
                            Simp_Msg_Impulse *pxData = (Simp_Msg_Impulse *)pxMessage->GetData();

                            if (pxData)
                            {
                                float fAngle = GetOrientation()->Heading() + m_fAngle;

                                pxData->m_xVector.x = m_fLateral * Asura_Maths::Sine(fAngle);
                                pxData->m_xVector.y = -m_fVertical;
                                pxData->m_xVector.z = m_fLateral * Asura_Maths::Cosine(fAngle);

                                xImpulse = pxData->m_xVector;

                                if (m_bAddImpulse)
                                {
                                    pxData->m_xVector *= Asura_Timers::GetGameTimeSlice();
                                }

                                pxData->m_bKillMomentum = !m_bAddImpulse;
                            }

                            Send(pxMessage, pxActor->GetGuid());
                        }

                        SendMessagesForEvent(10019);

                        bool bKnockDown = !pxActor->IsDazed();

                        if (bKnockDown)
                        {
                            Simp_ClientEntity_Actor *pxClientActor = Simp_ClientEntity_Actor::FindEntity(pxActor->GetGuid());

                            if (pxClientActor)
                            {
                                Simp_Movement_System *pxMoveSystem = pxClientActor->GetMovementSystem();
                                Simp_Move *pxMove = pxMoveSystem ? pxMoveSystem->GetCurrentMove() : 0;

                                if (pxMove)
                                {
                                    unsigned int uMoveHash = pxMove->GetHash();
                                    bKnockDown = uMoveHash != Simp_Move_KnockdownLand::GetClassHash() &&
                                                 uMoveHash != Simp_Move_KnockdownDazed::GetClassHash() &&
                                                 uMoveHash != Simp_Move_KnockdownGetUp::GetClassHash() &&
                                                 uMoveHash != Simp_Move_HeavyFlinch::GetClassHash() &&
                                                 (m_bIgnoreFlungMoves || uMoveHash != Simp_Move_Flung::GetClassHash());
                                }
                            }
                        }

                        if (bKnockDown)
                        {
                            Asura_Message *pxMoveMessage;

                            if (m_bIgnoreFlungMoves)
                            {
                                pxMoveMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);

                                if (pxMoveMessage)
                                {
                                    Simp_Msg_Move_Start *pxStart = (Simp_Msg_Move_Start *)pxMoveMessage->GetData();

                                    if (pxStart)
                                    {
                                        pxStart->m_bFromPlayerSystem = false;
                                        pxStart->m_uID = Simp_Move_HeavyFlinch::GetClassHash();
                                        pxStart->m_uMsgFlags = 0;
                                        pxStart->m_uStartFlags = 0;
                                        pxStart->m_bForceAbort = true;
                                        pxStart->m_xDirection = xImpulse;
                                    }

                                    pxMoveMessage->UseGuaranteedDelivery();
                                    // NOTE: the original sends the impulse message a second time here, not the move
                                    // message it just filled; kept as the game has it.
                                    Send(pxMessage, pxActor->GetGuid());
                                }
                            }
                            else
                            {
                                pxMoveMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Flung_Start), 0, 0);

                                if (pxMoveMessage)
                                {
                                    Simp_Msg_Move_Flung_Start *pxFlung = (Simp_Msg_Move_Flung_Start *)pxMoveMessage->GetData();

                                    if (pxFlung)
                                    {
                                        pxFlung->m_uID = Simp_Move_Flung::GetClassHash();
                                        pxFlung->m_bTarget = false;
                                        pxFlung->m_bCanStartFalling = false;
                                        pxFlung->m_xTarget = Asura_Maths::ZeroVector3;
                                        pxFlung->m_bFromPlayerSystem = false;
                                        pxFlung->m_bForceAbort = true;
                                        pxMoveMessage->UseGuaranteedDelivery();
                                    }

                                    Send(pxMoveMessage, pxActor->GetGuid());
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    Simp_ServerEntity_PhysicalObject::Update();
}
#pragma dont_inline reset

// Active: clears the physical object's 0x40 flag and updates. Inactive: sets the flag and stops updating.
inline void Simp_ServerEntity_Shover::SetIsActive(bool bIsActive)
{
    m_bIsActive = bIsActive;
    if (m_bIsActive)
    {
        SetPhysicalObjectFlags(GetPhysicalObjectFlags() & ~0x40);
        SetNeverUpdates(false);
    }
    else
    {
        SetPhysicalObjectFlags(GetPhysicalObjectFlags() | 0x40);
        SetNeverUpdates(true);
    }
}

// Activate fires event 0 if the shover was inactive, deactivate fires event 1 if it was active; both then set the
// state. Everything else goes to the TSG physical object.
bool Simp_ServerEntity_Shover::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->m_usMsgID)
    {
        case ASURA_MSG_ACTIVATE:
        {
            if (!m_bIsActive)
            {
                SendMessagesForEvent(0);
            }

            SetIsActive(true);

            return true;
        }

        case ASURA_MSG_DEACTIVATE:
        {
            if (m_bIsActive)
            {
                SendMessagesForEvent(1);
            }

            SetIsActive(false);

            return true;
        }
    }

    return Simp_ServerEntity_PhysicalObject::HandleMessage(pxMsg);
}
