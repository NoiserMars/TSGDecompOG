// Ragdolls: description tree and ragdoll pool, the verlet update with its constraints and environment contacts, and
// the animation bones the ragdoll drives.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Physics_Ragdoll.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_MempoolFactory_Template.h"
#include "Asura_Physics_Ragdoll_System.h"
#include "Asura_Physics.h"
#include "Asura_Physics_Zone.h"
#include "Asura_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_Tween.h"
#include "Asura_Hierarchy_TweenStore_BoneData.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Vector_3.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_AMatrix3x3.h"
#include "Asura_AVector3.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Sqrt.h"
#include "Asura_Hash.h"
#include "Asura_String.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <class T> inline Asura_TrackingHandlePool_Node<T>::~Asura_TrackingHandlePool_Node()
{
    delete[] m_pxElementPool;
    delete m_pxHandleList;
    delete m_pxNextNode;
}

Asura_TemplateHashTree<Asura_Physics_Ragdoll_Description> Asura_Physics_Ragdoll_System::s_xRagdollDescriptionTree;
Asura_MempoolFactory_Template<Asura_Physics_Ragdoll> Asura_Physics_Ragdoll_System::s_xFactory(16);
Asura_Vector_3 Asura_Physics_Ragdoll::s_axBonePosSP[45];
Asura_Matrix_3x3 Asura_Physics_Ragdoll::s_axBoneOriSP[45];
Asura_AVector3 g_xRagdollForceEffect;

inline void Asura_Hierarchy_TweenStore_BoneData::GetPosition(Asura_Vector_3 &xPosition) const
{
    xPosition = m_xPosition;
}

inline void Asura_Hierarchy_TweenStore_BoneData::GetOrientation(Asura_Matrix_3x3 &xOrientation) const
{
    m_xOrientation.ToMatrix(xOrientation);
}

inline void Asura_Hierarchy_TweenStore_BoneData::SetOrientation(const Asura_Matrix_3x3 &xOrientation)
{
    m_xOrientation.FromMatrix(xOrientation);
}

// New ragdoll from the description, posing the animation at the position and orientation; returns its handle.
int Asura_Physics_Ragdoll_System::CreateRagdoll(const Asura_Physics_Ragdoll_Description &xDescription,
                                                Asura_Animation *pxAnim, const Asura_Vector_3 &xPosition,
                                                const Asura_Matrix_3x3 &xOrientation, bool bWakeUp)
{
    return s_xFactory.CreateInstance();
}

// New named description; 0 if one of that name already exists.
Asura_Physics_Ragdoll_Description *Asura_Physics_Ragdoll_System::CreateNewRagdollDescription(const Asura_String &xName)
{
    if (s_xRagdollDescriptionTree.GetDataByHash(Asura_GetHashID(xName.GetString()), true))
        return 0;
    Asura_Physics_Ragdoll_Description *pxDescription =
        s_xRagdollDescriptionTree.AddNode(Asura_GetHashID(xName.GetString()));
    if (pxDescription)
        pxDescription->SetName(xName.GetString());
    return pxDescription;
}

void Asura_Physics_Ragdoll_System::Initialise()
{
}

void Asura_Physics_Ragdoll_System::Reset()
{
    s_xFactory.Reset();
}

void Asura_Physics_Ragdoll_System::Shutdown()
{
    s_xFactory.Reset();
    s_xRagdollDescriptionTree.Reset();
}

// Steps every ragdoll that is awake.
void Asura_Physics_Ragdoll_System::Update()
{
    Asura_TrackingHandlePool_Iterator<Asura_Physics_Ragdoll> xIt(s_xFactory.GetPool());
    for (xIt.Begin(); !xIt.End(); xIt.Next()) {
        Asura_Physics_Ragdoll *pxRagdoll = xIt.GetCurrentPointer();
        if (!pxRagdoll->IsAsleep()) {
            pxRagdoll->Update();
            pxRagdoll->CheckSleepiness();
        }
    }
}

#pragma dont_inline on
// The ragdoll's position: its root node.
void Asura_Physics_Ragdoll::GetRenderingPosition(Asura_Vector_3 &xPosition) const
{
    xPosition = m_pxNodes[0].m_xPosition;
}

