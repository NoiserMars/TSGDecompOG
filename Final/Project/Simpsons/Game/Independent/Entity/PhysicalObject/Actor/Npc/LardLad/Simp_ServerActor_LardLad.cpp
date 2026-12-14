// Server-side Lard Lad boss.
// Three hatches, each a lift entity linked to a marker, with a collision object following the hatch's bone. Hit
// hatch -> opens and brings a switch to its marker. Switch used -> hatch killed; otherwise it closes again and
// players standing on it get pushed away. Also: collision objects on head and body, pushes actors that touch it,
// eye lasers.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerActor_LardLad.h"
#include "Simp_ServerEntity_LardLadFlap.h"
#include "Simp_ClientEntity_LardLadFlap.h"
#include "Simp_ServerEntity_Interactive.h"
#include "Simp_ServerEntity_PhysicsObject.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_ClientActor_NPC.h"
#include "Simp_PhysicalObject_Message.h"
#include "Simp_Moves.h"
#include "Simp_Msg_Damage.h"
#include "Asura_Collision_Box.h"
#include "Asura_Physics_Object.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Animation.h"
#include "Asura_StreamValueViews.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Trig.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Where the switch and killed hatches get parked while not in use.
static Asura_Vector_3 xOutOfTheWay(0.0f, 1000.0f, 0.0f);

// One hatch: its skin, its opening animation, the marker it's linked to and where the switch's use area lies.
class LardLadFlapTable {
public:
    unsigned int m_uSkin;
    unsigned int m_uOpenAnim;
    unsigned int m_uMarker;
    Asura_Vector_3 m_xSwitchOffset;
};
LardLadFlapTable s_xLardLadFlapTable[SIMP_LARDLAD_NUM_FLAPS] = {
    { 0x13fe72ac, 0x6e2937fd, 0xa9bd5643, Asura_Vector_3(0.0f, -0.21f, 0.75f) },    // "lardlad_hatchdoor_rear", "lardlad_hatchdoor_rear_open", "hatch_rear"
    { 0x13f752aa, 0xe352a6bf, 0xa9b63641, Asura_Vector_3(0.0f, -0.21f, 0.25f) },    // "lardlad_hatchdoor_body", "lardlad_hatchdoor_body_open", "hatch_body"
    { 0x13f9e6e8, 0x8b990941, 0xa9b8ca7f, Asura_Vector_3(0.0f, 0.0f, 0.5f) },    // "lardlad_hatchdoor_head", "lardlad_hatchdoor_head_open", "hatch_head"
};

// Markers for the two eyes.
static const unsigned int s_puLardLadEyeMarkers[2] = { 0x973be72a, 0x149817b0 };    // "l_eye_laser", "r_eye_laser"

// WEAK inline copies this file keeps.
inline Simp_ClientActor_NPC *Simp_ClientActor_NPC::FindEntity(unsigned int guid)
{
    return FindAttractorParent(s_xList, guid);
}
inline bool Asura_ClientEntity_PhysicalObject::GetMarkerLocationFromHash(unsigned int uHash, Asura_Vector_3 *pxPosition,
                                                                         Asura_Matrix_3x3 *pxOrientation, bool bWorld,
                                                                         int iFrame) const
{
    return m_xShapeInstance.GetMarkerLocationFromHash(uHash, pxPosition, pxOrientation, bWorld, iFrame);
}
inline Asura_Animation *Asura_Shape_Instance::GetAnimation() const
{
    return m_pxAnimation;
}
inline const Asura_Shape_Instance *Asura_ClientEntity_PhysicalObject::GetShapeInstance() const
{
    return &m_xShapeInstance;
}
inline Asura_Hashed_List<Simp_ServerActor_NPC> *Simp_ServerActor_NPC::GetBuddyList()
{
    return &s_xBuddies;
}

// Virtual bases get the guid and bounding-box index -1, the NPC base gets the invalid guid (999).
Simp_ServerActor_LardLad::Simp_ServerActor_LardLad(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerActor_NPC(999),
      m_uSwitchGuid(ASURA_GUID_UNREGISTERED), m_uFlapOpenState(0), m_uSwitchInUseState(0), m_uFlapHitCount(0),
      m_uCurrentSelectedTargetGuid(ASURA_GUID_UNREGISTERED), m_bDialogueHatch1Played(false), m_uDonutGuid(ASURA_GUID_UNREGISTERED),
      m_fCollisionCheckTimer(0.0f), m_bShoversOn(false), m_fNextFlapTimer(-1.0f), m_uUnused268(0), m_uUnused26C(0)
{
    Classification = SIMP_ENTITYCLASS_LARDLAD;
    m_uAnimTableHashID = 0xfd1ca1c8;    // "Lardlad"
    SetSkinAndAnimID(0xfd1ca1c8, 0);    // "Lardlad"
    m_bKeepWeaponAway = true;

    int i;
    for (i = 0; i < SIMP_LARDLAD_NUM_PHYSICSOBJECTS; i++)
    {
        m_pxPhysicsObjects[i] = 0;
    }
    for (i = 0; i < SIMP_LARDLAD_NUM_COLLISIONOBJECTS; i++)
    {
        m_pxCollisionObjects[i] = 0;
    }
    for (i = 0; i < SIMP_LARDLAD_NUM_FLAPS; i++)
    {
        m_auFlapGuids[i] = 999;
        m_xFlaps[i].m_iState = SIMP_LARDLAD_FLAP_CLOSED;
        m_xFlaps[i].m_fAngle = 0.0f;
        m_xFlaps[i].m_fTimer = 0.0f;
        m_xFlaps[i].m_pxPhysicsObject = 0;
        m_xFlaps[i].m_uGuid = ASURA_GUID_UNREGISTERED;
    }
}

Simp_ServerActor_LardLad::~Simp_ServerActor_LardLad()
{
    Asura_Physics_Object::Destroy(m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_HEAD]);
    m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_HEAD] = 0;
    Asura_Physics_Object::Destroy(m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_BODY]);
    m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_BODY] = 0;

    for (int i = 0; i <= 2; i++)
    {
        if (m_xFlaps[i].m_pxPhysicsObject)
        {
            delete m_pxCollisionObjects[i];
            m_pxCollisionObjects[i] = 0;
            Asura_Physics_Object::Destroy(m_xFlaps[i].m_pxPhysicsObject);
            m_xFlaps[i].m_pxPhysicsObject = 0;
        }
    }

    delete m_pxCollisionObjects[SIMP_LARDLAD_COLLISIONOBJECT_HEAD];
    m_pxCollisionObjects[SIMP_LARDLAD_COLLISIONOBJECT_HEAD] = 0;
    delete m_pxCollisionObjects[SIMP_LARDLAD_COLLISIONOBJECT_BODY];
    m_pxCollisionObjects[SIMP_LARDLAD_COLLISIONOBJECT_BODY] = 0;
}

