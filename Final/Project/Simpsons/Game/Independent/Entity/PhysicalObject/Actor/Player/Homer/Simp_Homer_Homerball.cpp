// Soft-body Homerball: 43 points, 120 springs, 80 faces. Per frame the points follow Homer's hierarchy through the
// control positions and get spring, volume, ground and slam forces, then Verlet integration and push-out from the
// environment. Result drives the ball's own hierarchy and its attachments.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Homer_Homerball.h"
#include "Asura_Animation.h"
#include "Asura_AnimationAttachment.h"
#include "Asura_AnimationController.h"
#include "Asura_AnimationController_Animation.h"
#include "Asura_Hierarchy.h"
#include "Asura_Hierarchy_Tween.h"
#include "Asura_Hierarchy_TweenStore_BoneData.h"
#include "Asura_Dynamic_Extents.h"
#include "Asura_Collision_Object.h"
#include "Asura_Physics_Zone.h"
#include "Asura_LOS.h"
#include "Asura_Matrix_3x3.h"
#include "Asura_AVector3.h"
#include "Asura_Maths.h"
#include "Asura_Maths_Scalar.h"
#include "Asura_Quat_FromMatrix.h"
#include "Asura_Timers.h"
#include "Asura_Render.h"
#include "Asura_CommandConsole.h"
#include "Asura_NewArray.h"
#include "Simp_Physics.h"

// Engine-file static; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Rotation part of a matrix.
inline Asura_Quat::Asura_Quat(const Asura_Matrix_3x3 &xMatrix)
{
    FromMatrix(xMatrix);
}

// The springs: pairs of points.
static unsigned char g_aaucEdges[120][2] = {
    {41, 42}, {40, 42}, {39, 42}, {38, 42}, {37, 42}, {40, 41}, {37, 41}, {36, 41}, {35, 41}, {34, 41},
    {39, 40}, {36, 40}, {28, 40}, {27, 40}, {38, 39}, {30, 39}, {29, 39}, {28, 39}, {37, 38}, {32, 38},
    {31, 38}, {30, 38}, {34, 37}, {33, 37}, {32, 37}, {35, 36}, {27, 36}, {26, 36}, {17, 36}, {34, 35},
    {26, 35}, {25, 35}, {33, 34}, {25, 34}, {24, 34}, {32, 33}, {24, 33}, {23, 33}, {31, 32}, {23, 32},
    {22, 32}, {30, 31}, {22, 31}, {21, 31}, {29, 30}, {21, 30}, {20, 30}, {28, 29}, {20, 29}, {19, 29},
    {27, 28}, {19, 28}, {18, 28}, {18, 27}, {17, 27}, {25, 26}, {17, 26}, {16, 26}, {15, 26}, {24, 25},
    {15, 25}, {14, 25}, {23, 24}, {14, 24}, {13, 24}, {22, 23}, {13, 23}, {12, 23}, {21, 22}, {12, 22},
    {11, 22}, {20, 21}, {11, 21}, {10, 21}, {19, 20}, {10, 20}, {9, 20}, {18, 19}, {9, 19}, {8, 19},
    {17, 18}, {8, 18}, {7, 18}, {16, 17}, {7, 17}, {15, 16}, {7, 16}, {6, 16}, {14, 15}, {6, 15},
    {5, 15}, {13, 14}, {5, 14}, {12, 13}, {5, 13}, {4, 13}, {11, 12}, {4, 12}, {10, 11}, {4, 11},
    {3, 11}, {9, 10}, {3, 10}, {8, 9}, {3, 9}, {2, 9}, {7, 8}, {2, 8}, {6, 7}, {2, 7},
    {5, 6}, {2, 6}, {1, 6}, {4, 5}, {1, 5}, {3, 4}, {1, 4}, {2, 3}, {1, 3}, {1, 2}
};
// The faces: triples of points.
static unsigned char g_aaucFaces[80][3] = {
    {40, 41, 42}, {39, 40, 42}, {38, 39, 42}, {37, 41, 42}, {37, 38, 42}, {36, 40, 41}, {35, 36, 41}, {34, 37, 41},
    {34, 35, 41}, {28, 39, 40}, {27, 36, 40}, {27, 28, 40}, {30, 38, 39}, {29, 30, 39}, {28, 29, 39}, {32, 37, 38},
    {31, 32, 38}, {30, 31, 38}, {33, 34, 37}, {32, 33, 37}, {26, 35, 36}, {17, 27, 36}, {17, 26, 36}, {25, 34, 35},
    {25, 26, 35}, {24, 33, 34}, {24, 25, 34}, {23, 32, 33}, {23, 24, 33}, {22, 31, 32}, {22, 23, 32}, {21, 30, 31},
    {21, 22, 31}, {20, 29, 30}, {20, 21, 30}, {19, 28, 29}, {19, 20, 29}, {18, 27, 28}, {18, 19, 28}, {17, 18, 27},
    {16, 17, 26}, {15, 25, 26}, {15, 16, 26}, {14, 24, 25}, {14, 15, 25}, {13, 23, 24}, {13, 14, 24}, {12, 22, 23},
    {12, 13, 23}, {11, 21, 22}, {11, 12, 22}, {10, 20, 21}, {10, 11, 21}, {9, 19, 20}, {9, 10, 20}, {8, 18, 19},
    {8, 9, 19}, {7, 17, 18}, {7, 8, 18}, {7, 16, 17}, {6, 15, 16}, {6, 7, 16}, {5, 14, 15}, {5, 6, 15},
    {5, 13, 14}, {4, 12, 13}, {4, 5, 13}, {4, 11, 12}, {3, 10, 11}, {3, 4, 11}, {3, 9, 10}, {2, 8, 9},
    {2, 3, 9}, {2, 7, 8}, {2, 6, 7}, {1, 5, 6}, {1, 2, 6}, {1, 4, 5}, {1, 3, 4}, {1, 2, 3}
};

