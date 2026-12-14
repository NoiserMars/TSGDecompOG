// Server Homer. Player with the Homerball, Helium Homer and Gummi Homer forms. Each ball form runs on its own level
// (calories, helium, gummi calories), drains it, and ends when it runs out or is toggled off. Damage in a ball form
// drains the ball, not Homer. A form change moves the new bounding box clear of the ground first and is refused if it
// doesn't fit.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_Homer.h"
#include "Asura_Chunk_Stream.h"
#include "Simp_ClientEntity_Homer.h"
#include "Simp_Homer_Message.h"
#include "Simp_ServerEntity_PickupObject.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_PhysicalObject_Message.h"
#include "Simp_Msg_Damage.h"
#include "Simp_Damage_System.h"
#include "Simp_Dynamic_Extents.h"
#include "Simp_Physics.h"
#include "Simp_PlayerUpgrades.h"
#include "Simp_Settings.h"
#include "Asura_Dynamic_Extents.h"
#include "Asura_Collision_Object.h"
#include "Asura_Physics_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_LOS.h"
#include "Asura_LOS_OutputData.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_Vector_2.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
#include "Asura_CommandConsole.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

inline void Simp_ServerEntity_Homer::ClampCalories()
{
    m_fHomerCalories = Asura_Maths::ClampToRange(m_fHomerCalories, 0.0f, 1000.0f);
}

// Homer list uses a specialised ctor/dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerEntity_Homer>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Homer> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Homer>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Per-update drain for Gummi Homer and for the Homerball.
inline float GetGummiDrain() { return 0.0f; }
inline float GetCalorieDrain() { return 0.0f; }

Asura_Hashed_List<Simp_ServerEntity_Homer> Simp_ServerEntity_Homer::s_xList;
bool Simp_ServerEntity_Homer::s_bUnlimitedCalories;
bool Simp_ServerEntity_Homer::s_bUnlimitedGummiCalories;
bool Simp_ServerEntity_Homer::s_bUnlimitedHelium;

// Debug tuning: the share of damage each ball form takes, and the gummi blast's radius and damage.
static float dbg_fSimp_Homer_FatDamageScale = 0.5f;
static float dbg_fSimp_Homer_HeliumDamageScale = 2.0f;
static float dbg_fSimp_Homer_GummiDamageScale = 0.25f;
static float dbg_fSimp_Homer_GummiBlastRadius = 5.0f;
static float dbg_fSimp_Homer_GummiBlastDamage = 150.0f;

// Level drain message: an amount and the ball form whose level it drains.
struct Simp_Msg_HomerDrain {
    float m_fAmount;
    SIMP_HOMER_STATE m_eBallState;
};

// The gummi flinch message: the hit's heading and the damage.
struct Simp_Msg_HomerGummiHit {
    float m_fHeading;
    float m_fDamage;
};

// Horizontal offsets to try for Gummi Homer when he doesn't fit where Homer stands.
static Asura_Vector_2 dbg_axServerGummiTestOffsets[9] = {
    Asura_Vector_2(0.0f, 0.0f),     Asura_Vector_2(0.0f, 0.6f),      Asura_Vector_2(0.0f, -0.6f),
    Asura_Vector_2(0.6f, 0.0f),     Asura_Vector_2(-0.6f, 0.0f),     Asura_Vector_2(0.4242f, 0.4242f),
    Asura_Vector_2(-0.4242f, 0.4242f), Asura_Vector_2(0.4242f, -0.4242f), Asura_Vector_2(-0.4242f, -0.4242f)
};