// The ragdoll's orientation, from the directions of its two axes.
void Asura_Physics_Ragdoll::GetRenderingOrientation(Asura_Matrix_3x3 &xOrientation) const
{
    Asura_AVector3 xXAxis = m_pxNodes[m_xXAxis.m_ucEndNode].m_xPosition - m_pxNodes[m_xXAxis.m_ucStartNode].m_xPosition;
    xXAxis.Normalise();
    Asura_AVector3 xYAxis = m_pxNodes[m_xYAxis.m_ucEndNode].m_xPosition - m_pxNodes[m_xYAxis.m_ucStartNode].m_xPosition;
    xYAxis.Normalise();
    Asura_AVector3 xZAxis = xXAxis ^ xYAxis;
    xZAxis.Normalise();
    xYAxis = xZAxis ^ xXAxis;
    xYAxis.Normalise();
    xOrientation.Element[0][0] = xXAxis.GetX();
    xOrientation.Element[1][0] = xXAxis.GetY();
    xOrientation.Element[2][0] = xXAxis.GetZ();
    xOrientation.Element[0][1] = xYAxis.GetX();
    xOrientation.Element[1][1] = xYAxis.GetY();
    xOrientation.Element[2][1] = xYAxis.GetZ();
    xOrientation.Element[0][2] = xZAxis.GetX();
    xOrientation.Element[1][2] = xZAxis.GetY();
    xOrientation.Element[2][2] = xZAxis.GetZ();
}

// Builds the ragdoll's nodes and rest poses from the description and the animation's current pose.
void Asura_Physics_Ragdoll::InitialiseFromDescription(const Asura_Physics_Ragdoll_Description &xRagdollDesc,
                                                      Asura_Animation *pxAnim, const Asura_Vector_3 &xAnimPos,
                                                      const Asura_Matrix_3x3 &xAnimOri, bool bAnimateInitialPositions)
{
    m_pxAnim = pxAnim;
    m_pxRagdollDesc = &xRagdollDesc;
    m_bAsleep = bAnimateInitialPositions;
    m_uNumberOfNodes = xRagdollDesc.m_uNumberOfRagdollNodes;
    m_pxNodes = new Asura_Physics_Ragdoll_Node[m_uNumberOfNodes];
    for (unsigned int u = 0; u < m_uNumberOfNodes; u++) {
        m_pxNodes[u].GetPosition().Zero();
        m_pxNodes[u].SetContact(0);
    }
    m_pxRestPose = new Asura_Physics_Ragdoll_RestPose[m_uNumberOfNodes];
    Asura_Hierarchy_Skin *pxSkin = pxAnim->GetSkin();
    pxAnim->UpdateTimers(-1.0f, false);
    Asura_Hierarchy_Tween *pxTweenStore = pxAnim->GetTweenStore();
    for (unsigned int u = 0; u < m_uNumberOfNodes; u++) {
        unsigned int uBone = xRagdollDesc.m_pxUsedAnimationNodes[u].m_ucAnimationNode;
        Asura_Hierarchy_TweenStore_BoneData &xBoneData = pxTweenStore->GetBoneData(uBone);
        Asura_Matrix_3x3 xBoneOrientation;
        xBoneData.GetOrientation(xBoneOrientation);
        Asura_Vector_3 xBonePosition;
        xBoneData.GetPosition(xBonePosition);
        Asura_Vector_3 xWorldPosition = xBonePosition * xAnimOri + xAnimPos;
        m_pxNodes[u].GetPosition() = xWorldPosition;
        m_pxRestPose[u].m_xOrientation.FromMat3(xBoneOrientation);
        m_pxRestPose[u].m_xPosition = xBonePosition - pxSkin->BoneRestPose[uBone].Position;
        Asura_AVector3 xStart(m_pxNodes[u].GetPosition());
        m_pxNodes[u].GetPrevPosition() = xStart;
    }
}

#pragma dont_inline reset