const unsigned int Simp_Homer_Homerball::s_auAttachmentSkinHashes[5] = {0x27d8720d, 0x27d575bd, 0x27d575c3, 0xd3d26454, 0xd3d2645a};    // "HomerBall_Head", "HomerBall_ArmL", "HomerBall_ArmR", "HomerBall_ShoeL", "HomerBall_ShoeR"
const unsigned int Simp_Homer_Homerball::s_auAttachmentIDs[5] = {0xc373, 0xc374, 0xc375, 0xc376, 0xc377};
const unsigned int Simp_Homer_Homerball::s_auGIAttachmentSkinHashes[5] = {0xaed487d0, 0xaed18b80, 0xaed18b86, 0x2c5906f1, 0x2c5906f7};    // "HomerBall_GI_Head", "HomerBall_GI_ArmL", "HomerBall_GI_ArmR", "HomerBall_GI_ShoeL", "HomerBall_GI_ShoeR"; "homerball_GI_Head"
const unsigned int Simp_Homer_Homerball::s_auGIAttachmentIDs[5] = {0xc378, 0xc379, 0xc37a, 0xc37b, 0xc37c};
const unsigned int Simp_Homer_Homerball::s_auJapanAttachmentSkinHashes[5] = {0xec0ca4e6, 0xec09a896, 0xec09a89c, 0x96248c9b, 0x96248ca1};    // "HomerBall_Japan_Head", "Homerball_Japan_ArmL", "Homerball_Japan_ArmR", "HomerBall_Japan_ShoeL", "HomerBall_Japan_ShoeR"
const unsigned int Simp_Homer_Homerball::s_auJapanAttachmentIDs[5] = {0xc386, 0xc387, 0xc388, 0xc389, 0xc38a};
const unsigned int Simp_Homer_Homerball::s_auLinkAttachmentSkinHashes[5] = {0x4f72b2f8, 0x4f6fb6a8, 0x4f6fb6ae, 0x9f8040c9, 0x9f8040cf};    // "HomerBall_Link_Head", "Homerball_Link_ArmL", "HomerBall_Link_ArmR", "HomerBall_Link_ShoeL", "HomerBall_Link_ShoeR"; "Homerball_Link_head", "Homerball_Link_ShoeL", "Homerball_Link_ShoeR"
const unsigned int Simp_Homer_Homerball::s_auLinkAttachmentIDs[5] = {0xc37d, 0xc37e, 0xc37f, 0xc380, 0xc381};
static const unsigned int g_auAttachmentMarkerHashes[5] = {0x0030cde0, 0x002dd190, 0x002dd196, 0x0032a01e, 0x0032a024};   // "head", "armL", "armR", "LegL", "LegR"
const unsigned int Simp_Homer_Homerball::s_auAttachmentMovementAnimHashes[5] = {0x76ca199b, 0xfbc493eb, 0x46f74da5, 0, 0};    // "homerball_head_vague_motion", "homerball_armL_vague_motion", "homerball_armR_vague_motion"

static bool dbg_bRenderSprings = false;
static bool dbg_bRenderRadials = false;
static bool dbg_bRenderSkin = true;
static bool dbg_bUseEnvCache = true;

// Frees an array allocated by AsuraNewArray.
template <class T> inline void AsuraDeleteArray(T *pxArray)
{
    if (pxArray)
        delete[] pxArray;
}

// Copies a set of points into world space.
static inline void TransformToWorld(Asura_Vector_3 *pxWorldPositions, const Asura_Vector_3 *pPositions, unsigned int uNumPositions,
                                    const Asura_Matrix_3x3 *pxOrientation, const Asura_Vector_3 *pxPosition)
{
    for (unsigned int i = 0; i < uNumPositions; i++) {
        pxWorldPositions[i] = pPositions[i];
        if (pxOrientation)
            pxWorldPositions[i] = pxWorldPositions[i] * *pxOrientation;
        if (pxPosition)
            pxWorldPositions[i] += *pxPosition;
    }
}

