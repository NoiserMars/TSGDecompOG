#ifndef ASURA_PHYSICS_CONTACT_H
#define ASURA_PHYSICS_CONTACT_H

#include "Asura_AVector3.h"

class Asura_ResizingMempool;

// Rigid body contact vertex: position and previous position, base distances, normal.
class Asura_Physics_RigidBody_ContactVertex {
public:
    Asura_AVector3 m_xPosition;                                 // 0x0
    Asura_AVector3 m_xPrevPosition;                             // 0xC
    float m_afBaseDistance[5];                                  // 0x18
    Asura_AVector3 m_xNormal;                                   // 0x2C
    Asura_Physics_RigidBody_ContactVertex *m_pxNext;            // 0x38
};
typedef char AsuraPhysicsRigidBodyContactVertexSize[sizeof(Asura_Physics_RigidBody_ContactVertex) == 60 ? 1 : -1];

// Physics contact. Position and vertex, deepest penetration, broken flag, and the environment face or object face /
// edge it touches. Contacts come from a shared pool and form a list.
class Asura_Physics_Contact {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static Asura_Physics_Contact *Create();
    static void Destroy(Asura_Physics_Contact *pxContact);
    bool IsBroken() { return m_bBroken; }
    const Asura_AVector3 &GetContactPosition() const { return m_xContactPosition; }
    float GetMaxPenetration() const { return m_fMaxPenetration; }
    unsigned int GetEnvironmentFace() const { return m_uEnvironmentFaceIndex; }
    void SetContactPosition(const Asura_AVector3 &xPosition) { m_xContactPosition = xPosition; }
    void SetMaxPenetration(const float fMaxPenetration) { m_fMaxPenetration = fMaxPenetration; }
    // Lets the deepest penetration seen decay a little each step.
    void DecayPenetration() { m_fMaxPenetration *= 0.8f; }
    void SetEnvironmentFace(unsigned int uFace) { m_uEnvironmentFaceIndex = uFace; }
    void SetBrokenStatus(bool bBroken) { m_bBroken = bBroken; }

private:
    Asura_AVector3 m_xContactPosition;                          // 0x0
    Asura_Physics_RigidBody_ContactVertex m_xVertex;            // 0xC
    float m_fMaxPenetration;                                    // 0x48
    bool m_bBroken;                                             // 0x4C
    union {                                                     // 0x50
        unsigned int m_uEnvironmentFaceIndex;
        unsigned int m_uObjectFaceIndex;
        unsigned int m_uObjectEdgeIndex;
    };
public:
    Asura_Physics_Contact *m_pxPrev;                            // 0x54
    Asura_Physics_Contact *m_pxNext;                            // 0x58

private:
    static Asura_ResizingMempool *s_pxContactPool;
};
typedef char AsuraPhysicsContactSize[sizeof(Asura_Physics_Contact) == 92 ? 1 : -1];

#endif
