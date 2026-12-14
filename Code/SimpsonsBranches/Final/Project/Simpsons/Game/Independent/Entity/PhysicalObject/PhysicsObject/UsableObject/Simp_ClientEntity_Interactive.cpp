// Client half of an interactive usable object. Holds the five player anim hashes (one per playable character) and
// the use origin (pos + orientation from the server's heading) for the use move. Plays the update's use and done
// sound events at its pos.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_Interactive.h"
#include "Simp_ServerEntity_Interactive.h"
#include "Asura_StreamValueViews.h"   // Asura_Euler_3 and its ToMatrix
#include "Asura_Message.h"
#include "Asura_Sound_Event_Storage.h"
#include "Asura_Sound_Event_System.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Simp_ClientEntity_Interactive>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_Interactive> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_Interactive>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every client interactive object.
Asura_Hashed_List<Simp_ClientEntity_Interactive> Simp_ClientEntity_Interactive::s_xList;

// Sets the classification, clears the animation hashes and the use origin, and adds the object to the list.
Simp_ClientEntity_Interactive::Simp_ClientEntity_Interactive()
{
    Classification = SIMP_ENTITYCLASS_INTERACTIVE;

    for (int i = 0; i < 5; ++i)
        m_auPlayerAnimHashes[i] = 0;

    m_xOriginPos.Zero();
    m_xOriginOri.Identity();

    s_xList.AddToList(this);
}

// Removes the object from the list.
Simp_ClientEntity_Interactive::~Simp_ClientEntity_Interactive()
{
    s_xList.RemoveFromList(this);
}

// Takes the server update itself; any other message goes to the usable object.
bool Simp_ClientEntity_Interactive::HandleMessage(const Asura_Message *pxMsg)
{
    if ((int)pxMsg->m_usMsgID == ASURA_MSG_CLIENTUPDATE) {
        // NOTE: the sent time is read into a local before the data pointer, as the build needs.
        float fServerTime = pxMsg->SentTime;
        ProcessInteractiveUpdate((const Simp_MsgData_Interactive_ClientUpdate *)pxMsg->m_pData, fServerTime);
        return true;
    }
    return Simp_ClientEntity_UsableObject::HandleMessage(pxMsg);
}

// Applies a server update: usable object state, animation hashes, use origin, then the use and done sound events at
// the object's position.
void Simp_ClientEntity_Interactive::ProcessInteractiveUpdate(const Simp_MsgData_Interactive_ClientUpdate *pxMsgData,
                                                             float fServerTime)
{
    ProcessUsableUpdate(pxMsgData, fServerTime);

    for (int i = 0; i < 5; ++i)
        m_auPlayerAnimHashes[i] = pxMsgData->m_auPlayerAnimHashes[i];

    m_xOriginPos = Asura_Vector_3(pxMsgData->m_xOriginPos);
    Asura_Euler_3 xOriEuler(0.0f, pxMsgData->m_fOriginHeading, 0.0f);
    xOriEuler.ToMatrix(m_xOriginOri);

    const Asura_Sound_Event *pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(pxMsgData->m_uSoundUseHash);
    if (pxEvent)
    {
        Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
    }

    pxEvent = Asura_Sound_Event_Storage::s_xHandler.FindEvent(pxMsgData->m_uSoundDoneHash);
    if (pxEvent)
    {
        Asura_Sound_Event_System::PlayEvent(pxEvent, 0, GetCurrentPosition(), 1.0f);
    }
}

// Animation hash for a playable character (classifications 0x8009..0x800d), else 0.
unsigned int Simp_ClientEntity_Interactive::GetInteractAnimHash(const Simp_ClientEntity_Actor *pxActor) const
{
    unsigned short usClassification = pxActor->Classification;
    if (usClassification >= SIMP_ENTITYCLASS_BART && usClassification <= SIMP_ENTITYCLASS_MARGE)
    {
        return m_auPlayerAnimHashes[usClassification - SIMP_ENTITYCLASS_BART];
    }

    return 0;
}

// Updates as an engine physics object.
void Simp_ClientEntity_Interactive::Update()
{
    Asura_ClientEntity_PhysicsObject::Update();
}

// Creates an interactive object from its creation message.
void Simp_ClientEntity_Interactive::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientEntity_Interactive)
        ->HandleMessage(pxMsg);
}
