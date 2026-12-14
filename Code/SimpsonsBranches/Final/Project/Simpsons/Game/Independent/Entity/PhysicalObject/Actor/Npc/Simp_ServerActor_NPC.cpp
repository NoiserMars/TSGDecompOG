// Server NPC, base of the server NPC actors. Weapons come from its blueprint; joins Marge's mob and follows her
// orders. Can be hypnotised for a while, which puts it on the player's side. Ambient, sighting and reaction dialogue;
// drops power orbs on death; sends the client NPC its weapons, flags and aim.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerActor_NPC.h"
#include "Simp_ClientActor_NPC.h"
#include "Simp_ClientEntity_Actor.h"
#include "Simp_ClientEntity_Bart.h"
#include "Simp_ServerEntity_Player.h"
#include "Simp_ServerEntity_Marge.h"
#include "Simp_ServerEntity_Projectile.h"
#include "Simp_ServerEntity_Homer.h"
#include "Simp_ServerEntity_Bart.h"
#include "Simp_ServerEntity_DestructibleObject.h"
#include "Simp_ServerEntity_PickupObject.h"
#include "Simp_Message_NPC.h"
#include "Simp_Msg_Damage.h"
#include "Simp_Damage_System.h"
#include "Simp_Movement_System.h"
#include "Simp_Moves.h"
#include "Axon_Project_Brain.h"
#include "Axon_Project_Knowledge_System.h"
#include "Axon_Project_Tactical_System.h"
#include "Axon_Project_Route_Manager.h"
#include "Axon_Behaviour.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_StaticMessage_System.h"
#include "Asura_Blueprint.h"
#include "Asura_Blueprint_System.h"
#include "Asura_Physics_Object.h"
#include "Asura_Collision_Object.h"
#include "Asura_CommandConsole.h"
#include "Asura_Network.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Euler_3_FromMatrix.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"
#include "Asura_Guid.h"
#include "Simp_GUIDs.h"

// Engine-file static; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// NPC lists use a specialised ctor/dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerActor_NPC>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerActor_NPC> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerActor_NPC>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Simp_ServerActor_NPC> Simp_ServerActor_NPC::s_xList(5);
Asura_Hashed_List<Simp_ServerActor_NPC> Simp_ServerActor_NPC::s_xMob(2);
Asura_Hashed_List<Simp_ServerActor_NPC> Simp_ServerActor_NPC::s_xBuddies(1);
Asura_Hashed_List<Simp_ServerActor_NPC> Simp_ServerActor_NPC::s_xNotBuddies(5);
float Simp_ServerActor_NPC::s_fDialogueReactToHomerballBartmanRange = 5.0f;
float Simp_ServerActor_NPC::s_fDialogueAmbientRepeatDelay = 20.0f;
float Simp_ServerActor_NPC::s_fDialogueAmbientRangeCutoff = 30.0f;
float Simp_ServerActor_NPC::s_fHynosisTimer = 10.0f;
float Simp_ServerActor_NPC::s_fSecondsSpentInKnockdown = 10.0f;
bool Simp_ServerActor_NPC::s_bMobMemberKnockedDownOnce;

