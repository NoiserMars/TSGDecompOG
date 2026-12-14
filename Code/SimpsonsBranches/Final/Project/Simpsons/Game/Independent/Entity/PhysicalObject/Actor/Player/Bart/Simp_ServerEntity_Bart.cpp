// Server Bart. Cape max fall speed follows the updrafts at his position. Also: low-health dialogue latch, ring cloud
// test for the Bart Wings Wii moment, slingshot ammo (12 projectile types, capped at s_uAmmoLimit), Bartman flag from
// his command message, client update / chunk record.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_Bart.h"
#include "Simp_Bart_Message.h"
#include "Simp_ServerEntity_BartRing.h"
#include "Simp_ServerEntity_Updraft.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_Msg_Damage.h"
#include "Simp_Settings.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Bart list uses a specialised ctor/dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerEntity_Bart>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Bart> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Bart>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Simp_ServerEntity_Bart> Simp_ServerEntity_Bart::s_xList;

// Most slingshot ammo of one type Bart can carry.
const unsigned int Simp_ServerEntity_Bart::s_uAmmoLimit = 99;

// Virtual bases get the guid and bounding-box index -1, the player base the invalid guid (999). The cape speed, the
// previous position for the ring cloud test and the Bartman flag are cleared, then the classification, every ammo
// count and the list entry.
Simp_ServerEntity_Bart::Simp_ServerEntity_Bart(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerEntity_Player(999),
      m_fMaxCapeFallSpeed(0.0f), m_xPrevPositionForBartRing(0.0f, 0.0f, 0.0f), m_bIsBartman(false)
{
    Classification = SIMP_ENTITYCLASS_BART;

    for (unsigned int u = 0; u < 38; ++u)
    {
        m_auAmmoCounts[u] = 0;
    }

    s_xList.AddToList(this);
}

Simp_ServerEntity_Bart::~Simp_ServerEntity_Bart()
{
    s_xList.RemoveFromList(this);
}

// Cape max fall speed = negated updraft influence at Bart's position. The low-health line re-arms above the threshold
// and plays once at or below it. Then the ring cloud test and the player update.
void Simp_ServerEntity_Bart::Update()
{
    m_fMaxCapeFallSpeed = -Simp_ServerEntity_Updraft::GetTotalInfluence(*GetPosition());

    if (!m_bDialogueLowHealthCanPlay && m_fHealth > s_fDialogueLowHealthWarning)
    {
        m_bDialogueLowHealthCanPlay = true;
    }

    if (m_bDialogueLowHealthCanPlay && m_fHealth <= s_fDialogueLowHealthWarning)
    {
        PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_LOWHEALTH_BART);
        m_bDialogueLowHealthCanPlay = false;
    }

    UpdateForBartRings();

    Simp_ServerEntity_Player::Update();
}

// Bart Wings Wii moment only, and only while active. Once there's a previous position, each ring cloud tests Bart's
// movement since the last update; then the position is stored for next time.
void Simp_ServerEntity_Bart::UpdateForBartRings()
{
    if (Simp_Settings::s_eGameType != SIMP_GAMETYPE_WIIMOMENT_BARTWINGS)
    {
        return;
    }

    if (!IsActive())
    {
        return;
    }

    // NOTE: the zero-vector test is written as literal-first compares into a bool, as the original build needs.
    bool bAtOrigin = 0.0f == m_xPrevPositionForBartRing.x && 0.0f == m_xPrevPositionForBartRing.y && 0.0f == m_xPrevPositionForBartRing.z;
    if (!bAtOrigin)
    {
        for (Asura_Hashed_List_It<Simp_ServerEntity_BartRing> xIt(&Simp_ServerEntity_BartRing::s_xList); !xIt.Done();
             xIt.Next())
        {
            Simp_ServerEntity_BartRing *pxBartRing = xIt.GetCurrent();
            if (pxBartRing)
            {
                pxBartRing->TestActor(this);
            }
        }
    }

    m_xPrevPositionForBartRing = *GetPosition();
}