// Pulls each pair of linked nodes back to their rest length, half the error each.
inline void Asura_Physics_Ragdoll::SatisfyLinearConstraints()
{
    for (unsigned int u = 0; u < m_pxRagdollDesc->GetNumLinearConstraints(); u++) {
        int iStart = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(m_pxRagdollDesc->GetLinearConstraints()[u].m_ucStartNode);
        int iEnd = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(m_pxRagdollDesc->GetLinearConstraints()[u].m_ucEndNode);
        Asura_AVector3 xDisp = m_pxNodes[iStart].m_xPosition - m_pxNodes[iEnd].m_xPosition;
        float fLength = xDisp.NormaliseReturningMagnitude();
        xDisp *= (m_pfLinearConstraintLengths[u] - fLength) / 2.0f;
        m_pxNodes[iStart].m_xPosition += xDisp;
        m_pxNodes[iEnd].m_xPosition -= xDisp;
    }
}

// The box around every node's position this step and last.
inline void Asura_Physics_Ragdoll::UpdateBoundingBox()
{
    m_xBoundingBox.Reset();
    for (unsigned int u = 0; u < m_uNumberOfNodes; u++) {
        Asura_Vector_3 xPrevPosition;
        Asura_Vector_3 xPosition;
        xPosition = m_pxNodes[u].m_xPosition;
        m_xBoundingBox.Set(xPosition);
        xPrevPosition = m_pxNodes[u].m_xPrevPosition;
        m_xBoundingBox.Set(xPrevPosition);
    }
}

// Verlet step of every node (damped once the ragdoll has rested on something for a while), then three rounds of:
// length constraints, contacts, environment collision, angular constraints.
void Asura_Physics_Ragdoll::Update()
{
    bool bInContact = false;
    for (unsigned int u = 0; u < m_uNumberOfNodes; u++) {
        if (m_pxNodes[u].GetContact()) {
            bInContact = true;
            break;
        }
    }
    float fDampingScale = m_fDampingScale;
    if (m_fTimeInContact > 1.0f)
        fDampingScale = m_fDampingScale * (2.0f - m_fTimeInContact);
    for (unsigned int u = 0; u < m_uNumberOfNodes; u++) {
        Asura_Physics_Ragdoll_Node &xNode = m_pxNodes[u];
        Asura_AVector3 xVel = xNode.m_xPosition - xNode.m_xPrevPosition;
        xVel *= fDampingScale;
        if (bInContact && (m_pxRagdollDesc->GetRagdollNodes()[u].m_ucNodeFlags & 1))
            xVel *= 0.5f;
        Asura_AVector3 xNewPosition = xNode.m_xPosition + xVel * Asura_Physics_System::GetTimeCorrectionScale() +
                                      g_xRagdollForceEffect * 1.0f;
        if (u == 0)
            xNewPosition += g_xRagdollForceEffect * 1.0f;
        xNode.m_xPrevPosition = xNode.m_xPosition;
        m_pxNodes[u].m_xPosition = xNewPosition;
        m_pxNodes[u].m_xVelocity = m_pxNodes[u].m_xPosition - m_pxNodes[u].m_xPrevPosition;
    }
    for (unsigned int uIterations = 0; uIterations < 3; uIterations++) {
        SatisfyLinearConstraints();
        SatisfyContacts();
        UpdateBoundingBox();
        m_xEnvironmentCache.Update(m_xBoundingBox, 0.2f);
        CollideNodesWithEnvironment();
        SatisfyAngularConstraints();
    }
}