// NPC classification, physics settings, brain, empty weapons, random first ambient dialogue time. Every NPC starts in
// the NPC and not-buddy lists.
Simp_ServerActor_NPC::Simp_ServerActor_NPC(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerEntity_Actor(999),
      m_xStartOrientation(Asura_Maths::ZeroEuler3), m_xStartPosition(Asura_Maths::ZeroVector3),
      m_uSoundEventPainHashID(0), m_uWeapon(0), m_uRangedWeapon(0), m_uTool(0),
      m_fSecondsSpentInKnockdown(s_fSecondsSpentInKnockdown), m_uAnimToPlay(0), m_uPowerDropType(0),
      m_uMinNumberOfPowerDrops(0), m_uMaxNumberOfPowerDrops(0), m_uMobOrderTargetGuid(0), m_eWeaponType(WT_UNKNOWN),
      m_uMobTargeterCount(0), m_uMobActionState2TargeterCount(0), m_uNPCFlags(0),
      m_ePreHypnoAllegiance(SIMP_ALLEGIANCE_CIVILIAN), m_fHypoTimeStamp(0.0f), m_fAmbientDialogueTimeBase(0.0f)
{
    Classification = SIMP_ENTITYCLASS_NPC;
    for (int i = 0; i < NUM_SIMP_ALLEGIANCES; i++)
        m_aePreHypnoAllegianceReaction[i] = SIMP_ALLEGIANCE_REACTION_PEACEFUL;
    m_uAnimTableHashID = 0x22ccb979;    // "bumblebeeman"

    SetPhysicsObjectType(1, false);
    SetCollisionObject(0);
    SetPhysicsObjectAxisConstraint(2);
    Asura_Physics_Object *pxPhysicsObject = m_pxDynamicObject;
    if (pxPhysicsObject) {
        unsigned short usFlagsToIgnore = pxPhysicsObject->GetFlagsOfPolysToIgnore();
        pxPhysicsObject->SetFlagsOfPolysToIgnore(usFlagsToIgnore & ~0x4000);
        pxPhysicsObject->SetActorDontPushActors(true);
    }

    Axon_Project_Brain *pxBrain = new Axon_Project_Brain(this);
    m_pxBrain = pxBrain;
    if (pxBrain)
        pxBrain->Initialise();

    for (int i = 0; i < 4; i++) {
        Simp_Weapon_Data &xWeapon = m_axWeaponData[i];
        xWeapon.m_fDamageDone = 0.0f;
        xWeapon.m_fFireDelay = 0.0f;
        xWeapon.m_fMaxDistance = 0.0f;
        xWeapon.m_fMinDistance = 0.0f;
        xWeapon.m_uWeaponFlags = 0;
    }
    m_fAmbientDialogueTimeBase =
        Asura_Timers::GetLocalScaledTime() - Asura_Random::GetFloat(0.0f, s_fDialogueAmbientRepeatDelay);
    m_xAimEuler.Zero();

    s_xList.AddToList(this);
    s_xNotBuddies.AddToList(this);
}

Simp_ServerActor_NPC::~Simp_ServerActor_NPC()
{
    s_xList.RemoveFromList(this);
    if (m_bIsInMob)
        s_xMob.RemoveFromList(this);
    if (Simp_ClientEntity_Actor::IsPlayerCharacter(m_eCharacterType) && m_uBehaviourManager == 1006)
        s_xBuddies.RemoveFromList(this);
    else
        s_xNotBuddies.RemoveFromList(this);
}

// A loaded mob member rejoins the mob and Marge's list.
void Simp_ServerActor_NPC::PostLoadInitialise()
{
    Simp_ServerEntity_Actor::PostLoadInitialise();
    if (m_bIsInMob) {
        s_xMob.AddToList(this);
        Simp_ServerEntity_Marge *pxMarge = (Simp_ServerEntity_Marge *)Simp_ServerEntity_Player::FindPlayerForMetaGUID(SIMP_GUID_MARGE_PLAYER);
        if (pxMarge)
            pxMarge->m_xMobList.PushHead(this);
    }
}

// Dazed: only stunning or hypnotising damage gets through. A mob member that's knocked down leaves its order (the
// first one triggers the level's knocked-down messages). Buddies take a third of the damage. Attacker it was neutral
// to -> hostile. Hypnotising damage hypnotises it unless it already is.
void Simp_ServerActor_NPC::TakeDamageByMessage(const Simp_Msg_Damage *pxMessage)
{
    if ((pxMessage && ((pxMessage->m_uFlags & 0x10) || (pxMessage->m_uFlags & 0x200))) || !m_bIsDazed) {
        if (m_bIsInMob && pxMessage->m_fDamage >= GetHealth()) {
            RecallToMob();
            m_fSecondsSpentInKnockdown = s_fSecondsSpentInKnockdown;
            const Asura_EventAndMessage *pxNextEvent = GetEvents();
            for (int i = GetNumEvents(); i; i--) {
                unsigned short usMsgBlockID = pxNextEvent->m_usMessageBlockID;
                if (usMsgBlockID != 65535 && pxNextEvent->m_usEventID == 10133 && !s_bMobMemberKnockedDownOnce) {
                    s_bMobMemberKnockedDownOnce = true;
                    Asura_StaticMessage_System::s_xHandler.SendMessages(usMsgBlockID, Guid, 0.0f);
                }
                pxNextEvent++;
            }
        }
        float fOldHealth = m_fHealth;
        if (FindAttractorParent(s_xBuddies, Guid)) {
            Simp_Msg_Damage xMessage = *pxMessage;
            xMessage.m_fDamage *= 0.35f;
            Simp_ServerEntity_Actor::TakeDamageByMessage(&xMessage);
        } else {
            Simp_ServerEntity_Actor::TakeDamageByMessage(pxMessage);
            if (fOldHealth > m_fHealth) {
                Simp_ServerEntity_Actor *pxAttacker = Simp_ServerEntity_Actor::FindEntity(pxMessage->m_uSourceEntity);
                if (pxAttacker && m_aeAllegianceReaction[pxAttacker->m_eAllegiance] == 1) {
                    m_aeAllegianceReaction[pxAttacker->m_eAllegiance] = SIMP_ALLEGIANCE_REACTION_HOSTILE;
                    SetIsTargetable(true);
                }
            }
        }
        if ((!(fOldHealth > m_fHealth) || !m_bHypnotised) && (pxMessage->m_uFlags & 0x20))
            Hypnotise(pxMessage->m_uSourceEntity);
    }
}

// Forgets the players and buddies, keeps the current allegiance for later and switches to the player's side.
void Simp_ServerActor_NPC::Hypnotise(unsigned int uHypnotiser)
{
    m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(2000);
    m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(2001);
    for (Asura_Hashed_List_ConstIt<Simp_ServerActor_NPC> xIt(&s_xBuddies); !xIt.Done(); xIt.Next()) {
        if (xIt.GetCurrent())
            m_pxBrain->m_pxKnowledgeSystem->DestroyKnowledgeByGuid(xIt.GetCurrent()->Guid);
    }
    m_fHypoTimeStamp = Asura_Timers::s_fLocalScaledTime;
    if (!IsHypnotised()) {
        m_bHypnotised = true;
        m_ePreHypnoAllegiance = m_eAllegiance;
        for (int i = 0; i < NUM_SIMP_ALLEGIANCES; i++)
            m_aePreHypnoAllegianceReaction[i] = m_aeAllegianceReaction[i];
        Asura_Message *pxAlliegienceMsg = Asura_Network::CreateMessage(SIMP_MSGID_SWITCH_ALLEGIANCE, sizeof(Simp_Msg_SwitchAllegiance), 0, 0);
        if (pxAlliegienceMsg) {
            Simp_Msg_SwitchAllegiance *pxData = (Simp_Msg_SwitchAllegiance *)pxAlliegienceMsg->GetData();
            if (pxData) {
                pxData->m_uNewAllegiance = 4;
                for (unsigned int i = 0; i < NUM_SIMP_ALLEGIANCES; i++) {
                    if (i == 0)
                        pxData->m_auAllegianceReaction[i] = 1;
                    else if (i == 3)
                        pxData->m_auAllegianceReaction[i] = 2;
                    else
                        pxData->m_auAllegianceReaction[i] = m_aeAllegianceReaction[i];
                }
            }
            pxAlliegienceMsg->To = Guid;
            pxAlliegienceMsg->From = Guid;
            Asura_Network::Send(pxAlliegienceMsg, true, true);
        }
    }
}

// Switches back to the allegiance from before the hypnosis.
void Simp_ServerActor_NPC::Unhypnotise()
{
    if (IsHypnotised()) {
        m_bHypnotised = false;
        Asura_Message *pxAlliegienceMsg = Asura_Network::CreateMessage(SIMP_MSGID_SWITCH_ALLEGIANCE, sizeof(Simp_Msg_SwitchAllegiance), 0, 0);
        if (pxAlliegienceMsg) {
            Simp_Msg_SwitchAllegiance *pxData = (Simp_Msg_SwitchAllegiance *)pxAlliegienceMsg->GetData();
            if (pxData) {
                pxData->m_uNewAllegiance = m_ePreHypnoAllegiance;
                for (int i = 0; i < NUM_SIMP_ALLEGIANCES; i++)
                    pxData->m_auAllegianceReaction[i] = m_aePreHypnoAllegianceReaction[i];
            }
            pxAlliegienceMsg->To = Guid;
            pxAlliegienceMsg->From = Guid;
            Asura_Network::Send(pxAlliegienceMsg, true, true);
        }
    }
}

// Joins the mob (the first recruitment triggers the level's recruited messages), says its join line after a delay
// and stops its gamescene animation.
void Simp_ServerActor_NPC::JoinMob()
{
    SetIsInMob(true);
    s_xMob.AddToList(this);
    Axon_Project_Route_Manager::UpdateMobCentre();
    const Asura_EventAndMessage *pxNextEvent = GetEvents();
    for (int i = GetNumEvents(); i; i--) {
        unsigned short usMsgBlockID = pxNextEvent->m_usMessageBlockID;
        if (usMsgBlockID != 65535 && pxNextEvent->m_usEventID == 10120 && !m_bMobHasBeenRecruited) {
            m_bMobHasBeenRecruited = true;
            Asura_StaticMessage_System::s_xHandler.SendMessages(usMsgBlockID, Guid, 0.0f);
        }
        pxNextEvent++;
    }
    m_bJoinMobDialoguePending = true;
    m_fJoinMobDialogueDelay = 2.0f;
    Axon_Gamescene_AnimSequenceData xData;
    xData.m_uAnimTemplateSequenceID = 0xffffffff;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(0x3d, sizeof(Axon_Gamescene_AnimSequenceData), 0, &xData);
    if (pxMessage) {
        HandleMessage(pxMessage);
        Asura_Network::DestroyMessage(pxMessage);
    }
}

void Simp_ServerActor_NPC::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerActor_NPC *pxNPC = new Simp_ServerActor_NPC(uGUID);
    if (pxNPC)
        pxNPC->InitialiseFromChunkBuffer(pcChunkBfr);
}

