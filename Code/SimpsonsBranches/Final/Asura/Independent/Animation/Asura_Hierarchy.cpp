// Hierarchy skins and animations: skin setup / free, rest pose and bounding boxes, collision, marker points, sound
// definitions; an animation's bounding box and movement scale.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_NameTree.h"
#include "Asura_Collision_Box.h"
#include "Asura_CollisionMesh.h"
#include "Asura_Maths.h"
#include "Asura_Random.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Hierarchy_Section::Asura_Hierarchy_Section()
{
    m_pxCollisionMesh = 0;
}

Asura_Hierarchy_Section::~Asura_Hierarchy_Section()
{
    delete m_pxCollisionMesh;
}

Asura_Hierarchy_Skin::Asura_Hierarchy_Skin()
{
    Initialise();
}

void Asura_Hierarchy_Skin::Initialise()
{
    VertexData = 0;
    NormalData = 0;
    SectionData = 0;
    ParentBone = 0;
    m_piMirroredBone = 0;
    BoneRestPose = 0;
    m_pxSectionBoundingBoxData = 0;
    BoneRestPosition = 0;
    BoneRestOrientation = 0;
    NumberOfVertices = 0;
    NumberOfBones = 0;
    NumberOfMarkerPoints = 0;
    MarkerPoint = 0;
    m_pxNextHigherSkin = 0;
    m_pxNextLowerSkin = 0;
    m_fMinDistance = 0.0f;
    m_pxMesh = 0;

    BoneTree = new Asura_NameTree;

    m_fBoundingRadius = 0.0f;
    m_pxCollisionObject = 0;
    m_bHasCollisionBox = false;
    m_bHasCollisionMesh = false;
    m_bHasCustomCollisionBox = false;
    m_iNumberOfSoundDefns = 0;
    m_pxSoundDefns = 0;
}

Asura_Hierarchy_Skin::~Asura_Hierarchy_Skin()
{
    Shutdown();
}

void Asura_Hierarchy_Skin::Shutdown()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_ANIMATION);

    delete m_pxNextLowerSkin;

    if (VertexData) { delete[] VertexData; VertexData = 0; }
    if (NormalData) { delete[] NormalData; NormalData = 0; }
    delete BoneTree;

    // A lower detail skin shares its root skin's bones, sections and marker points.
    if (m_pxNextHigherSkin == 0) {
        if (SectionData) { delete[] SectionData; SectionData = 0; }
        if (ParentBone) { delete[] ParentBone; ParentBone = 0; }
        if (m_piMirroredBone) { delete[] m_piMirroredBone; m_piMirroredBone = 0; }
        if (BoneRestPose) { delete[] BoneRestPose; BoneRestPose = 0; }
        if (m_pxSectionBoundingBoxData) { delete[] m_pxSectionBoundingBoxData; m_pxSectionBoundingBoxData = 0; }
        if (BoneRestPosition) { delete[] BoneRestPosition; BoneRestPosition = 0; }
        if (BoneRestOrientation) { delete[] BoneRestOrientation; BoneRestOrientation = 0; }
        if (MarkerPoint) { delete[] MarkerPoint; MarkerPoint = 0; }
    }

    if (m_bHasCollisionBox) delete (Asura_Collision_Box *)m_pxCollisionObject;
    if (m_bHasCollisionMesh) delete (Asura_CollisionMesh *)m_pxCollisionObject;

    if (m_pxSoundDefns) { delete[] m_pxSoundDefns; m_pxSoundDefns = 0; }

    Asura_ResourceAllocator::PopResource();
}

// Marker point pos and orientation in the skin's rest pose.
bool Asura_Hierarchy_Skin::GetMarkerPositionInRestPose(unsigned int uHash, Asura_Vector_3 *pxPosition,
                                                       Asura_Matrix_3x3 *pxOrientation) const
{
    int iIndex = -1;
    if (GetMarkerPointIndex(uHash, iIndex)) {
        int iBone = MarkerPoint[iIndex].BoneIndex;
        if (iBone == -1) {
            if (pxPosition) *pxPosition = MarkerPoint[iIndex].Position;
            if (pxOrientation) *pxOrientation = MarkerPoint[iIndex].Matrix;
        } else {
            Asura_Matrix_3x3 xBoneOrientation = BoneRestOrientation[iBone];
            xBoneOrientation.Transpose();
            if (pxPosition) *pxPosition = BoneRestPosition[iBone] + MarkerPoint[iIndex].Position * xBoneOrientation;
            if (pxOrientation) *pxOrientation = xBoneOrientation * MarkerPoint[iIndex].Matrix;
        }
        return true;
    }
    return false;
}

