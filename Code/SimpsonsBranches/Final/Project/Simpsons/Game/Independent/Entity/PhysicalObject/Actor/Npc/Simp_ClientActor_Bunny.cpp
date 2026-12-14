// Client half of the bunny actor, shared by the Chocolate Bunny enemy and the White Chocolate Rabbit (same model,
// different textures). Own hashed list, plus a second anim used while shattered.
// Shatter message: shatter anim on it, the Actor's current controller removed, puff effect half a unit below the
// bunny. While a shatter anim plays, Render drives it instead of the Actor's; when it finishes, switches to the
// shatter-idle loop. Deactivation aborts the current move and clears the shatter state.
// Punch request is its own flag (read by the bunny attack move). Code animation flags 1..8 play its attack anims
// (White Chocolate Rabbit skin or the other one).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"

// The file's memory-management static.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

#include "Simp_ClientActor_Bunny.h"
#include "Simp_NPC_Moves.h"
#include "Asura_Animation.h"
#include "Asura_AnimationBlend.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Animation_System.h"
#include "Asura_Hierarchy.h"
#include "Asura_PFX_Effect.h"
#include "Asura_Maths.h"
#include "Asura_Timers.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"
#include "Simp_Messages.h"

template <> inline Asura_Hashed_List<Simp_ClientActor_Bunny>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientActor_Bunny> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientActor_Bunny>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}
// The list keys on Guid.
template <> inline void Asura_Hashed_List<Simp_ClientActor_Bunny>::AddToList(Simp_ClientActor_Bunny *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_ClientActor_Bunny> *node = new Asura_Hashed_Node<Simp_ClientActor_Bunny>;
    node->m_pxObject = object;
    node->m_pxNext = m_ppxHeadOfList[index];
    node->m_bDeleted = false;
    m_ppxHeadOfList[index] = node;
}

template <> inline void Asura_Hashed_List<Simp_ClientActor_Bunny>::RemoveFromList(Simp_ClientActor_Bunny *object)
{
    unsigned int index = object->Guid & (m_uHashSize - 1);
    Asura_Hashed_Node<Simp_ClientActor_Bunny> *previous = 0;
    for (Asura_Hashed_Node<Simp_ClientActor_Bunny> *node = m_ppxHeadOfList[index]; node;
         previous = node, node = node->m_pxNext) {
        if (node->m_pxObject == object) {
            if (m_uNumIterationsInProgress) {
                node->m_bDeleted = true;
            } else {
                if (previous)
                    previous->m_pxNext = node->m_pxNext;
                else
                    m_ppxHeadOfList[index] = node->m_pxNext;
                delete node;
            }
            return;
        }
    }
}

// Every bunny, 4 buckets.
Asura_Hashed_List<Simp_ClientActor_Bunny> Simp_ClientActor_Bunny::s_xList(2);

// Sets up the bunny's flags and classification and adds it to its lists.
Simp_ClientActor_Bunny::Simp_ClientActor_Bunny()
    : m_uBunnyFlags(0), m_pxAnimForBunnyShatter(0), m_pxBunnyShatterAnimController(0), m_fBunnyShatterIdleTimer(0.0f)
{
    Classification = SIMP_ENTITYCLASS_BUNNY;

    m_uCurrentAnimTablePage = 0;

    m_bClientControlsShapeSkinAndAnim = true;

    s_xList.AddToList(this);
    ((Asura_Entity_Client *)this)->AddToUpdateableList();
}

// Deletes the shatter animation and removes the bunny from its lists.
Simp_ClientActor_Bunny::~Simp_ClientActor_Bunny()
{
    delete m_pxAnimForBunnyShatter;

    s_xList.RemoveFromList(this);
    ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
}

// Loaded animation with the given hash.
inline Asura_Hierarchy_Anim *Asura_Animation_Handler::GetAnimByHash(unsigned int uHash)
{
    return m_xAnimTree.GetDataByHash(uHash, true);
}

// Hash of the Actor's current animation controller.
static inline unsigned int BunnyControllerHash(const Simp_ClientEntity_Actor *pxActor) { return pxActor->m_uCurrentAnimControllerHash; }
// Deactivation aborts the current move and clears the shatter state. The shatter message plays the shatter animation.
bool Simp_ClientActor_Bunny::HandleMessage(const Asura_Message *pxMessage)
{
    switch (pxMessage->m_usMsgID) {
        case ASURA_MSG_DEACTIVATE:
        {
            if (m_pxMovementSystem)
                m_pxMovementSystem->AbortCurrentMove(true);

            m_bPlayingBunnyShatterAnim = false;
            m_bPlayingBunnyShatterIdleAnim = false;
            m_bPlayingBunnyReformAnim = false;

            return Simp_ClientEntity_Actor::HandleMessage(pxMessage);
        }

        case SIMP_MSGID_BUNNY_SHATTER:
        {
            m_bPlayingBunnyShatterAnim = true;
            PlayBunnyAnim(0x9c282a7e, 0, 0.2f, 16, 0.0f, true, -1.0f, -1.0f);    // "choc_bunny_high_shatter_start"
            // Removes the Actor's current controller and starts the puff effect below the bunny.
            if (m_uCurrentAnimControllerHash && m_xShapeInstance.m_pxAnimation)
                m_xShapeInstance.m_pxAnimation->DestroyController(BunnyControllerHash(this));
            Asura_Vector_3 xPosition = *GetCurrentPosition();
            xPosition.y -= 0.5f;
            Asura_PFX_Entity_Effect::Create(xPosition, Asura_Maths::IdentityMatrix3x3, 0x316eba1f, 0, 15);    // "Gen_Bunny_Explode_E"
            return true;
        }
    }

    return Simp_ClientEntity_Actor::HandleMessage(pxMessage);
}