// Draws the springs of a set of points, moved into world space.
static void RenderSprings(const Asura_Vector_3 *pxCentre, const Asura_Matrix_3x3 *pxOri,
                          const Asura_Vector_3 *pPositions, unsigned int uNumPositions)
{
    Asura_Vector_3 *p;
    AsuraNewArray(p, uNumPositions);
    TransformToWorld(p, pPositions, uNumPositions, pxOri, pxCentre);
    for (unsigned int n = 0; n < 120; n++)
        Asura_Render::RenderLine(p[g_aaucEdges[n][0]], p[g_aaucEdges[n][1]], 0xff0000ff);
    if (p)
        AsuraDeleteArray(p);
}

// Draws a line from the centre to each of a set of points, moved into world space.
static void RenderRadials(const Asura_Vector_3 *pxCentre, const Asura_Matrix_3x3 *pxOri,
                          const Asura_Vector_3 *pPositions, unsigned int uNumPositions, const Asura_Vector_3 xCentre)
{
    Asura_Vector_3 *p;
    AsuraNewArray(p, uNumPositions);
    TransformToWorld(p, pPositions, uNumPositions, pxOri, pxCentre);
    unsigned short n = 0;
    while (n < uNumPositions) {
        Asura_Render::RenderLine(xCentre, p[n], 0xff00ff00);
        n++;
    }
    AsuraDeleteArray(p);
}

// Builds the ball from the first 43 bones of a hierarchy and links the costume's attachments to it.
Simp_Homer_Homerball::Simp_Homer_Homerball(unsigned int uSkin) : m_pxHomerballAnimation(0)
{
    m_bFirstFrame = true;
    m_pxHomerballAnimation = new Asura_Animation(uSkin);
    m_transform.m_localFramePosition.Zero();
    m_transform.m_localFrameOrientation.Identity();
    Asura_Vector_3 axPositions[43];
    Asura_Hierarchy_Skin *pxSkin = m_pxHomerballAnimation->GetSkin();
    for (unsigned int i = 0; i < 43; i++)
        axPositions[i] = pxSkin->BoneRestPose[i].Position;
    Create(0.8f, axPositions);
    SetFrameTime(0.0f);
    ApplyTransform();
    for (unsigned int j = 0; j < 43; j++) {
        m_xBones.m_pxPositions[j] = m_xControl.m_pxPositions[j];
        m_xBones.m_pxLastPositions[j] = m_xControl.m_pxPositions[j];
    }
    ClearForces();
    Asura_Hierarchy_Tween *pxTween = m_pxHomerballAnimation->GetTweenStore();
    pxTween->SetNumberOfBones(43);
    const Asura_Collision_Object *pxObject = Asura_Dynamic_Extents::GetCollisionObject(1, 0, 999);
    pxTween->m_xBoundingBox.MinX += pxObject->m_xBoundingBox.MinX;
    pxTween->m_xBoundingBox.MaxX += pxObject->m_xBoundingBox.MaxX;
    pxTween->m_xBoundingBox.MinY += pxObject->m_xBoundingBox.MinY;
    pxTween->m_xBoundingBox.MaxY += pxObject->m_xBoundingBox.MaxY;
    pxTween->m_xBoundingBox.MinZ += pxObject->m_xBoundingBox.MinZ;
    pxTween->m_xBoundingBox.MaxZ += pxObject->m_xBoundingBox.MaxZ;
    for (int k = 0; k < 5; k++) {
        if (uSkin == 0x7f44bbf2) {    // "HomerBall"; "homerball"
            m_pxAttachmentAnimation[k] = new Asura_Animation(s_auAttachmentSkinHashes[k]);
            m_auAttachmentIDs[k] = s_auAttachmentIDs[k];
        } else if (uSkin == 0x5facd84f) {    // "homerball_GI"
            m_pxAttachmentAnimation[k] = new Asura_Animation(s_auGIAttachmentSkinHashes[k]);
            m_auAttachmentIDs[k] = s_auGIAttachmentIDs[k];
        } else if (uSkin == 0xd3506579) {    // "Homerball_Japan"
            m_pxAttachmentAnimation[k] = new Asura_Animation(s_auJapanAttachmentSkinHashes[k]);
            m_auAttachmentIDs[k] = s_auJapanAttachmentIDs[k];
        } else if (uSkin == 0x27da5427) {    // "Homerball_Link"; "homerball_Link"
            m_pxAttachmentAnimation[k] = new Asura_Animation(s_auLinkAttachmentSkinHashes[k]);
            m_auAttachmentIDs[k] = s_auLinkAttachmentIDs[k];
        }
        if (m_pxAttachmentAnimation[k]) {
            bool bLinked = m_pxHomerballAnimation->LinkAnimation(m_pxAttachmentAnimation[k], g_auAttachmentMarkerHashes[k], true,
                                                                 m_auAttachmentIDs[k]);
            m_auAttachmentMovementAnimIDs[k] = 0;
            if (bLinked && s_auAttachmentMovementAnimHashes[k]) {
                m_pxAttachmentAnimation[k]->CreateControllerAnimation(0x581ff49a, 0x10005, 0, 0x581ff49a, 0, 0);    // "Standard_Rest_Anim"
                Asura_AnimationBlend *pxBlend = new Asura_AnimationBlend(0.0f, false);
                if (pxBlend) {
                    Asura_AnimationController_Animation *pxController = m_pxAttachmentAnimation[k]->CreateControllerAnimation(
                        s_auAttachmentMovementAnimHashes[k], 0x10005, 0, s_auAttachmentMovementAnimHashes[k], pxBlend, 0);
                    if (pxController)
                        m_auAttachmentMovementAnimIDs[k] = pxController->m_uControllerHash;
                }
            }
        }
    }
    m_xEnvironmentCache.Reset();
    m_xEnvironmentCache.SetFlagsOfPolysToIgnore(Simp_Physics::GetDefaultFlagsOfPolysToIgnore());
    m_xEnvironmentCache.SetFacesOnly(true);
}

