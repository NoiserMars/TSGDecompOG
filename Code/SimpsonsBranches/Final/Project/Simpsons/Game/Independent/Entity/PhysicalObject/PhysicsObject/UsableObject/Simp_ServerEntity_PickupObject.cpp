// Server pickup: food, ammo, collectibles, power-ups. Use -> reward (calories, ammo, collectible message, power-up
// or power), effect + use sound, then wait to respawn, or destroy if created in game. Can fly from spawn point to
// end point along an arc. In-game power pickups are capped; oldest goes when the limit is hit.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Chunk_Stream.h"
#include "Simp_ServerEntity_PickupObject.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerEntity_Bart.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_InteractionTrigger.h"
#include "Simp_PlayerProfile.h"
#include "Simp_Settings.h"
#include "Asura_PFX_Effect.h"
#include "Asura_CommandConsole.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "Asura_PlatformSqrt.h"
#include "Asura_Physics_Object.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The list's constructor and destructor, as for the server usable object.
template <> inline Asura_Hashed_List<Simp_ServerEntity_PickupObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_PickupObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_PickupObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every server pickup, in 32 buckets, and the power pickups created in game.
Asura_Hashed_List<Simp_ServerEntity_PickupObject> Simp_ServerEntity_PickupObject::s_xList(5);
Asura_LinkList<unsigned int> Simp_ServerEntity_PickupObject::s_xLimitedPickups;

float Simp_ServerEntity_PickupObject::s_fDialogueFoodPickupRange = 5.0f;
float Simp_ServerEntity_PickupObject::s_fSmallPowerPickup = 20.0f;
float Simp_ServerEntity_PickupObject::s_fLargePowerPickup = 100.0f;
// Max number of in-game-created power pickups that can exist at once.
static unsigned int g_uMaxLimitedPickups = 12;

// True if the profile already has this collectible.
static inline bool IsCollected(const Simp_ServerEntity_PickupObject *pxPickup)
{
    Simp_PlayerProfile *pxProfile = Simp_Settings::GetPlayerProfile(0);
    switch (pxPickup->m_eType) {
    case SIMP_PU_BARTCOUPON:
        return Simp_PlayerProfile::IsBitSet(pxProfile->m_aucBart, pxPickup->m_iValue, 80);
    case SIMP_PU_HOMERBEER:
        return Simp_PlayerProfile::IsBitSet(pxProfile->m_aucHomer, pxPickup->m_iValue, 72);
    case SIMP_PU_LISADOLL:
        return Simp_PlayerProfile::IsBitSet(pxProfile->m_aucLisa, pxPickup->m_iValue, 56);
    case SIMP_PU_MARGEHAIR:
        return Simp_PlayerProfile::IsBitSet(pxProfile->m_aucMarge, pxPickup->m_iValue, 32);
    default:
        return false;
    }
}

