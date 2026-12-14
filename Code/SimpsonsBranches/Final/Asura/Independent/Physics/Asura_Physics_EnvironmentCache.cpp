// Physics environment cache. Face / edge / vertex records come from three file-static resizing pools of 32-element
// nodes; their Create / Destroy are defined here and inlined at every use. Reset restores the poly-flag value 4.
#include "Asura_MemoryManagement_System.h"
#include "Asura_mempool.h"
#include "Asura_Physics_EnvironmentCache.h"
#include "Asura_Physics_Zone.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static Asura_ResizingMempool g_xFacePool(32, sizeof(Asura_Physics_EnvironmentCache_Face));
static Asura_ResizingMempool g_xEdgePool(32, sizeof(Asura_Physics_EnvironmentCache_Edge));
static Asura_ResizingMempool g_xVertexPool(32, sizeof(Asura_Physics_EnvironmentCache_Vertex));

Asura_Physics_EnvironmentCache_Face *Asura_Physics_EnvironmentCache_Face::Create()
{
    return (Asura_Physics_EnvironmentCache_Face *)g_xFacePool.Allocate();
}

void Asura_Physics_EnvironmentCache_Face::Destroy(Asura_Physics_EnvironmentCache_Face *pxFace)
{
    g_xFacePool.Deallocate(pxFace);
}

Asura_Physics_EnvironmentCache_Edge *Asura_Physics_EnvironmentCache_Edge::Create()
{
    return (Asura_Physics_EnvironmentCache_Edge *)g_xEdgePool.Allocate();
}

void Asura_Physics_EnvironmentCache_Edge::Destroy(Asura_Physics_EnvironmentCache_Edge *pxEdge)
{
    g_xEdgePool.Deallocate(pxEdge);
}

Asura_Physics_EnvironmentCache_Vertex *Asura_Physics_EnvironmentCache_Vertex::Create()
{
    return (Asura_Physics_EnvironmentCache_Vertex *)g_xVertexPool.Allocate();
}

void Asura_Physics_EnvironmentCache_Vertex::Destroy(Asura_Physics_EnvironmentCache_Vertex *pxVertex)
{
    g_xVertexPool.Deallocate(pxVertex);
}

unsigned int Asura_Physics_EnvironmentCache::s_uNumberOfCacheUpdates;

// Refill only when the new box leaves the cached one; the cached box is the new one grown by the tolerance.
void Asura_Physics_EnvironmentCache::Update(const Asura_Bounding_Box &xBoundingBox, const float fTolerance)
{
    if (m_xCacheBoundingBox.Contains(xBoundingBox))
        return;

    m_xCacheBoundingBox = xBoundingBox;

    if (fTolerance > 0.0f)
        m_xCacheBoundingBox.Grow(fTolerance);

    PruneCache();

    Asura_Physics_Environment::FillCache(this);

    s_uNumberOfCacheUpdates++;
}

void Asura_Physics_EnvironmentCache::Flush()
{
    Asura_Physics_EnvironmentCache_Face *pxCacheFace = m_pxFaceList;
    while (pxCacheFace) {
        Asura_Physics_EnvironmentCache_Face *pxNext = pxCacheFace->m_pxNext;
        Asura_Physics_EnvironmentCache_Face::Destroy(pxCacheFace);
        pxCacheFace = pxNext;
    }

    Asura_Physics_EnvironmentCache_Edge *pxCacheEdge = m_pxEdgeList;
    while (pxCacheEdge) {
        Asura_Physics_EnvironmentCache_Edge *pxNext = pxCacheEdge->m_pxNext;
        Asura_Physics_EnvironmentCache_Edge::Destroy(pxCacheEdge);
        pxCacheEdge = pxNext;
    }

    Asura_Physics_EnvironmentCache_Vertex *pxCacheVertex = m_pxVertexList;
    while (pxCacheVertex) {
        Asura_Physics_EnvironmentCache_Vertex *pxNext = pxCacheVertex->m_pxNext;
        Asura_Physics_EnvironmentCache_Vertex::Destroy(pxCacheVertex);
        pxCacheVertex = pxNext;
    }

    m_pxFaceList = 0;
    m_pxEdgeList = 0;
    m_pxVertexList = 0;

    m_xCacheBoundingBox.Reset();
}

void Asura_Physics_EnvironmentCache::Reset()
{
    Flush();

    m_bFacesOnly = false;

    m_usFlagsOfPolysToIgnore = 4;
}