// Version 1 adds the pain sound; the start position and orientation are where the NPC was created.
void Simp_ServerActor_NPC::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    int iVersion = *(const int *)pcChunkBfr;
    pcChunkBfr += 4;
    Simp_ServerEntity_Actor::InitialiseFromChunkBuffer(pcChunkBfr);
    if (iVersion > 0) {
        m_uSoundEventPainHashID = *(const unsigned int *)pcChunkBfr;
        pcChunkBfr += 4;
    }
    m_xStartOrientation.FromMatrix(*GetOrientation());
    m_xStartPosition = *GetPosition();
}

void Simp_ServerActor_NPC::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;
    Simp_ServerEntity_Actor::WriteToChunkStream(xStream);
    xStream << m_uSoundEventPainHashID;
}

// Loads one weapon from the blueprint named in the NPC's blueprint. Attack distance defaults to the max distance,
// strafe fire delay to the fire delay.
bool Simp_ServerActor_NPC::LoadWeaponData(const unsigned int uAttackBlueprintParam, const unsigned int uAttackType,
                                          const Asura_Blueprint &xBlueprint)
{
    Asura_Value xValue;
    if (xBlueprint.GetParameterValue(uAttackBlueprintParam, xValue)) {
        Asura_Blueprint *pxAttackBlueprint = 0;
        if (Asura_Blueprint_System::GetBlueprint(0xdfbb14c4, (unsigned int)xValue.GetIntValue(), pxAttackBlueprint)) {    // "Weapon Blueprints"
            if (pxAttackBlueprint->GetParameterValue(0x83f9a197, xValue))    // "Damage Dealt"
                m_axWeaponData[uAttackType].m_fDamageDone = xValue.GetFloatValue();
            if (pxAttackBlueprint->GetParameterValue(0x82bbc319, xValue))    // "Fire Delay"
                m_axWeaponData[uAttackType].m_fFireDelay = xValue.GetFloatValue();
            if (pxAttackBlueprint->GetParameterValue(0xcd779731, xValue))    // "Max Distance"
                m_axWeaponData[uAttackType].m_fMaxDistance = xValue.GetFloatValue();
            if (pxAttackBlueprint->GetParameterValue(0xe9bec203, xValue))    // "Min Distance"
                m_axWeaponData[uAttackType].m_fMinDistance = xValue.GetFloatValue();
            if (pxAttackBlueprint->GetParameterValue(0xa4a3d0a8, xValue))    // "Will Knockdown"
                m_axWeaponData[uAttackType].m_bWillKnockdown = xValue.GetBoolValue();
            if (pxAttackBlueprint->GetParameterValue(0xab340ecd, xValue))    // "Attack Distance"
                m_axWeaponData[uAttackType].m_fAttackDistance = xValue.GetFloatValue();
            else
                m_axWeaponData[uAttackType].m_fAttackDistance = m_axWeaponData[uAttackType].m_fMaxDistance;
            if (pxAttackBlueprint->GetParameterValue(0x3bc2eaca, xValue))    // "Strafe Fire Delay"
                m_axWeaponData[uAttackType].m_fStrafeFireDelay = xValue.GetFloatValue();
            else
                m_axWeaponData[uAttackType].m_fStrafeFireDelay = m_axWeaponData[uAttackType].m_fFireDelay;
            return true;
        }
    }
    return false;
}

// Weapons give the brain its attacks, then come the weapon skins and power drops. Buddies (player characters with
// the buddy behaviour manager) move from the not-buddy list to the buddy list.
void Simp_ServerActor_NPC::InitialiseFromBlueprint(const Asura_Blueprint &xBlueprint)
{
    Simp_ServerEntity_Actor::InitialiseFromBlueprint(xBlueprint);
    if (LoadWeaponData(0xd4d49e6a, 1, xBlueprint))    // "Attack Dash"
        m_pxBrain->m_bHasDashAttack = true;
    if (LoadWeaponData(0xc63fb99c, 0, xBlueprint))    // "Attack Melee"
        m_pxBrain->m_bHasMeleeAttack = true;
    if (LoadWeaponData(0x0a08479f, 3, xBlueprint)) {    // "Attack Ranged"
        m_pxBrain->m_bHasRangedAttack = true;
        if (!m_pxBrain->m_bHasMeleeAttack)
            m_bAimingRangedWeapon = true;
    }
    if (LoadWeaponData(0xc69b2479, 4, xBlueprint))
        m_pxBrain->m_bHasStompAttack = true;
    if (LoadWeaponData(0xefae2f42, 2, xBlueprint))    // "Attack Berserk"
        m_pxBrain->m_bHasBerserkAttack = true;
    Asura_Value xValue;
    if (xBlueprint.GetParameterValue(0xe53c0501, xValue))    // "Weapon Skin"
        m_uWeapon = (unsigned int)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0x5068ad28, xValue))
        m_uRangedWeapon = (unsigned int)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0xe3bcab05, xValue))    // "Tool Skin"
        m_uTool = (unsigned int)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0xdc1a3870, xValue))    // "Power Drop Type"
        m_uPowerDropType = (unsigned int)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0xc508fe5c, xValue))    // "Power Drop Min"
        m_uMinNumberOfPowerDrops = (unsigned int)xValue.GetIntValue();
    if (xBlueprint.GetParameterValue(0xc508fd6e, xValue))    // "Power Drop Max"
        m_uMaxNumberOfPowerDrops = (unsigned int)xValue.GetIntValue();
    if (Simp_ClientEntity_Actor::IsPlayerCharacter(m_eCharacterType)) {
        if (m_eCharacterType == 1)
            m_pxDynamicObject->SetInvMass(0.3f);
        if (m_uBehaviourManager == 1006) {
            s_xNotBuddies.RemoveFromList(this);
            s_xBuddies.AddToList(this);
        }
    }
}

