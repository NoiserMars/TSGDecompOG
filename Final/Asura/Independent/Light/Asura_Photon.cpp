// Photon system. Dynamic photons live in a tracking-handle pool, static ones in an AABB tree. A query collects the most
// influential photons around a box into LocalPhotons.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Photon.h"
#include "Asura_TrackingHandlePool.h"
#include "Asura_AABB_Tree.h"
#include "RVL_Mtx.h"

extern "C" void qsort(void *pvBase, unsigned long uCount, unsigned long uSize, int (*pfnCompare)(const void *, const void *));

// The pool node destructor, defined here as in Asura_Corona_System.cpp and Asura_Shard_System.cpp.
template <class T> inline Asura_TrackingHandlePool_Node<T>::~Asura_TrackingHandlePool_Node()
{
    delete[] m_pxElementPool;
    delete m_pxHandleList;
    delete m_pxNextNode;
}

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Asura_Photon_System::NumberOfLocalPhotons;
Asura_Local_Photon Asura_Photon_System::LocalPhotons[32];
Asura_TrackingHandlePool<Asura_Photon> *Asura_Photon_System::s_pxDynamicPhotonList;
Asura_AABB_Tree *Asura_Photon_System::s_pxStaticPhotonTree;
Asura_Photon *Asura_Photon_System::s_pxStaticPhotonStorage;
unsigned int Asura_Photon_System::s_uNumberOfStaticPhotons;
Asura_Photon *Asura_Photon_System::s_pxTemporaryAveragePhoton;
Asura_Vector_3 *Asura_Photon_System::s_pxProximityTestCentre;
Asura_Bounding_Box *Asura_Photon_System::s_pxProximityTestBoundingBox;
float Asura_Photon_System::s_fProximityTestMaxInfluence;
float Asura_Photon_System::s_fShadowVolumeScale;
bool Asura_Photon_System::s_bGettingPhotonsForEnv;

void Asura_Photon_System::Initialise()
{
    s_pxTemporaryAveragePhoton = new Asura_Photon;
    s_pxDynamicPhotonList = new Asura_TrackingHandlePool<Asura_Photon>(16);
    s_pxStaticPhotonStorage = 0;
    s_pxStaticPhotonTree = 0;
    s_uNumberOfStaticPhotons = 0;
}

void Asura_Photon_System::Reset()
{
    s_pxDynamicPhotonList->Reset();
}

void Asura_Photon_System::Shutdown()
{
    delete s_pxTemporaryAveragePhoton;
    s_pxTemporaryAveragePhoton = 0;
    delete s_pxDynamicPhotonList;
    s_pxDynamicPhotonList = 0;
    delete[] s_pxStaticPhotonStorage;
    s_pxStaticPhotonStorage = 0;
    delete s_pxStaticPhotonTree;
    s_pxStaticPhotonTree = 0;
    s_uNumberOfStaticPhotons = 0;
}

Asura_Photon *Asura_Photon_System::CreatePhoton()
{
    int iHandle = s_pxDynamicPhotonList->Allocate();
    if (iHandle == -1)
        return 0;
    Asura_Photon *pxPhoton = s_pxDynamicPhotonList->GetPointer(iHandle);
    pxPhoton->m_uFlags = 0;
    pxPhoton->m_bActive = 1;
    pxPhoton->m_iHandle = iHandle;
    return pxPhoton;
}

void Asura_Photon_System::DestroyPhoton(const Asura_Photon *pxPhoton)
{
    if (pxPhoton)
        s_pxDynamicPhotonList->Deallocate(pxPhoton->m_iHandle);
}

int Asura_Photon_System::PhotonSortSub(const void *cmp1, const void *cmp2)
{
    const Asura_Local_Photon *p1 = (const Asura_Local_Photon *)cmp1;
    const Asura_Local_Photon *p2 = (const Asura_Local_Photon *)cmp2;
    if (p1->Influence < p2->Influence)
        return 1;
    return -(p1->Influence > p2->Influence);
}

