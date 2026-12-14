#ifndef ASURA_PHYSICS_RAGDOLL_H
#define ASURA_PHYSICS_RAGDOLL_H

// Ragdolls. Verlet-integrated nodes joined by length and angular constraints, collide with the environment and
// drive an animation's bones while moving.
#include "Asura_AVector3.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_Bounding_Box.h"
#include "Asura_Physics_EnvironmentCache.h"
#include "Asura_Physics_Contact.h"

class Asura_Animation;
class Asura_Physics_Ragdoll_Description;
class Asura_Vector_3;
class Asura_Matrix_3x3;
class Asura_Chunk_Stream;

// Ragdoll point mass. Position this step and last, velocity, environment contacts.
class Asura_Physics_Ragdoll_Node {
public:
    Asura_AVector3 &GetPosition() { return m_xPosition; }
    Asura_AVector3 &GetPrevPosition() { return m_xPrevPosition; }
    Asura_AVector3 &GetVelocity() { return m_xVelocity; }
    Asura_Physics_Contact *GetContact() { return m_pxContact; }
    void SetContact(Asura_Physics_Contact *pxContact) { m_pxContact = pxContact; }
    // Adds a new contact to the front of the node's list.
    Asura_Physics_Contact *CreateContact()
    {
        Asura_Physics_Contact *pxContact = Asura_Physics_Contact::Create();
        if (m_pxContact)
            m_pxContact->m_pxPrev = pxContact;
        pxContact->m_pxNext = m_pxContact;
        m_pxContact = pxContact;
        return pxContact;
    }
    // Unlinks the contact from the node's list and frees it.
    void DestroyContact(Asura_Physics_Contact *pxContact)
    {
        if (!pxContact)
            return;
        Asura_Physics_Contact *pxNext = pxContact->m_pxNext;
        Asura_Physics_Contact *pxPrev = pxContact->m_pxPrev;
        if (pxPrev) {
            pxPrev->m_pxNext = pxNext;
            if (pxNext)
                pxNext->m_pxPrev = pxContact->m_pxPrev;
        } else {
            m_pxContact = pxNext;
            if (pxNext)
                pxNext->m_pxPrev = 0;
        }
        Asura_Physics_Contact::Destroy(pxContact);
    }

    Asura_AVector3 m_xPosition;                              // +0
    Asura_AVector3 m_xPrevPosition;                          // +12
    Asura_AVector3 m_xVelocity;                              // +24
    Asura_Physics_Contact *m_pxContact;                      // +36
};
typedef char AsuraPhysicsRagdollNodeSize[sizeof(Asura_Physics_Ragdoll_Node) == 40 ? 1 : -1];

// Node rest pos and orientation, relative to the parent node.
class Asura_Physics_Ragdoll_RestPose {
public:
    Asura_Physics_Ragdoll_RestPose() {}
    Asura_AVector3 m_xPosition;                              // +0
    Asura_AMatrix3x3 m_xOrientation;                         // +12
};
typedef char AsuraPhysicsRagdollRestPoseSize[sizeof(Asura_Physics_Ragdoll_RestPose) == 48 ? 1 : -1];

// Two nodes; the direction between them is one of the ragdoll's axes.
class Asura_Physics_Ragdoll_Axis {
public:
    unsigned char m_ucStartNode;
    unsigned char m_ucEndNode;
};

//-----------------------------------------------------------------------------
// Purpose: Ragdoll built from a description; drives the bones of the animation it's attached to.
//-----------------------------------------------------------------------------
class Asura_Physics_Ragdoll {
public:
    Asura_Physics_Ragdoll() {}
    ~Asura_Physics_Ragdoll() {}
    bool IsAsleep() const { return m_bAsleep; }
    void GetRenderingPosition(Asura_Vector_3 &xPosition) const;
    void GetRenderingOrientation(Asura_Matrix_3x3 &xOrientation) const;
    void UpdateAnimation();
    void Update();
    void CheckSleepiness();
    // Last pose of the animation -> drop env cache and all contacts -> stop updating.
    void Sleep()
    {
        UpdateAnimation();
        m_xEnvironmentCache.Flush();
        unsigned int u = m_uNumberOfNodes;
        while (u--) {
            Asura_Physics_Ragdoll_Node &xNode = m_pxNodes[u];
            Asura_Physics_Contact *pxContact;
            while ((pxContact = xNode.GetContact()) != 0)
                xNode.DestroyContact(pxContact);
        }
        m_bAsleep = true;
    }

private:
    void InitialiseFromDescription(const Asura_Physics_Ragdoll_Description &xRagdollDesc, Asura_Animation *pxAnim,
                                   const Asura_Vector_3 &xAnimPos, const Asura_Matrix_3x3 &xAnimOri,
                                   bool bAnimateInitialPositions);
    void SatisfyLinearConstraints();
    void SatisfyAngularConstraints();
    void SatisfyContacts();
    void CheckAnimationData();
    void CollideNodesWithEnvironment();
    void UpdateBoundingBox();

    Asura_Animation *m_pxAnim;                               // +0
    unsigned int m_uNumberOfNodes;                           // +4
    Asura_Physics_Ragdoll_Node *m_pxNodes;                   // +8
    float *m_pfLinearConstraintLengths;                      // +12
    Asura_Physics_Ragdoll_RestPose *m_pxRestPose;            // +16
    unsigned char *m_pucFlags;                               // +20
    Asura_Physics_Ragdoll_Axis m_xXAxis;                     // +24
    Asura_Physics_Ragdoll_Axis m_xYAxis;                     // +26
    const Asura_Physics_Ragdoll_Description *m_pxRagdollDesc;   // +28
    Asura_Bounding_Box m_xBoundingBox;                       // +32
    Asura_Physics_EnvironmentCache m_xEnvironmentCache;      // +56
    bool m_bAsleep;                                          // +96
    float m_fTimeMotionless;                                 // +100
    float m_fTimeInContact;                                  // +104
    float m_fDampingScale;                                   // +108

    static Asura_Vector_3 s_axBonePosSP[45];
    static Asura_Matrix_3x3 s_axBoneOriSP[45];
};
typedef char AsuraPhysicsRagdollSize[sizeof(Asura_Physics_Ragdoll) == 112 ? 1 : -1];

#endif