void Simp_ServerActor_NPC::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"Dialogue.ReactToHomerballOrBartmanRange", &s_fDialogueReactToHomerballBartmanRange,
                                 1.17549435e-38f, 3.40282347e+38f, Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"Dialogue.AmbientRangeCutoff", &s_fDialogueAmbientRangeCutoff, 1.17549435e-38f,
                                 3.40282347e+38f, Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"Dialogue.AmbientRepeatDelay", &s_fDialogueAmbientRepeatDelay, 1.17549435e-38f,
                                 3.40282347e+38f, Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"Marge.Mob.SecondsSpentInKnockdown", &s_fSecondsSpentInKnockdown, 1.17549435e-38f,
                                 3.40282347e+38f, Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"Lisa.MaxHypnosisDuration", &s_fHynosisTimer, 1.17549435e-38f, 3.40282347e+38f,
                                 Asura_CommandConsole::REMOVE_DEFAULT, 0);
}

// Order: hypnosis wears off; Homer (any form) and Bartman get a reaction line once each time they come close;
// joined-mob line after its delay; ambient dialogue.
void Simp_ServerActor_NPC::Update()
{
    Simp_ServerEntity_Actor::Update();
    if (m_bHypnotised && Asura_Timers::s_fLocalScaledTime - m_fHypoTimeStamp > s_fHynosisTimer)
        Unhypnotise();

    bool bHomerballNear = false;
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Homer> xIt(&Simp_ServerEntity_Homer::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_Homer *pxActor = xIt.GetCurrent();
        if (pxActor->IsFatBall()) {
            if ((*pxActor->GetPosition() - *GetPosition()).MagnitudeSquared() <
                    s_fDialogueReactToHomerballBartmanRange * s_fDialogueReactToHomerballBartmanRange &&
                m_bIsActive && !m_bIsDazed) {
                if (!m_bReactToHomerballDialoguePlayed) {
                    PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_HBALL);
                    m_bReactToHomerballDialoguePlayed = true;
                }
                bHomerballNear = true;
            }
        }
    }
    if (!bHomerballNear)
        m_bReactToHomerballDialoguePlayed = false;

    bool bBartmanNear = false;
    for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Bart> xIt(&Simp_ServerEntity_Bart::s_xList); !xIt.Done();
         xIt.Next()) {
        const Simp_ServerEntity_Bart *pxBart = xIt.GetCurrent();
        if (pxBart->m_bIsBartman) {
            if ((*pxBart->GetPosition() - *GetPosition()).MagnitudeSquared() <
                s_fDialogueReactToHomerballBartmanRange * s_fDialogueReactToHomerballBartmanRange) {
                if (!m_bReactToBartmanDialoguePlayed) {
                    PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_REACT_BARTMAN);
                    m_bReactToBartmanDialoguePlayed = true;
                }
                bBartmanNear = true;
            }
        }
    }
    if (!bBartmanNear)
        m_bReactToBartmanDialoguePlayed = false;

    if (m_bCowering)
        m_pxBrain->AddCodeAnimFlag(0x4000);
    if (m_bJoinMobDialoguePending) {
        m_fJoinMobDialogueDelay -= Asura_Timers::GetGameTimeSlice();
        if (m_fJoinMobDialogueDelay <= 0.0f) {
            PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_MOBMEMBER_JOIN);
            m_bJoinMobDialoguePending = false;
        }
    }
    PlayAmbientDialogue();
}

// With a player in range and the repeat delay up, plays the ambient line and waits the delay again (+/- a fifth).
void Simp_ServerActor_NPC::PlayAmbientDialogue()
{
    if (!m_bPCSightedDialoguePlayed) {
        bool bPlayerInRange = false;
        for (Asura_Hashed_List_ConstIt<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList);
             !xIt.Done(); xIt.Next()) {
            Asura_Vector_3 xToPlayer = *xIt.GetCurrent()->GetPosition() - *GetPosition();
            if (xToPlayer.MagnitudeSquared() < s_fDialogueAmbientRangeCutoff * s_fDialogueAmbientRangeCutoff)
                bPlayerInRange = true;
        }
        if (bPlayerInRange &&
            Asura_Timers::s_fLocalScaledTime - m_fAmbientDialogueTimeBase >= s_fDialogueAmbientRepeatDelay) {
            PlayDialogueEvent(SIMP_DIALOGUE_ACTIONNAME_AMBIENT);
            m_fAmbientDialogueTimeBase = Asura_Timers::GetLocalScaledTime() +
                s_fDialogueAmbientRepeatDelay * Asura_Random::GetFloat(-0.2f, 0.2f);
        }
    }
}

// Sends the client update; then the one-shot requests are cleared.
void Simp_ServerActor_NPC::MakeClientUpdateMessage()
{
    Asura_Message *pxMessage =
        Asura_Network::CreateMessage(0x5b, sizeof(Simp_Message_NPC_ClientUpdate), Classification, 0);
    if (pxMessage) {
        ((Simp_Message_NPC_ClientUpdate *)pxMessage->GetData())->FillIn_NPC(this);
        Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
        m_uAnimToPlay = 0;
        if (m_bPunchRequested)
            RequestPunch(false);
        if (IsUseRequested()) {
            m_uUseGuid = ASURA_GUID_UNREGISTERED;
            m_bUseRequested = false;
        }
        if (IsRangedFireRequested())
            m_bRangedFireRequested = false;
        if (m_pxBrain)
            m_pxBrain->ResetCodeAnimFlags();
    }
}

float Simp_ServerActor_NPC::GetMeleeDamage() const
{
    return m_axWeaponData[0].m_fDamageDone;
}

void Simp_ServerActor_NPC::Respawn(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation)
{
    Simp_ServerEntity_Actor::Respawn(xPosition, xOrientation);
    m_uMobTargeterCount = 0;
    m_bPCSightedDialoguePlayed = false;
    m_uMobActionState2TargeterCount = 0;
}

