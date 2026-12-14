// Respawn point: engine start point with its own list; chunk record is one (version) word. Blocked if an
// actor-sized box there overlaps a dynamic object, or a 50-unit LOS test straight down from just below the point
// hits a live physics object.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_Respawn.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Dynamic_Extents.h"
#include "Asura_Collision_Object.h"
#include "Asura_OBB.h"
#include "Asura_Physics_System.h"
#include "Asura_LOS.h"
#include "Simp_ServerEntity_PhysicsObject.h"   // Simp_ServerEntity_PhysicsObject::FindEntity
#include "Simp_Entity_Classification.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// List ctor/dtor, same as the TSG start point's.
template <> inline Asura_Hashed_List<Simp_ServerEntity_Respawn>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerEntity_Respawn> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerEntity_Respawn>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// Every respawn point, in 32 buckets.
Asura_Hashed_List<Simp_ServerEntity_Respawn> Simp_ServerEntity_Respawn::s_xList(5);

// Sets the classification and adds the point to the list.
inline Simp_ServerEntity_Respawn::Simp_ServerEntity_Respawn(unsigned int uGUID) : Asura_ServerEntity_StartPoint(uGUID)
{
    Classification = SIMP_ENTITYCLASS_RESPAWN;
    s_xList.AddToList(this);
}

// Removes the point from the list.
Simp_ServerEntity_Respawn::~Simp_ServerEntity_Respawn()
{
    s_xList.RemoveFromList(this);
}

// Creates a respawn point for the GUID and fills it from the level chunk.
void Simp_ServerEntity_Respawn::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_Respawn *pxRespawn = new Simp_ServerEntity_Respawn(uGUID);
    if (pxRespawn)
    {
        pxRespawn->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Skips the version word, then reads the start point's record.
void Simp_ServerEntity_Respawn::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    pcChunkBfr += sizeof(unsigned int);

    Asura_ServerEntity_StartPoint::InitialiseFromChunkBuffer(pcChunkBfr);
}

// Saves the version word (0), then the start point's record.
void Simp_ServerEntity_Respawn::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0u;

    Asura_ServerEntity_StartPoint::WriteToChunkStream(xStream);
}

bool Simp_ServerEntity_Respawn::IsFilledFromChunkBuffer() const
{
    return false;
}

void Simp_ServerEntity_Respawn::FillInChunkBuffer(char *&)
{
}

int Simp_ServerEntity_Respawn::GetChunkBufferSize()
{
    return 0;
}

// Collision box 3 at the point vs the dynamic objects. Then LOS from 0.1 below the point, 50 units straight down;
// hitting a live physics object blocks the point.
bool Simp_ServerEntity_Respawn::IsRespawnPointBlocked()
{
    const Asura_Collision_Object *pxCollisionObject = Asura_Dynamic_Extents::GetCollisionObject(3, 0, 999);
    Asura_OBB xOBB(pxCollisionObject->GetBoundingBox(), Asura_AVector3(m_xPosition));
    if (Asura_Physics_System::DoesOBBIntersectDynamicObjects(xOBB, -1))
    {
        return true;
    }

    Asura_LOS_InputData xInput;
    Asura_Vector_3 xStart(m_xPosition);
    xStart.y -= 0.1f;
    Asura_Vector_3 xDirection(0.0f, -1.0f, 0.0f);
    xInput.Initialise(xStart, xDirection, 999, 50.0f);
    const Asura_LOS_OutputData *pxOutput = Asura_LOS::TestAgainstEntities(&xInput);
    if (pxOutput->m_uHitEntity)
    {
        if (Simp_ServerEntity_PhysicsObject::FindEntity(pxOutput->m_uHitEntity))
        {
            return true;
        }
    }
    return false;
}