// Rewards the user. Homer eating food comments on it unless more food is close by; Bart gets ammo; collectibles go
// to the player's machine; players get power-ups and power. Then effect + use sound, and back to the spawn point
// (destroyed if created in game).
void Simp_ServerEntity_PickupObject::Use(Simp_ServerEntity_Actor *pxUser)
{
    if (m_eType >= SIMP_PU_FOOD && m_eType <= SIMP_PU_FOOD_HELIUM)
        m_fInactiveDelay = 0.175f;

    Simp_ServerEntity_UsableObject::Use(pxUser);

    switch (m_eType) {
    case SIMP_PU_FOOD:
    case SIMP_PU_FOOD_GUMMI:
    case SIMP_PU_FOOD_HELIUM: {
        bool bMoreFoodFound = false;
        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_PickupObject> xIt(&s_xList); !xIt.Done(); xIt.Next()) {
            const Simp_ServerEntity_UsableObject *pxPickup = xIt.GetCurrent();
            if (pxPickup) {
                if ((*pxPickup->GetPosition() - *pxUser->GetPosition()).MagnitudeSquared() <
                        s_fDialogueFoodPickupRange * s_fDialogueFoodPickupRange &&
                    pxPickup->m_bActive) {
                    bMoreFoodFound = true;
                    break;
                }
            }
        }

        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_HOMER) {
            Simp_ServerEntity_Homer *pxHomer = (Simp_ServerEntity_Homer *)pxUser;
            if (m_iValue > 0)
                pxHomer->AddCalories((float)m_iValue, m_eType);

            Simp_ServerEntity_InteractionTrigger::Trigger(SIMP_INTERACTION_HOMER_EAT);

            if (!bMoreFoodFound) {
                switch (GetSkinID()) {
                case 0xade10c75:    // "burger"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_BURGER);
                    break;
                case 0x281f6d78:
                case 0x9df9f579:
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_CHOCOCHUNK);
                    break;
                case 0x116d0297:    // "libertychocolate_1"
                case 0x116d0298:    // "libertychocolate_2"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_CHOCOLATE);
                    break;
                case 0x7dadf553:    // "croctail"
                case 0xa0ee2588:    // "80B_croctail"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_CROCTAIL);
                    break;
                case 0x81e00f0a:    // "LOC_FairyCake_large"
                case 0xc15f308d:    // "LOC_FairyCake_Pickup"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_CUPCAKE);
                    break;
                case 0x1f2840b0:    // "doughnut_hical"
                case 0xbf01dcd8:    // "LOC_donut_Pickup"
                case 0xd4612d5f:    // "LOC_donut_large"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_DONUT);
                    break;
                case 0x539085e3:    // "escargot_bucket"
                case 0xc258a00e:    // "80B_escargot_bucket"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_ESCARGOT);
                    break;
                case 0x517795e5:    // "fortunecookie"
                case 0x79463ed0:    // "80B_fortunecookie"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_FORTUNECOOKIE);
                    break;
                case 0x69afef9e:    // "frenchbread"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_FRENCHBREAD);
                    break;
                case 0xb6ff4a83:    // "haggis"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_HAGGIS);
                    break;
                case 0xb7ca71cf:    // "Hotdog"; "hotdog"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_HOTDOG);
                    break;
                case 0xc5cc3c4a:    // "Meatball"
                case 0xe90c6c7f:    // "80B_Meatball"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_MEATBALL);
                    break;
                case 0x5cdb1524:    // "nachohat"
                case 0x63c34ab1:    // "80B_nachos"
                case 0xc13a913c:    // "nachos"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_NACHOHAT);
                    break;
                case 0x065bdc88:    // "pizza"
                case 0xd1cba073:    // "80B_pizza"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_PIZZA);
                    break;
                case 0x9b96affb:    // "80B_pretzel"
                case 0xed083ad0:    // "pretzel"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_PRETZEL);
                    break;
                case 0x7318cb50:    // "rice_takeawaybox"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_RICEBOX);
                    break;
                case 0xb466ade6:    // "shrimpskewer"
                case 0xe1854895:
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_SHRIMPSKEWER);
                    break;
                case 0xce2a5269:    // "spaghetti"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_SPAGHETTI);
                    break;
                case 0x5118c64e:    // "80B_taco"
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD_TACO);
                    break;
                default:
                    pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD);
                    break;
                }
            }
        } else if (!bMoreFoodFound) {
            pxUser->PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_EATFOOD);
        }
        break;
    }

    case SIMP_PU_AMMO_EGG:
    case SIMP_PU_AMMO_GEODE:
    case SIMP_PU_AMMO_PILL:
    case SIMP_PU_AMMO_PINECONE:
    case SIMP_PU_AMMO_ARCADEBULLET:
    case SIMP_PU_AMMO_ATOM:
    case SIMP_PU_AMMO_TUNATIN:
    case SIMP_PU_AMMO_BASEBALL:
    case SIMP_PU_AMMO_LASER:
    case SIMP_PU_AMMO_M80:
    case SIMP_PU_AMMO_GOLDBRICK:
    case SIMP_PU_AMMO_HALO:
        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_BART) {
            Simp_ServerEntity_Bart *pxBart = (Simp_ServerEntity_Bart *)pxUser;
            if (m_iValue > 0)
                pxBart->AddAmmo(m_iValue, (SIMP_PROJECTILE)(m_eType - 1));
        }
        break;

    case SIMP_PU_BARTCOUPON:
    case SIMP_PU_HOMERBEER:
    case SIMP_PU_LISADOLL:
    case SIMP_PU_MARGEHAIR: {
        Asura_Message *pxCollectibleMessage = Asura_Network::CreateMessage(SIMP_MSGID_COLLECTIBLE_COLLECTED, 8, 0, 0);
        if (pxCollectibleMessage) {
            unsigned int *puData = (unsigned int *)pxCollectibleMessage->m_pData;
            puData[0] = m_eType;
            puData[1] = m_iValue;
            pxCollectibleMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxCollectibleMessage->From = pxUser->GetGuid();
            pxCollectibleMessage->UseGuaranteedDelivery();
            Asura_Network::Send(pxCollectibleMessage, true, true);
        }
        break;
    }

    case SIMP_PU_POWERUP:
        if (pxUser->GetClassification() >= SIMP_ENTITYCLASS_BART && pxUser->GetClassification() <= SIMP_ENTITYCLASS_MARGE) {
            Simp_ServerEntity_Player *pxPlayer = (Simp_ServerEntity_Player *)pxUser;
            pxPlayer->TriggerPowerUp();
        }
        break;

    case SIMP_PU_POWER_SMALL:
    case SIMP_PU_POWER_LARGE:
        if (pxUser->GetClassification() >= SIMP_ENTITYCLASS_BART && pxUser->GetClassification() <= SIMP_ENTITYCLASS_MARGE) {
            Simp_ServerEntity_Player *pxPlayer = (Simp_ServerEntity_Player *)pxUser;
            pxPlayer->AddPower(m_eType == SIMP_PU_POWER_SMALL ? s_fSmallPowerPickup : s_fLargePowerPickup);
        }
        break;
    }

    if (m_eType >= SIMP_PU_FOOD && m_eType <= SIMP_PU_FOOD_HELIUM) {
        Asura_Vector_3 xDirection(1.0f, 0.0f, 0.0f);
        Asura_PFX_Entity_Effect::Create(*GetPosition(), xDirection, 0x9c663d38, 0, 15);    // "Gen_pickup_food_E"
    } else {
        Asura_Vector_3 xDirection(1.0f, 0.0f, 0.0f);
        Asura_PFX_Entity_Effect::Create(*GetPosition(), xDirection, 0x97467446, 0, 15);    // "Gen_pickup_Coll_E"
    }

    m_bUseSoundShouldPlay = true;
    m_xSoundUsePosition = *pxUser->GetPosition();
    m_fRespawnTimer = 0.0f;

    if (m_bFlight && m_fInactiveDelay <= 0.0f)
        SetPosition(m_xSpawnPoint);

    RequestClientUpdate();

    if (m_bCreatedInGame && !m_bAutoRespawn)
        SetThisAndClientsAsDestroyed();
}