void Simp_ServerActor_LardLad::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerActor_LardLad *pxLardLad = new Simp_ServerActor_LardLad(uGUID);
    if (pxLardLad)
    {
        pxLardLad->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// From version 1000 on, the hatch, switch and donut guids are stored after the NPC's data.
void Simp_ServerActor_LardLad::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    int iVersion = *(const int *)pcChunkBuffer;
    if (iVersion < 1000)
    {
        Simp_ServerActor_NPC::InitialiseFromChunkBuffer(pcChunkBuffer);
        return;
    }
    pcChunkBuffer += sizeof(int);

    Simp_ServerActor_NPC::InitialiseFromChunkBuffer(pcChunkBuffer);

    for (int i = 0; i < SIMP_LARDLAD_NUM_FLAPS; i++)
    {
        m_auFlapGuids[i] = 999;
        m_auFlapGuids[i] = *(const unsigned int *)pcChunkBuffer;
        pcChunkBuffer += sizeof(unsigned int);
    }

    m_uSwitchGuid = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_uDonutGuid = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);

    if (iVersion >= 1001)
    {
        pcChunkBuffer += 2 * sizeof(unsigned int);
    }
}

void Simp_ServerActor_LardLad::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1002;

    Simp_ServerActor_NPC::WriteToChunkStream(xStream);

    for (int i = 0; i < SIMP_LARDLAD_NUM_FLAPS; i++)
    {
        xStream << m_xFlaps[i].m_uGuid;
    }
    xStream << m_uSwitchGuid;
    xStream << m_uDonutGuid;
}

// Head and body each get a box the physics system reports collisions for.
void Simp_ServerActor_LardLad::CreateHeadAndBodyCollisionObjects()
{
    Asura_Bounding_Box xBB;
    {
        xBB.MinX = -2.1f;
        xBB.MaxX = 2.1f;
        xBB.MinY = -2.1f;
        xBB.MaxY = 2.1f;
        xBB.MinZ = -2.1f;
        xBB.MaxZ = 2.1f;
        m_pxCollisionObjects[SIMP_LARDLAD_COLLISIONOBJECT_HEAD] = new Asura_Collision_Box(xBB);
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_HEAD] = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_HEAD]->SetAssociatedEntityGuid(GetGuid());
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_HEAD]->SetCollisionObject(
            m_pxCollisionObjects[SIMP_LARDLAD_COLLISIONOBJECT_HEAD]);
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_HEAD]->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_SPHERE);
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_HEAD]->SetHandleToIgnore(GetPhysicsObjectHandle());
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_HEAD]->SetCollisionGroups(16);
    }
    {
        xBB.MinX = -1.6f;
        xBB.MaxX = 1.6f;
        xBB.MinY = -1.6f;
        xBB.MaxY = 1.6f;
        xBB.MinZ = -1.6f;
        xBB.MaxZ = 1.6f;
        m_pxCollisionObjects[SIMP_LARDLAD_COLLISIONOBJECT_BODY] = new Asura_Collision_Box(xBB);
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_BODY] = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_BODY]->SetAssociatedEntityGuid(GetGuid());
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_BODY]->SetCollisionObject(
            m_pxCollisionObjects[SIMP_LARDLAD_COLLISIONOBJECT_BODY]);
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_BODY]->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_SPHERE);
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_BODY]->SetHandleToIgnore(GetPhysicsObjectHandle());
        m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_BODY]->SetCollisionGroups(16);
    }
}