// Virtual bases get the guid and bounding-box index -1, the player base the invalid guid (999). Homer starts on foot
// with no levels. The Homerball toggle control starts at 1 with the Homerball upgrade, else 3 (never).
Simp_ServerEntity_Homer::Simp_ServerEntity_Homer(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerEntity_Player(999),
      m_uHomerFlags(0), m_eBallState(SIMP_HOMER_ON_FOOT), m_fHomerCalories(0.0f), m_fHelium(0.0f), m_fGummi(0.0f),
      m_xBallPosition(Asura_Maths::ZeroVector3)
{
    Classification = SIMP_ENTITYCLASS_HOMER;
    m_iHomerballToggleControl = Simp_PlayerUpgrades::m_xFlags.m_bHomerballPermitted == 1 ? 1 : 3;
    m_iHomerballSpeedControl = 2;
    m_iHomerballCalorieControl = 1;
    m_bLowCaloriesDialoguePlayed = true;
    s_xList.AddToList(this);
}

Simp_ServerEntity_Homer::~Simp_ServerEntity_Homer()
{
    s_xList.RemoveFromList(this);
}

// Player update first. Then the Homerball toggle control: 1 = the request toggles the Homerball, and an empty
// Homerball ends unless the client is slamming or charging; 2 = always the Homerball; 3 = never. Then the helium and
// gummi forms' drains and requests, the Homerball's calorie drain, auto-used pickups while in a ball, the
// unlimited-level switches, and the low-health and low-calorie lines.
void Simp_ServerEntity_Homer::Update()
{
    Simp_ServerEntity_Player::Update();

    switch (m_iHomerballToggleControl) {
    case 1:
        if (m_bHomerballRequested) {
            if (m_eBallState == SIMP_HOMER_FAT_BALL)
                ChangeBallState(SIMP_HOMER_ON_FOOT, true);
            else if (m_eBallState == SIMP_HOMER_ON_FOOT || m_eBallState == SIMP_HOMER_GUMMI)
                ChangeBallState(SIMP_HOMER_FAT_BALL, true);
        }
        if (m_eBallState == SIMP_HOMER_FAT_BALL && m_fHomerCalories <= 0.0f) {
            const Simp_ClientEntity_Homer *pxClientHomer = Simp_ClientEntity_Homer::FindEntity(Guid);
            if (!pxClientHomer || (!pxClientHomer->m_bSlamming && !pxClientHomer->m_bCharging))
                ChangeBallState(SIMP_HOMER_ON_FOOT, true);
        }
        break;
    case 2:
        if (!IsFatBall())
            ChangeBallState(SIMP_HOMER_FAT_BALL, false);
        break;
    case 3:
        if (m_eBallState == SIMP_HOMER_FAT_BALL)
            ChangeBallState(SIMP_HOMER_ON_FOOT, true);
        break;
    }

    if (m_eBallState == SIMP_HOMER_HELIUM_BALL) {
        m_fHelium -= 0.005f * Asura_Timers::GetGameTimeSlice();
        if (m_fHelium <= 0.0f || m_bHeliumRequested)
            ChangeBallState(SIMP_HOMER_ON_FOOT, true);
    }

    if (IsGummi()) {
        float fGummiDrain = GetGummiDrain();
        m_fGummi -= fGummiDrain;
        if (m_fGummi <= 0.0f || m_bGummiRequested)
            ChangeBallState(SIMP_HOMER_ON_FOOT, true);
    } else if ((m_eBallState == SIMP_HOMER_ON_FOOT || m_eBallState == SIMP_HOMER_FAT_BALL) && m_bGummiRequested) {
        ChangeBallState(SIMP_HOMER_GUMMI, true);
    }

    if (m_eBallState == SIMP_HOMER_FAT_BALL) {
        float fCalorieDrain = GetCalorieDrain();
        m_fHomerCalories -= fCalorieDrain;
        if (m_fHomerCalories < 0.0f)
            m_fHomerCalories = 0.0f;
    }

    if (IsFatBall() || IsGummi()) {
        for (Asura_Hashed_List_It<Simp_ServerEntity_PickupObject> xPickupIt(&Simp_ServerEntity_PickupObject::s_xList);
             !xPickupIt.Done(); xPickupIt.Next()) {
            Simp_ServerEntity_PickupObject *pxPickup = xPickupIt.GetCurrent();
            if (pxPickup && pxPickup->CanUse(this, 0))
                pxPickup->Use(this);
        }
    }

    if (m_iHomerballCalorieControl == 2 || s_bUnlimitedCalories) {
        if (m_fHomerCalories < 1000.0f)
            m_fHomerCalories = 1000.0f;
    }
    if (s_bUnlimitedGummiCalories) {
        if (m_fGummi < 1000.0f)
            m_fGummi = 1000.0f;
    }
    if (s_bUnlimitedHelium) {
        if (m_fHelium < 100.0f)
            m_fHelium = 100.0f;
    }

    if (m_bDialogueLowHealthEnabled) {
        if (!m_bDialogueLowHealthCanPlay && m_fHealth > s_fDialogueLowHealthWarning)
            m_bDialogueLowHealthCanPlay = true;
        if (m_bDialogueLowHealthCanPlay && m_fHealth <= s_fDialogueLowHealthWarning) {
            PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_LOWHEALTH_HOMER);
            m_bDialogueLowHealthCanPlay = false;
        }
        if (!m_bLowCaloriesDialoguePlayed && m_fHomerCalories <= 200.0f) {
            m_bLowCaloriesDialoguePlayed = true;
            PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_LOWCALORIES);
        } else if (m_fHomerCalories > 300.0f) {
            m_bLowCaloriesDialoguePlayed = false;
        }
    }
}

