#ifndef ASURA_PHYSICS_PAIRING_H
#define ASURA_PHYSICS_PAIRING_H

// Pairings: two bodies close enough to collide, kept in a pooled list while their broadphase boxes overlap.
#include "Asura_mempool.h"

class Asura_Physics_RigidBodyInstance;
class Asura_AVector3;

// Pooled list entry: hash, next entry, data.
template <class T> class Asura_MempoolHashListTemplate_Node {
public:
    unsigned int m_uHash;
    Asura_MempoolHashListTemplate_Node *m_pxNext;
    T m_xData;
};

// Singly linked list with entries from a resizing pool.
template <class T> class Asura_MempoolHashListTemplate {
public:
    Asura_MempoolHashListTemplate(unsigned int uNumberOfElementsPerPool)
        : m_xMempool(uNumberOfElementsPerPool, sizeof(Asura_MempoolHashListTemplate_Node<T>))
    {
        m_pxHead = 0;
    }
    ~Asura_MempoolHashListTemplate() { FreeAll(); }
    // Frees every entry.
    void Reset()
    {
        FreeAll();
        m_pxHead = 0;
    }
    // Entry with this hash; created (and bNewNodeCreated set) if there's none.
    T *AddNode(const unsigned int uHash, bool &bNewNodeCreated)
    {
        bNewNodeCreated = false;
        for (Asura_MempoolHashListTemplate_Node<T> *pxNode = m_pxHead; pxNode; pxNode = pxNode->m_pxNext) {
            if (uHash == pxNode->m_uHash)
                return &pxNode->m_xData;
        }
        Asura_MempoolHashListTemplate_Node<T> *pxNode = (Asura_MempoolHashListTemplate_Node<T> *)m_xMempool.Allocate();
        if (!pxNode)
            return 0;
        pxNode->m_uHash = uHash;
        bNewNodeCreated = true;
        pxNode->m_pxNext = m_pxHead;
        m_pxHead = pxNode;
        return &pxNode->m_xData;
    }
    // Frees every entry whose data says it's broken.
    void RemoveBrokenParings()
    {
        Asura_MempoolHashListTemplate_Node<T> **ppxNode = &m_pxHead;
        while (*ppxNode) {
            Asura_MempoolHashListTemplate_Node<T> *pxNode = *ppxNode;
            if (pxNode->m_xData.IsBroken()) {
                *ppxNode = pxNode->m_pxNext;
                pxNode->m_xData.OnDeletion(false);
                m_xMempool.Deallocate(pxNode);
            } else {
                ppxNode = &pxNode->m_pxNext;
            }
        }
    }
    // Unlinks the entry holding the data and returns it to the pool.
    void DeleteNode(T *pxData)
    {
        for (Asura_MempoolHashListTemplate_Node<T> **ppxNode = &m_pxHead; *ppxNode; ppxNode = &(*ppxNode)->m_pxNext) {
            Asura_MempoolHashListTemplate_Node<T> *pxNode = *ppxNode;
            if (&pxNode->m_xData == pxData) {
                *ppxNode = pxNode->m_pxNext;
                pxNode->m_xData.OnDeletion(false);
                m_xMempool.Deallocate(pxNode);
                return;
            }
        }
    }
    void RemoveNodesUsingInstance(const Asura_Physics_RigidBodyInstance *pxInstance);

protected:
    // Returns every entry to the pool, then releases the pool's head block.
    void FreeAll()
    {
        Asura_MempoolHashListTemplate_Node<T> *pxNode = m_pxHead;
        while (pxNode) {
            Asura_MempoolHashListTemplate_Node<T> *pxDeleteNode = pxNode;
            pxNode = pxNode->m_pxNext;
            pxDeleteNode->m_xData.OnDeletion(false);
            m_xMempool.Deallocate(pxDeleteNode);
        }
        m_xMempool.Reset();
    }

    Asura_ResizingMempool m_xMempool;                    // +0
    Asura_MempoolHashListTemplate_Node<T> *m_pxHead;     // +12
};

// Two bodies with overlapping broadphase boxes, plus the step it was last updated in.
class Asura_Physics_Pairing {
public:
    static void Initialise() { s_uNumberOfActivePairings = 0; }
    static void Reset()
    {
        s_uNumberOfActivePairings = 0;
        s_xPairingsList.Reset();
    }
    static void Shutdown() { s_xPairingsList.Reset(); }
    static unsigned int GetNumberOfActivePairings() { return s_uNumberOfActivePairings; }
    static Asura_Physics_Pairing *GetOrCreatePairing(Asura_Physics_RigidBodyInstance *pxInstanceA,
                                                     Asura_Physics_RigidBodyInstance *pxInstanceB, bool bAssignIslands);
    static void RemovePairingsUsingInstance(const Asura_Physics_RigidBodyInstance *pxInstance);
    static bool AreAnyInstancesPairedWithThisOneWideAwake(Asura_Physics_RigidBodyInstance *pxInstance);
    static void RemoveBrokenParings();
    static void Destroy(Asura_Physics_Pairing *pxPairing) { s_xPairingsList.DeleteNode(pxPairing); }
    // Updates the contact between the two bodies; true if the pairing should be destroyed.
    bool Update();
    void OnDeletion(bool bRemovePairingsFromIslands);
    bool UsesInstance(const Asura_Physics_RigidBodyInstance *pxInstance) const;
    bool IsBroken() const;
    Asura_Physics_RigidBodyInstance *GetInstanceA() const { return m_pxInstanceA; }
    Asura_Physics_RigidBodyInstance *GetInstanceB() const { return m_pxInstanceB; }

private:
    void NotifyObjectsOfCollision(const Asura_AVector3 &xAxis);
    void CalculateCollisionResponses(Asura_Physics_RigidBodyInstance *pxDynamicInstance,
                                     Asura_Physics_RigidBodyInstance *pxActorInstance, unsigned int uNumberOfContacts,
                                     const Asura_AVector3 *pxContacts, const Asura_AVector3 &xAxis);
    void CalculateCollisionResponses(unsigned int uNumberOfContacts, const Asura_AVector3 *pxContactsOnA,
                                     const Asura_AVector3 *pxContactsOnB, const Asura_AVector3 &xAxis);
    bool FindContactPoints_SweptOBBs();
    bool FindContactPoints_SweptOBBVsSweptPolygons(Asura_Physics_RigidBodyInstance *pxOBBInstance,
                                                   Asura_Physics_RigidBodyInstance *pxPolygonInstance);
    bool FindContactPoints_SweptOBBVsSweptSphere(Asura_Physics_RigidBodyInstance *pxOBBInstance,
                                                 Asura_Physics_RigidBodyInstance *pxSphereInstance);
    bool FindContactPoints_SweptSphereVsSweptPolygons(Asura_Physics_RigidBodyInstance *pxSphereInstance,
                                                      Asura_Physics_RigidBodyInstance *pxPolygonInstance);

    unsigned int m_uLastUpdateStamp;                     // +0
    Asura_Physics_RigidBodyInstance *m_pxInstanceA;      // +4
    Asura_Physics_RigidBodyInstance *m_pxInstanceB;      // +8
    float m_fMassCoefficient;                            // +12

    static unsigned int s_uNumberOfActivePairings;
    static Asura_MempoolHashListTemplate<Asura_Physics_Pairing> s_xPairingsList;
};

#endif
