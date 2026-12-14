// TSG guard zone: engine zone + walk-to-points flag + the guard's wait limits (3 to 6s by default).
// Chunk record starts with a version word >= 1000 (1002: flags and both limits, 1001: just the flags). A smaller
// first word = older record with only the engine zone's data, read in place.
// Guard points are TSG oriented nodes listing the guids of the points linked to them. Next point = a random free
// linked point of the current one (of the previous one if the current has no links), never the previous point.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerNode_GuardZone.h"
#include "Simp_ServerNode_OrientedNode.h"
#include "Asura_ClientEntity_CameraVolume.h"   // Asura_OrientedVolume
#include "Asura_Chunk_Stream.h"
#include "Asura_Random.h"
#include "Simp_Entity_Classification.h"
#include "Asura_Guid.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// The zone list uses a specialised constructor and destructor (4 buckets).
template <> inline Asura_Hashed_List<Simp_ServerNode_GuardZone>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Simp_ServerNode_GuardZone> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Simp_ServerNode_GuardZone>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Simp_ServerNode_GuardZone> Simp_ServerNode_GuardZone::s_xList;

// Default flags and wait limits, with walking to points on. Then the classification and the list entry.
inline Simp_ServerNode_GuardZone::Simp_ServerNode_GuardZone(unsigned int uGUID)
    : Asura_ServerNode_GuardZone(uGUID)
{
    m_uChunkedGZFlags = 0;
    m_fMinWaitTime = 3.0f;
    m_fMaxWaitTime = 6.0f;
    m_bWalkToPoints = true;
    Classification = SIMP_ENTITYCLASS_GUARDZONE;
    s_xList.AddToList(this);
}

Simp_ServerNode_GuardZone::~Simp_ServerNode_GuardZone()
{
    s_xList.RemoveFromList(this);
}

void Simp_ServerNode_GuardZone::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerNode_GuardZone *pxGuardZone = new Simp_ServerNode_GuardZone(uGUID);
    if (pxGuardZone)
    {
        pxGuardZone->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}

// Reads the engine zone's record, plus the flag word and both wait limits for version 1002 (just the flag word for
// 1001).
void Simp_ServerNode_GuardZone::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    int iVersion = *(const int *)pcChunkBfr;

    if (iVersion < 1000)
    {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        Asura_ServerNode_GuardZone::ReadFromChunkStream(xStream);
    }
    else
    {
        pcChunkBfr += sizeof(int);

        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        Asura_ServerNode_GuardZone::ReadFromChunkStream(xStream);

        if (iVersion == 1002)
        {
            xStream >> m_uChunkedGZFlags;
            xStream >> m_fMinWaitTime;
            xStream >> m_fMaxWaitTime;
        }
        else if (iVersion == 1001)
        {
            xStream >> m_uChunkedGZFlags;
        }
    }
}

// Writes version 1002: engine zone record, flag word, both wait limits.
void Simp_ServerNode_GuardZone::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1002;

    Asura_ServerNode_GuardZone::WriteToChunkStream(xStream);

    xStream << m_uChunkedGZFlags;

    xStream << m_fMinWaitTime;
    xStream << m_fMaxWaitTime;
}

// After the engine zone's step, marks every guard point in the oriented-node list unoccupied.
void Simp_ServerNode_GuardZone::PostLoadInitialise()
{
    Asura_ServerNode_GuardZone::PostLoadInitialise();

    for (int i = 0; i < m_iNumGuardPoints; ++i)
    {
        Simp_ServerNode_OrientedNode *pxGuardPoint = Simp_ServerNode_OrientedNode::FindEntity(m_puGuardPointGuids[i]);
        if (pxGuardPoint)
        {
            pxGuardPoint->m_bIsOccupied = false;
        }
    }
}

