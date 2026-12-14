// Physics broadphase. Static and externally controlled bodies are kept in two spatial hashes. Queries collect the
// bodies whose bounding boxes overlap a box; an OBB can be tested against every hashed body.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Physics_Broadphase.h"
#include "Asura_Physics_SpatialHash.h"
#include "Asura_Physics_RigidBody.h"
#include "Asura_Physics_Pairing.h"
#include "Asura_Physics.h"
#include "Asura_Bounding_Box.h"
#include "Asura_OBB.h"
#include "Asura_Maths.h"
#include "Asura_RoundToInt.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static Asura_Physics_SpatialHash g_xDynamicObjects_SpatialHash;
static Asura_Physics_SpatialHash g_xStaticObjects_SpatialHash;

void Asura_Physics_Broadphase_System::Reset()
{
    ResetDynamicBroadphase();
    ResetStaticBroadphase();
}

void Asura_Physics_Broadphase_System::ResetStaticBroadphase()
{
    g_xStaticObjects_SpatialHash.Reset();
}

void Asura_Physics_Broadphase_System::ResetDynamicBroadphase()
{
    g_xDynamicObjects_SpatialHash.Reset();
}

void Asura_Physics_Broadphase_System::AddObjectToStaticBroadphase(Asura_Physics_RigidBodyInstance *pxInstance,
                                                                  const bool bMakePairings,
                                                                  const bool bRememberObject)
{
    g_xStaticObjects_SpatialHash.AddObject(pxInstance, pxInstance->GetBroadphaseAABB(), bMakePairings,
                                           bRememberObject);
}

void Asura_Physics_Broadphase_System::AddObjectToDynamicBroadphase(Asura_Physics_RigidBodyInstance *pxInstance,
                                                                   const bool bMakePairings,
                                                                   const bool bRememberObject)
{
    g_xDynamicObjects_SpatialHash.AddObject(pxInstance, pxInstance->GetBroadphaseAABB(), bMakePairings,
                                            bRememberObject);
}

bool Asura_Physics_Broadphase_System::DoesOBBIntersectStaticObjects(const Asura_OBB &xOBB, int iHandleOfObjectToIgnore)
{
    Asura_Physics_System::UpdateBroadphaseIfStaticObjectsHaveChanged();
    return g_xStaticObjects_SpatialHash.DoesOBBIntersectAnyObjects(xOBB, iHandleOfObjectToIgnore);
}

bool Asura_Physics_Broadphase_System::DoesOBBIntersectDynamicObjects(const Asura_OBB &xOBB, int iHandleOfObjectToIgnore)
{
    return g_xDynamicObjects_SpatialHash.DoesOBBIntersectAnyObjects(xOBB, iHandleOfObjectToIgnore);
}

Asura_Physics_Broadphase_Query::Asura_Physics_Broadphase_Query()
{
    m_pxFirstEntry = 0;
}

Asura_Physics_Broadphase_Query::~Asura_Physics_Broadphase_Query()
{
    Reset();
}

#pragma opt_common_subs off
void Asura_Physics_Broadphase_Query::MakeQuery(const Asura_Bounding_Box &xBroadphaseAABB, bool bTestAgainstStatics,
                                               bool bTestAgainstExternalControl, bool bTestAgainstActors,
                                               bool bTestAgainstDynamics)
{
    Reset();

    if (bTestAgainstExternalControl)
        g_xDynamicObjects_SpatialHash.BroadphaseQuery(xBroadphaseAABB, this, true);

    if (bTestAgainstStatics) {
        Asura_Physics_System::UpdateBroadphaseIfStaticObjectsHaveChanged();
        g_xStaticObjects_SpatialHash.BroadphaseQuery(xBroadphaseAABB, this, false);
    }

    if (bTestAgainstDynamics) {
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetDynamicList();
             pxInstance; pxInstance = pxInstance->GetNextInstance()) {
            if (!pxInstance->IsActor() && !pxInstance->IsIgnore() &&
                pxInstance->GetBroadphaseAABB().Intersects(xBroadphaseAABB))
                AddEntry(pxInstance);
        }
    }

    if (bTestAgainstActors) {
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetDynamicList();
             pxInstance; pxInstance = pxInstance->GetNextInstance()) {
            if (pxInstance->IsActor() && !pxInstance->IsIgnore() &&
                pxInstance->GetBroadphaseAABB().Intersects(xBroadphaseAABB))
                AddEntry(pxInstance);
        }
    }
}