// Places a bone and its children (recursively) in the rest pose.
void Asura_Hierarchy_Skin::CalcRestPoseBone(int bone, const Asura_Matrix_3x3 &parentMat, const Asura_Vector_3 &parentPos)
{
    Asura_Matrix_3x3 boneMat;
    BoneRestPose[bone].Quat.ToMatrix(boneMat);
    boneMat = parentMat * boneMat;

    Asura_Vector_3 ps = BoneRestPose[bone].Position;
    ps = parentPos + ps * parentMat;

    BoneRestPosition[bone] = ps;
    BoneRestOrientation[bone] = boneMat;
    BoneRestOrientation[bone].Transpose();

    for (int i = 1; i < NumberOfBones; i++) {
        if (ParentBone[i] == bone) {
            CalcRestPoseBone(i, boneMat, ps);
        }
    }
}

void Asura_Hierarchy_Skin::CalculateRestPose()
{
    Asura_Hierarchy_System::s_pxSkin = this;
    CalcRestPoseBone(0, Asura_Maths::IdentityMatrix3x3, Asura_Maths::ZeroVector3);
}

// Skin's bounding box from its section boxes, in the rest pose or the current bone positions.
void Asura_Hierarchy_Skin::SetupBB(bool bUseRestPose)
{
    if (m_pxSectionBoundingBoxData) {
        m_xBB.Reset();
        bool bBoxSet = false;

        const Asura_Matrix_3x3 *pxOri = bUseRestPose ? BoneRestOrientation : Asura_Hierarchy_System::s_axBoneOri;
        const Asura_Vector_3 *pxPos = bUseRestPose ? BoneRestPosition : Asura_Hierarchy_System::s_axBonePos;

        Asura_Bounding_Box xTmpBB;
        for (int i = IsSkinnedModel(); i < NumberOfBones; i++) {
            const Asura_Hierarchy_SectionBoundingBox &xNextSectionBB = m_pxSectionBoundingBoxData[i];
            if (xNextSectionBB.m_uValid) {
                if (bUseRestPose) {
                    Asura_Matrix_3x3 xInvMat = pxOri[i];
                    xInvMat.Transpose();
                    xTmpBB.FromOBB(xNextSectionBB.m_xBB, xInvMat, false);
                } else {
                    xTmpBB.FromOBB(xNextSectionBB.m_xBB, pxOri[i], false);
                }
                xTmpBB.Displace(pxPos[i]);
                bBoxSet = true;
                m_xBB.Set(xTmpBB);
            }
        }

        if (!bBoxSet) m_xBB.Zero();

        if (!bUseRestPose) {
            if (Asura_Hierarchy_System::s_bBonesInWorldspace)
                m_xBB.Displace(-*Asura_Hierarchy_System::s_pxPos);
            else
                m_xBB.FromOBB(m_xBB, *Asura_Hierarchy_System::s_pxOri, false);
        }

        m_fBoundingRadius = m_xBB.CalculateRadius();

        if (!m_pxCollisionObject) {
            m_bHasCollisionBox = true;
            m_pxCollisionObject = new Asura_Collision_Box(m_xBB);
        } else if (m_bHasCollisionBox && !m_bHasCustomCollisionBox) {
            ((Asura_Collision_Box *)m_pxCollisionObject)->ChangeBB(m_xBB);
        }
    }
}

// A lower detail skin uses its root skin's bones, rest pose, marker points and sections.
void Asura_Hierarchy_Skin::CopyFromRootSkin(const Asura_Hierarchy_Skin *pxRootSkin)
{
    NumberOfBones = pxRootSkin->NumberOfBones;
    ParentBone = pxRootSkin->ParentBone;
    m_piMirroredBone = pxRootSkin->m_piMirroredBone;
    BoneRestPose = pxRootSkin->BoneRestPose;
    BoneRestPosition = pxRootSkin->BoneRestPosition;
    BoneRestOrientation = pxRootSkin->BoneRestOrientation;
    NumberOfMarkerPoints = pxRootSkin->NumberOfMarkerPoints;
    MarkerPoint = pxRootSkin->MarkerPoint;
    SectionData = pxRootSkin->SectionData;
}

void Asura_Hierarchy_Anim::SetBB(const Asura_Bounding_Box *pxBB)
{
    if (pxBB) {
        if (!m_pxBB)
            m_pxBB = new Asura_Bounding_Box;
        *m_pxBB = *pxBB;
        m_fBoundingRadius = m_pxBB->CalculateRadius();
    } else if (m_pxBB) {
        delete m_pxBB;
        m_pxBB = 0;
        m_fBoundingRadius = 0.0f;
    }
}

// The movement is scaled by the second bone when the first is a short root bone.
void Asura_Hierarchy_Anim::DetermineMovementScaleBone()
{
    m_iBoneForMovementScale = 0;
    if (BoneLengths && NumberOfBones >= 2) {
        if (BoneLengths[0] < 0.1f && BoneLengths[1] > BoneLengths[0])
            m_iBoneForMovementScale = 1;
    }
}