// Gives an existing hatch entity its collision object. False if the hatch isn't there.
bool Simp_ServerActor_LardLad::CreateCollisionObjectForFlap(unsigned int uGuid, int iFlap)
{
    Simp_ServerEntity_LardLadFlap *pxFlap = Simp_ServerEntity_LardLadFlap::FindEntity(uGuid);
    if (pxFlap)
    {
        Asura_Bounding_Box xFlapBB;
        xFlapBB.MinX = -1.0f;
        xFlapBB.MaxX = 1.0f;
        xFlapBB.MinY = -0.2f;
        xFlapBB.MaxY = 0.1f;
        xFlapBB.MinZ = 0.0f;
        xFlapBB.MaxZ = 1.4f;
        float fFlapAngles[SIMP_LARDLAD_NUM_FLAPS] = { 1.2f, 2.25f, 1.5f };

        m_pxCollisionObjects[iFlap] = new Asura_Collision_Box(xFlapBB);

        Asura_Physics_Object *pxPhysicsObject = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
        pxPhysicsObject->SetAssociatedEntityGuid(pxFlap->GetGuid());
        pxPhysicsObject->SetCollisionObject(m_pxCollisionObjects[iFlap]);
        pxPhysicsObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_OBB);
        pxPhysicsObject->SetHandleToIgnore(GetPhysicsObjectHandle());
        pxPhysicsObject->SetIgnore(true);
        pxPhysicsObject->SetCollisionGroups(16);

        m_xFlaps[iFlap].m_pxPhysicsObject = pxPhysicsObject;
        m_xFlaps[iFlap].m_fAngle = fFlapAngles[iFlap];
        m_xFlaps[iFlap].m_uGuid = uGuid;
        m_xFlaps[iFlap].m_iState = SIMP_LARDLAD_FLAP_CLOSED;
        return true;
    }
    return false;
}

// Creates the three hatch entities, links each to its marker and gives it its collision object.
void Simp_ServerActor_LardLad::CreateFlapsAndCollisionObjects()
{
    for (int i = 0; i <= 2; i++)
    {
        Simp_ServerEntity_LardLadFlap *pxFlap = Simp_ServerEntity_LardLadFlap::Create();
        pxFlap->SetSkinAndAnimID(s_xLardLadFlapTable[i].m_uSkin, 0);
        pxFlap->LinkToParent(GetGuid(), s_xLardLadFlapTable[i].m_uMarker, true);
        if (pxFlap->m_pxDynamicObject)
        {
            pxFlap->m_pxDynamicObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_OBB);
        }
        pxFlap->SetNoCollisionsFlag(true);

        Asura_Bounding_Box xFlapBB;
        xFlapBB.MinX = -1.0f;
        xFlapBB.MaxX = 1.0f;
        xFlapBB.MinY = -0.2f;
        xFlapBB.MaxY = 0.1f;
        xFlapBB.MinZ = 0.0f;
        xFlapBB.MaxZ = 1.4f;
        float fFlapAngles[SIMP_LARDLAD_NUM_FLAPS] = { 1.2f, 2.25f, 1.5f };

        m_pxCollisionObjects[i] = new Asura_Collision_Box(xFlapBB);

        Asura_Physics_Object *pxPhysicsObject = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_EXTERNALCONTROL);
        pxPhysicsObject->SetAssociatedEntityGuid(pxFlap->GetGuid());
        pxPhysicsObject->SetCollisionObject(m_pxCollisionObjects[i]);
        pxPhysicsObject->SetCollisionProxy(Asura_Physics_Object::COLLISION_PROXY_OBB);
        pxPhysicsObject->SetHandleToIgnore(GetPhysicsObjectHandle());
        pxPhysicsObject->SetIgnore(true);
        pxPhysicsObject->SetCollisionGroups(16);

        m_xFlaps[i].m_pxPhysicsObject = pxPhysicsObject;
        m_xFlaps[i].m_fAngle = fFlapAngles[i];
        m_xFlaps[i].m_uGuid = pxFlap->GetGuid();
        m_auFlapGuids[i] = pxFlap->GetGuid();
        m_xFlaps[i].m_iState = SIMP_LARDLAD_FLAP_CLOSED;
    }
}

// Message 0x801a payload: the target to select.
struct Simp_Msg_SetSelectedTarget {
    unsigned int m_uTargetGuid;
};

// Type 9 damage from a closed hatch opens that hatch. Other damage from Homer makes him comment on it. Message
// 0x801a selects a target.
bool Simp_ServerActor_LardLad::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->GetMsgID())
    {
    case SIMP_MSGID_DAMAGE:
    {
        const Simp_Msg_Damage *pxData = (const Simp_Msg_Damage *)pxMessage->m_pData;
        if (!pxData)
        {
            return false;
        }

        if (pxData->m_eType == 9)
        {
            for (int i = 0; i < SIMP_LARDLAD_NUM_FLAPS; i++)
            {
                if (m_xFlaps[i].m_iState == SIMP_LARDLAD_FLAP_CLOSED)
                {
                    if (m_xFlaps[i].m_uGuid == pxMessage->GetFromGuid())
                    {
                        m_uFlapHitCount++;

                        Simp_ServerEntity_LardLadFlap *pxFlap = Simp_ServerEntity_LardLadFlap::FindEntity(m_xFlaps[i].m_uGuid);
                        if (pxFlap)
                        {
                            pxFlap->ChangeAnim(s_xLardLadFlapTable[i].m_uOpenAnim, 0, 2, 0.2f, 0.0f, 1.0f);
                            m_xFlaps[i].m_iState = SIMP_LARDLAD_FLAP_OPENING;
                        }
                    }
                    return true;
                }
            }
        }
        else
        {
            if ((unsigned int)pxData->m_eType <= 1)
            {
                Simp_ServerEntity_Homer *pxHomer = FindAttractorParent(Simp_ServerEntity_Homer::s_xList, pxData->m_uSourceEntity);
                if (pxHomer && pxHomer->IsActive())
                {
                    pxHomer->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_HINT_CANT_DAMAGE_LL);
                }
            }
            return Simp_ServerActor_NPC::HandleMessage(pxMessage);
        }
        return true;
    }

    case SIMP_MSGID_SET_SELECTED_TARGET:
    {
        const Simp_Msg_SetSelectedTarget *pxData = (const Simp_Msg_SetSelectedTarget *)pxMessage->m_pData;
        if (pxData)
        {
            m_uCurrentSelectedTargetGuid = pxData->m_uTargetGuid;
        }
        return true;
    }
    }

    return Simp_ServerActor_NPC::HandleMessage(pxMessage);
}

