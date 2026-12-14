// Ragdoll description: the animation nodes simulated as ragdoll nodes, linear and angular constraints between them,
// slave nodes copying a master's orientation, and two axes. SetAnimNodeFlags builds the per-animation-node lookup.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Physics_Ragdoll_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Physics_Ragdoll_Description::Asura_Physics_Ragdoll_Description()
{
    m_xXAxis.m_ucStartNode = 0;
    m_xXAxis.m_ucEndNode = 0;
    m_xYAxis.m_ucStartNode = 0;
    m_xYAxis.m_ucEndNode = 0;
    m_uNumberOfAnimNodes = 0;
    m_uNumberOfRagdollNodes = 0;
    m_uNumberOfLinearConstraints = 0;
    m_uNumberOfAngularConstraints = 0;
    m_uNumberOfSlaveOriNodes = 0;
    m_pxAnimNodeFlags = 0;
    m_pxUsedAnimationNodes = 0;
    m_pxLinearConstraints = 0;
    m_pxAngularConstraints = 0;
    m_pxSlaveOriNodes = 0;
}

// Sets the node count and allocates the animation nodes. The game never calls it.
void Asura_Physics_Ragdoll_Description::Initialise(unsigned int uNumberOfAnimNodes)
{
    m_uNumberOfAnimNodes = uNumberOfAnimNodes;
    m_pxAnimNodeFlags = new Asura_Physics_Ragdoll_Description_AnimNode[uNumberOfAnimNodes];
}

Asura_Physics_Ragdoll_Description::~Asura_Physics_Ragdoll_Description()
{
    delete[] m_pxAnimNodeFlags;
    delete[] m_pxUsedAnimationNodes;
    delete[] m_pxLinearConstraints;
    delete[] m_pxAngularConstraints;
    delete[] m_pxSlaveOriNodes;
}

void Asura_Physics_Ragdoll_Description::SetAnimNodeFlags()
{
    m_pxAnimNodeFlags = new Asura_Physics_Ragdoll_Description_AnimNode[m_uNumberOfAnimNodes];
    for (unsigned int i = 0; i < m_uNumberOfAnimNodes; i++) {
        m_pxAnimNodeFlags[i].m_bNodeUsedInRagdoll = false;
        m_pxAnimNodeFlags[i].m_bSlaveOrientation = false;
    }
    for (unsigned int i = 0; i < m_uNumberOfRagdollNodes; i++) {
        unsigned int uAnimNode = m_pxUsedAnimationNodes[i].m_ucAnimationNode;
        m_pxAnimNodeFlags[uAnimNode].m_bNodeUsedInRagdoll = true;
        m_pxAnimNodeFlags[uAnimNode].m_ucRagdollNode = i;
    }
    for (unsigned int i = 0; i < m_uNumberOfSlaveOriNodes; i++) {
        unsigned int uAnimNode = m_pxSlaveOriNodes[i].m_ucSlaveNode;
        m_pxAnimNodeFlags[uAnimNode].m_bSlaveOrientation = true;
        m_pxAnimNodeFlags[uAnimNode].m_ucMasterOrientationAnimNode = m_pxSlaveOriNodes[i].m_ucMasterNode;
    }
}

int Asura_Physics_Ragdoll_Description::GetRagdollNodeFromAnimationNode(const unsigned int uAnimNode) const
{
    if (m_pxAnimNodeFlags[uAnimNode].m_bNodeUsedInRagdoll)
        return m_pxAnimNodeFlags[uAnimNode].m_ucRagdollNode;
    return -1;
}

int Asura_Physics_Ragdoll_Description::GetMasterOrientationAnimNode(unsigned int uAnimNode) const
{
    if (m_pxAnimNodeFlags[uAnimNode].m_bSlaveOrientation)
        return m_pxAnimNodeFlags[uAnimNode].m_ucMasterOrientationAnimNode;
    return -1;
}

void Asura_Physics_Ragdoll_Description::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    xStream >> m_uNumberOfAnimNodes;
    xStream >> m_uNumberOfRagdollNodes;
    m_pxUsedAnimationNodes = new Asura_Physics_Ragdoll_Description_RagdollNode[m_uNumberOfRagdollNodes];
    for (unsigned int i = 0; i < m_uNumberOfRagdollNodes; i++) {
        xStream >> m_pxUsedAnimationNodes[i].m_ucAnimationNode;
        xStream >> m_pxUsedAnimationNodes[i].m_ucChildNodeForOrientation;
        xStream >> m_pxUsedAnimationNodes[i].m_ucNodeFlags;
    }
    xStream >> m_uNumberOfLinearConstraints;
    m_pxLinearConstraints = new Asura_Physics_Ragdoll_Description_LinearConstraint[m_uNumberOfLinearConstraints];
    for (unsigned int i = 0; i < m_uNumberOfLinearConstraints; i++) {
        xStream >> m_pxLinearConstraints[i].m_ucStartNode;
        xStream >> m_pxLinearConstraints[i].m_ucEndNode;
    }
    xStream >> m_uNumberOfAngularConstraints;
    m_pxAngularConstraints = new Asura_Physics_Ragdoll_Description_AngularConstraint[m_uNumberOfAngularConstraints];
    for (unsigned int i = 0; i < m_uNumberOfAngularConstraints; i++) {
        xStream >> m_pxAngularConstraints[i].m_uParentNode;
        xStream >> m_pxAngularConstraints[i].m_uChildNode;
        xStream >> m_pxAngularConstraints[i].m_fMinYAngle;
        xStream >> m_pxAngularConstraints[i].m_fMaxYAngle;
        xStream >> m_pxAngularConstraints[i].m_fMinZAngle;
        xStream >> m_pxAngularConstraints[i].m_fMaxZAngle;
    }
    xStream >> m_uNumberOfSlaveOriNodes;
    if (m_uNumberOfSlaveOriNodes)
        m_pxSlaveOriNodes = new Asura_Physics_Ragdoll_Description_SlaveOriNode[m_uNumberOfSlaveOriNodes];
    else
        m_pxSlaveOriNodes = 0;
    for (unsigned int i = 0; i < m_uNumberOfSlaveOriNodes; i++) {
        xStream >> m_pxSlaveOriNodes[i].m_ucMasterNode;
        xStream >> m_pxSlaveOriNodes[i].m_ucSlaveNode;
    }
    xStream >> m_xXAxis.m_ucStartNode;
    xStream >> m_xXAxis.m_ucEndNode;
    xStream >> m_xYAxis.m_ucStartNode;
    xStream >> m_xYAxis.m_ucEndNode;
    SetAnimNodeFlags();
}