void Asura_Physics_EnvironmentCache::AddFaceToCache(unsigned int uFaceID)
{
    Asura_Physics_EnvironmentCache_Face *pxCacheFace = m_pxFaceList;
    while (pxCacheFace) {
        if (pxCacheFace->m_uFaceID == uFaceID)
            return;
        pxCacheFace = pxCacheFace->m_pxNext;
    }

    pxCacheFace = Asura_Physics_EnvironmentCache_Face::Create();
    if (pxCacheFace) {
        pxCacheFace->m_uFaceID = uFaceID;
        pxCacheFace->m_pxNext = m_pxFaceList;
        pxCacheFace->m_pxContact = 0;
        pxCacheFace->m_uLastSeparationPlane = 0;
        m_pxFaceList = pxCacheFace;
    }
}

void Asura_Physics_EnvironmentCache::AddEdgeToCache(unsigned int uVertex0Index, unsigned int uVertex1Index)
{
    Asura_Physics_EnvironmentCache_Edge *pxCacheEdge = m_pxEdgeList;

    if (!Asura_Physics_Environment::DoesEdgeIntersectAABB(Asura_Physics_Environment::GetVertex(uVertex0Index),
                                                          Asura_Physics_Environment::GetVertex(uVertex1Index),
                                                          m_xCacheBoundingBox))
        return;

    while (pxCacheEdge) {
        if (pxCacheEdge->m_uEdgeVertex0ID == uVertex0Index && pxCacheEdge->m_uEdgeVertex1ID == uVertex1Index)
            return;
        if (pxCacheEdge->m_uEdgeVertex0ID == uVertex1Index && pxCacheEdge->m_uEdgeVertex1ID == uVertex0Index)
            return;
        pxCacheEdge = pxCacheEdge->m_pxNext;
    }

    pxCacheEdge = Asura_Physics_EnvironmentCache_Edge::Create();
    if (pxCacheEdge) {
        pxCacheEdge->m_uEdgeVertex0ID = uVertex0Index;
        pxCacheEdge->m_uEdgeVertex1ID = uVertex1Index;
        pxCacheEdge->m_pxContact = 0;
        pxCacheEdge->m_pxNext = m_pxEdgeList;
        m_pxEdgeList = pxCacheEdge;
    }
}

void Asura_Physics_EnvironmentCache::AddVertexToCache(unsigned int uVertexID)
{
    Asura_Physics_EnvironmentCache_Vertex *pxCacheVertex = m_pxVertexList;
    while (pxCacheVertex) {
        if (pxCacheVertex->m_uVertexID == uVertexID)
            return;
        pxCacheVertex = pxCacheVertex->m_pxNext;
    }

    pxCacheVertex = Asura_Physics_EnvironmentCache_Vertex::Create();
    if (pxCacheVertex) {
        pxCacheVertex->m_uVertexID = uVertexID;
        pxCacheVertex->m_pxContact = 0;
        pxCacheVertex->m_pxNext = m_pxVertexList;
        m_pxVertexList = pxCacheVertex;
    }
}

// Records no contact refers to any more are unlinked and returned to their pools.
void Asura_Physics_EnvironmentCache::PruneCache()
{
    Asura_Physics_EnvironmentCache_Face **ppxCacheFace = &m_pxFaceList;
    while (*ppxCacheFace) {
        Asura_Physics_EnvironmentCache_Face *pxCacheFace = *ppxCacheFace;
        if (!pxCacheFace->m_pxContact) {
            *ppxCacheFace = pxCacheFace->m_pxNext;
            Asura_Physics_EnvironmentCache_Face::Destroy(pxCacheFace);
        } else {
            ppxCacheFace = &pxCacheFace->m_pxNext;
        }
    }

    Asura_Physics_EnvironmentCache_Edge **ppxCacheEdge = &m_pxEdgeList;
    while (*ppxCacheEdge) {
        Asura_Physics_EnvironmentCache_Edge *pxCacheEdge = *ppxCacheEdge;
        if (!pxCacheEdge->m_pxContact) {
            *ppxCacheEdge = pxCacheEdge->m_pxNext;
            Asura_Physics_EnvironmentCache_Edge::Destroy(pxCacheEdge);
        } else {
            ppxCacheEdge = &pxCacheEdge->m_pxNext;
        }
    }

    Asura_Physics_EnvironmentCache_Vertex **ppxCacheVertex = &m_pxVertexList;
    while (*ppxCacheVertex) {
        Asura_Physics_EnvironmentCache_Vertex *pxCacheVertex = *ppxCacheVertex;
        if (!pxCacheVertex->m_pxContact) {
            *ppxCacheVertex = pxCacheVertex->m_pxNext;
            Asura_Physics_EnvironmentCache_Vertex::Destroy(pxCacheVertex);
        } else {
            ppxCacheVertex = &pxCacheVertex->m_pxNext;
        }
    }
}