void Asura_Photon_System::DynamicPhotonCallback(Asura_Photon *pxPhoton)
{
    if (!pxPhoton->m_bActive)
        return;
    if (s_bGettingPhotonsForEnv && pxPhoton->m_bDontLightEnv)
        return;
    float fPhotonRange = pxPhoton->m_fRange;
    if (fPhotonRange > 0.0f) {
        if (pxPhoton->m_bUseBoundingBox && !s_pxProximityTestBoundingBox->Intersects(pxPhoton->m_xBoundingBox))
            return;
        if (!s_pxProximityTestBoundingBox->IntersectsSphere(pxPhoton->m_xPosition, fPhotonRange))
            return;
        Asura_Vector_3 xToPhoton = pxPhoton->m_xPosition - *s_pxProximityTestCentre;
        float distance = PSVECMag((const Vec *)&xToPhoton);
        float range = fPhotonRange;
        float oorange = distance / range;
        float influence = 1.0f - oorange;
        if (influence < 0.0f)
            influence = 0.0f;
        influence *= pxPhoton->m_fR + pxPhoton->m_fG + pxPhoton->m_fB;
        unsigned int uIdx;
        if (NumberOfLocalPhotons == 32) {
            unsigned int min = 0;
            for (unsigned int p = 1; p < NumberOfLocalPhotons; p++) {
                if (LocalPhotons[min].Influence > LocalPhotons[p].Influence)
                    min = p;
            }
            if (influence <= LocalPhotons[min].Influence)
                return;
            s_fProximityTestMaxInfluence -= LocalPhotons[min].Influence;
            uIdx = min;
        } else {
            uIdx = NumberOfLocalPhotons++;
        }
        LocalPhotons[uIdx].Influence = influence;
        LocalPhotons[uIdx].Photon = pxPhoton;
        s_fProximityTestMaxInfluence += influence;
    }
}

bool Asura_Photon_System::StaticPhotonCallback(unsigned short index)
{
    Asura_Photon *pxPhoton = &s_pxStaticPhotonStorage[index];
    if (pxPhoton->m_bUseBoundingBox && !s_pxProximityTestBoundingBox->Intersects(pxPhoton->m_xBoundingBox))
        return true;
    Asura_Vector_3 xToPhoton = pxPhoton->m_xPosition - *s_pxProximityTestCentre;
    float distance = PSVECMag((const Vec *)&xToPhoton);
    float range = pxPhoton->m_fRange;
    float oorange = distance / range;
    float influence = 1.0f - oorange;
    if (influence < 0.0f)
        influence = 0.0f;
    if (pxPhoton->m_bIsShadowVolume) {
        float fShadow = 1.0f - pxPhoton->m_fR * influence;
        if (fShadow < 0.0f)
            fShadow = 0.0f;
        if (fShadow < s_fShadowVolumeScale)
            s_fShadowVolumeScale = fShadow;
    } else {
        influence *= pxPhoton->m_fR + pxPhoton->m_fG + pxPhoton->m_fB;
        unsigned int uIdx;
        if (NumberOfLocalPhotons == 32) {
            unsigned int min = 0;
            for (unsigned int p = 1; p < NumberOfLocalPhotons; p++) {
                if (LocalPhotons[min].Influence > LocalPhotons[p].Influence)
                    min = p;
            }
            if (influence <= LocalPhotons[min].Influence)
                return true;
            s_fProximityTestMaxInfluence -= LocalPhotons[min].Influence;
            uIdx = min;
        } else {
            uIdx = NumberOfLocalPhotons++;
        }
        LocalPhotons[uIdx].Influence = influence;
        LocalPhotons[uIdx].Photon = pxPhoton;
        s_fProximityTestMaxInfluence += influence;
    }
    return true;
}

