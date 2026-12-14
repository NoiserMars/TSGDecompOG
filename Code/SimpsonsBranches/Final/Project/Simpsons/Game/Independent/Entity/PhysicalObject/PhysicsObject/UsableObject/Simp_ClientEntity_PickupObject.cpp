// Client half of a pickup (usable object of a pickup type). Small/large power-ups carry a bobbing particle effect
// at the pickup's pos; other pickups with an anim carry a bone-relative effect, held while the pickup is invisible.
// Food pickup anim depends on the user's side and height (Homer has his own set). Small power-up plays a sound
// when it goes.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Simp_ClientEntity_PickupObject.h"
#include "Simp_ServerEntity_PickupObject.h"   // Simp_MsgData_PickupObject_ClientUpdate
#include "Asura_Message.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Sound_Event_System.h"
#include "Asura_PFX_Effect.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_Maths.h"                 // ZeroVector3, IdentityMatrix3x3, IdentityQuat, RadiansToZeroCentredRange
#include "Asura_Euler_3_FromMatrix.h"
#include "Asura_Random.h"
#include "Asura_Timers.h"
#include "Simp_ClientEntity_Actor.h"
#include "MSL_math.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Simp_ClientEntity_PickupObject>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_PickupObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_PickupObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every client pickup, in four buckets.
Asura_Hashed_List<Simp_ClientEntity_PickupObject> Simp_ClientEntity_PickupObject::s_xList;

// New pickups are food with no effect, marked for their first visibility pass, and join the list.
Simp_ClientEntity_PickupObject::Simp_ClientEntity_PickupObject()
    : m_uPFXID(0), m_bFirstFrame(true), m_pxPFXAttach(0), m_fBobPhase(0.0f)
{
    Classification = SIMP_ENTITYCLASS_PICKUPOBJECT;
    m_eType = SIMP_PU_FOOD;

    s_xList.AddToList(this);
}

// Leaves the list and destroys a power-up's effect. A small power-up plays its sound.
Simp_ClientEntity_PickupObject::~Simp_ClientEntity_PickupObject()
{
    s_xList.RemoveFromList(this);

    if (m_uPFXID && (m_eType == SIMP_PU_POWER_SMALL || m_eType == SIMP_PU_POWER_LARGE))
    {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uPFXID);

        if (pxEffect)
        {
            pxEffect->m_eState = ASURA_PFX_EFFECT_DESTROYED;
        }
    }

    if (m_eType == SIMP_PU_POWER_SMALL)
    {
        const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Lookup::FindEvent_CalledByMacro(0xc54e85f6, false);    // "hud_power_small_pickup"
        if (pxEvent)
        {
            Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
        }
    }
}

// Takes the server update itself; any other message goes to the usable object.
bool Simp_ClientEntity_PickupObject::HandleMessage(const Asura_Message *pxMsg)
{
    if ((int)pxMsg->m_usMsgID == ASURA_MSG_CLIENTUPDATE) {
        // NOTE: the sent time is read into a local before the data pointer, as the build needs.
        float fServerTime = pxMsg->SentTime;
        ProcessPickupObjectUpdate((const Simp_MsgData_PickupObject_ClientUpdate *)pxMsg->m_pData, fServerTime);
        return true;
    }
    return Simp_ClientEntity_UsableObject::HandleMessage(pxMsg);
}