// Finds or creates the donut, the collision objects, the hatches and the switch.
void Simp_ServerActor_LardLad::PostLoadInitialise()
{
    Simp_ServerActor_NPC::PostLoadInitialise();

    Simp_ServerEntity_PhysicsObject *pxDonut = Simp_ServerEntity_PhysicsObject::FindEntity(m_uDonutGuid);
    if (!pxDonut)
    {
        pxDonut = Simp_ServerEntity_PhysicsObject::Create();
        pxDonut->SetSkinAndAnimID(0x629ab099, 0);    // "LardLad_Doughnut"
        pxDonut->LinkToParent(GetGuid(), 0x453cad4f, true);    // "l_weapon"
        if (pxDonut->m_pxDynamicObject)
        {
            pxDonut->m_pxDynamicObject->SetCollisionGroups(16);
        }
        m_uDonutGuid = pxDonut->GetGuid();
    }
    else if (pxDonut->m_uParentGuid == ASURA_GUID_UNREGISTERED)
    {
        pxDonut->SetSkinAndAnimID(0x629ab099, 0);    // "LardLad_Doughnut"
        pxDonut->LinkToParent(GetGuid(), 0x453cad4f, true);    // "l_weapon"
        if (pxDonut->m_pxDynamicObject)
        {
            pxDonut->m_pxDynamicObject->SetCollisionGroups(16);
        }
    }

    CreateHeadAndBodyCollisionObjects();

    for (int i = 0; i < SIMP_LARDLAD_NUM_FLAPS; i++)
    {
        if (m_auFlapGuids[i] != 999)
        {
            if (!CreateCollisionObjectForFlap(GetFlapGuid(i), i))
            {
                CreateFlapsAndCollisionObjects();
                i = SIMP_LARDLAD_NUM_FLAPS;
            }
        }
        else
        {
            CreateFlapsAndCollisionObjects();
            i = SIMP_LARDLAD_NUM_FLAPS;
        }
    }

    Simp_ServerEntity_LardLadFlap *pxFlap = Simp_ServerEntity_LardLadFlap::FindEntity(m_xFlaps[0].m_uGuid);
    if (pxFlap)
    {
        pxFlap->MakeClientUpdateMessage();
        Send(Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0), m_xFlaps[0].m_uGuid);
        m_xFlaps[0].m_pxPhysicsObject->SetIgnore(false);
    }

    Simp_ServerEntity_Interactive *pxSwitch = Simp_ServerEntity_Interactive::FindEntity(m_uSwitchGuid);
    if (!pxSwitch)
    {
        pxSwitch = Simp_ServerEntity_Interactive::Create();
        m_uSwitchGuid = pxSwitch->GetGuid();
    }
    pxSwitch->SetSkinAndAnimID(0x1c792822, 0);    // "BSA_Ammo_Shadow"
    pxSwitch->TeleportTo(xOutOfTheWay, *pxSwitch->GetOrientation(), true);
    pxSwitch->SetNoCollisionsFlag(true);
    pxSwitch->SetPhysicalObjectFlags(pxSwitch->m_uPhysicalObjectFlags | 0x40);
    pxSwitch->m_auPlayerAnimHashes[0] = 0x105de27c;    // "bart_lardlad_destroy_wiring"
    pxSwitch->m_auPlayerAnimHashes[1] = 0x6fd85198;    // "homer_csa_lardlad_destroy_wiring"

    if (m_pxDynamicObject)
    {
        m_pxDynamicObject->SetAxisConstraint(Asura_Physics_Object::AXIS_CONSTRAINT_Y_AXIS);
        m_pxDynamicObject->SetActorDontPushActors(false);
        m_pxDynamicObject->SetReportObjectCollisions(true);
        m_pxDynamicObject->SetInvMass(0.01f);
        m_pxDynamicObject->SetCollisionGroups(16);
    }
}

