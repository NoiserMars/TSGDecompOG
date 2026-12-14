// Server interactive object: usable object operated in place. Use -> user's use move towards the object's origin;
// trigger -> user's event + the object's anim for that Simpson; finish -> done events.
// Chunk record (version 3) adds sounds, allowed Simpsons, player and object anims, reset anim, user, flags, and the
// use origin, radius and angle.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_Interactive.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ClientEntity_Player.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_Moves.h"
#include "Asura_ServerEntity_PhysicalObject.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Matrix_3x3.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The list's constructor and destructor, as for the server usable object.
template <> inline Asura_Hashed_List<Simp_ServerEntity_Interactive>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Interactive> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Interactive>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every server interactive object, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_Interactive> Simp_ServerEntity_Interactive::s_xList(5);

// Starts the user's use move towards this object (in place if the user isn't to be moved), records the user and
// deactivates the object.
void Simp_ServerEntity_Interactive::Use(Simp_ServerEntity_Actor *pxUser)
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Usable_Start), 0, 0);
    if (pxMessage)
    {
        Simp_Msg_Move_Usable_Start *pxData = (Simp_Msg_Move_Usable_Start *)pxMessage->m_pData;
        if (pxData)
        {
            pxData->m_uID = 0x916b6b1f;    // "Simp_Move_Use"
            pxData->m_uUsableGuid = GetGuid();
            pxData->m_bDontMove = m_bDontMoveUser;
            pxData->m_bFromPlayerSystem = false;
            pxData->m_bForceAbort = true;
            pxMessage->To = pxUser->GetGuid();
            pxMessage->From = GetGuid();
            pxMessage->m_bGuaranteed = true;
            Asura_Network::Send(pxMessage, true, true);
        }
    }

    m_uUser = pxUser->GetGuid();

    pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
    if (pxMessage)
    {
        Send(pxMessage, GetGuid());
    }
}

// Usable if: active, user is an allowed Simpson, in the use area, and for a helium object the Helium Homer upgrade
// is unlocked. Players must be alive and able to use moves (Homer always can), and grounded if the object asks.
// Wrong Simpson -> told the first one that can.
bool Simp_ServerEntity_Interactive::CanUse(const Simp_ServerEntity_Actor *pxUser, unsigned int *puSimpsonNeeded) const
{
    if (!m_bActive)
        return false;

    if (!pxUser)
        return false;

    if (!IsInUseArea(pxUser))
        return false;

    if (GetUsableObjectType() == 1 && !Simp_PlayerUpgrades::m_xFlags.m_bHeliumHomerPermitted)
        return false;

    unsigned short usClassification = pxUser->GetClassification();
    if (usClassification >= SIMP_ENTITYCLASS_BART && usClassification <= SIMP_ENTITYCLASS_MARGE)
    {
        if (!(m_uSimpsons & (1 << (usClassification - SIMP_ENTITYCLASS_BART))))
        {
            if (puSimpsonNeeded)
            {
                for (unsigned int u = 1; u <= 5; u++)
                {
                    if (m_uSimpsons & (1 << (u - 1)))
                    {
                        *puSimpsonNeeded = u;
                        break;
                    }
                }
            }

            return false;
        }
    }
    else
    {
        return false;
    }

    const Simp_ClientEntity_Player *pxPlayer = Simp_ClientEntity_Player::FindEntity(pxUser->GetGuid());
    if (pxPlayer)
    {
        if (pxPlayer->GetHealth() < 0.01f)
            return false;

        if (usClassification != SIMP_ENTITYCLASS_MAGGIE && !pxPlayer->CanCurrentlyUseMoves())
            return false;

        if (m_bOnlyIfUserOnGround && !pxPlayer->m_pxDynamicObject->IsInContactWithFloor())
            return false;
    }

    return true;
}

// User has to be within the use radius of the origin, facing the origin's heading within the angle tolerance, and
// (unless the object skips this check) coming from the origin's side.
bool Simp_ServerEntity_Interactive::IsInUseArea(const Simp_ServerEntity_Actor *pxUser) const
{
    if (!pxUser)
        return false;

    Asura_Vector_3 xDisplacement = *GetPosition() + m_xOriginOffset * *GetOrientation();
    xDisplacement -= *pxUser->GetPosition();
    if (xDisplacement.MagnitudeSquared() > m_fUseRadius * m_fUseRadius)
        return false;

    float fOriginHeading = Asura_Maths::RadiansToZeroCentredRange(m_fOriginAngle + GetOrientation()->Heading());
    if (Asura_Maths::Abs(Asura_Maths::RadiansToZeroCentredRange(fOriginHeading - pxUser->GetOrientation()->Heading())) >
        m_fUseAngleTolerance)
        return false;

    if (!m_bSkipApproachTest)
    {
        Asura_Vector_3 xToObject = *GetPosition();
        xToObject -= *pxUser->GetPosition();
        if (xToObject.MagnitudeSquared() > 0.0f)
        {
            float fHeading = Asura_Maths::RadiansToZeroCentredRange(m_fOriginAngle + GetOrientation()->Heading());
            if (Asura_Maths::Abs(Asura_Maths::RadiansToZeroCentredRange(fHeading - atan2f(xToObject.x, xToObject.z))) >
                m_fUseAngleTolerance)
                return false;
        }
    }

    return true;
}