// No guard points -> none. No current and no previous point -> a random free point. If the current point's only
// link is the previous point -> a random free point.
// Otherwise draws one of the free linked points (of the current point, or of the previous one if the current has no
// links) that isn't the previous point, using the shared random generator. No candidate, or no links at all -> a
// random free point.
Asura_ServerNode_OrientedNode *Simp_ServerNode_GuardZone::GetNextGuardPoint(const unsigned int uCurrentGPGuid,
                                                                           const unsigned int uPreviousGPGuid) const
{
    if (m_iNumGuardPoints == 0)
    {
        return 0;
    }

    if (uCurrentGPGuid == ASURA_GUID_UNREGISTERED && uPreviousGPGuid == ASURA_GUID_UNREGISTERED)
    {
        return GetRandomUnoccupiedGuardPoint();
    }

    Simp_ServerNode_OrientedNode *pxCurrentGuardPoint = Simp_ServerNode_OrientedNode::FindEntity(uCurrentGPGuid);

    Simp_ServerNode_OrientedNode *pxPreviousGuardPoint = Simp_ServerNode_OrientedNode::FindEntity(uPreviousGPGuid);

    int iNumLinkedGuardPoints = pxCurrentGuardPoint ? pxCurrentGuardPoint->m_iNumLinkedGuardpoints : 0;
    if (pxCurrentGuardPoint && pxPreviousGuardPoint && iNumLinkedGuardPoints == 1 &&
        uPreviousGPGuid == pxCurrentGuardPoint->GetLinkedGuardpointGuid(0))
    {
        return GetRandomUnoccupiedGuardPoint();
    }

    bool bUsingPreviousGP = false;
    if (iNumLinkedGuardPoints == 0)
    {
        iNumLinkedGuardPoints = pxPreviousGuardPoint ? pxPreviousGuardPoint->m_iNumLinkedGuardpoints : 0;
        bUsingPreviousGP = true;
    }

    if (iNumLinkedGuardPoints > 0)
    {
        int iNumValidOptions = 0;
        unsigned int *puValidOptions = new unsigned int[iNumLinkedGuardPoints];

        for (int i = 0; i < iNumLinkedGuardPoints; ++i)
        {
            unsigned int uLinkedGuid = bUsingPreviousGP ? pxPreviousGuardPoint->GetLinkedGuardpointGuid(i)
                                                        : pxCurrentGuardPoint->GetLinkedGuardpointGuid(i);

            Simp_ServerNode_OrientedNode *pxGuardPoint = Simp_ServerNode_OrientedNode::FindEntity(uLinkedGuid);

            if (pxGuardPoint && !pxGuardPoint->m_bIsOccupied && uPreviousGPGuid != pxGuardPoint->GetGuid())
            {
                puValidOptions[iNumValidOptions] = pxGuardPoint->GetGuid();
                ++iNumValidOptions;
            }
        }

        if (iNumValidOptions > 0)
        {
            Asura_ServerNode_OrientedNode *pxNewGuardPoint = static_cast<Asura_ServerNode_OrientedNode *>(
                FindNode(puValidOptions[Asura_Random::GetInt(0, iNumValidOptions - 1)]));

            delete[] puValidOptions;
            return pxNewGuardPoint;
        }

        delete[] puValidOptions;
        return GetRandomUnoccupiedGuardPoint();
    }

    return GetRandomUnoccupiedGuardPoint();
}

// Nearest (or furthest) free guard point by squared distance. None if the zone has no guard points.
Asura_ServerNode_OrientedNode *Simp_ServerNode_GuardZone::GetNearestGuardPoint(const Asura_Vector_3 xPosition,
                                                                              bool bFurthestAway) const
{
    if (m_iNumGuardPoints == 0)
    {
        return 0;
    }

    Asura_ServerNode_OrientedNode *pxBestGuardPoint = 0;
    float fBestDistance = 1.0e30f;

    if (bFurthestAway) fBestDistance = 0.0f;

    for (int i = 0; i < m_iNumGuardPoints; ++i)
    {
        Asura_ServerNode_OrientedNode *pxGuardPoint =
            static_cast<Asura_ServerNode_OrientedNode *>(FindNode(m_puGuardPointGuids[i]));
        if (pxGuardPoint && !pxGuardPoint->m_bIsOccupied)
        {
            Asura_Vector_3 xDelta = xPosition - pxGuardPoint->m_xPosition;
            float fDist = xDelta.MagnitudeSquared();
            if (bFurthestAway)
            {
                if (fDist > fBestDistance)
                {
                    fBestDistance = fDist;
                    pxBestGuardPoint = pxGuardPoint;
                }
            }
            else
            {
                if (fDist < fBestDistance)
                {
                    fBestDistance = fDist;
                    pxBestGuardPoint = pxGuardPoint;
                }
            }
        }
    }

    return pxBestGuardPoint;
}

// Inside any of the zone's oriented volumes if it uses them, else within the radius of the zone's position.
bool Simp_ServerNode_GuardZone::IsPointInsideGuardZone(const Asura_Vector_3 &xPosition) const
{
    if (m_bUseAdvancedVolumes)
    {
        for (int i = 0; i < m_iNumVolumes; ++i)
        {
            if (m_pxVolumes[i].Contains(xPosition))
            {
                return true;
            }
        }
    }
    else
    {
        Asura_Vector_3 xDelta = xPosition - m_xPosition;
        float fRadius2 = m_fRadius * m_fRadius;
        if (xDelta.MagnitudeSquared() < fRadius2)
        {
            return true;
        }
    }

    return false;
}

// Never when inside. With volumes, when the smallest squared distance into any volume exceeds the squared
// allowance. Otherwise when the distance beyond the radius exceeds the allowance.
bool Simp_ServerNode_GuardZone::IsPointTooFarOutsideGuardZone(const Asura_Vector_3 &xPosition,
                                                              const float fMaxDistOutside) const
{
    if (IsPointInsideGuardZone(xPosition))
    {
        return false;
    }

    if (m_bUseAdvancedVolumes)
    {
        float fMinDist2 = 1.0e38f;
        for (int i = 0; i < m_iNumVolumes; ++i)
        {
            Asura_Vector_3 xOffsetVector;
            m_pxVolumes[i].CalcMinVectorIntoVolume(xPosition, xOffsetVector);
            float fDist2 = xOffsetVector.MagnitudeSquared();

            if (fDist2 < fMinDist2) fMinDist2 = fDist2;
        }

        if (fMinDist2 > fMaxDistOutside * fMaxDistOutside)
        {
            return true;
        }
    }
    else
    {
        Asura_Vector_3 xDelta = xPosition - m_xPosition;
        float fDist = xDelta.Magnitude();
        if (fDist - m_fRadius > fMaxDistOutside)
        {
            return true;
        }
    }

    return false;
}