// Rotates each child node back inside its joint's limits about its parent node.
void Asura_Physics_Ragdoll::SatisfyAngularConstraints()
{
    CheckAnimationData();
    for (unsigned int uConstraint = 0; uConstraint < m_pxRagdollDesc->GetNumAngularConstraints(); uConstraint++) {
        const Asura_Physics_Ragdoll_Description_AngularConstraint &xConstraint =
            m_pxRagdollDesc->GetAngularConstraints()[uConstraint];
        int iParentRagdollNode = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(xConstraint.m_uParentNode);
        int iChildRagdollNode = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(xConstraint.m_uChildNode);
        Asura_AVector3 xDisp = m_pxNodes[iChildRagdollNode].m_xPosition - m_pxNodes[iParentRagdollNode].m_xPosition;
        Asura_AMatrix3x3 xTransposedOri = m_pxRestPose[iParentRagdollNode].m_xOrientation;
        xTransposedOri.Transpose();
        xDisp = xDisp * xTransposedOri;
        Asura_Quat xFromRest;
        {
            Asura_AVector3 xA = m_pxRestPose[iChildRagdollNode].m_xPosition;
            xA.Normalise();
            Asura_AVector3 xB = xDisp;
            xB.Normalise();
            xFromRest.RotationFromAToB(xA, xB);
        }
        bool bConstraintActive = false;
        int iFlags = m_pucFlags[uConstraint];
        float *pfTestYAngle = iFlags == 0 ? &xFromRest.y : &xFromRest.x;
        float *pfTestZAngle = iFlags == 2 ? &xFromRest.y : &xFromRest.z;
        float fTestYAngle = *pfTestYAngle;
        float fTestZAngle = *pfTestZAngle;
        if (fTestYAngle < xConstraint.m_fMinYAngle) {
            fTestYAngle = xConstraint.m_fMinYAngle;
            bConstraintActive = true;
        } else if (fTestYAngle > xConstraint.m_fMaxYAngle) {
            fTestYAngle = xConstraint.m_fMaxYAngle;
            bConstraintActive = true;
        }
        if (fTestZAngle < xConstraint.m_fMinZAngle) {
            fTestZAngle = xConstraint.m_fMinZAngle;
            bConstraintActive = true;
        } else if (fTestZAngle > xConstraint.m_fMaxZAngle) {
            fTestZAngle = xConstraint.m_fMaxZAngle;
            bConstraintActive = true;
        }
        *pfTestYAngle = fTestYAngle;
        *pfTestZAngle = fTestZAngle;
        if (bConstraintActive) {
            xFromRest.w = AsuraPlatformSqrt(1.0f - (xFromRest.x * xFromRest.x + xFromRest.y * xFromRest.y +
                                                    xFromRest.z * xFromRest.z));
            Asura_AMatrix3x3 xM;
            xFromRest.ToMatrix(xM);
            xDisp = m_pxRestPose[iChildRagdollNode].m_xPosition * xM;
            xDisp = xDisp * m_pxRestPose[iParentRagdollNode].m_xOrientation + m_pxNodes[iParentRagdollNode].m_xPosition;
            xDisp = (m_pxNodes[iChildRagdollNode].m_xPosition - xDisp) * 0.25f;
            m_pxNodes[iParentRagdollNode].m_xPosition += xDisp;
            m_pxNodes[iChildRagdollNode].m_xPosition -= xDisp;
        }
    }
}

// Keeps each node on the faces it touches: slides while inside the friction cone, otherwise the contact breaks.
void Asura_Physics_Ragdoll::SatisfyContacts()
{
    for (unsigned int u = 0; u < m_uNumberOfNodes; u++) {
        Asura_Physics_Ragdoll_Node &xNode = m_pxNodes[u];
        Asura_Physics_Contact *pxNext;
        for (Asura_Physics_Contact *pxContact = xNode.GetContact(); pxContact; pxContact = pxNext) {
            const Asura_AVector3 &xVertex0 = Asura_Physics_Environment::GetFaceVertex(pxContact->GetEnvironmentFace(), 0);
            const Asura_AVector3 &xVertex1 = Asura_Physics_Environment::GetFaceVertex(pxContact->GetEnvironmentFace(), 1);
            const Asura_AVector3 &xVertex2 = Asura_Physics_Environment::GetFaceVertex(pxContact->GetEnvironmentFace(), 2);
            Asura_AVector3 xNormal = (xVertex1 - xVertex0) ^ (xVertex2 - xVertex0);
            xNormal.Normalise();
            Asura_AVector3 xOffset = xNode.m_xPosition - pxContact->GetContactPosition();
            float fDistance = -xOffset * xNormal;
            if (fDistance > pxContact->GetMaxPenetration())
                pxContact->SetMaxPenetration(fDistance);
            Asura_AVector3 xSlide = xOffset + xNormal * fDistance;
            if (fDistance < -0.002f) {
                pxContact->SetBrokenStatus(true);
            } else {
                float fFriction = 0.002f + 0.8f * pxContact->GetMaxPenetration();
                if (fFriction * fFriction < xSlide.MagnitudeSquared())
                    pxContact->SetBrokenStatus(true);
                else if (fDistance >= 0.0f)
                    xNode.m_xPosition = pxContact->GetContactPosition();
                else
                    xNode.m_xPosition -= xSlide;
            }
            if (pxContact->IsBroken() && fDistance >= 0.0f)
                xNode.m_xPosition += xNormal * fDistance;
            pxNext = pxContact->m_pxNext;
            if (pxContact->IsBroken())
                xNode.DestroyContact(pxContact);
            else
                pxContact->DecayPenetration();
        }
    }
}