// The console variables.
void Simp_ServerEntity_PickupObject::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Dialogue.FoodPickupRange", &s_fDialogueFoodPickupRange, 1.17549435e-38f,
                                 3.40282347e+38f, Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.SmallPowerGain", &s_fSmallPowerPickup, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.LargePowerGain", &s_fLargePowerPickup, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
    Asura_CommandConsole::AddVar(L"Player.MaxPowerPickups", &g_uMaxLimitedPickups, 0, 0x7fffffff,
                                 Asura_CommandConsole::REMOVE_AT_RESET, 0);
}

// Can the user take it now: active and landed, user close and not dazed, user can use this type (food, ammo,
// power: not already full). Wrong Simpson -> gives the one needed.
bool Simp_ServerEntity_PickupObject::CanUse(const Simp_ServerEntity_Actor *pxUser, unsigned int *puSimpsonNeeded) const
{
    if (!m_bActive)
        return false;

    if (m_bFlight && m_fFlight < 1.0f)
        return false;

    if (!pxUser)
        return false;

    if (pxUser->m_bIsDazed)
        return false;

    if (!IsInUseArea(pxUser))
        return false;

    switch (m_eType) {
    case SIMP_PU_FOOD: {
        unsigned short usClassification = pxUser->GetClassification();
        if (usClassification == SIMP_ENTITYCLASS_HOMER) {
            const Simp_ServerEntity_Homer *pxHomer = (const Simp_ServerEntity_Homer *)pxUser;
            if (pxHomer->m_iHomerballCalorieControl == 2)
                return true;
            if (pxHomer->m_fHomerCalories < 1000.0f)
                return true;
        }
        if (usClassification == SIMP_ENTITYCLASS_NPC)
            return true;
        break;
    }

    case SIMP_PU_AMMO_EGG:
    case SIMP_PU_AMMO_GEODE:
    case SIMP_PU_AMMO_PILL:
    case SIMP_PU_AMMO_PINECONE:
    case SIMP_PU_AMMO_ARCADEBULLET:
    case SIMP_PU_AMMO_ATOM:
    case SIMP_PU_AMMO_TUNATIN:
    case SIMP_PU_AMMO_BASEBALL:
    case SIMP_PU_AMMO_LASER:
    case SIMP_PU_AMMO_M80:
    case SIMP_PU_AMMO_GOLDBRICK:
    case SIMP_PU_AMMO_HALO:
        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_BART) {
            const Simp_ServerEntity_Bart *pxBart = (const Simp_ServerEntity_Bart *)pxUser;
            if (pxBart->GetAmmoCount((SIMP_PROJECTILE)(m_eType - 1)) < Simp_ServerEntity_Bart::s_uAmmoLimit)
                return true;
        } else if (puSimpsonNeeded && m_eType >= SIMP_PU_AMMO_EGG && m_eType <= SIMP_PU_AMMO_HALO) {
            *puSimpsonNeeded = 1;
        }
        break;

    case SIMP_PU_BARTCOUPON:
        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_BART)
            return true;
        if (puSimpsonNeeded && m_eType == SIMP_PU_BARTCOUPON)
            *puSimpsonNeeded = 1;
        break;

    case SIMP_PU_FOOD_GUMMI:
        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_HOMER) {
            Simp_ServerEntity_Homer *pxHomer = FindAttractorParent(Simp_ServerEntity_Homer::s_xList, pxUser->GetGuid());
            if (pxHomer && pxHomer->m_fGummi < 1000.0f)
                return true;
        } else if (puSimpsonNeeded) {
            *puSimpsonNeeded = 2;
        }
        break;

    case SIMP_PU_FOOD_HELIUM:
        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_HOMER) {
            Simp_ServerEntity_Homer *pxHomer = FindAttractorParent(Simp_ServerEntity_Homer::s_xList, pxUser->GetGuid());
            if (pxHomer && pxHomer->m_fHelium < 100.0f)
                return true;
        }
        break;

    case SIMP_PU_HOMERBEER:
        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_HOMER)
            return true;
        if (puSimpsonNeeded && m_eType == SIMP_PU_HOMERBEER)
            *puSimpsonNeeded = 2;
        break;

    case SIMP_PU_LISADOLL:
        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_LISA)
            return true;
        if (puSimpsonNeeded)
            *puSimpsonNeeded = 3;
        break;

    case SIMP_PU_MARGEHAIR:
        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_MARGE || pxUser->GetClassification() == SIMP_ENTITYCLASS_MAGGIE)
            return true;
        if (puSimpsonNeeded)
            *puSimpsonNeeded = 5;
        break;

    case SIMP_PU_POWERUP: {
        unsigned short usClassification = pxUser->GetClassification();
        if (usClassification != SIMP_ENTITYCLASS_NPC) {
            if (usClassification == SIMP_ENTITYCLASS_HOMER &&
                ((const Simp_ServerEntity_Homer *)pxUser)->m_eBallState != SIMP_HOMER_ON_FOOT)
                return false;
            return true;
        }
        break;
    }

    case SIMP_PU_POWER_SMALL:
    case SIMP_PU_POWER_LARGE:
        if (pxUser->GetClassification() != SIMP_ENTITYCLASS_NPC) {
            const Simp_ServerEntity_Player *pxPlayer = (const Simp_ServerEntity_Player *)pxUser;
            if (pxPlayer->m_fPower < pxPlayer->GetInitialHealth())
                return true;
        }
        break;
    }

    return false;
}