// Skin bone length over the animation's, for scaling the movement.
float Asura_Hierarchy_Anim::GetMovementScale(const Asura_Hierarchy_Skin *pxSkin) const
{
    if (pxSkin && BoneLengths && BoneLengths[m_iBoneForMovementScale] > 0.01f &&
        m_iBoneForMovementScale < pxSkin->NumberOfBones)
        return pxSkin->BoneRestPose[m_iBoneForMovementScale].Position.Magnitude() / BoneLengths[m_iBoneForMovementScale];
    return 1.0f;
}

Asura_Collision_Object *Asura_Hierarchy_Skin::GetCollisionObject() const
{
    return m_pxCollisionObject;
}

const Asura_Bounding_Box &Asura_Hierarchy_Skin::GetCollisionBB() const
{
    return m_pxCollisionObject ? m_pxCollisionObject->GetBoundingBox() : m_xBB;
}

// Replaces the collision with a custom box.
void Asura_Hierarchy_Skin::SetCollisionBB(const Asura_Bounding_Box &xBB)
{
    if (m_bHasCollisionBox) delete (Asura_Collision_Box *)m_pxCollisionObject;
    if (m_bHasCollisionMesh) delete (Asura_CollisionMesh *)m_pxCollisionObject;

    m_bHasCollisionBox = true;
    m_bHasCustomCollisionBox = true;
    m_bHasCollisionMesh = false;

    m_pxCollisionObject = new Asura_Collision_Box(xBB);
}

// Replaces the collision with a mesh.
void Asura_Hierarchy_Skin::SetCollisionMesh(Asura_CollisionMesh *pxCollMesh)
{
    if (m_bHasCollisionBox) delete (Asura_Collision_Box *)m_pxCollisionObject;
    if (m_bHasCollisionMesh) delete (Asura_CollisionMesh *)m_pxCollisionObject;

    m_bHasCollisionBox = false;
    m_bHasCustomCollisionBox = false;
    m_bHasCollisionMesh = true;

    m_pxCollisionObject = pxCollMesh;
}

// Finds a sound definition by animation sound ID in a sorted table. If several share the ID, one is picked at random.
static const Asura_Hierarchy_Sound *GetSoundPropertiesFromAnimSoundIDMain(int iNumberOfSoundDefns,
                                                                          const Asura_Hierarchy_Sound *pxSoundDefns,
                                                                          int iAnimSoundID)
{
    if (iNumberOfSoundDefns) {
        int iMax = iNumberOfSoundDefns;
        int iMin = 0;
        int iCurrent = iNumberOfSoundDefns / 2;

        do {
            if (iAnimSoundID == pxSoundDefns[iCurrent].m_iAnimSoundID)
                break;
            if (pxSoundDefns[iCurrent].m_iAnimSoundID > iAnimSoundID)
                iMax = iCurrent;
            if (pxSoundDefns[iCurrent].m_iAnimSoundID <= iAnimSoundID)
                iMin = iCurrent;
            iCurrent = (iMin + iMax) / 2;
        } while (iCurrent != iMin);

        if (iAnimSoundID == pxSoundDefns[iCurrent].m_iAnimSoundID) {
            int iFirst = iCurrent;
            while (iFirst > 0 && iAnimSoundID == pxSoundDefns[iFirst - 1].m_iAnimSoundID)
                iFirst--;
            int iLast = iCurrent;
            while (iLast < iNumberOfSoundDefns - 1 && iAnimSoundID == pxSoundDefns[iLast + 1].m_iAnimSoundID)
                iLast++;

            if (iFirst != iLast)
                iCurrent = iFirst + Asura_Random::GetIntU() % (iLast + 1 - iFirst);

            return &pxSoundDefns[iCurrent];
        }
    }
    return 0;
}

const Asura_Hierarchy_Sound *Asura_Hierarchy_Skin::GetSoundPropertiesFromAnimSoundID(int iAnimSoundID) const
{
    if (m_iNumberOfSoundDefns)
        return GetSoundPropertiesFromAnimSoundIDMain(m_iNumberOfSoundDefns, m_pxSoundDefns, iAnimSoundID);
    return 0;
}

const Asura_Hierarchy_Sound *Asura_Hierarchy_Anim::GetSoundPropertiesFromAnimSoundID(int iAnimSoundID) const
{
    if (m_iNumberOfSoundDefns)
        return GetSoundPropertiesFromAnimSoundIDMain(m_iNumberOfSoundDefns, m_pxSoundDefns, iAnimSoundID);
    return 0;
}

// Mirrors a bone's rotation and position, unless it or one of its parents maps onto another bone.
void Asura_Hierarchy_Skin::ApplyMirroring(int iBone, bool bDeltaAnim, Asura_Quat &xQuat, Asura_Vector_3 &xPos) const
{
    if (m_piMirroredBone && m_piMirroredBone[iBone] == iBone) {
        int iParent = ParentBone[iBone];
        while (iParent != 0) {
            if (m_piMirroredBone[iParent] != iParent)
                return;
            iParent = ParentBone[iParent];
        }
    }

    xQuat.y = -xQuat.y;
    xQuat.z = -xQuat.z;
    xPos.x = -xPos.x;
}