// Tests each node's step against the cached faces it isn't already touching. A node that crossed a face is put back
// on it; one just under a face is pushed out along its normal. Either way, a new contact.
void Asura_Physics_Ragdoll::CollideNodesWithEnvironment()
{
    for (Asura_Physics_EnvironmentCache_Face *pxFace = m_xEnvironmentCache.GetFaceList(); pxFace;
         pxFace = pxFace->m_pxNext) {
        float fDistance;
        bool bFacingTowards;
        const Asura_Physics_EnvironmentCache_Face &xFace = *pxFace;
        const Asura_AVector3 &xVertex0 = Asura_Physics_Environment::GetFaceVertex(xFace.m_uFaceID, 0);
        const Asura_AVector3 &xVertex1 = Asura_Physics_Environment::GetFaceVertex(xFace.m_uFaceID, 1);
        const Asura_AVector3 &xVertex2 = Asura_Physics_Environment::GetFaceVertex(xFace.m_uFaceID, 2);
        Asura_AVector3 xNormal = (xVertex1 - xVertex0) ^ (xVertex2 - xVertex0);
        xNormal.Normalise();
        for (unsigned int u = 0; u < m_uNumberOfNodes; u++) {
            bool bAlreadyInContact = false;
            for (Asura_Physics_Contact *pxContact = m_pxNodes[u].GetContact(); pxContact;
                 pxContact = pxContact->m_pxNext) {
                if (pxFace->m_uFaceID == pxContact->GetEnvironmentFace()) {
                    bAlreadyInContact = true;
                    break;
                }
            }
            if (bAlreadyInContact)
                continue;
            Asura_AVector3 xBase = m_pxNodes[u].m_xPosition - xNormal * 0.15f;
            float fDepth = (xVertex0 - xBase) * xNormal;
            if (fDepth < 0.0f)
                continue;
            Asura_AVector3 xStart = m_pxNodes[u].m_xPrevPosition - xNormal * 0.15f;
            Asura_AVector3 xMovement = xBase - xStart;
            xStart -= xMovement;
            float fLength = xMovement.NormaliseReturningMagnitude();
            float fRayLength = 2.0f * fLength;
            if (fRayLength == 0.0f)
                continue;
            if (xNormal * xMovement <= -0.001f &&
                Asura_Physics_System::RayIntersectsTri(xStart, xMovement, xVertex0, xVertex1, xVertex2, bFacingTowards,
                                                       fDistance, 0.0f) &&
                bFacingTowards && fDistance >= 0.0f && fDistance <= fRayLength) {
                const float &fHitDistance = fDistance;
                Asura_AVector3 xContactPosition = xStart + xMovement * fHitDistance + xNormal * 0.15002f;
                m_pxNodes[u].m_xPosition = xContactPosition;
                Asura_Physics_Contact *pxContact = m_pxNodes[u].CreateContact();
                pxContact->SetContactPosition(xContactPosition);
                pxContact->SetEnvironmentFace(pxFace->m_uFaceID);
                pxContact->SetMaxPenetration(fDepth);
            } else if (Asura_Physics_System::RayIntersectsTri(xBase, xNormal, xVertex0, xVertex1, xVertex2,
                                                              bFacingTowards, fDistance, 0.0f) &&
                       !bFacingTowards && fDistance >= 0.0f && fDistance <= 0.15f) {
                const float &fHitDistance = fDistance;
                Asura_AVector3 xContactPosition = m_pxNodes[u].m_xPosition + xNormal * fHitDistance;
                m_pxNodes[u].m_xPosition = xContactPosition;
                Asura_Physics_Contact *pxContact = m_pxNodes[u].CreateContact();
                pxContact->SetContactPosition(xContactPosition);
                pxContact->SetEnvironmentFace(pxFace->m_uFaceID);
                pxContact->SetMaxPenetration(fDepth);
            }
        }
    }
}