// User is close enough if within the pickup radius. Homer as the Homerball or Gummi Homer takes food from further
// away, and power pickups are measured from a point above the pickup.
bool Simp_ServerEntity_PickupObject::IsInUseArea(const Simp_ServerEntity_Actor *pxUser) const
{
    if (!pxUser)
        return false;

    Asura_Vector_3 xDisplacement = *GetPosition();
    xDisplacement -= *pxUser->GetPosition();

    if (m_eType >= SIMP_PU_FOOD && m_eType <= SIMP_PU_FOOD_GUMMI) {
        if (pxUser->GetClassification() == SIMP_ENTITYCLASS_HOMER) {
            const Simp_ServerEntity_Homer *pxHomer = (const Simp_ServerEntity_Homer *)pxUser;
            if (pxHomer->IsFatBall() || pxHomer->IsGummi())
                return xDisplacement.MagnitudeSquared() < 4.0f;
        }
    } else if (m_eType >= SIMP_PU_POWER_SMALL && m_eType <= SIMP_PU_POWER_LARGE) {
        xDisplacement.y -= -0.8f;
    }

    return xDisplacement.MagnitudeSquared() < m_fPickupRadius * m_fPickupRadius;
}

// New pickup: food, value 100, radius 1, flies at speed 1 if it flies, used automatically.
Simp_ServerEntity_PickupObject::Simp_ServerEntity_PickupObject(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_UsableObject(999), m_fPickupRadius(1.0f), m_xSpawnPoint(0.0f, 0.0f, 0.0f),
      m_xEndPoint(0.0f, 0.0f, 0.0f), m_fFlightHeight(0.0f), m_fFlightSpeed(1.0f), m_fFlight(0.0f),
      m_fFlightLength(0.0f), m_fRespawnDelay(0.0f), m_fRespawnTimer(0.0f), m_fInactiveDelay(0.0f), m_uPickupFlags(0),
      m_eType(SIMP_PU_FOOD), m_iValue(100), m_uSoundUseHash(0), m_xSoundUsePosition(Asura_Maths::ZeroVector3),
      m_uSoundBounceHash(0), m_xPos(Asura_Maths::ZeroVector3), m_xOri(Asura_Maths::IdentityMatrix3x3)
{
    Classification = SIMP_ENTITYCLASS_PICKUPOBJECT;
    m_bAutoUse = true;
    s_xList.AddToList(this);
}

// Leaves the list. A power pickup created in game also leaves the limited list.
Simp_ServerEntity_PickupObject::~Simp_ServerEntity_PickupObject()
{
    s_xList.RemoveFromList(this);

    if (m_bCreatedInGame && IsPowerPickup(m_eType))
        s_xLimitedPickups.Remove(s_xLimitedPickups.Find(Guid));
}

// Active: flies along its arc until it lands. Inactive: waits out its delay, then counts down to respawn (sends
// itself the activate message), or deactivates if it doesn't respawn.
void Simp_ServerEntity_PickupObject::Update()
{
    if (!m_bActive) {
        if (m_fInactiveDelay > 0.0f) {
            m_fInactiveDelay -= Asura_Timers::GetGameTimeSlice();
        } else if (!(GetPhysicalObjectFlags() & 0x40)) {
            Simp_ServerEntity_UsableObject::OnDeactivation();
            if (m_bFlight)
                SetPosition(m_xSpawnPoint);
            RequestClientUpdate();
        } else {
            if (m_bFlight)
                SetPosition(m_xSpawnPoint);
            m_fRespawnTimer += Asura_Timers::GetGameTimeSlice();
            if (m_fRespawnTimer >= m_fRespawnDelay) {
                Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
                if (pxMessage)
                    Send(pxMessage, GetGuid());
            }
        }
        return;
    }

    if (m_bFlight) {
        if (m_fFlight < 1.0f) {
            m_fFlight += m_fFlightSpeed * Asura_Timers::GetGameTimeSlice() / m_fFlightLength;
            if (m_fFlight >= 1.0f) {
                m_fFlight = 1.0f;
                m_bBounceSoundShouldPlay = true;
            }
            Asura_Vector_3 xNewPos = m_xEndPoint;
            xNewPos *= m_fFlight;
            xNewPos += m_xSpawnPoint * (1.0f - m_fFlight);
            float fTemp = 2.0f * (m_fFlight - 0.5f);
            fTemp = 1.0f - fTemp * fTemp;
            xNewPos.y -= fTemp * m_fFlightHeight;
            SetPosition(xNewPos);
        } else {
            GetClientUpdateMode();
        }
    }

    Simp_ServerEntity_PhysicsObject::Update();
}

// Activate is ignored for a collectible the profile already has.
bool Simp_ServerEntity_PickupObject::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage && (int)pxMessage->m_usMsgID == ASURA_MSG_ACTIVATE && IsCollected(this))
        return true;

    return Simp_ServerEntity_UsableObject::HandleMessage(pxMessage);
}