// What Lard Lad's physics object collided with: destructible objects are destroyed; while the shovers are on,
// actors get pushed away to the front or the back.
void Simp_ServerActor_LardLad::CheckCollisiontReport() const
{
    const Asura_Physics_ObjectCollisionReport *pxReport = m_pxDynamicObject->GetObjectCollisionReportList();
    while (pxReport)
    {
        unsigned int uGuid = pxReport->GetEntityGuid();
        pxReport = pxReport->GetNextReport();

        Simp_ServerEntity_DestructibleObject *pxDestructible = Simp_ServerEntity_DestructibleObject::FindEntity(uGuid);
        if (pxDestructible)
        {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_APPLY_DAMAGE, sizeof(Simp_Msg_ApplyDamage), 0, 0);
            if (pxMessage)
            {
                Simp_Msg_ApplyDamage *pxData = (Simp_Msg_ApplyDamage *)pxMessage->GetData();
                if (pxData)
                {
                    pxData->m_uFlags = 0;
                    pxData->m_iType = 10;
                    pxData->m_fDamage = 999.0f;
                }
                pxMessage->To = uGuid;
                pxMessage->From = GetGuid();
                Asura_Network::Send(pxMessage, true, true);
            }
        }
        else if (m_bShoversOn)
        {
            Simp_ServerEntity_Actor *pxActor = Simp_ServerEntity_Actor::FindEntity(uGuid);
            if (pxActor)
            {
                Simp_Msg_Impulse *pxData;
                Asura_Matrix_3x3 xOrientation(*GetOrientation());
                Asura_Vector_3 xFacing(xOrientation.e13, 0.0f, xOrientation.e33);
                xFacing.Normalise();

                Asura_Vector_3 xToActor = *pxActor->GetPosition() - *GetPosition();
                xToActor.y = 0.0f;
                xToActor.Normalise();

                float fDot = xToActor * xFacing;
                bool bInFront = true;
                if (fDot < 0.0f)
                {
                    bInFront = false;
                }

                Asura_Vector_3 xImpulse(Asura_Maths::ZeroVector3);

                Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_IMPULSE, sizeof(Simp_Msg_Impulse), 0, 0);
                if (pxMessage)
                {
                    pxData = (Simp_Msg_Impulse *)pxMessage->GetData();
                    if (pxData)
                    {
                        float fAngle = GetOrientation()->Heading();
                        if (!bInFront)
                        {
                            fAngle += 180.0f;
                        }

                        pxData->m_xVector.x = 15.0f * Asura_Maths::Sine(fAngle);
                        pxData->m_xVector.y = -6.0f;
                        pxData->m_xVector.z = 15.0f * Asura_Maths::Cosine(fAngle);

                        xImpulse = pxData->m_xVector;

                        pxData->m_xVector *= Asura_Timers::GetGameTimeSlice();
                        pxData->m_bKillMomentum = false;
                    }

                    Send(pxMessage, pxActor->GetGuid());
                }

                Asura_Message *pxMoveMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);
                if (pxMoveMessage)
                {
                    Simp_Msg_Move_Start *pxStart = (Simp_Msg_Move_Start *)pxMoveMessage->GetData();
                    if (pxStart)
                    {
                        pxStart->m_bFromPlayerSystem = false;
                        pxStart->m_uID = 0xdf352b2f;    // "Simp_Move_HeavyFlinch"
                        pxStart->m_uMsgFlags = 0;
                        pxStart->m_uStartFlags = 0;
                        pxStart->m_bForceAbort = true;
                        pxStart->m_xDirection = xImpulse;
                    }
                    // NOTE: the original sends the impulse message a second time here, not the move message it just
                    // filled. Kept as the game has it.
                    Send(pxMessage, pxActor->GetGuid());
                }
            }
        }
    }
}