// New objects allow every Simpson and have no animations, user or sounds. Use radius 5, angle tolerance pi/4.
// Sets its classification and joins the list.
Simp_ServerEntity_Interactive::Simp_ServerEntity_Interactive(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_UsableObject(999), m_uSimpsons(31), m_uResetAnimHash(0), m_uUser(999), m_uInteractiveFlags(0),
      m_fOriginAngle(0.0f), m_fUseRadius(5.0f), m_fUseAngleTolerance(0.7853982f), m_uSoundUseHash(0), m_uSoundDoneHash(0)
{
    Classification = SIMP_ENTITYCLASS_INTERACTIVE;

    for (unsigned int u = 0; u < 5; u++)
    {
        m_auPlayerAnimHashes[u] = 0;
        m_auObjectAnimHashes[u] = 0;
    }

    m_xOriginOffset.x = m_xOriginOffset.y = m_xOriginOffset.z = 0.0f;

    s_xList.AddToList(this);
}

// Removes the object from the list.
Simp_ServerEntity_Interactive::~Simp_ServerEntity_Interactive()
{
    s_xList.RemoveFromList(this);
}

// Creates an interactive object with a new physics object (group 1, collides with every group) and sends the first
// client update.
Simp_ServerEntity_Interactive *Simp_ServerEntity_Interactive::Create()
{
    Simp_ServerEntity_Interactive *pxInteractive = new Simp_ServerEntity_Interactive(999);

    pxInteractive->m_pxDynamicObject = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_TYPE(3));
    pxInteractive->m_pxDynamicObject->SetCollisionGroups(1);
    pxInteractive->m_pxDynamicObject->SetCollisionGroupsToCollideWith(31);
    pxInteractive->m_pxDynamicObject->SetAssociatedEntityGuid(pxInteractive->GetGuid());
    pxInteractive->MakeClientUpdateMessage();

    return pxInteractive;
}

// Trigger and the user's finished notice are handled here; everything else goes to the usable object.
bool Simp_ServerEntity_Interactive::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage)
    {
        switch (pxMessage->m_usMsgID)
        {
            case ASURA_MSG_NOTIFYFINISHED:
                OnFinished();
                return true;

            case ASURA_MSG_TRIGGER:
                OnTrigger();
                return true;
        }
    }

    return Simp_ServerEntity_UsableObject::HandleMessage(pxMessage);
}

// An activated object plays its reset animation.
void Simp_ServerEntity_Interactive::OnActivation()
{
    Simp_ServerEntity_UsableObject::OnActivation();

    if (m_uResetAnimHash)
    {
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_CHANGE_ANIMATION,
                                                                sizeof(Asura_Message_PhysicalObject_ChangeAnimation), 0, 0);
        if (pxMessage)
        {
            Asura_Message_PhysicalObject_ChangeAnimation *pxData =
                (Asura_Message_PhysicalObject_ChangeAnimation *)pxMessage->m_pData;
            if (pxData)
            {
                pxData->Initialise();
                pxData->m_uAnimID = m_uResetAnimHash;
            }

            Send(pxMessage, GetGuid());
        }
    }
}

void Simp_ServerEntity_Interactive::OnDeactivation()
{
}

// Trigger: plays the use sound, fires the user's use event (one per Simpson) and plays the object's animation for
// that Simpson.
void Simp_ServerEntity_Interactive::OnTrigger()
{
    m_bUseSoundShouldPlay = true;

    Simp_ServerEntity_UsableObject::OnTrigger();

    Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindEntity(m_uUser);
    if (pxPlayer)
    {
        unsigned short usClassification = pxPlayer->GetClassification();
        if (usClassification >= SIMP_ENTITYCLASS_BART && usClassification <= SIMP_ENTITYCLASS_MARGE)
        {
            unsigned int uSimpson = usClassification - SIMP_ENTITYCLASS_BART;
            SendMessagesForEvent(uSimpson * 2 + 10002);

            if (m_auObjectAnimHashes[uSimpson])
            {
                Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_CHANGE_ANIMATION,
                                                                        sizeof(Asura_Message_PhysicalObject_ChangeAnimation), 0, 0);
                if (pxMessage)
                {
                    Asura_Message_PhysicalObject_ChangeAnimation *pxData =
                        (Asura_Message_PhysicalObject_ChangeAnimation *)pxMessage->m_pData;
                    if (pxData)
                    {
                        pxData->Initialise();
                        pxData->m_uAnimID = m_auObjectAnimHashes[uSimpson];
                    }

                    Send(pxMessage, GetGuid());
                }
            }
        }
    }
}