// While a shatter animation plays, draws that instead of the Actor. A finished shatter switches to the shatter-idle loop.
void Simp_ClientActor_Bunny::Render()
{
    if (!IsPlayingBunnyAnim()) {
        Simp_ClientEntity_Actor::Render();
        return;
    }

    m_pxAnimForBunnyShatter->Update(*GetCurrentPosition(), *GetCurrentOrientation(), -1.0f, 0);
    m_fBunnyShatterIdleTimer += Asura_Timers::GetGameTimeSlice();

    if (!m_bPlayingBunnyShatterIdleAnim && m_pxBunnyShatterAnimController->IsFinished()) {
        if (m_bPlayingBunnyShatterAnim) {
            m_bPlayingBunnyShatterAnim = false;
            m_bPlayingBunnyShatterIdleAnim = true;
            PlayBunnyAnim(0xf480a638, 0x10000, 0.2f, 16, 0.0f, true, -1.0f, -1.0f);    // "choc_bunny_high_shatter_idle"
            m_fBunnyShatterIdleTimer = 0.0f;
        }
    }
}

// Plays one of the bunny's own animations on its shatter animation, tween-blended when tween times are given.
void Simp_ClientActor_Bunny::PlayBunnyAnim(unsigned int uAnimID, unsigned int uFlags, float fTweenTime,
                                           unsigned int uPriority, float fTweenOutTime, bool bAnimatedTween,
                                           float fStartTime, float fEndTime)
{
    if (!m_pxAnimForBunnyShatter) return;

    unsigned int uAnimHashID = uAnimID;

    if (uAnimHashID == 3507) return;

    if (!Asura_Animation_System::s_xHandler.GetAnimByHash(uAnimHashID)) return;

    Asura_AnimationBlend *pxBlend;
    if (fTweenTime == 0.0f && fTweenOutTime == 0.0f) {
        pxBlend = new Asura_AnimationBlend(1.0f, false);
    } else {
        if (bAnimatedTween)
            pxBlend = new Asura_AnimationBlend_AnimatedTween(fTweenTime, fTweenOutTime, false);
        else
            pxBlend = new Asura_AnimationBlend_Tween(fTweenTime, fTweenOutTime, false);
        uFlags |= 8;
    }

    Asura_AnimationController_Animation *pxAnim =
        m_pxAnimForBunnyShatter->CreateControllerAnimation(uAnimHashID, uFlags | 5, uPriority, uAnimHashID, pxBlend, 0);
    if (pxAnim) {
        if (fStartTime >= 0.0f)
            pxAnim->SetParametricStartTime(fStartTime);

        if (fEndTime >= 0.0f)
            pxAnim->SetParametricEndTime(fEndTime);

        pxAnim->ChangeState(Asura_AnimationController_Animation::PLAYING);
    }

    m_pxBunnyShatterAnimController = pxAnim;
}

// Creates a bunny from its update message: its shatter animation (by skin) and its movement system, with the bunny
// attack as the initial move.
void Simp_ClientActor_Bunny::Create(const Asura_Message *pxMsg)
{
    Simp_ClientActor_Bunny *pxBunny = new Simp_ClientActor_Bunny;
    pxBunny->InitialiseFromUpdateMsg(pxMsg);
    if (pxBunny->m_eCharacterType == SIMP_CHARACTER_TYPE_WHITE_RABBIT)
        pxBunny->m_pxAnimForBunnyShatter = new Asura_Animation(0x7aaeb084);    // "Choc_Bunny_White_Shatter"
    else
        pxBunny->m_pxAnimForBunnyShatter = new Asura_Animation(0x5cdc335b);    // "choc_bunny_high_shatter"
    pxBunny->m_pxAnimForBunnyShatter->ParentEntityGuid = pxBunny->Guid;
    pxBunny->m_pxMovementSystem = new Simp_Movement_System(pxBunny);
    pxBunny->m_pxMovementSystem->AddInitialMove(new Simp_NPC_Move_BunnyAttack(pxBunny->m_pxMovementSystem));
}

// Plays the attack animations for the code animation flags while no move is running.
void Simp_ClientActor_Bunny::UpdateCodeAnimFlagEvents()
{
    if (m_bIsDazed || !m_pxMovementSystem) return;


    if (((m_uCodeAnimFlags & 4) || (m_uCodeAnimFlags & 8)) && !m_pxMovementSystem->m_pxCurrentMove) {
        if (m_eCharacterType == SIMP_CHARACTER_TYPE_WHITE_RABBIT) {
            PlayAnim(0x529e5074, 0x410000, 0.2f, true, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);    // "choc_bunny_white_hop"
        } else {
            PlayAnim(0xcab4d6cb, 0x410000, 0.2f, true, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);    // "choc_bunny_high_hop"
        }
    } else if (((m_uCodeAnimFlags & 1) && !m_pxMovementSystem->m_pxCurrentMove) ||
               ((m_uCodeAnimFlags & 2) && !m_pxMovementSystem->m_pxCurrentMove)) {
        if (m_eCharacterType == SIMP_CHARACTER_TYPE_WHITE_RABBIT) {
            PlayAnim(0x012c0909, 0x410000, 0.2f, true, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);    // "choc_bunny_white_idle"
        } else {
            PlayAnim(0x8be64d92, 0x410000, 0.2f, true, 16, false, true, -1.0f, true, -1.0f, -1.0f, -1.0f, false);    // "choc_bunny_high_idle"
        }
    }
}