// Head/body collision objects to their markers, each hatch's collision object to the hatch's bone; collision
// report checked every 0.3s; then each hatch runs. Opening: brings the switch. Open: waits for the switch to be
// used (kills it) or times out and closes. Closing: hittable again.
#pragma dont_inline on
void Simp_ServerActor_LardLad::Update()
{
    if (m_fNextFlapTimer >= 0.0f)
    {
        m_fNextFlapTimer += Asura_Timers::GetGameTimeSlice();
        if (m_fNextFlapTimer >= 15.0f)
        {
            SetNextFlapAsTargetable();
        }
    }

    Simp_ClientActor_NPC *pxClient = Simp_ClientActor_NPC::FindEntity(GetGuid());
    Asura_Vector_3 xPosition(Asura_Maths::ZeroVector3);
    if (pxClient)
    {
        if (pxClient->GetMarkerLocationFromHash(0x65814963, &xPosition, 0, true, -1))    // "body_col"
        {
            m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_HEAD]->TeleportTo(xPosition);
        }
        if (pxClient->GetMarkerLocationFromHash(0xbd838ea1, &xPosition, 0, true, -1))    // "head_col"
        {
            m_pxPhysicsObjects[SIMP_LARDLAD_PHYSICSOBJECT_BODY]->TeleportTo(xPosition);
        }
    }

    m_fCollisionCheckTimer -= Asura_Timers::GetGameTimeSlice();
    if (m_fCollisionCheckTimer <= 0.0f)
    {
        m_fCollisionCheckTimer = 0.3f;
        CheckCollisiontReport();
    }

    bool bSwitchUsed = false;

    for (int i = 0; i <= 2; i++)
    {
        if (m_xFlaps[i].m_pxPhysicsObject)
        {
            const Simp_ClientEntity_LardLadFlap *pxClientFlap = Simp_ClientEntity_LardLadFlap::FindEntity(m_xFlaps[i].m_uGuid);
            if (pxClientFlap)
            {
                const Asura_Animation *pxAnimation = pxClientFlap->GetShapeInstance()->GetAnimation();
                if (pxAnimation)
                {
                    Asura_Matrix_3x3 xBoneOrient;
                    Asura_Vector_3 xBonePosition;
                    bool bFound = pxAnimation->GetBoneLocation(0, &xBonePosition, &xBoneOrient, true);

                    Asura_Euler_3 xInitialOrient(m_xFlaps[i].m_fAngle, 0.0f, 0.0f);
                    Asura_Matrix_3x3 xRotation;
                    xInitialOrient.ToMatrix(xRotation);

                    if (bFound)
                    {
                        Asura_Matrix_3x3 xOrient = xBoneOrient * xRotation;
                        m_xFlaps[i].m_pxPhysicsObject->TeleportTo(xBonePosition);
                        m_xFlaps[i].m_pxPhysicsObject->SetOrientation(xOrient);
                    }
                }
            }
        }

        switch (m_xFlaps[i].m_iState)
        {
        case SIMP_LARDLAD_FLAP_OPENING:
        {
            m_uFlapOpenState = 1;
            m_uSwitchInUseState = 0;
            m_xFlaps[i].m_fTimer = 20.0f;
            m_xFlaps[i].m_iState = SIMP_LARDLAD_FLAP_OPEN;

            Simp_ServerEntity_Interactive *pxSwitch = Simp_ServerEntity_Interactive::FindEntity(m_uSwitchGuid);
            if (pxSwitch)
            {
                MoveSwitchIntoPosition(pxSwitch, i);
                pxSwitch->SetActive(true);
            }

            switch (i)
            {
            case 0:
                if (!m_bDialogueHatch1Played)
                {
                    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(Simp_ServerActor_NPC::GetBuddyList());
                         !xIt.Done(); xIt.Next(true))
                    {
                        if (xIt.GetCurrent()->IsActive())
                        {
                            xIt.GetCurrent()->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_HATCH1);
                            m_bDialogueHatch1Played = true;
                        }
                    }
                }
                PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_HATCH1_OPEN);
                break;

            case 1:
                PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_HATCH2_OPEN);
                break;

            case 2:
                PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_HATCH3_OPEN);
                break;
            }
            break;
        }

        case SIMP_LARDLAD_FLAP_OPEN:
        {
            m_xFlaps[i].m_fTimer -= Asura_Timers::GetGameTimeSlice();

            Simp_ServerEntity_Interactive *pxSwitch = Simp_ServerEntity_Interactive::FindEntity(m_uSwitchGuid);
            if (pxSwitch)
            {
                MoveSwitchIntoPosition(pxSwitch, i);

                switch (m_uSwitchInUseState)
                {
                case 0:
                    if (pxSwitch->GetUser() != 999)
                    {
                        m_uSwitchInUseState = 1;
                        m_xFlaps[i].m_fTimer = 20.0f;
                    }
                    break;

                case 1:
                    m_xFlaps[i].m_fTimer = 20.0f;
                    if (pxSwitch->GetUser() == 999)
                    {
                        m_uSwitchInUseState = 2;
                    }
                    break;

                case 2:
                    m_uSwitchInUseState = 0;
                    bSwitchUsed = true;
                    m_xFlaps[i].m_fTimer = -1.0f;

                    switch (i)
                    {
                    case 0:
                        SendMessagesForEvent(10121);

                        if (pxSwitch)
                        {
                            float fLisaDistSq = -1.0f;
                            float fBartDistSq = -1.0f;

                            for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(Simp_ServerEntity_Player::GetList());
                                 !xIt.Done(); xIt.Next(true))
                            {
                                const Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();
                                if (pxPlayer && pxPlayer->IsActive())
                                {
                                    if (pxPlayer->GetClassification() == SIMP_ENTITYCLASS_HOMER)
                                    {
                                        fBartDistSq = (*pxPlayer->GetPosition() - *pxSwitch->GetPosition()).MagnitudeSquared();
                                    }
                                    if (pxPlayer->GetClassification() == SIMP_ENTITYCLASS_BART)
                                    {
                                        fLisaDistSq = (*pxPlayer->GetPosition() - *pxSwitch->GetPosition()).MagnitudeSquared();
                                    }
                                }
                            }

                            if (fLisaDistSq != -1.0f)
                            {
                                if (fBartDistSq == -1.0f || fLisaDistSq < fBartDistSq)
                                {
                                    PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_HATCH1_DESTROYED);
                                }
                            }
                        }

                        for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(Simp_ServerActor_NPC::GetBuddyList());
                             !xIt.Done(); xIt.Next(true))
                        {
                            if (xIt.GetCurrent()->IsActive())
                            {
                                xIt.GetCurrent()->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_WIRE_RIP);
                            }
                        }
                        break;

                    case 1:
                        SendMessagesForEvent(10122);
                        PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_HATCH2_DESTROYED);
                        break;

                    case 2:
                        SendMessagesForEvent(10123);
                        break;
                    }
                    break;
                }
            }

            if (m_xFlaps[i].m_fTimer <= 0.0f)
            {
                m_xFlaps[i].m_fTimer = 0.0f;

                Simp_ServerEntity_LardLadFlap *pxFlap = Simp_ServerEntity_LardLadFlap::FindEntity(m_xFlaps[i].m_uGuid);
                if (pxFlap)
                {
                    pxFlap->ChangeAnim(0, 0, 2, 0.2f, 0.0f, 1.0f);
                    m_xFlaps[i].m_pxPhysicsObject->SetIgnore(true);
                }

                if (pxSwitch)
                {
                    pxSwitch->TeleportTo(xOutOfTheWay, *pxSwitch->GetOrientation(), true);
                    pxSwitch->SetActive(false);
                }

                if (!bSwitchUsed)
                {
                    m_xFlaps[i].m_iState = SIMP_LARDLAD_FLAP_CLOSING;
                    m_xFlaps[i].m_fTimer = 2.0f;
                    ForcePlayerAwayFromFlap(i);

                    Simp_ClientEntity_LardLadFlap *pxClientFlap = Simp_ClientEntity_LardLadFlap::FindEntity(m_xFlaps[i].m_uGuid);
                    if (pxClientFlap)
                    {
                        pxClientFlap->SetTargetable(false);
                    }
                }
                else
                {
                    if (pxFlap)
                    {
                        pxFlap->UnlinkFromParent();
                        pxFlap->TeleportTo(xOutOfTheWay, *pxFlap->GetOrientation(), true);
                        Send(Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0), m_xFlaps[i].m_uGuid);
                        m_xFlaps[i].m_pxPhysicsObject->SetIgnore(true);
                    }

                    m_uFlapHitCount = 0;
                    if (i < 2)
                    {
                        m_uFlapOpenState = 2;
                        m_fNextFlapTimer = 0.0f;
                    }
                    else
                    {
                        m_uFlapOpenState = 3;
                    }
                    m_xFlaps[i].m_iState = SIMP_LARDLAD_FLAP_KILLED;

                    Simp_ClientEntity_Actor *pxClientActor = Simp_ClientEntity_Actor::FindEntity(GetGuid());
                    if (pxClientActor)
                    {
                        Asura_Vector_3 xMarkerPosition;
                        Asura_Matrix_3x3 xMarkerOrient;
                        pxClientActor->GetMarkerLocationFromHash(s_xLardLadFlapTable[i].m_uMarker, &xMarkerPosition,
                                                                 &xMarkerOrient, true, -1);
                        Asura_PFX_Entity_Effect::Create(xMarkerPosition, xMarkerOrient, 0x6ee64606, 0, 15);    // "LardLard_stomp_E"
                    }
                }
            }
            break;
        }

        case SIMP_LARDLAD_FLAP_CLOSING:
            if (m_uFlapOpenState != 0)
            {
                m_uFlapHitCount = 0;
                m_uFlapOpenState = 0;

                switch (i)
                {
                case 0:
                    PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_HATCH1_CLOSE);
                    break;

                case 1:
                    PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_HATCH2_CLOSE);
                    break;
                }
            }

            m_xFlaps[i].m_fTimer -= Asura_Timers::GetGameTimeSlice();
            if (m_xFlaps[i].m_fTimer <= 0.0f)
            {
                m_xFlaps[i].m_fTimer = 0.0f;
                m_xFlaps[i].m_iState = SIMP_LARDLAD_FLAP_CLOSED;
                m_xFlaps[i].m_pxPhysicsObject->SetIgnore(false);
            }
            break;
        }
    }

    Simp_ServerActor_NPC::Update();
}
#pragma dont_inline reset

