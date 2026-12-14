// TSG client physics object: client physical object over the engine physics object, own 32-bucket hashed list. Server
// update = physical object's update + shape alpha + TSG physics flags. Destroyed -> breaks into fragments, and
// switches to its destroyed shape if the fragment type names one. While its second flag is set, LOS tests that ignore
// poly flag 0x80 pass through it.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Simp_ClientEntity_PhysicsObject.h"
#include "Simp_ServerEntity_PhysicsObject.h"   // Simp_MsgData_PhysicsObject_ClientUpdate
#include "Simp_SpecialFX.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Animation.h"
#include "Asura_Shape.h"
#include "Asura_Fragment_System.h"
#include "Asura_Timers.h"
#include "Asura_LOS.h"
#include "Asura_CodeFreeStatement.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The outline and darken colours from Simp_SpecialFX.h; every file that includes it gets its own copy.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

template <> inline Asura_Hashed_List<Simp_ClientEntity_PhysicsObject>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_PhysicsObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_PhysicsObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every client physics object, in 32 buckets, keyed by Guid.
Asura_Hashed_List<Simp_ClientEntity_PhysicsObject> Simp_ClientEntity_PhysicsObject::s_xList(5);

// Classifies the entity as a physics object and adds it to the list.
Simp_ClientEntity_PhysicsObject::Simp_ClientEntity_PhysicsObject()
{
    Classification = AsuraEntityClass_PhysicsObject;

    s_xList.AddToList(this);
}

// Removes the object from the list.
Simp_ClientEntity_PhysicsObject::~Simp_ClientEntity_PhysicsObject()
{
    s_xList.RemoveFromList(this);
}

// DOES_NOTHING: the dynamic-object set-up is compiled out of the release build. The placeholders stand in for its
// statements.
void Simp_ClientEntity_PhysicsObject::SetupDynamicObject(unsigned int)
{
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
}

// Creates a physics object from its creation message, places its shape and sets up its dynamics from the physical
// object flags.
void Simp_ClientEntity_PhysicsObject::Create(const Asura_Message *pxMsg)
{
    Simp_ClientEntity_PhysicsObject *pxObject = new Simp_ClientEntity_PhysicsObject;

    const Simp_MsgData_PhysicsObject_ClientUpdate *pxMsgData =
        (const Simp_MsgData_PhysicsObject_ClientUpdate *)pxMsg->m_pData;

    pxObject->HandleMessage(pxMsg);
    pxObject->InitialiseShapePositionAndOrientation();

    pxObject->SetupDynamicObject(pxMsgData->m_uPhysicalObjectFlags);
}

// Handles the server update itself. Anything else goes to the engine physics object, then the TSG physical object.
bool Simp_ClientEntity_PhysicsObject::HandleMessage(const Asura_Message *pxMsg)
{
    if ((int)pxMsg->m_usMsgID == ASURA_MSG_CLIENTUPDATE) {
        const Simp_MsgData_PhysicsObject_ClientUpdate *pxMsgData =
            (const Simp_MsgData_PhysicsObject_ClientUpdate *)pxMsg->m_pData;
        ProcessPhysicsUpdate(pxMsgData, pxMsg->SentTime);
        return true;
    }

    return Asura_ClientEntity_PhysicsObject::HandleMessage(pxMsg) || Simp_ClientEntity_PhysicalObject::HandleMessage(pxMsg);
}

// Server update: physical object state, shape alpha (also set on the anim), translucent-lines flag, second TSG
// flag. Translucent with lines disabled -> project flag 1024 on the anim.
void Simp_ClientEntity_PhysicsObject::ProcessPhysicsUpdate(const Simp_MsgData_PhysicsObject_ClientUpdate *pxMsgData,
                                                           float fServerTime)
{
    ProcessClientUpdate(pxMsgData, fServerTime, true);

    pxMsgData->Extract_PhysicalObject(this, fServerTime);

    m_xShapeInstance.m_fAlpha = pxMsgData->m_fAlpha;
    if (m_xShapeInstance.m_pxAnimation)
        m_xShapeInstance.m_pxAnimation->SetAlpha(pxMsgData->m_fAlpha, false);

    m_bDisableLinesIfTranslucent = pxMsgData->m_bDisableLinesIfTranslucent;
    m_bLOSTreatsAsActor = pxMsgData->m_bLOSTreatsAsActor;

    if (m_bDisableLinesIfTranslucent && m_xShapeInstance.m_pxAnimation)
        Simp_SpecialFX::SetAnimationProjectFlag(m_xShapeInstance.m_pxAnimation, 1024, true);
}

// Breaks into fragments and switches to the destroyed shape if the fragment type names one. Otherwise it's just
// marked destroyed.
void Simp_ClientEntity_PhysicsObject::MakeDead()
{
    Asura_ClientEntity_PhysicalObject::MakeDead();

    const Asura_Shape_Instance *pxShapeInstance = &m_xShapeInstance;
    const Asura_Shape *pxShape = pxShapeInstance->m_pxTheShape;
    if (pxShape) {
        Asura_Fragment_System::GenerateFragments(pxShapeInstance, 0, 0.01f);

        if (pxShape->m_uFragmentHashID) {
            unsigned int uShapeHash = Asura_Fragment_System::GetDestroyedShapeHash(pxShape->m_uFragmentHashID);
            if (uShapeHash) {
                SetShapeID(uShapeHash, Asura_Timers::GetLocalScaledTime());

                return;
            }
        }
    }

    SetAsDestroyed();
}

// While the second flag is set, a line-of-sight test that ignores poly flag 0x80 misses the object.
bool Simp_ClientEntity_PhysicsObject::LOSTest(const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput)
{
    if (m_bLOSTreatsAsActor && (pxInput->m_uPolyFlagsToIgnore & 0x80))
        return false;
    return Simp_ClientEntity_PhysicalObject::LOSTest(pxInput, pxOutput);
}