#pragma dont_inline on
// Rebuilds the skeleton's bones from the ragdoll's nodes and refreshes each node's rest orientation from them.
void Asura_Physics_Ragdoll::CheckAnimationData()
{
    Asura_Hierarchy_Skin *pxSkin = m_pxAnim->GetSkin();
    if (!pxSkin)
        return;
    Asura_Matrix_3x3 *pxBoneOri = (Asura_Matrix_3x3 *)s_axBoneOriSP;
    Asura_Vector_3 *pxBonePos = (Asura_Vector_3 *)s_axBonePosSP;
    Asura_AVector3 xXAxis = m_pxNodes[m_xXAxis.m_ucEndNode].GetPosition() - m_pxNodes[m_xXAxis.m_ucStartNode].GetPosition();
    xXAxis.Normalise();
    Asura_AVector3 xYAxis = m_pxNodes[m_xYAxis.m_ucEndNode].GetPosition() - m_pxNodes[m_xYAxis.m_ucStartNode].GetPosition();
    xYAxis.Normalise();
    Asura_AVector3 xZAxis = xXAxis ^ xYAxis;
    xZAxis.Normalise();
    xYAxis = xZAxis ^ xXAxis;
    xYAxis.Normalise();
    pxBoneOri[0].Element[0][0] = xXAxis.GetX();
    pxBoneOri[0].Element[1][0] = xXAxis.GetY();
    pxBoneOri[0].Element[2][0] = xXAxis.GetZ();
    pxBoneOri[0].Element[0][1] = xYAxis.GetX();
    pxBoneOri[0].Element[1][1] = xYAxis.GetY();
    pxBoneOri[0].Element[2][1] = xYAxis.GetZ();
    pxBoneOri[0].Element[0][2] = xZAxis.GetX();
    pxBoneOri[0].Element[1][2] = xZAxis.GetY();
    pxBoneOri[0].Element[2][2] = xZAxis.GetZ();
    Asura_Matrix_3x3 xRootOrientation;
    pxSkin->BoneRestPose[0].Quat.ToMatrix(xRootOrientation);
    pxBoneOri[0] = pxBoneOri[0] * xRootOrientation;
    pxBonePos[0] = m_pxNodes[0].GetPosition();
    Asura_Matrix_3x3 xBoneOrientation;
    for (int i = 1; i < pxSkin->NumberOfBones; i++) {
        int iParent = pxSkin->ParentBone[i];
        pxSkin->BoneRestPose[i].Quat.ToMatrix(xBoneOrientation);
        pxBoneOri[i] = pxBoneOri[iParent] * xBoneOrientation;
        pxBonePos[i] = pxSkin->BoneRestPose[i].Position * pxBoneOri[iParent] + pxBonePos[iParent];
    }
    Asura_Matrix_3x3 xAnimOrientation;
    for (int i = 1; i < pxSkin->NumberOfBones; i++) {
        int iParent = pxSkin->ParentBone[i];
        bool bUseRestPose = true;
        int iNode = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(i);
        if (iNode >= 0) {
            unsigned int uChildAnimationNode = m_pxRagdollDesc->m_pxUsedAnimationNodes[iNode].m_ucChildNodeForOrientation;
            if (uChildAnimationNode) {
                int iChildNode = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(uChildAnimationNode);
                Asura_Vector_3 xRestDirection = pxBonePos[uChildAnimationNode] - pxBonePos[i];
                xRestDirection.Normalise();
                Asura_Vector_3 xDirection;
                xDirection = m_pxNodes[iChildNode].GetPosition() - m_pxNodes[iNode].GetPosition();
                xDirection.Normalise();
                Asura_Quat xRotation;
                xRotation.RotationFromAToB(xRestDirection, xDirection);
                Asura_Matrix_3x3 xRotationMatrix;
                xRotation.ToMatrix(xRotationMatrix);
                pxBoneOri[i] = xRotationMatrix * pxBoneOri[i];
                bUseRestPose = false;
            }
        } else {
            int iMaster = m_pxRagdollDesc->GetMasterOrientationAnimNode(i);
            if (iMaster >= 0) {
                pxBoneOri[i] = pxBoneOri[iMaster];
                bUseRestPose = false;
            }
        }
        if (bUseRestPose) {
            pxSkin->BoneRestPose[i].Quat.ToMatrix(xAnimOrientation);
            pxBoneOri[i] = pxBoneOri[iParent] * xAnimOrientation;
        }
    }
    Asura_Matrix_3x3 xRestOrientation;
    for (int i = 1; i < pxSkin->NumberOfBones; i++) {
        int iParent = pxSkin->ParentBone[i];
        int iNode = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(i);
        if (iNode >= 0) {
            pxSkin->BoneRestPose[i].Quat.ToMatrix(xRestOrientation);
            m_pxRestPose[iNode].m_xOrientation.FromMat3(pxBoneOri[iParent] * xRestOrientation);
        }
    }
}