// Puts the switch on a hatch's marker and sets its use area.
void Simp_ServerActor_LardLad::MoveSwitchIntoPosition(Simp_ServerEntity_Interactive *pxSwitch, int iFlap)
{
    if (pxSwitch)
    {
        Simp_ClientEntity_Actor *pxClientActor = Simp_ClientEntity_Actor::FindEntity(GetGuid());
        if (pxClientActor)
        {
            Asura_Vector_3 xMarkerPosition;
            Asura_Matrix_3x3 xMarkerOrient;
            pxClientActor->m_xShapeInstance.GetMarkerLocationFromHash(s_xLardLadFlapTable[iFlap].m_uMarker, &xMarkerPosition,
                                                                      &xMarkerOrient, true, -1);
            pxSwitch->TeleportTo(xMarkerPosition, xMarkerOrient, true);

            Asura_Vector_3 xOffset(s_xLardLadFlapTable[iFlap].m_xSwitchOffset);
            pxSwitch->m_xOriginOffset = xOffset;
            pxSwitch->m_fUseRadius = 1.0f;
            pxSwitch->m_fOriginAngle = 3.1415927f;
            pxSwitch->m_fUseAngleTolerance = 0.7853982f;
        }
    }
}

// Pushes every player standing on a closing hatch off it.
void Simp_ServerActor_LardLad::ForcePlayerAwayFromFlap(int iFlap)
{
    Simp_ClientEntity_LardLadFlap *pxClientFlap = Simp_ClientEntity_LardLadFlap::FindEntity(m_xFlaps[iFlap].m_uGuid);
    if (pxClientFlap)
    {
        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(Simp_ServerEntity_Player::GetList()); !xIt.Done();
             xIt.Next())
        {
            Asura_Message *pxMessage;
            const Simp_ServerEntity_Player *pxPlayer = xIt.GetCurrent();

            Asura_Vector_3 xPlayerPosition = *pxPlayer->GetPosition();
            Asura_Vector_3 xFlapPosition = *pxClientFlap->GetCurrentPosition();

            float fHeight = xPlayerPosition.y - xFlapPosition.y;
            if (fHeight < -1.5f || fHeight > 0.25f)
            {
                break;
            }
            if ((xPlayerPosition - xFlapPosition).Magnitude() > 2.5f)
            {
                break;
            }

            pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_IMPULSE, sizeof(Simp_Msg_Impulse), 0, 0);
            if (pxMessage)
            {
                Asura_Vector_3 xImpulse = Asura_Vector_3(0.0f, 0.0f, -1.0f) * *GetOrientation();
                xImpulse *= 5.0f;
                xImpulse.y = -8.0f;

                unsigned int uGuid = pxPlayer->GetGuid();
                pxMessage->To = uGuid;
                pxMessage->From = uGuid;

                Simp_Msg_Impulse *pxData = (Simp_Msg_Impulse *)pxMessage->GetData();
                if (pxData)
                {
                    pxData->m_xVector = xImpulse;
                    pxData->m_bKillMomentum = true;
                    pxData->m_bIsForce = false;
                    pxData->m_bLimitedImpulse = false;
                }

                Asura_Network::Send(pxMessage, true, true);
            }
        }
    }
}