// A buddy takes over from the player of the same character: power, health, damage time and respawn point. With
// almost no health left it's dazed and the clients are told to show it.
void Simp_ServerActor_NPC::SyncToPlayer()
{
    Simp_ServerEntity_Player *pxPlayer = 0;
    for (Asura_Hashed_List_It<Simp_ServerEntity_Player> xIt(&Simp_ServerEntity_Player::s_xList);
         !xIt.Done(); xIt.Next()) {
        if (m_eCharacterType == xIt.GetCurrent()->m_eCharacterType)
            pxPlayer = xIt.GetCurrent();
    }
    if (pxPlayer) {
        m_fInitialHealth = pxPlayer->m_fInitialHealth;
        SetHealth(pxPlayer->m_fHealth);
        m_fLastDamageTime = pxPlayer->m_fLastDamageTime;
        SetRespawnPosition(pxPlayer->GetRespawnPosition());
        SetRespawnOri(pxPlayer->GetRespawnOri());
        m_bRespawnPositionValid = pxPlayer->m_bRespawnPositionValid;
        if (m_fHealth < 0.01f) {
            m_bIsDazed = true;
            Asura_Message *pxMessage = Asura_Network::CreateMessage(SIMP_MSGID_MOVE_START, sizeof(Simp_Msg_Move_Start), 0, 0);
            if (pxMessage) {
                Simp_Msg_Move_Start *pxStart = (Simp_Msg_Move_Start *)pxMessage->GetData();
                if (pxStart) {
                    pxStart->m_uID = 0xeaf926ae;    // "Simp_Move_KnockdownDazed"
                    pxStart->m_uMsgFlags = 0;
                    pxStart->m_uStartFlags = 0;
                    pxStart->m_bForceAbort = true;
                    pxStart->m_xDirection.Zero();
                }
                pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
                pxMessage->From = Guid;
                pxMessage->UseGuaranteedDelivery();
                Asura_Network::Send(pxMessage, true, true);
            }
        } else {
            m_bIsDazed = false;
        }
    }
}

// - 0x8058: recruited by Marge, joins the mob.
// - 0x804c: brain's attack request. Ranged fires a projectile from the client NPC's weapon (or chest) at the
//   target, melee fans damage at it, and a destructible target with an attractor for the NPC gets hit.
// - 0x805e: new physics object type (type 1 moves by its animation).
// - 3: a buddy takes over from its player.
// - 0x8062: weapon type. 0x8063: stand still.
bool Simp_ServerActor_NPC::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;
    switch (pxMessage->m_usMsgID) {
    case SIMP_MSGID_MOB_RECRUIT:
        m_pxBrain->InitialiseMobMember(pxMessage->From);
        JoinMob();
        return true;
    case SIMP_MSGID_ANIM_EVENT: {
        Simp_Msg_FireProjectile *pxData;
        const unsigned int *puFlags = (const unsigned int *)pxMessage->GetData();
        if (puFlags && (*puFlags & 0x20)) {
            unsigned int uTargetGuid = m_pxBrain->m_uCurrentTargetGuid;
            Simp_ServerEntity_Actor *pxTargetActor = Simp_ServerEntity_Actor::FindEntity(uTargetGuid);
            if (pxTargetActor) {
                if (m_bMobRangedAttackRequested) {
                    Asura_Message *pxProjectile = Asura_Network::CreateMessage(SIMP_MSGID_FIRE_PROJECTILE, sizeof(Simp_Msg_FireProjectile), 0, 0);
                    if (pxProjectile) {
                        pxData = (Simp_Msg_FireProjectile *)pxProjectile->GetData();
                        if (pxData) {
                            unsigned int uGuid = Guid;
                            Simp_ClientEntity_Actor *pxClientActor = Simp_ClientEntity_Actor::FindEntity(uGuid);
                            if (pxClientActor) {
                                Simp_ClientActor_NPC *pxClientNPC = FindAttractorParent(Simp_ClientActor_NPC::s_xList, uGuid);
                                Asura_Vector_3 xPosition;
                                Asura_Matrix_3x3 xMarkerOrient;
                                bool bGotMarker;
                                if (pxClientNPC && pxClientNPC->GetWeaponType(m_uRangedWeapon) == 3) {
                                    bGotMarker = pxClientActor->m_xShapeInstance.GetMarkerLocationFromHash(
                                        0x48ea81d6, &xPosition, &xMarkerOrient, true, -1);    // "weaponR"
                                    pxClientNPC->DetachWeapon(false, false);
                                } else {
                                    bGotMarker = pxClientActor->m_xShapeInstance.GetMarkerLocationFromHash(
                                        0x1a7d2, &xPosition, &xMarkerOrient, true, -1);
                                }
                                if (!bGotMarker) {
                                    xPosition = *pxClientActor->GetCurrentPosition();
                                    xPosition.y -= 1.0f;
                                    xMarkerOrient.e33 = 0.0f;
                                    xMarkerOrient.e32 = 0.0f;
                                    xMarkerOrient.e31 = 0.0f;
                                    xMarkerOrient.e23 = 0.0f;
                                    xMarkerOrient.e22 = 0.0f;
                                    xMarkerOrient.e21 = 0.0f;
                                    xMarkerOrient.e13 = 0.0f;
                                    xMarkerOrient.e12 = 0.0f;
                                    xMarkerOrient.e11 = 0.0f;
                                }
                                pxData->m_xPosition = xPosition;
                                pxData->m_xDirection = *pxTargetActor->GetPosition() - pxData->m_xPosition;
                                pxData->m_xDirection.Normalise();
                                if (m_uRangedWeapon == 0xe1c17d63) {    // "slingshot"
                                    pxData->m_eType = SIMP_PROJECTILE_STONE;
                                    pxData->m_fSpeed = 60.0f;
                                    pxData->m_fPower = 0.35f * Simp_ClientEntity_Bart::s_fSlingshotDamage;
                                } else if (m_uRangedWeapon == 0x7757bc56) {    // "Slingshot_2"; "slingshot_2"
                                    pxData->m_eType = SIMP_PROJECTILE_STEELBALL;
                                    pxData->m_fSpeed = 60.0f;
                                    pxData->m_fPower = 0.35f * Simp_ClientEntity_Bart::s_fWristRocketDamage;
                                } else {
                                    GetProjectileTypeAndVelocity(pxData->m_eType, pxData->m_fSpeed);
                                }
                                if (m_uRangedWeapon != 0xe1c17d63 && m_uRangedWeapon != 0x7757bc56)    // "slingshot", "Slingshot_2"; "slingshot_2"
                                    pxData->m_fPower = m_axWeaponData[3].m_fDamageDone;
                                pxData->m_uTarget = m_pxBrain->m_uCurrentTargetGuid;
                                Send(pxProjectile, Guid);
                                if (m_uRangedWeapon == 0xc0d8483d && pxClientNPC) {    // "cletus_shotgun"
                                    Asura_Animation *pxAnimation = pxClientNPC->m_xShapeInstance.m_pxAnimation;
                                    if (pxAnimation) {
                                        Asura_AnimationAttachment_PFX *pxPFX =
                                            new Asura_AnimationAttachment_PFX(0xebe738e3, (unsigned short)128);    // "Cletus_Shotgun_E"
                                        pxPFX->LinkAttachment(pxAnimation, 0x1a7d2, true);
                                    }
                                }
                            }
                        } else {
                            Asura_Network::DestroyMessage(pxProjectile);
                        }
                    }
                } else {
                    const Asura_Matrix_3x3 *xOri = GetOrientation();
                    float fAngle = Asura_Maths::ArcTangent(xOri->e13, xOri->e33);
                    Asura_Vector_3 xPosition = *GetPosition();
                    xPosition.y -= 1.0f;
                    unsigned int uTarget = m_pxBrain->m_uCurrentTargetGuid;
                    unsigned int uFlags = 128;
                    if (m_axWeaponData[0].m_bWillKnockdown)
                        uFlags |= 256;
                    SIMP_DAMAGETYPE eType = SIMP_DT_NORMAL;
                    if (m_bIsInMob)
                        eType = SIMP_DT_MOB;
                    unsigned int uVictim = m_pxBrain->m_uCurrentTargetGuid;
                    if (Simp_Damage_System::FanSingleTarget(uVictim, Guid, xPosition,
                                                            Axon_Project_Tactical_System::s_fMeleeRange,
                                                            Axon_Project_Tactical_System::s_fMeleeHeight, fAngle,
                                                            Axon_Project_Tactical_System::s_fMeleeAttackAngle,
                                                            GetMeleeDamage(), eType, uFlags, true, true, 0.0f))
                        PlayImpactSoundEvent(&uTarget, 1);
                }
            } else {
                Simp_ServerEntity_DestructibleObject *pxObject =
                    Simp_ServerEntity_DestructibleObject::FindEntity(uTargetGuid);
                if (pxObject && pxObject->GetMyAttractorPosition(Guid)) {
                    unsigned int uTarget = m_pxBrain->m_uCurrentTargetGuid;
                    unsigned int uAttacker = m_pxBrain->m_uOwnerGuid;
                    Simp_Damage_System::DealDamage(uAttacker, uTarget, Asura_Maths::ZeroVector3, GetMeleeDamage(),
                                                   SIMP_DT_MOB, 0, 0, Asura_Maths::ZeroVector3, 0);
                    PlayImpactSoundEvent(&uTarget, 1);
                }
            }
            return true;
        }
        return Simp_ServerEntity_Actor::HandleMessage(pxMessage);
    }
    case SIMP_MSGID_SET_PHYSICS_OBJECT_TYPE: {
        const unsigned int *puType = (const unsigned int *)pxMessage->GetData();
        if (puType) {
            SetPhysicsObjectType(*puType, false);
            if (*puType == 1) {
                m_pxBrain->m_pxTacticalSystem->m_bUseCharAvoid = true;
                m_pxBrain->m_bUseAnimMovement = true;
            }
        }
        return true;
    }
    case ASURA_MSG_ACTIVATE:
        SyncToPlayer();
        return Simp_ServerEntity_Actor::HandleMessage(pxMessage);
    case SIMP_MSGID_SET_WEAPON_TYPE: {
        const unsigned int *puWeaponType = (const unsigned int *)pxMessage->GetData();
        if (puWeaponType)
            m_eWeaponType = (WeaponType)*puWeaponType;
        return true;
    }
    case SIMP_MSGID_STAND_STILL:
        m_pxBrain->StandStill();
        return true;
    default:
        return Simp_ServerEntity_Actor::HandleMessage(pxMessage);
    }
}