void Asura_Photon_System::MakePhotonListForBoundingBox(const Asura_Bounding_Box &xBoundingBox, const Asura_Vector_3 &xBoundingBoxCentre,
                                                       const bool bIncludeStaticPhotons, const bool bIncludeDynamicPhotons,
                                                       unsigned int uMaxNumberOfPhotons, bool bResetLocalPhotons)
{
    if (bResetLocalPhotons)
        Asura_Photon_System::NumberOfLocalPhotons = 0;
    Asura_Photon_System::s_fProximityTestMaxInfluence = 0.0f;
    Asura_Photon_System::s_pxProximityTestCentre = (Asura_Vector_3 *)&xBoundingBoxCentre;
    Asura_Photon_System::s_pxProximityTestBoundingBox = (Asura_Bounding_Box *)&xBoundingBox;
    Asura_Photon_System::s_bGettingPhotonsForEnv = !bIncludeStaticPhotons;
    // Walks the dynamic photon pool through DynamicPhotonCallback.
    if (bIncludeDynamicPhotons) {
        for (Asura_TrackingHandlePool_Node<Asura_Photon> *pxNode = Asura_Photon_System::s_pxDynamicPhotonList->m_pxHeadOfPoolList; pxNode;
             pxNode = pxNode->m_pxNextNode) {
            Asura_Tracking_Handle_List *pxList = pxNode->m_pxHandleList;
            for (int i = pxList->Position - 1; i >= 0; --i) {
                Asura_Photon *pxPhoton = &pxNode->m_pxElementPool[pxList->List[i]];
                Asura_Photon_System::DynamicPhotonCallback(pxPhoton);
            }
        }
    }
    if (bIncludeStaticPhotons && Asura_Photon_System::s_uNumberOfStaticPhotons) {
        Asura_Photon_System::s_fShadowVolumeScale = 1.0f;
        Asura_Photon_System::s_pxStaticPhotonTree->TestTree(xBoundingBox, Asura_Photon_System::StaticPhotonCallback);
    }
    Asura_Photon_System::s_bGettingPhotonsForEnv = false;
    qsort(Asura_Photon_System::LocalPhotons, Asura_Photon_System::NumberOfLocalPhotons, sizeof(Asura_Local_Photon), Asura_Photon_System::PhotonSortSub);
    if (uMaxNumberOfPhotons < Asura_Photon_System::NumberOfLocalPhotons)
        Asura_Photon_System::NumberOfLocalPhotons = uMaxNumberOfPhotons;
}

bool Asura_Photon_System::AABBTreeCreateCallback(unsigned int uNumStaticPhotons, Asura_Bounding_Box *pxBBs,
                                                 Asura_Vector_3 *)
{
    for (unsigned int u = 0; u < uNumStaticPhotons; u++) {
        Asura_Photon &xPhoton = s_pxStaticPhotonStorage[u];
        pxBBs[u].Reset();
        float fRange = xPhoton.m_fRange;
        Asura_Vector_3 xSize(fRange, fRange, fRange);
        Asura_Vector_3 xPosition = xPhoton.m_xPosition - xSize;
        pxBBs[u].Set(xPosition);
        xPosition = xPhoton.m_xPosition + xSize;
        pxBBs[u].Set(xPosition);
        if (xPhoton.m_bUseBoundingBox) {
            if (pxBBs[u].MinX < xPhoton.m_xBoundingBox.MinX)
                pxBBs[u].MinX = xPhoton.m_xBoundingBox.MinX;
            if (pxBBs[u].MinY < xPhoton.m_xBoundingBox.MinY)
                pxBBs[u].MinY = xPhoton.m_xBoundingBox.MinY;
            if (pxBBs[u].MinZ < xPhoton.m_xBoundingBox.MinZ)
                pxBBs[u].MinZ = xPhoton.m_xBoundingBox.MinZ;
            if (pxBBs[u].MaxX > xPhoton.m_xBoundingBox.MaxX)
                pxBBs[u].MaxX = xPhoton.m_xBoundingBox.MaxX;
            if (pxBBs[u].MaxY > xPhoton.m_xBoundingBox.MaxY)
                pxBBs[u].MaxY = xPhoton.m_xBoundingBox.MaxY;
            if (pxBBs[u].MaxZ > xPhoton.m_xBoundingBox.MaxZ)
                pxBBs[u].MaxZ = xPhoton.m_xBoundingBox.MaxZ;
            if (pxBBs[u].MaxX < pxBBs[u].MinX)
                pxBBs[u].MaxX = pxBBs[u].MinX;
            if (pxBBs[u].MaxY < pxBBs[u].MinY)
                pxBBs[u].MaxY = pxBBs[u].MinY;
            if (pxBBs[u].MaxZ < pxBBs[u].MinZ)
                pxBBs[u].MaxZ = pxBBs[u].MinZ;
        }
    }
    return false;
}
