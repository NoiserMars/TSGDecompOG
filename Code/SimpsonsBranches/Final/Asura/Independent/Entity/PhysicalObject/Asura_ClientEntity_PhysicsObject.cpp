// Client physics object: classification 7, updated by its server with physical-object client updates (message 91).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // for the destructor's delete
#include "Asura_ClientEntity_PhysicsObject.h"
#include "Asura_Message.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ClientEntity_PhysicsObject::Asura_ClientEntity_PhysicsObject()
{
    Classification = AsuraEntityClass_PhysicsObject;
}

bool Asura_ClientEntity_PhysicsObject::HandleMessage(const Asura_Message *pxMsg)
{
    if ((int)pxMsg->m_usMsgID == ASURA_MSG_CLIENTUPDATE) {
        float fTime = pxMsg->SentTime;
        ProcessClientUpdate((const Asura_Message_PhysicalObject_ClientUpdate *)pxMsg->m_pData, fTime, true);
        return true;
    }
    return false;
}

void Asura_ClientEntity_PhysicsObject::Update()
{
}