void Simp_ServerEntity_Homer::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"HomerBall.UnlimitedCalories", &s_bUnlimitedCalories,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.UnlimitedGummiCalories", &s_bUnlimitedGummiCalories,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.UnlimitedHelium", &s_bUnlimitedHelium, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.CaloriesLostPerHPDamageTaken", &dbg_fSimp_Homer_FatDamageScale, 0.0f,
                                 100.0f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.HeliumLostPerHPDamageTaken", &dbg_fSimp_Homer_HeliumDamageScale, 0.0f,
                                 1.0f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.GummiCaloriesLostPerHPDamageTaken", &dbg_fSimp_Homer_GummiDamageScale,
                                 0.0f, 100.0f, (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.BlastRadius", &dbg_fSimp_Homer_GummiBlastRadius, 0.0f, 25.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.Gummi.BlastDamage", &dbg_fSimp_Homer_GummiBlastDamage, 0.0f, 1000.0f,
                                 (Asura_CommandConsole::REMOVE)1, 0);
}

void Simp_ServerEntity_Homer::MakeClientUpdateMessage()
{
    Asura_Message *pxMsg = Asura_Network::CreateMessage(91, sizeof(Simp_Message_Homer_ClientUpdate), Classification, 0);
    if (pxMsg) {
        ((Simp_Message_Homer_ClientUpdate *)pxMsg->m_pData)->FillIn_Homer(this);
        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

void Simp_ServerEntity_Homer::SetHomerballToggleControlForAllHomers(int iControl)
{
    if (iControl) {
        for (Asura_Hashed_List_It<Simp_ServerEntity_Homer> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
            Simp_ServerEntity_Homer *pxHomer = xIt.GetCurrent();
            if (iControl)
                pxHomer->m_iHomerballToggleControl = iControl;
        }
    }
}

void Simp_ServerEntity_Homer::SetHomerballSpeedControlForAllHomers(int iControl)
{
    if (iControl) {
        for (Asura_Hashed_List_It<Simp_ServerEntity_Homer> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
            Simp_ServerEntity_Homer *pxHomer = xIt.GetCurrent();
            if (iControl)
                pxHomer->m_iHomerballSpeedControl = iControl;
        }
    }
}

void Simp_ServerEntity_Homer::SetHomerballCalorieControlForAllHomers(int iControl)
{
    if (iControl) {
        for (Asura_Hashed_List_It<Simp_ServerEntity_Homer> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
            Simp_ServerEntity_Homer *pxHomer = xIt.GetCurrent();
            if (iControl)
                pxHomer->m_iHomerballCalorieControl = iControl;
        }
    }
}

// Level drain (calories only in Heartburn when the toggle control is 2; clamped to range). Command message: the
// requests, plus the gummi blast (costs 100 gummi calories). A trigger hash that ends the ball forms, and the
// messages that put Homer back on foot.
bool Simp_ServerEntity_Homer::HandleMessage(const Asura_Message *pxMsg)
{
    if (!pxMsg)
        return false;

    switch (pxMsg->m_usMsgID) {
    case SIMP_MSGID_HOMER_DRAIN: {
        const Simp_Msg_HomerDrain *pxDrain = (const Simp_Msg_HomerDrain *)pxMsg->m_pData;
        if (pxDrain) {
            switch (pxDrain->m_eBallState) {
            case SIMP_HOMER_FAT_BALL:
            case SIMP_HOMER_FIRE_BALL: {
                float fAmount = pxDrain->m_fAmount;
                if (m_iHomerballToggleControl != 2 || Simp_Settings::s_eGameType == SIMP_GAMETYPE_WIIMOMENT_HOMERBOWLING) {
                    m_fHomerCalories -= fAmount;
                    ClampCalories();
                }
                break;
            }
            case SIMP_HOMER_HELIUM_BALL:
                m_fHelium -= pxDrain->m_fAmount;
                break;
            case SIMP_HOMER_GUMMI:
                m_fGummi -= pxDrain->m_fAmount;
                break;
            }
        }
        return true;
    }
    case SIMP_MSGID_PLAYER_COMMAND: {
        const Simp_ClientEntity_Homer_CommandMessage *pxCommand =
            (const Simp_ClientEntity_Homer_CommandMessage *)pxMsg->m_pData;
        if (pxCommand) {
            HandlePlayerCommandMessage(pxCommand);
            m_bHomerballRequested = pxCommand->m_bBallToggle;
            m_bHeliumRequested = pxCommand->m_bHeliumToggle;
            m_bGummiRequested = pxCommand->m_bGummiToggle;
            if (pxCommand->m_bRequestGummiBlast) {
                m_fGummi = Asura_Maths::Max(0.0f, m_fGummi - 100.0f);
                Asura_Vector_3 xOffset(0.0f, -1.0f, 0.0f);
                Simp_Damage_System::Explode(Guid, *GetPosition() + xOffset, dbg_fSimp_Homer_GummiBlastRadius,
                                            dbg_fSimp_Homer_GummiBlastDamage, SIMP_DT_GUMMI, true, false, 3, 768);
            }
        }
        return true;
    }
    case SIMP_MSGID_MOVE_START:
        if (IsInBall() || IsGummi()) {
            const unsigned int *puData = (const unsigned int *)pxMsg->m_pData;
            if (puData && puData[1] == 0x540f6026)    // "Simp_Move_DeathVolume"
                ChangeBallState(SIMP_HOMER_ON_FOOT, true);
        }
        break;
    case ASURA_MSG_DEACTIVATE:
    case ASURA_MSG_HIDE:
        if (m_eBallState != SIMP_HOMER_ON_FOOT)
            ChangeBallState(SIMP_HOMER_ON_FOOT, true);
        break;
    }

    return Simp_ServerEntity_Player::HandleMessage(pxMsg);
}

// Immunity blocks damage that doesn't kill instantly. On foot the player takes it. In a ball form, damage the ball
// doesn't resist drains the ball (scaled by the form's debug factor) and knocks the Homerball / Helium Homer back.
// Big enough hit on Gummi Homer -> clients told which way it came from.
void Simp_ServerEntity_Homer::TakeDamageByMessage(const Simp_Msg_Damage *pxMessage)
{
    bool bInstantKill = (pxMessage->m_uFlags & 0x10) != 0;
    if (!bInstantKill && IsImmune())
        return;

    switch (m_eBallState) {
    case SIMP_HOMER_ON_FOOT:
        Simp_ServerEntity_Player::TakeDamageByMessage(pxMessage);
        break;
    case SIMP_HOMER_FAT_BALL: {
        if (!bInstantKill && (m_uResistance & (1 << pxMessage->m_eType)))
            return;
        Simp_Msg_Damage xMessage = *pxMessage;
        if (!bInstantKill)
            xMessage.m_fDamage *= dbg_fSimp_Homer_FatDamageScale;
        Simp_ServerEntity_Player::TakeDamageByMessage(&xMessage);
        if (pxMessage->m_uFlags & 1) {
            Asura_Vector_3 xKnockbackImpulse = pxMessage->m_xDirection;
            xKnockbackImpulse.Normalise();
            xKnockbackImpulse *= 0.15f * pxMessage->m_fDamage;
            Asura_Message *pxImpulseMessage = Asura_Network::CreateMessage(SIMP_MSGID_IMPULSE, sizeof(Simp_Msg_Impulse), 0, 0);
            if (pxImpulseMessage) {
                Simp_Msg_Impulse *pxImpulse = (Simp_Msg_Impulse *)pxImpulseMessage->m_pData;
                if (pxImpulse) {
                    pxImpulse->m_xVector = xKnockbackImpulse;
                    pxImpulse->m_bIsForce = true;
                }
                Send(pxImpulseMessage, Guid);
            }
        }
        break;
    }
    case SIMP_HOMER_HELIUM_BALL: {
        if (!bInstantKill && (m_uResistance & (1 << pxMessage->m_eType)))
            return;
        Simp_Msg_Damage xMessage = *pxMessage;
        if (!bInstantKill)
            xMessage.m_fDamage *= dbg_fSimp_Homer_HeliumDamageScale;
        Simp_ServerEntity_Player::TakeDamageByMessage(&xMessage);
        if (pxMessage->m_uFlags & 1) {
            Asura_Vector_3 xKnockbackImpulse = pxMessage->m_xDirection;
            xKnockbackImpulse.Normalise();
            xKnockbackImpulse *= pxMessage->m_fDamage;
            Asura_Message *pxImpulseMessage = Asura_Network::CreateMessage(SIMP_MSGID_IMPULSE, sizeof(Simp_Msg_Impulse), 0, 0);
            if (pxImpulseMessage) {
                Simp_Msg_Impulse *pxImpulse = (Simp_Msg_Impulse *)pxImpulseMessage->m_pData;
                if (pxImpulse) {
                    pxImpulse->m_xVector = xKnockbackImpulse;
                    pxImpulse->m_bIsForce = true;
                }
                Send(pxImpulseMessage, Guid);
            }
        }
        break;
    }
    case SIMP_HOMER_GUMMI: {
        if (!bInstantKill && (m_uResistance & (1 << pxMessage->m_eType)))
            return;
        Simp_Msg_Damage xMessage = *pxMessage;
        if (!bInstantKill)
            xMessage.m_fDamage *= dbg_fSimp_Homer_GummiDamageScale;
        Simp_ServerEntity_Player::TakeDamageByMessage(&xMessage);
        if (xMessage.m_fDamage >= 100.0f) {
            Simp_Msg_HomerGummiHit *pxHit;
            Asura_Message *pxHitMessage = Asura_Network::CreateMessage(SIMP_MSGID_HOMER_GUMMI_HIT, sizeof(Simp_Msg_HomerGummiHit), 0, 0);
            if (pxHitMessage) {
                pxHit = (Simp_Msg_HomerGummiHit *)pxHitMessage->m_pData;
                if (pxHit) {
                    pxHit->m_fHeading = GetOrientation()->Heading();
                    if (pxMessage->m_xDirection.x != 0.0f || pxMessage->m_xDirection.z != 0.0f)
                        pxHit->m_fHeading = atan2f(pxMessage->m_xDirection.x, pxMessage->m_xDirection.z);
                    pxHit->m_fDamage = xMessage.m_fDamage;
                }
                Send(pxHitMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
            }
        }
        break;
    }
    }
}

void Simp_ServerEntity_Homer::AddCalories(float fCalories, unsigned int uType)
{
    switch (uType) {
    case 0:
        m_fHomerCalories += fCalories;
        if (m_fHomerCalories > 1000.0f)
            m_fHomerCalories = 1000.0f;
        break;
    case 1:
        m_fGummi += fCalories;
        if (m_fGummi > 1000.0f)
            m_fGummi = 1000.0f;
        break;
    }
}

// bCheck: an empty Homerball or Gummi Homer can't start, and the client must already show the current form. Leaving
// the Homerball or starting Gummi Homer moves the new bounding box clear of the ground first (Gummi Homer also tries
// the test offsets around him, each needing a clear line from where he is); refused if it doesn't fit. Then form +
// bounding box change; first Homerball and Helium Homer play their lines.
void Simp_ServerEntity_Homer::ChangeBallState(SIMP_HOMER_STATE eState, bool bCheck)
{
    if (bCheck && eState == SIMP_HOMER_FAT_BALL && m_fHomerCalories <= 0.0f)
        return;
    if (bCheck && eState == SIMP_HOMER_GUMMI && m_fGummi <= 0.0f)
        return;

    const Simp_ClientEntity_Homer *pxClientHomer = Simp_ClientEntity_Homer::FindEntity(Guid);
    if (pxClientHomer && m_eBallState != pxClientHomer->m_eBallState)
        return;

    SIMP_BB_TYPE eOldBBType = m_eBoundingBoxType;
    int iHandleToIgnore;
    bool bTestPlacement = false;
    SIMP_BB_TYPE eBBType = eOldBBType;
    switch (eState) {
    case SIMP_HOMER_ON_FOOT:
        eBBType = SIMP_BB_TYPE_FAT_ADULT;
        bTestPlacement = m_eBallState == SIMP_HOMER_FAT_BALL;
        break;
    case SIMP_HOMER_FAT_BALL:
        eBBType = SIMP_BB_TYPE_HOMERBALL;
        break;
    case SIMP_HOMER_GUMMI:
        eBBType = SIMP_BB_TYPE_GUMMI_HOMER;
        bTestPlacement = true;
        break;
    case SIMP_HOMER_HELIUM_BALL:
        eBBType = SIMP_BB_TYPE_HELIUM_HOMER;
        break;
    case SIMP_HOMER_FIRE_BALL:
        eBBType = SIMP_BB_TYPE_HOMERBALL;
        break;
    }

    bool bCanChange = !bTestPlacement;
    if (bTestPlacement) {
        m_xBallPosition = *GetPosition();
        const Asura_Collision_Object *pxOldBox = Asura_Dynamic_Extents::GetCollisionObject(
            Simp_Dynamic_Extents::GetCollisionBoxFromBBType(eOldBBType), 0, Guid);
        const Asura_Collision_Object *pxNewBox = Asura_Dynamic_Extents::GetCollisionObject(
            Simp_Dynamic_Extents::GetCollisionBoxFromBBType(eBBType), 0, Guid);
        if (pxOldBox && pxNewBox) {
            float fTopOffset = pxNewBox->m_xBoundingBox.MaxY - pxOldBox->m_xBoundingBox.MaxY;
            m_xBallPosition.y -= fTopOffset;
            const Asura_Matrix_3x3 *pxOrientation = GetOrientation();
            bool bGummi = eBBType == 8;
            const Simp_ClientEntity_Homer *pxClient = Simp_ClientEntity_Homer::FindEntity(Guid);
            bool bHasDynamicObject = pxClient && pxClient->m_pxDynamicObject;
            if (bHasDynamicObject)
                iHandleToIgnore = pxClient->m_pxDynamicObject->GetHandle();
            else
                iHandleToIgnore = -1;
            bool bGummiTest = eBBType == 8;
            if (bTestPlacement && !Asura_Physics_System::CanPlaceSphereStackAt(pxNewBox->m_xBoundingBox, m_xBallPosition,
                                                            Simp_Physics::GetDefaultFlagsOfPolysToIgnore(), 0.01f,
                                                            iHandleToIgnore, bGummi, bGummi,
                                                            bGummiTest ? pxOrientation : 0)) {
                if (bGummiTest) {
                    Asura_Vector_3 xTestPosition;
                    for (int i = 0; !bCanChange && i < 9; i++) {
                        xTestPosition = m_xBallPosition + Asura_Vector_3(dbg_axServerGummiTestOffsets[i].x, -0.1f,
                                                                         dbg_axServerGummiTestOffsets[i].y) * *pxOrientation;
                        bCanChange = Asura_Physics_System::CanPlaceSphereStackAt(
                            pxNewBox->m_xBoundingBox, xTestPosition, Simp_Physics::GetDefaultFlagsOfPolysToIgnore(), 0.01f,
                            iHandleToIgnore, true, true, pxOrientation);
                        if (bCanChange) {
                            Asura_Vector_3 xDirection = xTestPosition - m_xBallPosition;
                            float fDistance = xDirection.Normalise();
                            Asura_LOS_InputData xLOS;
                            xLOS.Initialise(m_xBallPosition, xDirection, Guid, fDistance, true,
                                            Simp_Physics::GetDefaultFlagsOfPolysToIgnore());
                            bCanChange = !Asura_LOS::TestAgainstEnvironment(&xLOS)->m_bHitEnvironment;
                        }
                    }
                    if (bCanChange)
                        m_xBallPosition = xTestPosition;
                } else {
                    m_xBallPosition.y -= pxNewBox->m_xBoundingBox.MinY - pxOldBox->m_xBoundingBox.MinY - fTopOffset;
                    bCanChange = Asura_Physics_System::CanPlaceSphereStackAt(
                        pxNewBox->m_xBoundingBox, m_xBallPosition, Simp_Physics::GetDefaultFlagsOfPolysToIgnore(), 0.01f, -1,
                        false, false, 0);
                }
            } else {
                bCanChange = true;
            }
        }
    }
    if (!bCanChange)
        return;

    if (m_eBallState == SIMP_HOMER_HELIUM_BALL && eState != SIMP_HOMER_HELIUM_BALL)
        m_fHelium = 0.0f;
    if (m_eBallState == SIMP_HOMER_ON_FOOT && eState != SIMP_HOMER_ON_FOOT)
        m_fImmunityTimer = 0.0f;
    m_eBallState = eState;
    if (eBBType != eOldBBType)
        SetBBType(eBBType);

    switch (m_eBallState) {
    case SIMP_HOMER_FAT_BALL:
        if (!m_bInitialHomerballDialoguePlayed) {
            PlayAnnouncedDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_HBALL_INITIAL);
            for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&Simp_ServerActor_NPC::s_xBuddies); !xIt.Done();
                 xIt.Next()) {
                const Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
                if (pxBuddy->m_eCharacterType != m_eCharacterType && pxBuddy->m_bIsActive) {
                    pxBuddy->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_HBALL_INITIAL);
                    m_bInitialHomerballDialoguePlayed = true;
                }
            }
        }
        break;
    case SIMP_HOMER_HELIUM_BALL:
        if (!m_bInitialHeliumballDialoguePlayed) {
            PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_HELIUM_INITIAL);
            m_bInitialHeliumballDialoguePlayed = true;
        }
        break;
    }
}