Simp_Homer_Homerball::~Simp_Homer_Homerball()
{
    if (m_xControl.m_pxPositions) {
        delete[] m_xControl.m_pxPositions;
        m_xControl.m_pxPositions = 0;
    }
    if (m_xControl.m_pxTransformedPositions) {
        delete[] m_xControl.m_pxTransformedPositions;
        m_xControl.m_pxTransformedPositions = 0;
    }
    if (m_xBones.m_pxPositions) {
        delete[] m_xBones.m_pxPositions;
        m_xBones.m_pxPositions = 0;
    }
    if (m_xBones.m_pxForces) {
        delete[] m_xBones.m_pxForces;
        m_xBones.m_pxForces = 0;
    }
    if (m_xBones.m_pxLastPositions) {
        delete[] m_xBones.m_pxLastPositions;
        m_xBones.m_pxLastPositions = 0;
    }
    if (m_xBones.m_pxWSPositions) {
        delete[] m_xBones.m_pxWSPositions;
        m_xBones.m_pxWSPositions = 0;
    }
    if (m_xBones.m_pxLastWSPositions) {
        delete[] m_xBones.m_pxLastWSPositions;
        m_xBones.m_pxLastWSPositions = 0;
    }
    if (m_xBones.m_pxPreviousWSPositions) {
        delete[] m_xBones.m_pxPreviousWSPositions;
        m_xBones.m_pxPreviousWSPositions = 0;
    }
    if (m_pxSpringLengths) {
        delete[] m_pxSpringLengths;
        m_pxSpringLengths = 0;
    }
    if (m_pxFaceNormals) {
        delete[] m_pxFaceNormals;
        m_pxFaceNormals = 0;
    }
    delete m_pxHomerballAnimation;
}

