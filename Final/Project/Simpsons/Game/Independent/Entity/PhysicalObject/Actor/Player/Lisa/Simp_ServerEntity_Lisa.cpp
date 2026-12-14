// Server Lisa, a player who can take over a Hand of Buddha. Start: her Hand of Buddha line, dazed flag set, immunity
// timer cleared. Leave: exits the hand, clears the flag. Hand of Buddha level from the player upgrades. Hit with
// damage flag 0x200 -> she drops the hand. Rumbles come from the hand's cursor while she's using it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_Lisa.h"
#include "Simp_ServerEntity_HandOfBuddha.h"
#include "Simp_ClientEntity_HandOfBuddha.h"
#include "Simp_Lisa_Message.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_Msg_Damage.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Lisa list uses a specialised ctor/dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerEntity_Lisa>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Lisa> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Lisa>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Simp_ServerEntity_Lisa> Simp_ServerEntity_Lisa::s_xList;

// Virtual bases get the guid and bounding-box index -1, the player base the invalid guid (999). Then no hand, the
// classification and the list entry.
Simp_ServerEntity_Lisa::Simp_ServerEntity_Lisa(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerEntity_Player(999),
      m_pxHoBInstance(0)
{
    Classification = SIMP_ENTITYCLASS_LISA;
    s_xList.AddToList(this);
}

Simp_ServerEntity_Lisa::~Simp_ServerEntity_Lisa()
{
    s_xList.RemoveFromList(this);
}

// A hand that's no longer active ends Lisa's use of it. Then the player update.
void Simp_ServerEntity_Lisa::Update()
{
    if (m_pxHoBInstance && !m_pxHoBInstance->m_bHoBActive)
        StopUsingHandOfBuddha();
    Simp_ServerEntity_Player::Update();
}

// Clears the dazed flag and exits the hand.
void Simp_ServerEntity_Lisa::StopUsingHandOfBuddha()
{
    if (m_pxHoBInstance) {
        m_bIsDazed = false;
        m_pxHoBInstance->ExitHandOfBuddha();
        m_pxHoBInstance = 0;
    }
}

// Leaves the hand, then the player's handling.
void Simp_ServerEntity_Lisa::MakeDeadByMessage(const Simp_Msg_Damage *pxMsg)
{
    StopUsingHandOfBuddha();
    Simp_ServerEntity_Player::MakeDeadByMessage(pxMsg);
}

// A hit carrying damage flag 0x200 while Lisa holds a hand ends its use, then the player's handling.
void Simp_ServerEntity_Lisa::TakeDamageByMessage(const Simp_Msg_Damage *pxMsg)
{
    if (m_pxHoBInstance && (pxMsg->m_uFlags & 0x200))
        StopUsingHandOfBuddha();
    Simp_ServerEntity_Player::TakeDamageByMessage(pxMsg);
}

// No hand -> level 0. Otherwise the Hand of Buddha upgrades give levels 1..3, each needing the one before.
short Simp_ServerEntity_Lisa::GetHandOfBuddhaLevel() const
{
    short sLevel = 0;
    if (m_pxHoBInstance && Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaPermitted) {
        sLevel = 1;
        if (Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaFlickPermitted) {
            sLevel = 2;
            if (Simp_PlayerUpgrades::m_xFlags.m_bHandOfBuddhaLightningPermitted)
                sLevel = 3;
        }
    }
    return sLevel;
}

// Plays the Hand of Buddha line first, then keeps the hand, sets the dazed flag and clears the immunity timer.
void Simp_ServerEntity_Lisa::StartUsingHandOfBuddha(Simp_ServerEntity_HandOfBuddha *pxHoB)
{
    PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_HOG_INITIAL);
    m_pxHoBInstance = pxHoB;
    m_bIsDazed = true;
    m_fImmunityTimer = 0.0f;
}

// Sends the Lisa client update to the clients.
void Simp_ServerEntity_Lisa::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Simp_Message_Lisa_ClientUpdate),
                                                        GetClassification(), 0);
    if (pxMsg) {
        ((Simp_Message_Lisa_ClientUpdate *)pxMsg->m_pData)->FillIn_Lisa(this);
        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

// Lisa's power pick-up effect (the same as Bart's).
unsigned int Simp_ServerEntity_Lisa::GetPowerPickupPFX()
{
    return 0x3ca683d0;    // "power_pickup_BART_E"
}

// While Lisa uses a hand, rumbles come from the client hand's cursor; otherwise from her position.
Asura_Vector_3 Simp_ServerEntity_Lisa::GetRumblerPosition()
{
    if (IsUsingHOB()) {
        Simp_ClientEntity_HandOfBuddha *pxClientHoB =
            FindAttractorParent(Simp_ClientEntity_HandOfBuddha::s_xList, m_pxHoBInstance->Guid);
        if (pxClientHoB)
            return pxClientHoB->m_xCursorPosition;
    }
    return *GetPosition();
}
