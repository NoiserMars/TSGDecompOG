// Physics vehicle list, 4 buckets. This file defines the list's ctor and dtor before use, as Asura_Attractor_System.cpp
// does for its list.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Physics_Vehicle.h"
#include "Asura_Platform_MemoryManagement.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_Physics_Vehicle>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_Physics_Vehicle> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_Physics_Vehicle>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_Physics_Vehicle> Asura_Physics_Vehicle::s_xVehicleList;