void Simp_ServerActor_LardLad::StartEyeGlow()
{
}

void Simp_ServerActor_LardLad::StopEyeGlow()
{
}

// Fires a laser projectile from alternating eyes at a point near the destination and plays the laser sound.
void Simp_ServerActor_LardLad::FireLaser(const Asura_Vector_3 xDestination)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_FIRE_PROJECTILE, sizeof(Simp_Msg_FireProjectile), 0, 0);
    if (pxMessage)
    {
        Simp_Msg_FireProjectile *pxData = (Simp_Msg_FireProjectile *)pxMessage->m_pData;
        if (pxData)
        {
            Simp_ClientEntity_Actor *pxClientActor = Simp_ClientEntity_Actor::FindEntity(GetGuid());
            if (pxClientActor)
            {
                static unsigned int uEye;
                Asura_Vector_3 xMarkerPosition;
                Asura_Matrix_3x3 xMarkerOrient;
                uEye++;
                if (pxClientActor->m_xShapeInstance.GetMarkerLocationFromHash(s_puLardLadEyeMarkers[uEye % 2], &xMarkerPosition,
                                                                              &xMarkerOrient, true, -1))
                {
                    pxData->m_xPosition = xMarkerPosition;

                    Asura_Vector_3 xRandomness(Asura_Random::GetFloat(-2.0f, 2.0f), 0.0f, Asura_Random::GetFloat(-2.0f, 2.0f));
                    pxData->m_xDirection = (xDestination + xRandomness) - pxData->m_xPosition;
                    pxData->m_xDirection.y -= 0.3f;
                    pxData->m_xDirection.Normalise();
                    pxData->m_fSpeed = 30.0f;
                    pxData->m_fPower = m_axWeaponData[3].m_fDamageDone;
                    pxData->m_eType = SIMP_PROJECTILE_LARDLAD_LASER;
                    pxData->m_uTarget = 999;
                    Send(pxMessage, GetGuid());

                    Asura_Message *pxSoundMessage = Asura_Network::CreateMessage(SIMP_MSGID_PLAY_SOUND_EVENT, sizeof(Simp_MsgData_PlaySoundEvent), 0, 0);
                    if (pxSoundMessage)
                    {
                        Simp_MsgData_PlaySoundEvent *pxSound = (Simp_MsgData_PlaySoundEvent *)pxSoundMessage->m_pData;
                        if (pxSound)
                        {
                            pxSound->m_bUsePosition = true;
                            pxSound->m_xPosition = xMarkerPosition;
                            pxSound->m_uSoundEventHash = 0xe6b54022;    // "lardlad_eyebeam_blast"
                            Send(pxSoundMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
                        }
                        else
                        {
                            Asura_Network::DestroyMessage(pxSoundMessage);
                        }
                        return;
                    }
                }
            }
        }
        Asura_Network::DestroyMessage(pxMessage);
    }
}

void Simp_ServerActor_LardLad::SwitchOnShovers()
{
    m_bShoversOn = true;
}

void Simp_ServerActor_LardLad::SwitchOffShovers()
{
    m_bShoversOn = false;
}

// Uses the physical object's death handling, then drops power orbs if the actor can die.
void Simp_ServerActor_LardLad::MakeDeadByMessage(const Simp_Msg_Damage *pxMessage)
{
    Simp_ServerEntity_PhysicalObject::MakeDeadByMessage(pxMessage);
    if (m_bCanDie)
    {
        DropPowerOrb();
    }
}

unsigned int Simp_ServerActor_LardLad::GetKilledFlapCount()
{
    unsigned int uTotal = 0;
    for (unsigned int i = 0; i < SIMP_LARDLAD_NUM_FLAPS; i++)
    {
        if (m_xFlaps[i].m_iState == SIMP_LARDLAD_FLAP_KILLED)
        {
            uTotal++;
        }
    }
    return uTotal;
}

// Lard Lad never flinches.
unsigned int Simp_ServerActor_LardLad::ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMessage)
{
    return 0;
}

// Activates the first hatch that hasn't been killed and makes it hittable.
void Simp_ServerActor_LardLad::SetNextFlapAsTargetable()
{
    for (int i = 0; i < SIMP_LARDLAD_NUM_FLAPS; i++)
    {
        if (m_xFlaps[i].m_iState != SIMP_LARDLAD_FLAP_KILLED)
        {
            Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
            Send(pxMessage, m_xFlaps[i].m_uGuid);
            m_xFlaps[i].m_pxPhysicsObject->SetIgnore(false);
            m_fNextFlapTimer = -1.0f;
            break;
        }
    }
}