#pragma dont_inline on
// Steps the ball one frame towards a new position and orientation and poses its hierarchy from the points.
void Simp_Homer_Homerball::Render(const Asura_Vector_3 xPosition, const Asura_Matrix_3x3 xOrientation,
                                  const unsigned int uGuidToRender, float fSlamSquishCoefficient)
{
    if (m_pxHomerballAnimation) {
        Asura_AnimationAttachment *pxAttachment = m_pxHomerballAnimation->GetFirstAttachment();
        while (pxAttachment) {
            Asura_AnimationAttachment *pxNextAttachment = pxAttachment->GetNextAttachment();
            pxAttachment->Update(-1.0f, false);
            if (pxAttachment->NeedsDeleting())
                pxAttachment->UnlinkAttachment(true);
            pxAttachment = pxNextAttachment;
        }
    }
    m_uGuidToRender = uGuidToRender;
    Asura_Vector_3 xBallPosition(xPosition);
    SetPosition(xBallPosition);
    Asura_Matrix_3x3 xInverseOrientation(xOrientation);
    xInverseOrientation.Transpose();
    if (m_bFirstFrame) {
        m_bFirstFrame = false;
        m_xPosition = m_transform.m_localFramePosition;
        m_xOrientation = xOrientation;
        for (unsigned int i = 0; i < 43; i++) {
            m_xBones.m_pxWSPositions[i] = m_xBones.m_pxPositions[i] * m_xOrientation + m_xPosition;
            m_xBones.m_pxLastWSPositions[i] = m_xBones.m_pxWSPositions[i];
        }
    }
    m_xLastPosition = m_xPosition;
    m_xLastOrientation = m_xOrientation;
    for (unsigned int i = 0; i < 43; i++)
        m_xBones.m_pxPreviousWSPositions[i] = m_xBones.m_pxWSPositions[i];
    m_xPosition = m_transform.m_localFramePosition;
    m_xOrientation = xOrientation;
    float fFrameTime = Asura_Timers::GetGameTimeSlice();
    if (fFrameTime) {
        SetFrameTime(fFrameTime);
        ClearForces();
        m_transform.m_localFrameOrientation = Asura_Quat(xOrientation);
        ApplyTransform();
        SetDownwardLOS();
        ConstructFaceNormals(m_xBones.m_pxWSPositions);
        Velocity(m_frameTime);
        ApplyForces(m_frameTime, fSlamSquishCoefficient);
        IntegrateVerlet(m_frameTime);
        m_xPosition = m_transform.m_localFramePosition;
        Constrain(m_frameTime, fSlamSquishCoefficient);
        for (unsigned int i = 0; i < 43; i++) {
            m_xBones.m_pxPositions[i] = (m_xBones.m_pxWSPositions[i] - m_xPosition) * xInverseOrientation;
            m_xBones.m_pxLastWSPositions[i] = m_xBones.m_pxPreviousWSPositions[i];
            m_xBones.m_pxLastPositions[i] = (m_xBones.m_pxPreviousWSPositions[i] - m_xPosition) * xInverseOrientation;
        }
    }
    ConstructFaceNormals(m_xBones.m_pxWSPositions);
    if (dbg_bRenderSprings)
        RenderSprings(&m_xPosition, &m_xOrientation, m_xBones.m_pxPositions, 43);
    if (dbg_bRenderRadials)
        RenderRadials(&m_xPosition, &m_xOrientation, m_xBones.m_pxPositions, 43, m_transform.m_localFramePosition);
    Asura_Matrix_3x3 xRenderOrientation;
    xRenderOrientation = m_xOrientation;
    Asura_Hierarchy_Tween *pxTweenStore = m_pxHomerballAnimation->GetTweenStore();
    Asura_Hierarchy_TweenStore_BoneData &xRootBone = pxTweenStore->GetBoneData(0);
    xRootBone.SetPosition(m_pxHomerballAnimation->GetSkin()->BoneRestPose[0].Position);
    xRootBone.SetOrientation(m_pxHomerballAnimation->GetSkin()->BoneRestPose[0].Quat);
    for (unsigned int uBone = 1; uBone < pxTweenStore->GetNumberOfBones(); uBone++) {
        Asura_Hierarchy_TweenStore_BoneData &xBone = pxTweenStore->GetBoneData(uBone);
        xBone.SetPosition(m_xBones.m_pxPositions[uBone]);
        xBone.SetOrientation(m_pxHomerballAnimation->GetSkin()->BoneRestPose[uBone].Quat);
    }
    Asura_Matrix_3x3 xRestOrientation;
    for (int iBone = 1; iBone < m_pxHomerballAnimation->GetSkin()->NumberOfBones; iBone++) {
        int iParent = m_pxHomerballAnimation->GetSkin()->ParentBone[iBone];
        Asura_Hierarchy_TweenStore_BoneData &xBone = pxTweenStore->GetBoneData(iBone);
        Asura_Hierarchy_TweenStore_BoneData &xParentBone = pxTweenStore->GetBoneData(iParent);
        m_pxHomerballAnimation->GetSkin()->BoneRestPose[iBone].Quat.ToMatrix(xRestOrientation);
        Asura_Matrix_3x3 xParentOrientation;
        xParentBone.GetOrientation(xParentOrientation);
        Asura_Vector_3 xParentPosition;
        xParentBone.GetPosition(xParentPosition);
        Asura_Matrix_3x3 xBoneOrientation;
        xBone.GetOrientation(xBoneOrientation);
        xBoneOrientation = xParentOrientation * xRestOrientation;
        Asura_Vector_3 xBonePosition;
        xBone.GetPosition(xBonePosition);
        xBone.SetPosition(xBonePosition * xParentOrientation + xParentPosition);
        xBone.SetOrientation(xBoneOrientation);
    }
    Asura_Vector_3 xRenderPosition;
    xRenderPosition = xBallPosition;
    xRenderPosition -= m_pxHomerballAnimation->GetSkin()->BoneRestPose[0].Position;
    xRenderPosition -= m_pxHomerballAnimation->GetSkin()->BoneRestPose[0].Position;
    xRenderPosition.y -= 0.05f;
    if (dbg_bRenderSkin) {
        m_pxHomerballAnimation->UpdateAttachmentLocations();
        m_pxHomerballAnimation->Render(xRenderPosition, xRenderOrientation, 0);
    }
}
#pragma dont_inline reset

// Moves the control points into world space by the local frame.
void Simp_Homer_Homerball::ApplyTransform()
{
    Asura_Matrix_3x3 xTransformationMatrix;
    m_transform.m_localFrameOrientation.ToMatrix(xTransformationMatrix);
    for (unsigned int n = 0; n < 43; n++) {
        m_xControl.m_pxTransformedPositions[n] = m_xControl.m_pxPositions[n] * xTransformationMatrix;
        m_xControl.m_pxTransformedPositions[n] += m_transform.m_localFramePosition;
    }
}