// Finish: plays the done sound, fires the done event and the user's done event, and frees the object.
void Simp_ServerEntity_Interactive::OnFinished()
{
    m_bDoneSoundShouldPlay = true;

    SendMessagesForEvent(12);

    Simp_ServerEntity_Player *pxPlayer = Simp_ServerEntity_Player::FindEntity(m_uUser);
    if (pxPlayer)
    {
        unsigned short usClassification = pxPlayer->GetClassification();
        if (usClassification >= SIMP_ENTITYCLASS_BART && usClassification <= SIMP_ENTITYCLASS_MARGE)
        {
            SendMessagesForEvent((usClassification - SIMP_ENTITYCLASS_BART) * 2 + 10003);
        }
    }

    m_uUser = 999;
}

// Saves chunk version (3), usable object record, sounds, allowed Simpsons, player/object anims, reset anim, user,
// flags, use origin, radius, angle tolerance.
void Simp_ServerEntity_Interactive::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 3u;

    Simp_ServerEntity_UsableObject::WriteToChunkStream(xStream);

    xStream << m_uSoundUseHash;
    xStream << m_uSoundDoneHash;
    xStream << m_uSimpsons;

    for (unsigned int u = 0; u < 5; u++)
    {
        xStream << m_auPlayerAnimHashes[u];
        xStream << m_auObjectAnimHashes[u];
    }

    xStream << m_uResetAnimHash;
    xStream << m_uUser;
    xStream << m_uInteractiveFlags;
    xStream << m_xOriginOffset;
    xStream << m_fOriginAngle;
    xStream << m_fUseRadius;
    xStream << m_fUseAngleTolerance;
}

// Reads the record back. Version 1 added everything after the sounds, version 2 the player animations. If the
// physical object has no file, its physics are ignored.
void Simp_ServerEntity_Interactive::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);

    unsigned int uVersion;
    xStream >> uVersion;

    Simp_ServerEntity_UsableObject::InitialiseFromChunkBuffer(pcChunkBfr);

    xStream >> m_uSoundUseHash;
    xStream >> m_uSoundDoneHash;

    if (uVersion >= 1)
    {
        xStream >> m_uSimpsons;

        for (unsigned int u = 0; u < 5; u++)
        {
            if (uVersion >= 2)
            {
                xStream >> m_auPlayerAnimHashes[u];
            }
            else
            {
                unsigned int uAnimID = 0;
                xStream >> uAnimID;
            }

            xStream >> m_auObjectAnimHashes[u];
        }

        xStream >> m_uResetAnimHash;
        xStream >> m_uUser;
        xStream >> m_uInteractiveFlags;
        xStream >> m_xOriginOffset;
        xStream >> m_fOriginAngle;
        xStream >> m_fUseRadius;
        xStream >> m_fUseAngleTolerance;
    }

    if (!m_uSkinID && m_pxDynamicObject)
    {
        m_pxDynamicObject->SetIgnore(true);
    }
}

// Sends the client update and clears the sound flags it carried.
void Simp_ServerEntity_Interactive::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_MsgData_Interactive_ClientUpdate),
                                                        GetClassification(), 0);
    if (!pxMsg)
        return;

    ((Simp_MsgData_Interactive_ClientUpdate *)pxMsg->m_pData)->FillInteractive(this);

    m_bUseSoundShouldPlay = false;
    m_bDoneSoundShouldPlay = false;

    Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
}

// Creates an object for the GUID and fills it from the level chunk.
void Simp_ServerEntity_Interactive::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_Interactive *pxInteractive = new Simp_ServerEntity_Interactive(uGUID);
    if (pxInteractive)
    {
        pxInteractive->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Fills the client update: usable object update, player animations, origin position and heading, and whichever
// sounds should play.
void Simp_MsgData_Interactive_ClientUpdate::FillInteractive(const Simp_ServerEntity_Interactive *pxInteractive)
{
    FillUsable(pxInteractive);

    for (unsigned int u = 0; u < 5; u++)
    {
        m_auPlayerAnimHashes[u] = pxInteractive->m_auPlayerAnimHashes[u];
    }

    m_xOriginPos = *pxInteractive->GetPosition() + pxInteractive->m_xOriginOffset * *pxInteractive->GetOrientation();
    m_fOriginHeading = Asura_Maths::RadiansToZeroCentredRange(pxInteractive->m_fOriginAngle +
                                                             pxInteractive->GetOrientation()->Heading());

    if (pxInteractive->m_bUseSoundShouldPlay)
        m_uSoundUseHash = pxInteractive->m_uSoundUseHash;
    else
        m_uSoundUseHash = 0;

    if (pxInteractive->m_bDoneSoundShouldPlay)
        m_uSoundDoneHash = pxInteractive->m_uSoundDoneHash;
    else
        m_uSoundDoneHash = 0;
}