void Asura_Physics_Broadphase_Query::MakeQuery_StandardActorMovement(const Asura_Bounding_Box &xBroadphaseAABB,
                                                                     bool bTestAgainstExternalControl,
                                                                     bool bTestAgainstActors,
                                                                     bool bTestAgainstDynamics)
{
    Reset();

    if (bTestAgainstExternalControl)
        g_xDynamicObjects_SpatialHash.BroadphaseQuery(xBroadphaseAABB, this, true);

    Asura_Physics_System::UpdateBroadphaseIfStaticObjectsHaveChanged();
    g_xStaticObjects_SpatialHash.BroadphaseQuery(xBroadphaseAABB, this, false);

    if (bTestAgainstActors || bTestAgainstDynamics) {
        for (Asura_Physics_RigidBodyInstance *pxInstance = Asura_Physics_RigidBodyInstance::GetDynamicList();
             pxInstance; pxInstance = pxInstance->GetNextInstance()) {
            if (pxInstance->IsIgnore() || pxInstance->GetIgnoreDynamicObjects())
                continue;
            if (pxInstance->IsActor()) {
                if (!bTestAgainstActors)
                    continue;
            } else if (!bTestAgainstDynamics || !pxInstance->GetActorsDontPushMe()) {
                continue;
            }
            if (pxInstance->GetBroadphaseAABB().Intersects(xBroadphaseAABB))
                AddEntry(pxInstance);
        }
    }
}

#pragma opt_common_subs reset

// A new entry at the head of a list.
inline Asura_Physics_Broadphase_Entry *Asura_Physics_Broadphase_Entry::Create(Asura_Physics_RigidBodyInstance *pxInstance,
                                                                              Asura_Physics_Broadphase_Entry *pxNextEntry)
{
    Asura_Physics_Broadphase_Entry *pxEntry = new Asura_Physics_Broadphase_Entry;
    pxEntry->m_pxInstance = pxInstance;
    pxEntry->m_pxNextEntry = pxNextEntry;
    return pxEntry;
}

inline void Asura_Physics_Broadphase_Entry::Destroy(const Asura_Physics_Broadphase_Entry *pxEntry)
{
    delete pxEntry;
}

// Frees every entry of the query.
inline void Asura_Physics_Broadphase_Query::Reset()
{
    const Asura_Physics_Broadphase_Entry *pxEntry = m_pxFirstEntry;
    while (pxEntry) {
        const Asura_Physics_Broadphase_Entry *pxNext = pxEntry->GetNextEntry();
        Asura_Physics_Broadphase_Entry::Destroy(pxEntry);
        pxEntry = pxNext;
    }
    m_pxFirstEntry = 0;
}

// Adds a body to the query unless it is already in it.
inline void Asura_Physics_Broadphase_Query::AddEntry(Asura_Physics_RigidBodyInstance *pxInstance)
{
    for (const Asura_Physics_Broadphase_Entry *pxEntry = m_pxFirstEntry; pxEntry; pxEntry = pxEntry->GetNextEntry()) {
        if (pxEntry->GetInstance() == pxInstance)
            return;
    }
    m_pxFirstEntry = Asura_Physics_Broadphase_Entry::Create(pxInstance, m_pxFirstEntry);
}

inline void Asura_Physics_SpatialHash::ResetBetweenLevels()
{
    m_fLargestObjectExtent = 0.0f;
    for (unsigned int u = 0; u < uHASH_ENTRIES; u++)
        m_apxFirstNodes[u] = 0;
    m_pucFreeMem = m_pucBuffer;
    if (m_fLargestObjectExtent)
        m_fBestGuessSpatialHashScale = 1.0f / m_fLargestObjectExtent;
    else
        m_fBestGuessSpatialHashScale = 0.25f;
}

inline void Asura_Physics_SpatialHash::Reset()
{
    ResetBetweenLevels();
    m_fLargestObjectExtent = 0.0f;
}