// The count grows by the amount, capped at s_uAmmoLimit.
void Simp_ServerEntity_Bart::AddAmmo(unsigned int uAmount, SIMP_PROJECTILE eProjectile)
{
    unsigned int uNewCount = uAmount + m_auAmmoCounts[eProjectile];
    m_auAmmoCounts[eProjectile] = uNewCount < s_uAmmoLimit ? uNewCount : s_uAmmoLimit;
}

// Bart's 12 slingshot projectiles (SIMP_PROJECTILE_EGG..SIMP_PROJECTILE_HALO) each have a count. Any other type answers
// 0xffff.
unsigned int Simp_ServerEntity_Bart::GetAmmoCount(SIMP_PROJECTILE eProjectile) const
{
    if (eProjectile >= SIMP_PROJECTILE_EGG && eProjectile <= SIMP_PROJECTILE_HALO)
    {
        return m_auAmmoCounts[eProjectile];
    }

    return 0xffff;
}

// - 0x8052: a fired projectile of one of Bart's types uses up one round, then the player's handling.
// - 0x802a: the damage record built from the message is never used. Forwarded to the clients; handled.
// - 0x8051: Bart's command message sets the Bartman flag and goes to the player's command handler; handled.
// - Anything else: the player's handling.
bool Simp_ServerEntity_Bart::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->m_usMsgID)
    {
        case SIMP_MSGID_FIRE_PROJECTILE:
        {
            SIMP_PROJECTILE eProjectile = ((const Simp_Msg_FireProjectile *)pxMsg->m_pData)->m_eType;
            if (eProjectile >= SIMP_PROJECTILE_EGG && eProjectile <= SIMP_PROJECTILE_HALO && m_auAmmoCounts[eProjectile])
            {
                m_auAmmoCounts[eProjectile]--;
            }
            break;
        }

        case SIMP_MSGID_FLAK_HIT:
        {
            Simp_Msg_Damage xDamage;
            xDamage.m_xDirection = Asura_Vector_3(0.0f, 0.0f, -1.0f);
            xDamage.m_fDamage = *(const float *)pxMsg->m_pData;
            xDamage.m_eType = SIMP_DT_NORMAL;
            xDamage.m_uSourceEntity = pxMsg->From;
            xDamage.m_iHitLocation = 0;
            xDamage.m_uHitAttachment = 0;
            xDamage.m_xPosition = *GetPosition();

            Asura_Network::Forward(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES, Guid, false);
            return true;
        }

        case SIMP_MSGID_PLAYER_COMMAND:
        {
            const Simp_ClientEntity_Bart_CommandMessage *pxCommand =
                (const Simp_ClientEntity_Bart_CommandMessage *)pxMsg->m_pData;
            if (pxCommand)
            {
                m_bIsBartman = pxCommand->m_bIsBartman;
                HandlePlayerCommandMessage(pxCommand);
            }
            return true;
        }
    }

    return Simp_ServerEntity_Player::HandleMessage(pxMsg);
}

// Sends the Bart client update to the clients.
void Simp_ServerEntity_Bart::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_Message_Bart_ClientUpdate),
                                                        GetClassification(), 0);
    if (pxMsg)
    {
        ((Simp_Message_Bart_ClientUpdate *)pxMsg->m_pData)->FillIn_Bart(this);

        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

// Record version (read, not tested), the player's record, then the ammo counts.
void Simp_ServerEntity_Bart::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    unsigned int uVersion;
    xStream >> uVersion;

    Simp_ServerEntity_Player::InitialiseFromChunkBuffer(pcChunkBfr);

    for (unsigned int u = 0; u < 38; ++u)
    {
        xStream >> m_auAmmoCounts[u];
    }
}

// Version 1, the player's record, then the ammo counts.
void Simp_ServerEntity_Bart::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1u;

    Simp_ServerEntity_Player::WriteToChunkStream(xStream);

    for (unsigned int u = 0; u < 38; ++u)
    {
        xStream << m_auAmmoCounts[u];
    }
}

// Bart's power pick-up effect (the same as Lisa's).
unsigned int Simp_ServerEntity_Bart::GetPowerPickupPFX()
{
    return 0x3ca683d0;    // "power_pickup_BART_E"
}
