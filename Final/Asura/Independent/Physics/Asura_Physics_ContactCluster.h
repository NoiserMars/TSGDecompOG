#ifndef ASURA_PHYSICS_CONTACTCLUSTER_H
#define ASURA_PHYSICS_CONTACTCLUSTER_H

#include "Asura_AVector3.h"

// Cluster of up to 15 contact positions sharing one normal; links to the next cluster.
class Asura_Physics_ContactCluster {
public:
    unsigned int GetNumberOfContacts() const;
    const Asura_AVector3 &GetContactNormal() const;
    const Asura_AVector3 &GetContactPosition(unsigned int uContact) const;
    const Asura_Physics_ContactCluster *GetNextCluster() const;
    float GetPlanePenetrationConstant() const;
private:
    friend class Asura_Physics_ContactCluster_List;

    bool AddContactPosition(const Asura_AVector3 &xPosition, const Asura_AVector3 &xNormal, const Asura_AVector3 &xBodyPosition,
                            float fPenetration);

    static Asura_Physics_ContactCluster *Create();
    static void Destroy(Asura_Physics_ContactCluster *pxCluster);

    Asura_Physics_ContactCluster *m_pxNextCluster;
    unsigned int m_uNumberOfContacts;
    float m_fPlanePenetrationConstant;
    Asura_AVector3 m_xNormal;
    Asura_AVector3 m_axContactPositions[15];
};

// Contact cluster list.
class Asura_Physics_ContactCluster_List {
public:
    Asura_Physics_ContactCluster_List() { m_pxClusterHead = 0; }
    ~Asura_Physics_ContactCluster_List() { Destroy(); }
    // Frees every cluster in the list.
    void Destroy()
    {
        Asura_Physics_ContactCluster *pxCluster = m_pxClusterHead;
        while (pxCluster) {
            Asura_Physics_ContactCluster *pxNextCluster = pxCluster->m_pxNextCluster;
            Asura_Physics_ContactCluster::Destroy(pxCluster);
            pxCluster = pxNextCluster;
        }
        m_pxClusterHead = 0;
    }
    // Destroys every cluster in the list.
    void Reset()
    {
        Asura_Physics_ContactCluster *pxCluster = m_pxClusterHead;
        while (pxCluster) {
            Asura_Physics_ContactCluster *pxNextCluster = pxCluster->m_pxNextCluster;
            Asura_Physics_ContactCluster::Destroy(pxCluster);
            pxCluster = pxNextCluster;
        }
        m_pxClusterHead = 0;
    }
    const Asura_Physics_ContactCluster *GetFirstCluster() const;
    void AddContactPosition(const Asura_AVector3 &xPosition, const Asura_AVector3 &xNormal, const Asura_AVector3 &xBodyPosition,
                            float fPenetration);

private:
    Asura_Physics_ContactCluster *m_pxClusterHead;
};

#endif