inline void Asura_Physics_SpatialHash::AddObjectWithHash(const unsigned int uHash,
                                                  Asura_Physics_RigidBodyInstance *pxInstance,
                                                  const bool bMakePairings, const bool bAddObjectToHash)
{
    const unsigned int uIndex = uHash % uHASH_ENTRIES;

    if (!m_apxFirstNodes[uIndex]) {
        if (bAddObjectToHash) {
            Asura_Physics_SpatialHash_Entry *pxNewEntry = (Asura_Physics_SpatialHash_Entry *)m_pucFreeMem;
            m_pucFreeMem += sizeof(Asura_Physics_SpatialHash_Entry);
            if (m_pucFreeMem < m_pucBuffer + uBUFFER_SIZE) {
                pxNewEntry->m_uHash = uHash;
                pxNewEntry->m_pxInstance = pxInstance;
                pxNewEntry->m_pxNextEntry = 0;
                m_apxFirstNodes[uIndex] = pxNewEntry;
            }
        }
    } else {
        Asura_Physics_SpatialHash_Entry *pxEntry = m_apxFirstNodes[uIndex];
        if (bMakePairings) {
            while (pxEntry) {
                if (pxEntry->m_uHash == uHash) {
                    Asura_Physics_RigidBodyInstance *pxOther = pxEntry->m_pxInstance;
                    if (pxOther == pxInstance)
                        return;
                    if (pxInstance->GetHandle() < pxOther->GetHandle())
                        Asura_Physics_Pairing::GetOrCreatePairing(pxInstance, pxOther, true);
                    else
                        Asura_Physics_Pairing::GetOrCreatePairing(pxOther, pxInstance, true);
                }
                pxEntry = pxEntry->m_pxNextEntry;
            }
        } else {
            while (pxEntry) {
                if (pxEntry->m_uHash == uHash && pxEntry->m_pxInstance == pxInstance)
                    return;
                pxEntry = pxEntry->m_pxNextEntry;
            }
        }

        if (bAddObjectToHash) {
            Asura_Physics_SpatialHash_Entry *pxNewEntry = (Asura_Physics_SpatialHash_Entry *)m_pucFreeMem;
            m_pucFreeMem += sizeof(Asura_Physics_SpatialHash_Entry);
            if (m_pucFreeMem < m_pucBuffer + uBUFFER_SIZE) {
                pxNewEntry->m_uHash = uHash;
                pxNewEntry->m_pxInstance = pxInstance;
                pxNewEntry->m_pxNextEntry = m_apxFirstNodes[uIndex];
                m_apxFirstNodes[uIndex] = pxNewEntry;
            }
        }
    }
}

inline void Asura_Physics_SpatialHash::AddObject(Asura_Physics_RigidBodyInstance *pxInstance,
                                          const Asura_Bounding_Box &xBoundingBox, const bool bMakePairings,
                                          const bool bAddObjectToHash)
{
    const float fSizeX = xBoundingBox.MaxX - xBoundingBox.MinX;
    m_fLargestObjectExtent = Asura_Maths::Max(fSizeX, m_fLargestObjectExtent);
    const float fSizeY = xBoundingBox.MaxY - xBoundingBox.MinY;
    m_fLargestObjectExtent = Asura_Maths::Max(fSizeY, m_fLargestObjectExtent);
    const float fSizeZ = xBoundingBox.MaxZ - xBoundingBox.MinZ;
    m_fLargestObjectExtent = Asura_Maths::Max(fSizeZ, m_fLargestObjectExtent);

    if (Asura_Maths::Max(Asura_Maths::Max(fSizeX, fSizeY), fSizeZ) > 60.0f)
        return;

    const int iMinX = RoundToInt(xBoundingBox.MinX * m_fBestGuessSpatialHashScale);
    const int iMinY = RoundToInt(xBoundingBox.MinY * m_fBestGuessSpatialHashScale);
    const int iMinZ = RoundToInt(xBoundingBox.MinZ * m_fBestGuessSpatialHashScale);
    const int iMaxX = RoundToInt(xBoundingBox.MaxX * m_fBestGuessSpatialHashScale);
    const int iMaxY = RoundToInt(xBoundingBox.MaxY * m_fBestGuessSpatialHashScale);
    const int iMaxZ = RoundToInt(xBoundingBox.MaxZ * m_fBestGuessSpatialHashScale);

    if (iMaxX == 0x7fffffff || iMaxY == 0x7fffffff || iMaxZ == 0x7fffffff)
        return;

    for (int iX = iMinX; iX <= iMaxX; iX++) {
        for (int iY = iMinY; iY <= iMaxY; iY++) {
            for (int iZ = iMinZ; iZ <= iMaxZ; iZ++)
                AddObjectWithHash(GetHash(iX, iY, iZ), pxInstance, bMakePairings, bAddObjectToHash);
        }
    }
}