// Projectile and its speed for the NPC's ranged weapon.
void Simp_ServerActor_NPC::GetProjectileTypeAndVelocity(SIMP_PROJECTILE &eType, float &fSpeed) const
{
    switch (m_uRangedWeapon) {
    case 0x00019140: eType = SIMP_PROJECTILE_MOB_GUN; fSpeed = 20.0f; return;    // "gun"
    case 0x70f84274: eType = SIMP_PROJECTILE_MOB_ROCKETLAUNCHER; fSpeed = 16.0f; return;
    case 0xc97840a1: eType = SIMP_PROJECTILE_MOB_ROCK; fSpeed = 10.0f; return;    // "throwingrock"
    case 0xa8b54753:    // "alien_laser"
    case 0xc817f0d6: eType = SIMP_PROJECTILE_ALIENBOLT; fSpeed = 20.0f; return;    // "raygun"
    case 0x17862b6d: eType = SIMP_PROJECTILE_FOOTBALL; fSpeed = 12.0f; return;    // "football"
    case 0x24d4ceea: eType = SIMP_PROJECTILE_LIGHTNING_BOLT; fSpeed = 20.0f; return;    // "lightning_bolt"
    case 0xc0d8483d: eType = SIMP_PROJECTILE_SHOTGUN; fSpeed = 20.0f; return;    // "cletus_shotgun"
    case 0x4e7683aa: eType = SIMP_PROJECTILE_STARFISH; fSpeed = 16.0f; return;    // "starfish"
    case 0x1faf6e11: eType = SIMP_PROJECTILE_LOGGERBULLET; fSpeed = 16.0f; return;    // "logger_gun"
    case 0x7e8efd8a: eType = SIMP_PROJECTILE_CROSSBOWBOLT; fSpeed = 16.0f; return;    // "crossbow"
    case 0xef746526: eType = SIMP_PROJECTILE_LAWYERBRIEF; fSpeed = 16.0f; return;    // "lawyerbriefcase"
    case 0x05de3a12:    // "glock"
    case 0x0033375f: eType = SIMP_PROJECTILE_GUNBULLET; fSpeed = 20.0f; return;    // "mp40"
    case 0xa076be63: eType = SIMP_PROJECTILE_MARTIALARTS_FIREBALL; fSpeed = 16.0f; return;    // "martialartsfireball"
    case 0xbec14dad: eType = SIMP_PROJECTILE_INK_SQUIRT; fSpeed = 16.0f; return;    // "ink_squirt"
    case 0xde15cb90: eType = SIMP_PROJECTILE_SUMO_FIREBALL; fSpeed = 16.0f; return;    // "sumo_fireball"
    case 0xbbef4d4f: eType = SIMP_PROJECTILE_SUMO_ICEBALL; fSpeed = 16.0f; return;    // "sumo_iceball"
    case 0x94db87fb: eType = SIMP_PROJECTILE_SUMO_RAINBOW; fSpeed = 16.0f; return;    // "sumo_rainbow"
    case 0x066f2705: eType = SIMP_PROJECTILE_QUILL; fSpeed = 20.0f; return;    // "quill"
    case 0x0686f75d: eType = SIMP_PROJECTILE_SKULL; fSpeed = 20.0f; return;    // "skull"
    case 0xea491add: eType = SIMP_PROJECTILE_SELMATTY_PROJECTILE; fSpeed = 20.0f; return;    // "selmatty_projectile"
    case 0x43fda4cd: eType = SIMP_PROJECTILE_BARREL; fSpeed = 20.0f; return;    // "che_ape_barrel_destructible_placeholder"
    default: eType = SIMP_PROJECTILE_MOB_GUN; fSpeed = 20.0f; return;
    }
}