// Unit normal of every face.
void Simp_Homer_Homerball::ConstructFaceNormals(const Asura_Vector_3 *pPositions)
{
    Asura_Vector_3 xEdge0;
    Asura_Vector_3 xEdge1;
    for (unsigned int n = 0; n < 80; n++) {
        xEdge0 = pPositions[g_aaucFaces[n][1]] - pPositions[g_aaucFaces[n][0]];
        xEdge1 = pPositions[g_aaucFaces[n][2]] - pPositions[g_aaucFaces[n][1]];
        xEdge0.Normalise();
        xEdge1.Normalise();
        m_pxFaceNormals[n] = xEdge0 ^ xEdge1;
    }
}

// Allocates the points and springs and takes the rest lengths of the springs.
void Simp_Homer_Homerball::Create(float fRadius, const Asura_Vector_3 *pPositions)
{
    m_fRadius = fRadius;
    m_uFirstCollisionBone = 0;
    m_xControl.m_pxPositions = new Asura_Vector_3[43];
    m_xControl.m_pxTransformedPositions = new Asura_Vector_3[43];
    m_xBones.m_pxPositions = new Asura_Vector_3[43];
    m_xBones.m_pxForces = new Asura_Vector_3[43];
    m_xBones.m_pxLastPositions = new Asura_Vector_3[43];
    m_xBones.m_pxWSPositions = new Asura_Vector_3[43];
    m_xBones.m_pxLastWSPositions = new Asura_Vector_3[43];
    m_xBones.m_pxPreviousWSPositions = new Asura_Vector_3[43];
    m_pxSpringLengths = new float[120];
    m_pxFaceNormals = new Asura_Vector_3[80];
    for (unsigned int i = 0; i < 43; i++)
        m_xControl.m_pxPositions[i] = pPositions[i];
    for (unsigned int j = 0; j < 43; j++)
        m_xBones.m_pxPositions[j] = pPositions[j];
    unsigned int uEdge;
    const unsigned char *pucEdge = g_aaucEdges[0];
    for (uEdge = 0; uEdge < 120; uEdge++, pucEdge += 2)
        m_pxSpringLengths[uEdge] =
            (m_xBones.m_pxPositions[pucEdge[0]] - m_xBones.m_pxPositions[pucEdge[1]]).Magnitude();
}

#pragma auto_inline off
// Nearest hit along a ray among the cached environment faces, up to the given distance.
float Simp_Homer_Homerball::TestAgainstEnvCache(const Asura_AVector3 &xStart, const Asura_AVector3 &xDir, const float fMaxDistance) const
{
    float fDistance = fMaxDistance;
    for (Asura_Physics_EnvironmentCache_Face *pxFace = m_xEnvironmentCache.GetFaceList(); pxFace; pxFace = pxFace->m_pxNext) {
        unsigned int uFaceID = pxFace->m_uFaceID;
        const Asura_AVector3 &xVertex0 = Asura_Physics_Environment::s_xZone.GetFaceVertex(uFaceID, 0);
        const Asura_AVector3 &xVertex1 = Asura_Physics_Environment::s_xZone.GetFaceVertex(uFaceID, 1);
        const Asura_AVector3 &xVertex2 = Asura_Physics_Environment::s_xZone.GetFaceVertex(uFaceID, 2);
        bool bFacing = true;
        float fHit = Asura_Maths::RayIntersectsTri(xStart, xDir, xVertex0, xVertex1, xVertex2, bFacing);
        if (bFacing && fHit > 0.0f)
            fDistance = Asura_Maths::Min(fDistance, fHit);
    }
    return fDistance;
}
#pragma auto_inline reset

// Pushes each point back to where the ray from the centre to it first meets the environment.
void Simp_Homer_Homerball::Collide(const Asura_Vector_3 &xStart, Asura_Vector_3 *pPositions, float fSlamSquishCoefficient)
{
    if (dbg_bUseEnvCache) {
        Asura_Bounding_Box xBB;
        xBB.SetToPoint(xStart);
        xBB.Grow(1.0f);
        m_xEnvironmentCache.Update(xBB, 1.0f);
    }
    Asura_Vector_3 xAdjustedStart = xStart;
    xAdjustedStart.y += 0.1f * fSlamSquishCoefficient;
    Asura_AVector3 xAdjustedStartA(xAdjustedStart);
    for (unsigned int n = 0; n < 43; n++) {
        if (dbg_bUseEnvCache) {
            Asura_AVector3 xDir = Asura_AVector3(pPositions[n]) - xAdjustedStartA;
            float fLength = xDir.NormaliseReturningMagnitude();
            float fDistance = TestAgainstEnvCache(xAdjustedStartA, xDir, fLength);
            pPositions[n] = xAdjustedStartA + xDir * fDistance;
        } else {
            Asura_Vector_3 xDir = pPositions[n] - xAdjustedStart;
            float fLength = xDir.Normalise();
            Asura_LOS_InputData xLOSInput;
            xLOSInput.Initialise(xAdjustedStart, xDir, m_uGuidToRender, fLength);
            xLOSInput.m_uPolyFlagsToIgnore = 4;
            Asura_LOS_OutputData *pxLOSOutput = Asura_LOS::TestAgainstEnvironment(&xLOSInput);
            if (pxLOSOutput->m_bHitEnvironment)
                fLength = pxLOSOutput->m_fDistanceToIntersection;
            fLength = Asura_Maths::Max(fLength, 0.0f);
            pPositions[n] = xAdjustedStart + xDir * fLength;
        }
    }
}