// Activation fires the event, and for a flying pickup starts the flight from the spawn point.
void Simp_ServerEntity_PickupObject::OnActivation()
{
    SendMessagesForEvent(10018);
    Simp_ServerEntity_UsableObject::OnActivation();

    if (m_bFlight) {
        m_fFlight = 0.0f;
        Asura_Vector_3 xDisplacement = m_xSpawnPoint;
        xDisplacement -= m_xEndPoint;
        m_fFlightLength = Asura_Maths::Max(
            AsuraPlatformSqrt(4.0f * m_fFlightHeight * m_fFlightHeight + xDisplacement.MagnitudeSquared()), 0.01f);
        SetPosition(m_xSpawnPoint);
        if (GetClientUpdateMode())
            SetAlwaysUpdateClient(true);
    } else {
        RequestClientUpdate();
    }
}

// The usable object deactivates only once the inactive delay is over.
void Simp_ServerEntity_PickupObject::OnDeactivation()
{
    if (m_fInactiveDelay > 0.0f)
        return;

    Simp_ServerEntity_UsableObject::OnDeactivation();
}

// Respawns an inactive pickup immediately. A flying one is put at the end of its flight.
void Simp_ServerEntity_PickupObject::InstantRespawn()
{
    if (!m_bActive) {
        OnActivation();
        m_bActive = true;
        if (m_bFlight) {
            m_fFlight = 0.99f;
            Asura_Vector_3 xDisplacement = m_xSpawnPoint;
            xDisplacement -= m_xEndPoint;
            m_fFlightLength = Asura_Maths::Max(
                AsuraPlatformSqrt(4.0f * m_fFlightHeight * m_fFlightHeight + xDisplacement.MagnitudeSquared()), 0.01f);
        }
    }
}