// An NPC that can die stops pushing dynamic objects and drops its power orbs.
void Simp_ServerActor_NPC::MakeDeadByMessage(const Simp_Msg_Damage *pxMessage)
{
    Simp_ServerEntity_Actor::MakeDeadByMessage(pxMessage);
    if (m_bCanDie) {
        Asura_Physics_Object *pxPhysicsObject = m_pxDynamicObject;
        if (pxPhysicsObject) {
            pxPhysicsObject->SetIgnoreDynamicObjects(true);
            DropPowerOrb();
        }
    }
}

// Drops between the min and max number of power orbs (small ones for drop type 1). Each one is thrown up and out over
// the NPC's bounding box with a random spin.
void Simp_ServerActor_NPC::DropPowerOrb() const
{
    if (m_uPowerDropType && m_pxDynamicObject && m_pxDynamicObject->GetCollisionObject()) {
        unsigned int uNumDrops =
            Asura_Random::GetInt(m_uMinNumberOfPowerDrops, m_uMaxNumberOfPowerDrops);
        for (unsigned int i = 0; i < uNumDrops; i++) {
            Simp_ServerEntity_PickupObject *pxPickup = Simp_ServerEntity_PickupObject::Create();
            if (pxPickup) {
                Asura_Vector_3 xPosition = *GetPosition();
                SIMP_PICKUPS eType = SIMP_PU_POWER_LARGE;
                if (m_uPowerDropType == 1)
                    eType = SIMP_PU_POWER_SMALL;
                pxPickup->SetAlwaysUpdateClient(true);
                pxPickup->SetActive(true);
                pxPickup->SetType(eType);
                pxPickup->m_bAutoUse = true;
                pxPickup->TeleportTo(xPosition, *GetOrientation(), false);
                pxPickup->m_xSpawnPoint = xPosition;
                const Asura_Bounding_Box &xBox = m_pxDynamicObject->GetCollisionObject()->GetBoundingBox();
                Asura_Vector_3 xOffset(Asura_Random::GetFloat(xBox.MinX, xBox.MaxX), -0.8f,
                                       Asura_Random::GetFloat(xBox.MinZ, xBox.MaxZ));
                pxPickup->m_xEndPoint = xPosition + xOffset;
                pxPickup->m_fFlightHeight = Asura_Random::GetFloat(0.5f, 2.0f);
                pxPickup->m_fFlightLength = 1.0f;
                pxPickup->m_bFlight = true;
            }
        }
    }
}

bool Simp_ServerActor_NPC::IsCarringOutMobOrder() const
{
    if (m_pxBrain) {
        Axon_Behaviour *pxBehaviour = m_pxBrain->m_pxFirstBehaviour;
        if ((pxBehaviour ? pxBehaviour->m_uType : 0) == 1013)
            return true;
    }
    return false;
}

// Refuses if dazed, dead, destroyed or not a mob member. Also refuses if four mob members already have its target.
bool Simp_ServerActor_NPC::HandleMobOrder(unsigned int uTargetGuid)
{
    if (!m_bIsDazed && !IsDead() && !IsDestroyed() && m_bIsInMob) {
        Simp_ServerActor_NPC *pxTarget = FindEntity(uTargetGuid);
        if (pxTarget && pxTarget->m_uMobTargeterCount >= 4)
            return false;
        if (m_pxBrain->HandleMobOrder(uTargetGuid)) {
            m_uMobOrderTargetGuid = uTargetGuid;
            return true;
        }
    }
    return false;
}

void Simp_Message_NPC_ClientUpdate::FillIn_NPC(const Simp_ServerActor_NPC *pxNPC)
{
    FillIn_Actor(pxNPC);
    m_uFlinchSoundHash = pxNPC->m_uSoundEventPainHashID;
    m_uWeapon = pxNPC->m_uWeapon;
    m_uRangedWeapon = pxNPC->m_uRangedWeapon;
    m_uTool = pxNPC->m_uTool;
    m_bMobAttackRequested = pxNPC->m_bMobAttackRequested;
    m_bMobBuildRequested = pxNPC->m_bMobBuildRequested;
    m_bMobWaitRequested = pxNPC->m_bMobWaitRequested;
    m_bMobRangedAttackRequested = pxNPC->m_bMobRangedAttackRequested;
    m_bUseAimEuler = pxNPC->m_bUseAimEuler;
    m_bUseHeadAimEuler = pxNPC->m_bUseHeadAimEuler;
    m_xAimEuler = pxNPC->m_xAimEuler;
    m_bAimingRangedWeapon = pxNPC->m_bAimingRangedWeapon;
    m_fSecondsSpentInKnockdown = pxNPC->m_fSecondsSpentInKnockdown;
    m_uAnimToPlay = pxNPC->m_uAnimToPlay;
    m_bUseStrafeControl = pxNPC->m_bUseStrafeControl;
    if (m_bUseStrafeControl)
        m_fStrafeHeading = pxNPC->m_fStrafeHeading;
    m_bKeepWeaponAway = pxNPC->m_bKeepWeaponAway;
}