// Moves every point by how far its control point moved, keeping the last positions.
void Simp_Homer_Homerball::Velocity(float fTime)
{
    Asura_Matrix_3x3 xInverseOrient = m_xOrientation;
    xInverseOrient.Transpose();
    for (unsigned int n = 0; n < 43; n++) {
        Asura_Vector_3 xDist = m_xControl.m_pxTransformedPositions[n] - m_xBones.m_pxWSPositions[n];
        m_xBones.m_pxLastWSPositions[n] = m_xBones.m_pxWSPositions[n];
        m_xBones.m_pxLastPositions[n] = m_xBones.m_pxPositions[n];
        m_xBones.m_pxWSPositions[n] += xDist;
        m_xBones.m_pxPositions[n] = (m_xBones.m_pxWSPositions[n] - m_xPosition) * xInverseOrient;
    }
}

// Verlet step. Each point keeps part of its velocity and gains its force.
void Simp_Homer_Homerball::IntegrateVerlet(float fTime)
{
    Asura_Vector_3 xGravity(0.0f, 9.8f, 0.0f);
    Asura_Matrix_3x3 xInverseOrient = m_xOrientation;
    xInverseOrient.Transpose();
    for (unsigned int n = 0; n < 43; n++) {
        Asura_Vector_3 xVelocity = m_xBones.m_pxWSPositions[n] - m_xBones.m_pxLastWSPositions[n];
        xVelocity *= 0.75f;
        Asura_Vector_3 xLastWSPosition = m_xBones.m_pxWSPositions[n];
        Asura_Vector_3 xLastPosition = m_xBones.m_pxPositions[n];
        xVelocity += m_xBones.m_pxForces[n];
        m_xBones.m_pxWSPositions[n] = m_xBones.m_pxLastWSPositions[n] + xVelocity;
        m_xBones.m_pxLastWSPositions[n] = xLastWSPosition;
        m_xBones.m_pxLastPositions[n] = xLastPosition;
        m_xBones.m_pxPositions[n] = (m_xBones.m_pxWSPositions[n] - m_xPosition) * xInverseOrient;
    }
}

void Simp_Homer_Homerball::ClearForces()
{
    for (unsigned int n = 0; n < 43; n++)
        m_xBones.m_pxForces[n].Zero();
}

void Simp_Homer_Homerball::Constrain(float fTime, float fSlamSquishCoefficient)
{
    for (unsigned int uLoop = 0; uLoop < 2; uLoop++)
        Collide(m_xPosition, m_xBones.m_pxWSPositions, fSlamSquishCoefficient);
}

// Volume enclosed by a closed triangle mesh (sum of the face determinants).
static inline float CalculateVolume(const Asura_Vector_3 *pxPositions, const unsigned char (*paucFaces)[3], unsigned int uNumFaces)
{
    float fVolume = 0.0f;
    for (unsigned int uFace = 0; uFace < uNumFaces; uFace++) {
        const Asura_Vector_3 &xA = pxPositions[paucFaces[uFace][0]];
        const Asura_Vector_3 &xB = pxPositions[paucFaces[uFace][1]];
        const Asura_Vector_3 &xC = pxPositions[paucFaces[uFace][2]];
        float fDet = xA.x * (xB.y * xC.z - xB.z * xC.y);
        fDet -= xB.x * (xA.y * xC.z - xA.z * xC.y);
        fDet += xC.x * (xA.y * xB.z - xA.z * xB.y);
        fVolume += Asura_Maths::Abs(fDet);
    }
    return fVolume;
}