// Saves chunk version (8), the usable object's record and the pickup's own state.
void Simp_ServerEntity_PickupObject::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 8u;

    Simp_ServerEntity_UsableObject::WriteToChunkStream(xStream);

    xStream << m_uSoundUseHash;
    xStream << m_uSoundBounceHash;
    xStream << m_uPickupFlags;
    xStream << m_fPickupRadius;
    xStream << m_xSpawnPoint;
    xStream << m_xEndPoint;
    xStream << m_fFlightHeight;
    xStream << m_fFlightSpeed;
    xStream << m_fFlight;
    xStream << m_fFlightLength;
    xStream << m_fRespawnDelay;
    xStream << m_fRespawnTimer;
    xStream << (unsigned int)m_eType;
    xStream << m_iValue;
    xStream << m_xPos;
    xStream << m_xOri;
}

// Reads the record (versions 5-8). Version 6+ also has pos and orientation; in version 6 the pos is the end point.
// No physics object. A collectible the profile already has stays inactive.
void Simp_ServerEntity_PickupObject::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    unsigned int uVersion;
    uVersion = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);

    Simp_ServerEntity_UsableObject::InitialiseFromChunkBuffer(pcChunkBfr);

    m_bAutoUse = true;

    if (m_pxDynamicObject) {
        Asura_Physics_Object::Destroy(m_pxDynamicObject);
        m_pxDynamicObject = 0;
    }

    if (uVersion >= 6 && uVersion <= 8) {
        m_uSoundUseHash = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_uSoundBounceHash = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_uPickupFlags = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_fPickupRadius = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_xSpawnPoint = *(const Asura_Vector_3 *)pcChunkBfr; pcChunkBfr += sizeof(Asura_Vector_3);
        m_xEndPoint = *(const Asura_Vector_3 *)pcChunkBfr; pcChunkBfr += sizeof(Asura_Vector_3);
        m_fFlightHeight = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fFlightSpeed = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fFlight = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fFlightLength = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fRespawnDelay = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fRespawnTimer = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        unsigned int uType = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_eType = (SIMP_PICKUPS)uType;
        m_iValue = *(const int *)pcChunkBfr; pcChunkBfr += sizeof(int);
        m_xPos = *(const Asura_Vector_3 *)pcChunkBfr; pcChunkBfr += sizeof(Asura_Vector_3);
        m_xOri = *(const Asura_Matrix_3x3 *)pcChunkBfr; pcChunkBfr += sizeof(Asura_Matrix_3x3);
        if (uVersion == 6)
            m_xPos = m_xEndPoint;
    } else if (uVersion == 5) {
        m_uSoundUseHash = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_uSoundBounceHash = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_uPickupFlags = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_fPickupRadius = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_xSpawnPoint = *(const Asura_Vector_3 *)pcChunkBfr; pcChunkBfr += sizeof(Asura_Vector_3);
        m_xEndPoint = *(const Asura_Vector_3 *)pcChunkBfr; pcChunkBfr += sizeof(Asura_Vector_3);
        m_fFlightHeight = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fFlightSpeed = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fFlight = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fFlightLength = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fRespawnDelay = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fRespawnTimer = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        unsigned int uType = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_eType = (SIMP_PICKUPS)uType;
        m_iValue = *(const int *)pcChunkBfr; pcChunkBfr += sizeof(int);
    }

    m_fFlightLength = Asura_Maths::Max(m_fFlightLength, 0.01f);
    SetUpdateWhileInactive(m_bAutoRespawn);

    if (m_bActive && IsCollected(this))
        SetActive(false);
}

