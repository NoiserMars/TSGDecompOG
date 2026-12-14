// Client half of a usable object. A client physics object kept in its own hashed list. The server update is the
// physics object's update plus the auto-use flag.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ClientEntity_UsableObject.h"
#include "Simp_ServerEntity_UsableObject.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Simp_ClientEntity_UsableObject>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ClientEntity_UsableObject> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ClientEntity_UsableObject>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every client usable object.
Asura_Hashed_List<Simp_ClientEntity_UsableObject> Simp_ClientEntity_UsableObject::s_xList;

// Sets the classification, clears the usable flags and adds the object to the list.
Simp_ClientEntity_UsableObject::Simp_ClientEntity_UsableObject()
{
    Classification = SIMP_ENTITYCLASS_USABLEOBJECT;
    m_uUsableFlags = 0;
    s_xList.AddToList(this);
}

// Removes the object from the list.
Simp_ClientEntity_UsableObject::~Simp_ClientEntity_UsableObject()
{
    s_xList.RemoveFromList(this);
}

// Handles the server update itself; anything else goes to the physics object.
bool Simp_ClientEntity_UsableObject::HandleMessage(const Asura_Message *pxMsg)
{
    if ((int)pxMsg->m_usMsgID == ASURA_MSG_CLIENTUPDATE) {
        const Simp_MsgData_UsableObject_ClientUpdate *pxMsgData =
            (const Simp_MsgData_UsableObject_ClientUpdate *)pxMsg->m_pData;
        ProcessUsableUpdate(pxMsgData, pxMsg->SentTime);
        return true;
    }
    return Simp_ClientEntity_PhysicsObject::HandleMessage(pxMsg);
}

// Applies a server update: physics object state, then the auto-use flag.
void Simp_ClientEntity_UsableObject::ProcessUsableUpdate(const Simp_MsgData_UsableObject_ClientUpdate *pxMsgData,
                                                         float fServerTime)
{
    ProcessPhysicsUpdate(pxMsgData, fServerTime);
    m_bAutoUse = pxMsgData->m_bAutoUse;
}

// Creates a usable object from its creation message.
void Simp_ClientEntity_UsableObject::Create(const Asura_Message *pxMsg)
{
    (new Simp_ClientEntity_UsableObject)
        ->HandleMessage(pxMsg);
}