// Spring forces, then the ground and slam forces if the ball is on something.
void Simp_Homer_Homerball::ApplyForces(float fTime, float fSlamSquishCoefficient)
{
    float fFrameTimeSquared = 0.0f;
    fFrameTimeSquared = fTime * fTime;
    for (unsigned int uEdge = 0; uEdge < 120; uEdge++) {
        unsigned int uFirst = g_aaucEdges[uEdge][0];
        unsigned int uSecond = g_aaucEdges[uEdge][1];
        Asura_Vector_3 xSpring = m_xBones.m_pxWSPositions[uSecond] - m_xBones.m_pxWSPositions[uFirst];
        float fLength = xSpring.Magnitude();
        if (fLength != 0.0f) {
            Asura_Vector_3 xDirection = xSpring;
            xDirection.Normalise();
            float fStretch = 0.9f * (fLength - m_pxSpringLengths[uEdge]);
            Asura_Vector_3 xForce = xDirection * (fStretch * fFrameTimeSquared);
            m_xBones.m_pxForces[uFirst] += xForce;
            m_xBones.m_pxForces[uSecond] -= xForce;
        }
    }
    float fVolume = CalculateVolume(m_xBones.m_pxLastWSPositions, g_aaucFaces, 80);
    Asura_Vector_3 p(0.0f, 1.0f, 0.0f);
    Asura_Vector_3 *pxOrigin = &m_xDownwardLOSOrigin;
    Asura_Vector_3 xYAxis(0.0f, -1.0f, 0.0f);
    if (m_xDownwardLOS.m_bHitEnvironment || m_xDownwardLOS.m_uHitEntity) {
        Asura_Vector_3 xNormal = m_xDownwardLOS.m_xNormal;
        xNormal.Normalise();
        m_xNormalOfGround = xNormal;
        for (unsigned int n = 0; n < 43; n++) {
            Asura_Vector_3 xDist = m_xBones.m_pxWSPositions[n] - *pxOrigin;
            float fDist = xNormal * xDist;
            if (fDist <= 0.5f) {
                float fForce = (1.0f + fDist) / 1.5f;
                fForce = 1.0f - fForce * fForce;
                Asura_Vector_3 distNorm = xDist;
                distNorm.y = 0.0f;
                distNorm.Normalise();
                distNorm = distNorm * (0.2f * fForce);
                m_xBones.m_pxForces[n] = m_xBones.m_pxForces[n] + distNorm;
            }
            Asura_Vector_3 xSide = m_xBones.m_pxWSPositions[n] - *pxOrigin;
            xSide.y = 0.0f;
            xSide.Normalise();
            float fSideDot = xSide * xDist;
            m_xBones.m_pxForces[n] += xSide * (0.5f * (fSideDot * fSlamSquishCoefficient));
            float fDownDot = xYAxis * xDist;
            m_xBones.m_pxForces[n] += xYAxis * (-0.5f * (fDownDot * fSlamSquishCoefficient));
        }
    }
}

void Simp_Homer_Homerball::AddConsoleCommands()
{
    Asura_CommandConsole::AddVar(L"HomerBall.RenderSprings", &dbg_bRenderSprings, Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.RenderRadials", &dbg_bRenderRadials, Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.RenderSkin", &dbg_bRenderSkin, Asura_CommandConsole::REMOVE_DEFAULT, 0);
    Asura_CommandConsole::AddVar(L"HomerBall.UseEnvCache", &dbg_bUseEnvCache, Asura_CommandConsole::REMOVE_DEFAULT, 0);
}

// Casts the line of sight from the centre straight down.
void Simp_Homer_Homerball::SetDownwardLOS()
{
    m_xDownwardLOSOrigin = m_xPosition;
    Asura_LOS_InputData xLOSInput;
    xLOSInput.Initialise(m_xDownwardLOSOrigin, Asura_Vector_3(0.0f, 1.0f, 0.0f), m_uGuidToRender, 1.3f);
    m_xDownwardLOS = *Asura_LOS::TestAgainstEverything(&xLOSInput);
}

Asura_Vector_3 Simp_Homer_Homerball::GetFloorPosition()
{
    Asura_Vector_3 xDirection(0.0f, 1.0f, 0.0f);
    return m_xDownwardLOSOrigin + xDirection * m_xDownwardLOS.m_fDistanceToIntersection;
}

// Plays each attachment's movement animation, weighted by the ball's speed.
void Simp_Homer_Homerball::UpdateAttachmentAnimations(const Asura_Vector_3 &xVelocity, const Asura_Vector_3 &xPosition)
{
    float fWeight = 0.0f;
    if (!xVelocity.ApproximatelyEquals(Asura_Maths::ZeroVector3, 1e-6f)) {
        fWeight = Asura_Maths::Min(0.1f * xVelocity.Magnitude(), 1.0f);
    }
    for (int i = 0; i < 5; i++) {
        if (m_pxAttachmentAnimation[i]) {
            Asura_AnimationController_Animation *pxController =
                m_pxAttachmentAnimation[i]->GetControllerAnimationFromHash(m_auAttachmentMovementAnimIDs[i]);
            if (pxController) {
                if (fWeight <= 0.001f) {
                    if (pxController->m_eCurrentState != Asura_AnimationController_Animation::PAUSED)
                        pxController->HandleMessage(1, 0);
                } else if (pxController->m_eCurrentState != Asura_AnimationController_Animation::PLAYING) {
                    pxController->HandleMessage(0, 0);
                }
                pxController->SetDuration(1.2f);
                if (pxController->m_pxBlendToPreviousController) {
                    pxController->m_pxBlendToPreviousController->SetWeight(fWeight);
                    m_pxAttachmentAnimation[i]->UpdateTimers(-1.0f, false);
                }
            }
        }
    }
}

void Simp_Homer_Homerball::Reset()
{
    m_bFirstFrame = true;
}