// Version 1 adds the gummi level and the console controls; the flags' dialogue bits are not restored.
void Simp_ServerEntity_Homer::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    unsigned int uVersion;
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
    xStream >> uVersion;
    Simp_ServerEntity_Player::InitialiseFromChunkBuffer(pcChunkBfr);
    xStream >> m_uHomerFlags;
    m_uHomerFlags &= 0x1fffffff;
    xStream >> m_fHomerCalories;
    xStream >> m_fHelium;
    unsigned int uState;
    xStream >> uState;
    ChangeBallState((SIMP_HOMER_STATE)uState, false);
    if (uVersion >= 1) {
        xStream >> m_fGummi;
        xStream >> m_iHomerballToggleControl;
        xStream >> m_iHomerballSpeedControl;
        xStream >> m_iHomerballCalorieControl;
    }
}

void Simp_ServerEntity_Homer::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1u;
    Simp_ServerEntity_Player::WriteToChunkStream(xStream);
    xStream << m_uHomerFlags;
    xStream << m_fHomerCalories;
    xStream << m_fHelium;
    xStream << (unsigned int)m_eBallState;
    xStream << m_fGummi;
    xStream << m_iHomerballToggleControl;
    xStream << m_iHomerballSpeedControl;
    xStream << m_iHomerballCalorieControl;
}