// Poses the animation's bones from the ragdoll's nodes and hands them to its tween store in world space.
void Asura_Physics_Ragdoll::UpdateAnimation()
{
    if (IsAsleep()) {
        m_pxAnim->IncrementUpdateTimerFrameStamp();
        return;
    }
    m_pxAnim->UpdateTimers(-1.0f, false);
    Asura_Hierarchy_Skin *pxSkin = m_pxAnim->GetSkin();
    if (!pxSkin)
        return;
    Asura_Matrix_3x3 *pxBoneOri = (Asura_Matrix_3x3 *)s_axBoneOriSP;
    Asura_Vector_3 *pxBonePos = (Asura_Vector_3 *)s_axBonePosSP;
    Asura_AVector3 xXAxis = m_pxNodes[m_xXAxis.m_ucEndNode].GetPosition() - m_pxNodes[m_xXAxis.m_ucStartNode].GetPosition();
    xXAxis.Normalise();
    Asura_AVector3 xYAxis = m_pxNodes[m_xYAxis.m_ucEndNode].GetPosition() - m_pxNodes[m_xYAxis.m_ucStartNode].GetPosition();
    xYAxis.Normalise();
    Asura_AVector3 xZAxis = xXAxis ^ xYAxis;
    xZAxis.Normalise();
    xYAxis = xZAxis ^ xXAxis;
    xYAxis.Normalise();
    pxBoneOri[0].Element[0][0] = xXAxis.GetX();
    pxBoneOri[0].Element[1][0] = xXAxis.GetY();
    pxBoneOri[0].Element[2][0] = xXAxis.GetZ();
    pxBoneOri[0].Element[0][1] = xYAxis.GetX();
    pxBoneOri[0].Element[1][1] = xYAxis.GetY();
    pxBoneOri[0].Element[2][1] = xYAxis.GetZ();
    pxBoneOri[0].Element[0][2] = xZAxis.GetX();
    pxBoneOri[0].Element[1][2] = xZAxis.GetY();
    pxBoneOri[0].Element[2][2] = xZAxis.GetZ();
    Asura_Matrix_3x3 xRootOrientation;
    pxSkin->BoneRestPose[0].Quat.ToMatrix(xRootOrientation);
    pxBoneOri[0] = pxBoneOri[0] * xRootOrientation;
    pxBonePos[0] = m_pxNodes[0].GetPosition();
    Asura_Matrix_3x3 xBoneOrientation;
    for (int i = 1; i < pxSkin->NumberOfBones; i++) {
        int iParent = pxSkin->ParentBone[i];
        pxSkin->BoneRestPose[i].Quat.ToMatrix(xBoneOrientation);
        pxBoneOri[i] = pxBoneOri[iParent] * xBoneOrientation;
        pxBonePos[i] = pxSkin->BoneRestPose[i].Position * pxBoneOri[iParent] + pxBonePos[iParent];
    }
    Asura_Matrix_3x3 xAnimOrientation;
    for (int i = 1; i < pxSkin->NumberOfBones; i++) {
        int iParent = pxSkin->ParentBone[i];
        bool bUseRestPoseForOri = true;
        int iNode = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(i);
        if (iNode >= 0) {
            unsigned int uChildAnimationNode = m_pxRagdollDesc->m_pxUsedAnimationNodes[iNode].m_ucChildNodeForOrientation;
            if (uChildAnimationNode) {
                int iChildNode = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(uChildAnimationNode);
                Asura_Vector_3 xRestDirection = pxBonePos[uChildAnimationNode] - pxBonePos[i];
                xRestDirection.Normalise();
                Asura_Vector_3 xDirection;
                xDirection = m_pxNodes[iChildNode].GetPosition() - m_pxNodes[iNode].GetPosition();
                xDirection.Normalise();
                Asura_Quat xRotation;
                xRotation.RotationFromAToB(xRestDirection, xDirection);
                Asura_Matrix_3x3 xRotationMatrix;
                xRotation.ToMatrix(xRotationMatrix);
                pxBoneOri[i] = xRotationMatrix * pxBoneOri[i];
                bUseRestPoseForOri = false;
            }
        } else {
            int iMaster = m_pxRagdollDesc->GetMasterOrientationAnimNode(i);
            if (iMaster >= 0) {
                pxBoneOri[i] = pxBoneOri[iMaster];
                bUseRestPoseForOri = false;
            }
        }
        if (bUseRestPoseForOri) {
            pxSkin->BoneRestPose[i].Quat.ToMatrix(xAnimOrientation);
            pxBoneOri[i] = pxBoneOri[iParent] * xAnimOrientation;
        }
    }
    for (int i = 1; i < pxSkin->NumberOfBones; i++) {
        int iParent = pxSkin->ParentBone[i];
        int iNode = m_pxRagdollDesc->GetRagdollNodeFromAnimationNode(i);
        if (iNode >= 0)
            pxBonePos[i] = m_pxNodes[iNode].GetPosition();
        else
            pxBonePos[i] = pxSkin->BoneRestPose[i].Position * pxBoneOri[iParent] + pxBonePos[iParent];
    }
    Asura_Hierarchy_Tween *pxTween = m_pxAnim->GetTweenStore();
    if (pxTween) {
        for (unsigned int u = 0; u < pxTween->GetNumberOfBones(); u++) {
            Asura_Hierarchy_TweenStore_BoneData &xBoneData = pxTween->GetBoneData(u);
            xBoneData.SetOrientation(*pxBoneOri);
            xBoneData.SetPosition(*pxBonePos);
            pxBoneOri++;
            pxBonePos++;
        }
        pxTween->SetPositionDataValid(true);
        pxTween->SetPositionDataInWorldspace(true);
        m_pxAnim->IncrementUpdateTimerFrameStamp();
    }
    Asura_Hierarchy_System::s_bBonesInWorldspace = true;
}
#pragma dont_inline reset

// Ragdoll sleeps once it has barely moved for half a second, or rested on something for two.
void Asura_Physics_Ragdoll::CheckSleepiness()
{
    float fDist = 0.0f;
    bool bInContact = false;
    for (unsigned int u = 0; u < m_uNumberOfNodes; u++) {
        Asura_AVector3 xDisplacement = m_pxNodes[u].m_xPosition - m_pxNodes[u].m_xPrevPosition;
        fDist += xDisplacement.Magnitude();
        if (m_pxNodes[u].GetContact())
            bInContact = true;
    }
    if (fDist < 0.25f * Asura_Physics_System::GetTimeSlice())
        m_fTimeMotionless += Asura_Physics_System::GetTimeSlice();
    else
        m_fTimeMotionless = 0.0f;
    if (m_fTimeMotionless > 0.5f) {
        Sleep();
    } else {
        if (bInContact)
            m_fTimeInContact += Asura_Physics_System::GetTimeSlice();
        else
            m_fTimeInContact = 0.0f;
        if (m_fTimeInContact > 2.0f)
            Sleep();
    }
}
