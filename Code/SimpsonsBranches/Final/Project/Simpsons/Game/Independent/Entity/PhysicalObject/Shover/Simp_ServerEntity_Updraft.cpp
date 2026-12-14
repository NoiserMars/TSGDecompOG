// Updraft: static TSG physical object, never updates clients. Vertical column (height, radius) pushing up; speed
// falls off linearly with depth below the top. GetTotalInfluence sums every active updraft's push at a point.
// Activate/deactivate: event 0 / 1 on a state change, set the flag, and match the physical object's 0x40 flag and
// the never-update state.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_Updraft.h"
#include "Asura_Vector_2.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Message.h"
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the server lift's.
template <> inline Asura_Hashed_List<Simp_ServerEntity_Updraft>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Updraft> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Updraft>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every updraft, in four buckets.
Asura_Hashed_List<Simp_ServerEntity_Updraft> Simp_ServerEntity_Updraft::s_xList;

// Most-derived ctor builds the virtual bases (server entity w/ GUID, physical object w/o bounding-box index), then
// the TSG physical object. Starts active, joins the list, static physics object. Column: height 10, radius 2,
// speed 10. Never updates clients.
Simp_ServerEntity_Updraft::Simp_ServerEntity_Updraft(unsigned int uGUID)
    : Asura_Entity_Server(uGUID), Asura_ServerEntity_PhysicalObject(-1)
{
    m_bIsActive = true;

    Classification = SIMP_ENTITYCLASS_UPDRAFT;

    s_xList.AddToList(this);

    m_pxDynamicObject = Asura_Physics_Object::Create(ASURA_PHYSICS_OBJECT_STATIC);

    m_fHeight = 10.0f;
    m_fRadius = 2.0f;
    m_fSpeed = 10.0f;

    SetNeverUpdateClient();
}

// Removes the updraft from the list.
Simp_ServerEntity_Updraft::~Simp_ServerEntity_Updraft()
{
    s_xList.RemoveFromList(this);
}

// Saves chunk version (0), the TSG physical object's record, then the flag word and the three floats.
void Simp_ServerEntity_Updraft::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0u;

    Simp_ServerEntity_PhysicalObject::WriteToChunkStream(xStream);

    xStream << m_uUpdraftFlags;
    xStream << m_fHeight;
    xStream << m_fRadius;
    xStream << m_fSpeed;
}

// Reads the chunk version and the TSG physical object's record. Only version 0 has the updraft's own fields.
void Simp_ServerEntity_Updraft::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    unsigned int uVersion;
    uVersion = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);

    Simp_ServerEntity_PhysicalObject::InitialiseFromChunkBuffer(pcChunkBfr);

    if (uVersion == 0)
    {
        m_uUpdraftFlags = *(const unsigned int *)pcChunkBfr; pcChunkBfr += sizeof(unsigned int);
        m_fHeight = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fRadius = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
        m_fSpeed = *(const float *)pcChunkBfr; pcChunkBfr += sizeof(float);
    }
}

// Creates an updraft for the GUID and fills it from the level chunk. The simulation ignores its physics object.
void Simp_ServerEntity_Updraft::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_Updraft *pxUpdraft = new Simp_ServerEntity_Updraft(uGUID);
    if (pxUpdraft)
    {
        pxUpdraft->InitialiseFromChunkBuffer(pcChunkBfr);
        pxUpdraft->GetPhysicsObject()->SetIgnore(true);
    }
}

// One updraft's push at a sample point. None if the updraft is inactive, or the point is above the column's top,
// below its base or outside its radius. Otherwise the speed scaled by 1 - depth / height.
// NOTE: an out-of-line member that's only ever inlined into GetTotalInfluence. Defining it here puts the IsActive
// copy where the original has it.
float Simp_ServerEntity_Updraft::GetInfluence(const Asura_Vector_3 &xSample) const
{
    if (!IsActive())
        return 0.0f;

    if (xSample.y > GetPosition()->y)
        return 0.0f;

    if (xSample.y < GetPosition()->y - m_fHeight)
        return 0.0f;

    Asura_Vector_2 xOffset(GetPosition()->x, GetPosition()->z);
    xOffset.x -= xSample.x;
    xOffset.y -= xSample.z;
    if (xOffset.MagnitudeSquared() > m_fRadius * m_fRadius)
        return 0.0f;

    float fDepth = GetPosition()->y - xSample.y;
    fDepth /= m_fHeight;
    return m_fSpeed * (1.0f - fDepth);
}

// Sets the flag. Active clears the physical object's 0x40 flag and updates; inactive sets the flag and stops
// updating.
inline void Simp_ServerEntity_Updraft::SetIsActive(bool bIsActive)
{
    m_bIsActive = bIsActive;
    if (m_bIsActive)
    {
        SetPhysicalObjectFlags(GetPhysicalObjectFlags() & ~0x40);
        SetNeverUpdates(false);
    }
    else
    {
        SetPhysicalObjectFlags(GetPhysicalObjectFlags() | 0x40);
        SetNeverUpdates(true);
    }
}

// Sums the push of every updraft at the sample point.
float Simp_ServerEntity_Updraft::GetTotalInfluence(const Asura_Vector_3 &xSample)
{
    float fTotal = 0.0f;
    for (Asura_Hashed_List_It<Simp_ServerEntity_Updraft> xIt(&s_xList); !xIt.Done(); xIt.Next())
    {
        Simp_ServerEntity_Updraft *pxUpdraft = xIt.GetCurrent();
        if (pxUpdraft)
        {
            fTotal += pxUpdraft->GetInfluence(xSample);
        }
    }
    return fTotal;
}

// Updates the TSG physical object.
void Simp_ServerEntity_Updraft::Update()
{
    Simp_ServerEntity_PhysicalObject::Update();
}

// Activate fires event 0 if the updraft was inactive, deactivate fires event 1 if it was active; both then set the
// state. Everything else goes to the TSG physical object.
bool Simp_ServerEntity_Updraft::HandleMessage(const Asura_Message *pxMsg)
{
    switch (pxMsg->m_usMsgID)
    {
        case ASURA_MSG_ACTIVATE:
        {
            if (!m_bIsActive)
            {
                SendMessagesForEvent(0);
            }

            SetIsActive(true);

            return true;
        }

        case ASURA_MSG_DEACTIVATE:
        {
            if (m_bIsActive)
            {
                SendMessagesForEvent(1);
            }

            SetIsActive(false);

            return true;
        }
    }

    return Simp_ServerEntity_PhysicalObject::HandleMessage(pxMsg);
}
