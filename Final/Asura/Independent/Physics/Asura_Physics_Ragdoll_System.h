#ifndef ASURA_PHYSICS_RAGDOLL_SYSTEM_H
#define ASURA_PHYSICS_RAGDOLL_SYSTEM_H

// Ragdoll descriptions (animation nodes used, constraints, axes) plus the ragdoll system, which creates them by
// name.
#include "Asura_StringView.h"
template <class T> class Asura_TemplateHashTree;
template <class T> class Asura_MempoolFactory_Template;
class Asura_Chunk_Stream;
class Asura_Physics_Ragdoll;
class Asura_Animation;
class Asura_Vector_3;
class Asura_Matrix_3x3;

// Ragdoll node: animation node, child node used for orientation, flags.
class Asura_Physics_Ragdoll_Description_RagdollNode {
public:
    unsigned char m_ucAnimationNode;
    unsigned char m_ucChildNodeForOrientation;
    unsigned char m_ucNodeFlags;
};

// A distance constraint between two ragdoll nodes.
class Asura_Physics_Ragdoll_Description_LinearConstraint {
public:
    unsigned char m_ucStartNode;
    unsigned char m_ucEndNode;
};

// An angle constraint between a parent and a child node, with Y and Z angle limits.
class Asura_Physics_Ragdoll_Description_AngularConstraint {
public:
    unsigned char m_uParentNode;
    unsigned char m_uChildNode;
    float m_fMinYAngle;
    float m_fMaxYAngle;
    float m_fMinZAngle;
    float m_fMaxZAngle;
};

// An axis of the ragdoll, from one node to another.
class Asura_Physics_Ragdoll_Description_RagdollAxis {
public:
    unsigned char m_ucStartNode;
    unsigned char m_ucEndNode;
};

// A node whose orientation follows a master node.
class Asura_Physics_Ragdoll_Description_SlaveOriNode {
public:
    unsigned char m_ucSlaveNode;
    unsigned char m_ucMasterNode;
};

// Per-animation-node ragdoll flags (used in the ragdoll, damped on contact, slave orientation) plus its ragdoll
// node or master orientation node. Cleared on construction.
class Asura_Physics_Ragdoll_Description_AnimNode {
public:
    Asura_Physics_Ragdoll_Description_AnimNode()
    {
        m_ucFlags = 0;
        m_ucRagdollNode = 0;
    }

    union {
        unsigned char m_ucFlags;
        struct {
            unsigned char m_bNodeUsedInRagdoll : 1;
            unsigned char m_bDampNodeOnContact : 1;
            unsigned char m_bSlaveOrientation : 1;
        };
    };
    union {
        unsigned char m_ucRagdollNode;
        unsigned char m_ucMasterOrientationAnimNode;
    };
};

// Ragdoll description, read from a chunk stream. Holds the ragdoll nodes, linear + angular constraints, X / Y axes,
// slave orientation nodes, per-animation-node flags and the name.
class Asura_Physics_Ragdoll_Description {
    friend class Asura_Physics_Ragdoll;

public:
    Asura_Physics_Ragdoll_Description();
    // Allocates the animation node flags; defined after the destructor in the .cpp.
    void Initialise(unsigned int uNumberOfAnimNodes);
    ~Asura_Physics_Ragdoll_Description();
    void SetAnimNodeFlags();
    int GetRagdollNodeFromAnimationNode(const unsigned int uAnimNode) const;
    int GetMasterOrientationAnimNode(unsigned int uAnimNode) const;
    void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    void SetName(const Asura_String xName) { m_xDescriptionName = xName; }
    unsigned int GetNumLinearConstraints() const { return m_uNumberOfLinearConstraints; }
    unsigned int GetNumAngularConstraints() const { return m_uNumberOfAngularConstraints; }
    Asura_Physics_Ragdoll_Description_RagdollNode *GetRagdollNodes() const { return m_pxUsedAnimationNodes; }
    Asura_Physics_Ragdoll_Description_LinearConstraint *GetLinearConstraints() const { return m_pxLinearConstraints; }
    Asura_Physics_Ragdoll_Description_AngularConstraint *GetAngularConstraints() const { return m_pxAngularConstraints; }

private:
    unsigned int m_uNumberOfAnimNodes;
    unsigned int m_uNumberOfRagdollNodes;
    Asura_Physics_Ragdoll_Description_RagdollNode *m_pxUsedAnimationNodes;
    unsigned int m_uNumberOfLinearConstraints;
    Asura_Physics_Ragdoll_Description_LinearConstraint *m_pxLinearConstraints;
    unsigned int m_uNumberOfAngularConstraints;
    Asura_Physics_Ragdoll_Description_AngularConstraint *m_pxAngularConstraints;
    Asura_Physics_Ragdoll_Description_RagdollAxis m_xXAxis;
    Asura_Physics_Ragdoll_Description_RagdollAxis m_xYAxis;
    unsigned int m_uNumberOfSlaveOriNodes;
    Asura_Physics_Ragdoll_Description_SlaveOriNode *m_pxSlaveOriNodes;
    Asura_Physics_Ragdoll_Description_AnimNode *m_pxAnimNodeFlags;
public:
    Asura_String m_xDescriptionName; // 0x2C the description's name
};
typedef char AsuraRagdollDescriptionSize[sizeof(Asura_Physics_Ragdoll_Description) == 56 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Ragdoll system (static). Creates descriptions by name, updates the ragdolls.
//-----------------------------------------------------------------------------
class Asura_Physics_Ragdoll_System {
public:
    static int CreateRagdoll(const Asura_Physics_Ragdoll_Description &xDescription, Asura_Animation *pxAnim,
                             const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrientation, bool bWakeUp);
    static Asura_Physics_Ragdoll_Description *CreateNewRagdollDescription(const Asura_String &xName);
    static void DebugRender();
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void Update();

private:
    static Asura_TemplateHashTree<Asura_Physics_Ragdoll_Description> s_xRagdollDescriptionTree;
    static Asura_MempoolFactory_Template<Asura_Physics_Ragdoll> s_xFactory;
};

#endif
