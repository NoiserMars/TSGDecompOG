// TSG part of the physical object's client update: the engine's physical-object data plus the resistance.
#include "Asura_MemoryManagement_System.h"
#include "Asura_PhysicalObject_Message.h"
#include "Axon_PickupViews.h"            // Simp_ServerEntity_PhysicalObject
#include "Simp_ClientEntity_ActorViews.h" // Simp_ClientEntity_PhysicalObject

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Fills the update from a server physical object.
void Simp_Message_PhysicalObject_ClientUpdate::FillIn_PhysicalObject(const Simp_ServerEntity_PhysicalObject *pxPhysicalObject)
{
    FillPhysical(pxPhysicalObject);
    m_uResistance = pxPhysicalObject->m_uResistance;
}

// Copies the resistance to a client physical object. Server time isn't used.
void Simp_Message_PhysicalObject_ClientUpdate::Extract_PhysicalObject(Simp_ClientEntity_PhysicalObject *pxPhysicalObject,
                                                                      float) const
{
    pxPhysicalObject->m_uResistance = m_uResistance;
}