// Client Homer's position, or the entity's if there's no client.
Asura_Vector_3 Simp_ServerEntity_Homer::GetVTPosition() const
{
    const Simp_ClientEntity_Homer *pxClientHomer = Simp_ClientEntity_Homer::FindEntity(GetGuid());
    if (pxClientHomer)
        return pxClientHomer->GetFeetPos();
    return *GetPosition();
}

// Death ends any ball form first.
void Simp_ServerEntity_Homer::MakeDeadByMessage(const Simp_Msg_Damage *pxMessage)
{
    if (IsInBall() || IsGummi()) {
        ChangeBallState(SIMP_HOMER_ON_FOOT, false);
        MakeClientUpdateMessage();
    }
    Simp_ServerEntity_Player::MakeDeadByMessage(pxMessage);
}

// As the Homerball or Gummi Homer, the respawn spot must take Homer's standing box (tried twice, lowered). Never as
// Helium Homer.
bool Simp_ServerEntity_Homer::CanStoreRespawnLocation(bool bDoLOSTest)
{
    if (IsInBall() || IsGummi()) {
        if (IsHeliumBall())
            return false;
        SIMP_BB_TYPE eBBType;
        if (IsFatBall())
            eBBType = SIMP_BB_TYPE_HOMERBALL;
        else if (IsGummi())
            eBBType = SIMP_BB_TYPE_GUMMI_HOMER;
        else
            return false;
        if (bDoLOSTest) {
            Asura_Vector_3 xPosition = *GetPosition();
            bool bCanStore = false;
            const Asura_Collision_Object *pxBallBox = Asura_Dynamic_Extents::GetCollisionObject(
                Simp_Dynamic_Extents::GetCollisionBoxFromBBType(eBBType), 0, Guid);
            const Asura_Collision_Object *pxFootBox = Asura_Dynamic_Extents::GetCollisionObject(
                Simp_Dynamic_Extents::GetCollisionBoxFromBBType(SIMP_BB_TYPE_FAT_ADULT), 0, Guid);
            if (pxBallBox && pxFootBox) {
                float fTopOffset = pxFootBox->m_xBoundingBox.MaxY - pxBallBox->m_xBoundingBox.MaxY;
                xPosition.y -= fTopOffset;
                if (!Asura_Physics_System::CanPlaceSphereStackAt(pxFootBox->m_xBoundingBox, xPosition,
                                                                 Simp_Physics::GetDefaultFlagsOfPolysToIgnore(), 0.01f, -1,
                                                                 false, false, 0)) {
                    xPosition.y -= pxFootBox->m_xBoundingBox.MinY - pxBallBox->m_xBoundingBox.MinY - fTopOffset;
                    bCanStore = Asura_Physics_System::CanPlaceSphereStackAt(
                        pxFootBox->m_xBoundingBox, xPosition, Simp_Physics::GetDefaultFlagsOfPolysToIgnore(), 0.01f, -1,
                        false, false, 0);
                } else {
                    bCanStore = true;
                }
            }
            if (!bCanStore)
                return false;
        }
    }
    return Simp_ServerEntity_Actor::CanStoreRespawnLocation(bDoLOSTest);
}

unsigned int Simp_ServerEntity_Homer::GetPowerPickupPFX()
{
    return 0xad263250;    // "power_pickup_HOMER_E"
}

bool Simp_ServerEntity_Homer::CanRevive() const
{
    return m_eBallState == SIMP_HOMER_ON_FOOT;
}

void Simp_ServerEntity_Homer::HandleHideForCutscene(bool bHide)
{
    if (bHide && m_eBallState != SIMP_HOMER_ON_FOOT)
        ChangeBallState(SIMP_HOMER_ON_FOOT, true);
}

// No immunity effect in a ball form.
bool Simp_ServerEntity_Homer::ShouldDisplayImmunityPFX()
{
    if (IsGummi() || IsFatBall() || IsHeliumBall())
        return false;
    return Simp_ServerEntity_Player::ShouldDisplayImmunityPFX();
}

// No flinch in a ball form.
unsigned int Simp_ServerEntity_Homer::ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMessage)
{
    if (IsGummi() || IsFatBall() || IsHeliumBall())
        return 0;
    return Simp_ServerEntity_Actor::ChooseDamageFlinchMove(pxMessage);
}