void Simp_Message_NPC_ClientUpdate::Extract_NPC(Simp_ClientActor_NPC *pxNPC, float fTime) const
{
    pxNPC->SetFlinchSoundEventHashID(m_uFlinchSoundHash);
    pxNPC->m_uWeapon = m_uWeapon;
    pxNPC->m_uRangedWeapon = m_uRangedWeapon;
    pxNPC->m_uTool = m_uTool;
    pxNPC->m_bMobAttackRequested = m_bMobAttackRequested;
    pxNPC->m_bMobBuildRequested = m_bMobBuildRequested;
    pxNPC->m_bMobWaitRequested = m_bMobWaitRequested;
    pxNPC->m_bMobRangedAttackRequested = m_bMobRangedAttackRequested;
    pxNPC->m_bUseAimEuler = m_bUseAimEuler;
    pxNPC->m_bUseHeadAimEuler = m_bUseHeadAimEuler;
    pxNPC->m_xAimEuler = m_xAimEuler;
    pxNPC->m_bAimingRangedWeapon = m_bAimingRangedWeapon;
    pxNPC->m_fSecondsSpentInKnockdown = m_fSecondsSpentInKnockdown;
    if (m_uAnimToPlay)
        pxNPC->m_uAnimToPlay = m_uAnimToPlay;
    pxNPC->m_bUseStrafeControl = m_bUseStrafeControl;
    if (m_bUseStrafeControl)
        pxNPC->m_fStrafeHeading = m_fStrafeHeading;
    pxNPC->m_bKeepWeaponAway = m_bKeepWeaponAway;
}

// Buddy NPC playing a character, looked up by the character's meta GUID.
Simp_ServerActor_NPC *Simp_ServerActor_NPC::FindBuddyForMetaGUID(unsigned int uMetaGuid)
{
    SIMP_CHARACTER_TYPE eCharType;
    switch (uMetaGuid) {
    case SIMP_GUID_HOMER: eCharType = SIMP_CHARACTER_TYPE_HOMER; break;
    case SIMP_GUID_BART: eCharType = SIMP_CHARACTER_TYPE_BART; break;
    case SIMP_GUID_LISA: eCharType = SIMP_CHARACTER_TYPE_LISA; break;
    case SIMP_GUID_MARGE: eCharType = SIMP_CHARACTER_TYPE_MARGE; break;
    default: return 0;
    }
    for (Asura_Hashed_List_It<Simp_ServerActor_NPC> xIt(&s_xBuddies); !xIt.Done(); xIt.Next()) {
        Simp_ServerActor_NPC *pxBuddy = xIt.GetCurrent();
        if (eCharType == pxBuddy->m_eCharacterType)
            return pxBuddy;
    }
    return 0;
}

// A mob member gives up its order target's attractor and its current behaviour, unless it's following the mob.
void Simp_ServerActor_NPC::RecallToMob()
{
    if (m_bIsInMob == true) {
        if (m_uMobOrderTargetGuid) {
            Simp_ServerEntity_DestructibleObject *pxObject =
                Simp_ServerEntity_DestructibleObject::FindEntity(m_uMobOrderTargetGuid);
            if (pxObject)
                pxObject->RemoveMobMember(Guid);
        }
        Axon_Project_Brain *pxBrain = m_pxBrain;
        Axon_Behaviour *pxBehaviour = pxBrain->m_pxFirstBehaviour;
        if ((pxBehaviour ? pxBehaviour->m_uType : 0) != 1022)
            pxBrain->GetFirstBehaviour()->m_bIsFinished = true;
    }
}

// Light damage during a dash or berserk attack doesn't interrupt it.
unsigned int Simp_ServerActor_NPC::ChooseDamageFlinchMove(const Simp_Msg_Damage *pxMessage)
{
    Axon_Project_Brain *pxBrain = m_pxBrain;
    if (pxBrain && (pxBrain->IsPerformingDashAttack() || pxBrain->IsPerformingBerserkAttack()) &&
        GetDamageLevel(pxMessage->m_fDamage) < 2)
        return 0xc6b8b83e;    // "Simp_Move_LightFlinch"
    return Simp_ServerEntity_Actor::ChooseDamageFlinchMove(pxMessage);
}

bool Simp_ServerActor_NPC::CanKnockBack(const Simp_Msg_Damage *pxMessage) const
{
    Axon_Project_Brain *pxBrain = m_pxBrain;
    if (pxBrain && (pxBrain->IsPerformingDashAttack() || pxBrain->IsPerformingBerserkAttack()) &&
        GetDamageLevel(pxMessage->m_fDamage) < 2)
        return false;
    return Simp_ServerEntity_PhysicalObject::CanKnockBack(pxMessage);
}

// Not while one of the knockdown, get-up or death moves runs.
bool Simp_ServerActor_NPC::CanSwitch() const
{
    Simp_Movement_System *pxMovementSystem = GetMovementSystem();
    if (!pxMovementSystem)
        return true;
    Simp_Move *pxMove = pxMovementSystem->m_pxCurrentMove;
    if (pxMove) {
        unsigned int uMoveHash = pxMove->m_uHash;
        if (pxMove->m_uHash == 0x415eed4a ||    // "Simp_NPC_Move_LadderExit"
            uMoveHash == 0xea7a582c ||    // "Simp_NPC_Move_LadderEnter"
            uMoveHash == 0xc7774864 ||    // "Simp_NPC_Move_LadderClimbUp"
            uMoveHash == 0xc6bf102b ||    // "Simp_NPC_Move_LadderClimbDown"
            uMoveHash == 0xe4fed4b8 ||    // "Simp_NPC_Move_Jump"
            uMoveHash == 0xeaf926ae ||    // "Simp_Move_KnockdownDazed"
            uMoveHash == 0xeb252a23 ||    // "Simp_Move_KnockdownGetUp"
            uMoveHash == 0x540f6026 ||    // "Simp_Move_DeathVolume"
            uMoveHash == 0xdf352b2f)    // "Simp_Move_HeavyFlinch"
            return false;
    }
    return true;
}

bool Simp_ServerActor_NPC::IsUsingMeleeWeapon()
{
    if (Simp_ClientEntity_Actor::IsPlayerCharacter(m_eCharacterType))
        return true;
    bool bResult = false;
    if (m_eWeaponType == WT_CLUB || m_eWeaponType == WT_PITCHFORK)
        bResult = true;
    return bResult;
}

bool Simp_ServerActor_NPC::IsUsingRangedWeapon()
{
    if (m_eCharacterType == 2)
        return true;
    bool bResult = false;
    if (m_eWeaponType == WT_GUN || m_eWeaponType == WT_ROCK)
        bResult = true;
    return bResult;
}