// Applies a server update: usable object state, type, use and bounce sounds, then the pickup's effect.
void Simp_ClientEntity_PickupObject::ProcessPickupObjectUpdate(const Simp_MsgData_PickupObject_ClientUpdate *pxMsgData,
                                                               float fServerTime)
{
    bool bWasVisible = m_ucInvisibleFlags == 0;

    ProcessUsableUpdate(pxMsgData, fServerTime);

    m_eType = pxMsgData->m_eType;

    const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(pxMsgData->m_uSoundUseHash);
    if (pxEvent)
    {
        Asura_Sound_Event_System::PlayEvent(pxEvent, 0, &pxMsgData->m_xSoundUsePosition, 1.0f);
    }

    pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(pxMsgData->m_uSoundBounceHash);
    if (pxEvent)
    {
        Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
    }

    // A power-up gets its effect at the pickup, with its bob phase started at random.
    if (!m_uPFXID && (m_eType == SIMP_PU_POWER_SMALL || m_eType == SIMP_PU_POWER_LARGE))
    {
        unsigned int uEffectHash = (m_eType == SIMP_PU_POWER_SMALL) ? 0xe6b9632c : 0xe6b948e5;    // "Gen_powerpickup_s_E", "Gen_powerpickup_l_E"
        m_uPFXID = Asura_PFX_Entity_Effect::Create(*GetCurrentPosition(), Asura_Maths::IdentityMatrix3x3, uEffectHash, 0, 15);
        m_fBobPhase = Asura_Random::GetFloat(0.0f, 1.0f);
    }
    // Other pickups with an animation carry a bone-relative effect.
    else if (!m_uPFXID && m_xShapeInstance.m_pxAnimation)
    {
        m_uPFXID = Asura_PFX_Entity_Effect::Create(Asura_Maths::ZeroVector3, Asura_Maths::IdentityMatrix3x3, 0x0a54bc49, 0,    // "Food_Glow1_E"
                                                   911);
        m_pxPFXAttach = new Asura_AnimationAttachment_BoneRelativePFX(m_uPFXID, true);
        m_pxPFXAttach->LinkAttachment_BoneRelative(m_xShapeInstance.m_pxAnimation, Asura_Maths::ZeroVector3,
                                                   Asura_Maths::IdentityQuat, 0, true);
    }

    // On a visibility change (and on the first pass) the attached effect is stopped or re-armed.
    if (bWasVisible == (m_ucInvisibleFlags != 0) || m_bFirstFrame)
    {
        if (m_ucInvisibleFlags)
        {
            Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uPFXID);
            if (pxEffect)
            {
                pxEffect->Stop(true);
            }

            if (m_pxPFXAttach)
            {
                m_pxPFXAttach->m_uStartOnFirstUpdate = false;
            }
        }
        else
        {
            if (m_pxPFXAttach)
            {
                m_pxPFXAttach->m_uStartOnFirstUpdate = true;
            }
        }

        SetFirstFrame(false);
    }

    // A power-up's effect follows the pickup, bobbing up and down once a second.
    if (m_eType == SIMP_PU_POWER_SMALL || m_eType == SIMP_PU_POWER_LARGE)
    {
        Asura_PFX_Entity_Effect *pxEffect = Asura_PFX_System::s_xHandler.GetEntityEffect(m_uPFXID);
        if (pxEffect)
        {
            Asura_Vector_3 xOffset(0.0f, 0.1f * sinf(2.0f * (3.1415927f * m_fBobPhase)), 0.0f);
            pxEffect->SetPosition(*GetCurrentPosition() + xOffset, true);

            m_fBobPhase += Asura_Timers::GetGameTimeSlice();
            if (m_fBobPhase > 1.0f)
            {
                m_fBobPhase -= 1.0f;
            }
        }
    }
}

// Food is picked up with an animation chosen from the user's side and height (Homer has his own set). Other pickups
// use none.
unsigned int Simp_ClientEntity_PickupObject::GetUseAnimID(const Simp_ClientEntity_Actor *pxUser) const
{
    if (m_eType == SIMP_PU_FOOD || m_eType == SIMP_PU_FOOD_GUMMI)
    {
        Asura_Vector_3 xDiff = *GetCurrentPosition() - *pxUser->GetCurrentPosition();
        float fAngle = 0.0f;
        if (xDiff.x != 0.0f || xDiff.z != 0.0f)
        {
            fAngle = atan2f(xDiff.x, xDiff.z);
            Asura_Euler_3 xUserOri;
            xUserOri.FromMatrix(*pxUser->GetCurrentOrientation());
            fAngle = Asura_Maths::RadiansToZeroCentredRange(fAngle - xUserOri.y);
        }

        bool bIsHomer = pxUser->m_eCharacterType == SIMP_CHARACTER_TYPE_HOMER;
        if (xDiff.y <= -0.5f)
        {
            if (fAngle > 0.0f)
            {
                return bIsHomer ? 142 : 72;
            }
            else
            {
                return bIsHomer ? 141 : 71;
            }
        }
        else
        {
            if (fAngle > 0.0f)
            {
                return bIsHomer ? 140 : 70;
            }
            else
            {
                return bIsHomer ? 139 : 69;
            }
        }
    }

    return 0;
}

// Creates a pickup from its creation message, marked for its first visibility pass.
void Simp_ClientEntity_PickupObject::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_PickupObject *pxPickup = new Simp_ClientEntity_PickupObject;
    pxPickup->SetFirstFrame(true);
    pxPickup->HandleMessage(pxMsg);
}