inline bool Asura_Physics_SpatialHash::TestForIntersection(const unsigned int uHash, const Asura_OBB &xOBB,
                                                    int iHandleToIgnore)
{
    for (Asura_Physics_SpatialHash_Entry *pxEntry = m_apxFirstNodes[uHash % uHASH_ENTRIES]; pxEntry;
         pxEntry = pxEntry->m_pxNextEntry) {
        if (pxEntry->m_uHash != uHash)
            continue;
        Asura_Physics_RigidBodyInstance *pxInstance = pxEntry->m_pxInstance;
        if (iHandleToIgnore == pxInstance->GetHandle() || pxInstance->IsIgnore())
            continue;
        Asura_OBB xInstanceOBB(pxInstance->GetHalfExtents(), pxInstance->GetCentreOfMass(),
                               pxInstance->GetOrientation());
        if (xInstanceOBB.Intersects(xOBB))
            return true;
    }
    return false;
}

inline bool Asura_Physics_SpatialHash::DoesOBBIntersectAnyObjects(const Asura_OBB &xOBB, int iHandleToIgnore)
{
    Asura_Bounding_Box xAABB;
    xOBB.CalculateEnclosingAABB(xAABB);

    const int iMinX = RoundToInt(xAABB.MinX * m_fBestGuessSpatialHashScale);
    const int iMinY = RoundToInt(xAABB.MinY * m_fBestGuessSpatialHashScale);
    const int iMinZ = RoundToInt(xAABB.MinZ * m_fBestGuessSpatialHashScale);
    const int iMaxX = RoundToInt(xAABB.MaxX * m_fBestGuessSpatialHashScale);
    const int iMaxY = RoundToInt(xAABB.MaxY * m_fBestGuessSpatialHashScale);
    const int iMaxZ = RoundToInt(xAABB.MaxZ * m_fBestGuessSpatialHashScale);

    if (iMaxX == 0x7fffffff || iMaxY == 0x7fffffff || iMaxZ == 0x7fffffff)
        return false;

    for (int iX = iMinX; iX <= iMaxX; iX++) {
        for (int iY = iMinY; iY <= iMaxY; iY++) {
            for (int iZ = iMinZ; iZ <= iMaxZ; iZ++) {
                if (TestForIntersection(GetHash(iX, iY, iZ), xOBB, iHandleToIgnore))
                    return true;
            }
        }
    }
    return false;
}

inline void Asura_Physics_SpatialHash::BroadphaseQuery(const Asura_Bounding_Box &xAABB,
                                                Asura_Physics_Broadphase_Query *pxQuery,
                                                bool bConsiderOnlyExternalControl)
{
    const int iMinX = RoundToInt(xAABB.MinX * m_fBestGuessSpatialHashScale);
    const int iMinY = RoundToInt(xAABB.MinY * m_fBestGuessSpatialHashScale);
    const int iMinZ = RoundToInt(xAABB.MinZ * m_fBestGuessSpatialHashScale);
    const int iMaxX = RoundToInt(xAABB.MaxX * m_fBestGuessSpatialHashScale);
    const int iMaxY = RoundToInt(xAABB.MaxY * m_fBestGuessSpatialHashScale);
    const int iMaxZ = RoundToInt(xAABB.MaxZ * m_fBestGuessSpatialHashScale);

    if (iMaxX == 0x7fffffff || iMaxY == 0x7fffffff || iMaxZ == 0x7fffffff)
        return;

    for (int iX = iMinX; iX <= iMaxX; iX++) {
        for (int iY = iMinY; iY <= iMaxY; iY++) {
            for (int iZ = iMinZ; iZ <= iMaxZ; iZ++) {
                const unsigned int uHash = GetHash(iX, iY, iZ);
                for (Asura_Physics_SpatialHash_Entry *pxEntry = m_apxFirstNodes[uHash % uHASH_ENTRIES]; pxEntry;
                     pxEntry = pxEntry->m_pxNextEntry) {
                    if (pxEntry->m_uHash != uHash)
                        continue;
                    Asura_Physics_RigidBodyInstance *pxInstance = pxEntry->m_pxInstance;
                    if (pxInstance->IsIgnore())
                        continue;
                    if (bConsiderOnlyExternalControl && !pxInstance->IsExternallyControlled())
                        continue;
                    if (pxInstance->GetBroadphaseAABB().Intersects(xAABB))
                        pxQuery->AddEntry(pxInstance);
                }
            }
        }
    }
}