// Sends the usable object's update with the type and, once each, the use and bounce sounds (power pickups use their
// own bounce sound).
void Simp_ServerEntity_PickupObject::MakeClientUpdateMessage()
{
    Simp_MsgData_PickupObject_ClientUpdate *pxData;
    Asura_Message *pxMsg = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE,
                                                        sizeof(Simp_MsgData_PickupObject_ClientUpdate),
                                                        GetClassification(), 0);
    if (pxMsg) {
        pxData = (Simp_MsgData_PickupObject_ClientUpdate *)pxMsg->m_pData;
        pxData->FillUsable(this);
        pxData->m_eType = m_eType;

        if (m_bUseSoundShouldPlay) {
            pxData->m_xSoundUsePosition = m_xSoundUsePosition;
            pxData->m_uSoundUseHash = m_uSoundUseHash;
        } else {
            pxData->m_uSoundUseHash = 0;
            pxData->m_xSoundUsePosition.x = pxData->m_xSoundUsePosition.y = pxData->m_xSoundUsePosition.z = 0.0f;
        }

        if (m_bBounceSoundShouldPlay) {
            unsigned int uBounceHash;
            if (m_eType >= SIMP_PU_POWER_SMALL && m_eType <= SIMP_PU_POWER_LARGE)
                uBounceHash = 0x649f0fe0;    // "ui_death_sparkle"
            else
                uBounceHash = m_uSoundBounceHash;
            pxData->m_uSoundBounceHash = uBounceHash;
        } else {
            pxData->m_uSoundBounceHash = 0;
        }

        m_bUseSoundShouldPlay = false;
        m_bBounceSoundShouldPlay = false;

        Send(pxMsg, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

// Creates a pickup from its chunk record. An inactive one gets marked as such on its physical object.
void Simp_ServerEntity_PickupObject::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_PickupObject *pxPickup = new Simp_ServerEntity_PickupObject(uGUID);
    if (pxPickup) {
        pxPickup->InitialiseFromChunkBuffer(pcChunkBfr);
        pxPickup->SetAlwaysUpdateClient(false);
        if (pxPickup->m_bActive)
            pxPickup->SetPhysicalObjectFlags(pxPickup->GetPhysicalObjectFlags() & ~0x40);
        else
            pxPickup->SetPhysicalObjectFlags(pxPickup->GetPhysicalObjectFlags() | 0x40);
    }
}

// Creates a pickup in game. Not saved.
Simp_ServerEntity_PickupObject *Simp_ServerEntity_PickupObject::Create()
{
    Simp_ServerEntity_PickupObject *pxPickup = new Simp_ServerEntity_PickupObject(999);
    if (pxPickup) {
        pxPickup->SetAlwaysUpdateClient(false);
        pxPickup->SetUpdateWhileInactive(pxPickup->m_bAutoRespawn);
        pxPickup->m_bCreatedInGame = true;
    }
    return pxPickup;
}

// Moves the pickup's own position and orientation along with the physical object's.
void Simp_ServerEntity_PickupObject::TeleportTo(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation,
                                                bool bInformClients)
{
    m_xPos = xPosition;
    m_xOri = xOrientation;
    Asura_ServerEntity_PhysicalObject::TeleportTo(xPosition, xOrientation, bInformClients);
}

// An in-game pickup that becomes a power pickup joins the limited list (destroying the oldest if it's full). One
// that stops being a power pickup leaves it.
void Simp_ServerEntity_PickupObject::SetType(SIMP_PICKUPS eType)
{
    if (m_bCreatedInGame && eType != m_eType) {
        if (IsPowerPickup(m_eType) && !IsPowerPickup(eType)) {
            s_xLimitedPickups.Remove(s_xLimitedPickups.Find(Guid));
        } else if (IsPowerPickup(eType)) {
            if (s_xLimitedPickups.GetSize() >= g_uMaxLimitedPickups) {
                Asura_ListElt<unsigned int> *pxOldest = s_xLimitedPickups.Front();
                if (pxOldest) {
                    Send(Asura_Network::CreateMessage(ASURA_MSG_DESTRUCT, 0, 0, 0), pxOldest->m_xData);
                    s_xLimitedPickups.Remove(pxOldest);
                }
            }
            s_xLimitedPickups.Push_Back(Guid);
        }
    }
    m_eType = eType;
}
