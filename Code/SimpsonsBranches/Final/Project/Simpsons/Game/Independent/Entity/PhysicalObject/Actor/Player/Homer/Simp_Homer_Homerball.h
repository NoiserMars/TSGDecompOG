#ifndef SIMP_HOMER_HOMERBALL_H
#define SIMP_HOMER_HOMERBALL_H

#include "Asura_StreamValueViews.h"   // Asura_Vector_3, Asura_Matrix_3x3, Asura_Quat
#include "Asura_LOS_OutputData.h"
#include "Asura_Physics_EnvironmentCache.h"

class Asura_Animation;
class Asura_AVector3;

// Soft-body Homerball: bones are points joined by springs, driven by forces. Keeps a downward LOS to the
// ground, its environment cache, and the anims of Homer and his attachments inside the ball.
class Simp_Homer_Homerball {
public:
    Simp_Homer_Homerball(unsigned int uSkin);
    static void AddConsoleCommands();
    virtual ~Simp_Homer_Homerball();
    virtual void Render(const Asura_Vector_3, const Asura_Matrix_3x3, const unsigned int, float);
    virtual void Reset();

    void SetFrameTime(float fFrameTime) { m_frameTime = fFrameTime; }
    void SetPosition(const Asura_Vector_3 &xPosition) { m_transform.m_localFramePosition = xPosition; }
    void ApplyTransform();
    void ConstructFaceNormals(const Asura_Vector_3 *pPositions);
    void Create(float fRadius, const Asura_Vector_3 *pPositions);
    float TestAgainstEnvCache(const Asura_AVector3 &xStart, const Asura_AVector3 &xDir, const float fMaxDistance) const;
    void Collide(const Asura_Vector_3 &xStart, Asura_Vector_3 *pPositions, float fSlamSquishCoefficient);
    void Velocity(float fTime);
    void IntegrateVerlet(float fTime);
    void ClearForces();
    void Constrain(float fTime, float fSlamSquishCoefficient);
    void ApplyForces(float fTime, float fSlamSquishCoefficient);
    void SetDownwardLOS();
    Asura_Vector_3 GetFloorPosition();
    void UpdateAttachmentAnimations(const Asura_Vector_3 &xVelocity, const Asura_Vector_3 &xPosition);

    // Attachment tables, one set per costume: attachment skins, their attachment IDs, the markers they hang from,
    // and each one's movement anim.
    static const unsigned int s_auAttachmentSkinHashes[5];
    static const unsigned int s_auAttachmentIDs[5];
    static const unsigned int s_auGIAttachmentSkinHashes[5];
    static const unsigned int s_auGIAttachmentIDs[5];
    static const unsigned int s_auJapanAttachmentSkinHashes[5];
    static const unsigned int s_auJapanAttachmentIDs[5];
    static const unsigned int s_auLinkAttachmentSkinHashes[5];
    static const unsigned int s_auLinkAttachmentIDs[5];
    static const unsigned int s_auAttachmentMovementAnimHashes[5];

    unsigned int m_uFirstCollisionBone;         // 0x04
    float m_fRadius;                            // 0x08
    struct {
        Asura_Vector_3 *m_pxPositions;
        Asura_Vector_3 *m_pxTransformedPositions;
    } m_xControl;                               // 0x0C
    struct {
        Asura_Vector_3 *m_pxLastPositions;
        Asura_Vector_3 *m_pxPositions;
        Asura_Vector_3 *m_pxLastWSPositions;
        Asura_Vector_3 *m_pxWSPositions;
        Asura_Vector_3 *m_pxForces;
        Asura_Vector_3 *m_pxPreviousWSPositions;
    } m_xBones;                                 // 0x14 the soft-body points
    float *m_pxSpringLengths;                   // 0x2C
    Asura_Vector_3 *m_pxFaceNormals;            // 0x30
    Asura_Vector_3 m_xPosition;                 // 0x34
    Asura_Matrix_3x3 m_xOrientation;            // 0x40
    Asura_Vector_3 m_xLastPosition;             // 0x64
    Asura_Matrix_3x3 m_xLastOrientation;        // 0x70
    Asura_Vector_3 m_xNormalOfGround;           // 0x94
    Asura_LOS_OutputData m_xDownwardLOS;        // 0xA0
    Asura_Vector_3 m_xDownwardLOSOrigin;        // 0xC8
    unsigned int m_uGuidToRender;               // 0xD4
    struct {
        Asura_Quat m_localFrameOrientation;
        Asura_Vector_3 m_localFramePosition;
    } m_transform;                              // 0xD8
    float m_frameTime;                          // 0xF4
    Asura_Animation *m_pxHomerballAnimation;    // 0xF8
    Asura_Animation *m_pxAttachmentAnimation[5];   // 0xFC
    unsigned int m_auAttachmentIDs[5];          // 0x110
    unsigned int m_auAttachmentMovementAnimIDs[5];   // 0x124 each attachment's movement controller
    Asura_Physics_EnvironmentCache m_xEnvironmentCache;   // 0x138
    bool m_bFirstFrame;                         // 0x160
};
// Layout checks
typedef char SimpHomerHomerballCacheOffset[(unsigned)&((Simp_Homer_Homerball *)0)->m_xEnvironmentCache == 312 ? 1 : -1];
typedef char SimpHomerHomerballBoolOffset[(unsigned)&((Simp_Homer_Homerball *)0)->m_bFirstFrame == 352 ? 1 : -1];

#endif
