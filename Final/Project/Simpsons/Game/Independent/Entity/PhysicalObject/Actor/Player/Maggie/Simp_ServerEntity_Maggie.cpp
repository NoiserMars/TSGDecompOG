// Server Maggie. Created by Marge's update (guid 2004) when Marge needs her. Only sets classification, skin,
// bounding box and list entry; ignores damage, stays out of the chunk save, reports the physical object's position as
// its VT position.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_Maggie.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Maggie list: specialised ctor/dtor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerEntity_Maggie>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Maggie> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Maggie>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Simp_ServerEntity_Maggie> Simp_ServerEntity_Maggie::s_xList;

// Virtual bases get the guid and bounding-box index -1, the player base the invalid guid (999). Then the
// classification, the skin with no animation, Maggie's bounding-box type and the list entry.
Simp_ServerEntity_Maggie::Simp_ServerEntity_Maggie(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Simp_ServerEntity_Player(999)
{
    Classification = SIMP_ENTITYCLASS_MAGGIE;
    SetSkinAndAnimID(0x7bd141d9, 0);   // "maggie_FP"
    SetBBType(SIMP_BB_TYPE_MAGGIE);
    s_xList.AddToList(this);
}

Simp_ServerEntity_Maggie::~Simp_ServerEntity_Maggie()
{
    s_xList.RemoveFromList(this);
}

void Simp_ServerEntity_Maggie::Update()
{
    Simp_ServerEntity_Player::Update();
}

void Simp_ServerEntity_Maggie::MakeClientUpdateMessage()
{
    Simp_ServerEntity_Player::MakeClientUpdateMessage();
}

bool Simp_ServerEntity_Maggie::HandleMessage(const Asura_Message *pxMsg)
{
    return pxMsg ? Simp_ServerEntity_Player::HandleMessage(pxMsg) : false;
}

// Maggie takes no damage.
void Simp_ServerEntity_Maggie::TakeDamageByMessage(const Simp_Msg_Damage *pxMsg)
{
}

// A copy of the physical object's position.
Asura_Vector_3 Simp_ServerEntity_Maggie::GetVTPosition() const
{
    return *GetPosition();
}
