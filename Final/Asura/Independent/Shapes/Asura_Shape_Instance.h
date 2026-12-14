#ifndef ASURA_SHAPE_INSTANCE_H
#define ASURA_SHAPE_INSTANCE_H
#include "Asura_StreamValueViews.h"
class Asura_Shape;
class Asura_Animation;
class Asura_SphericalHarmonics_Order2_RGB;
class Asura_LOS_InputData;
class Asura_LOS_OutputData;

// Lighting at a point. Stored static + dynamic irradiance, with flags for which are kept and which are current.
class Asura_Lighting_Solution {
public:
    Asura_Lighting_Solution(bool bKeepStatic, bool bKeepDynamic);
    ~Asura_Lighting_Solution();
    void SetPosition(const Asura_Vector_3 &xPosition);
    void RecalculateLighting(const bool bIncludeStaticLight, const bool bIncludeDynamicLight);
    bool IsStaticValid() const { return m_bStaticValid; }
    Asura_SphericalHarmonics_Order2_RGB *m_pxStoredStaticIrradiance;    // 0x00
    Asura_SphericalHarmonics_Order2_RGB *m_pxStoredDynamicIrradiance;   // 0x04
    Asura_Vector_3 m_xLightingPosition;                                 // 0x08
    unsigned int m_bKeepStatic:1, m_bKeepDynamic:1, m_bStaticValid:1, m_bDynamicValid:1;   // 0x14
};
// Layout checks
typedef char AsuraLightingSolutionSize[sizeof(Asura_Lighting_Solution) == 24 ? 1 : -1];
#define ASURA_LIGHTING_OFFSET(member, offset) \
    typedef char AsuraLighting_##member##_offset[(unsigned)&((Asura_Lighting_Solution *)0)->member == offset ? 1 : -1]
ASURA_LIGHTING_OFFSET(m_pxStoredStaticIrradiance, 0);
ASURA_LIGHTING_OFFSET(m_pxStoredDynamicIrradiance, 4);
ASURA_LIGHTING_OFFSET(m_xLightingPosition, 8);
#undef ASURA_LIGHTING_OFFSET

// Placed instance of a shape (or animated skin). Pos + orientation, modules it's in, ambient colour and alpha,
// which players see it, lighting.
class Asura_Shape_Instance {
public:
    Asura_Shape_Instance();
    virtual ~Asura_Shape_Instance();
    void Platform_SetAmbientRGB(const unsigned char ucA, const unsigned char ucR,
                                const unsigned char ucG, const unsigned char ucB);
    void Platform_SetDefaultAmbientRGB();
    void SetShape(const unsigned int uShapeHashID);
    void SetAnimationPointer(Asura_Animation *pxAnimation);
    void SetSkinAndAnimID(const unsigned int uSkinID, const unsigned int uAnimID, const int iAnimFlags, float fInitialAnimTime);
    void ChangeAnimation(const unsigned int uAnimID, const int iAnimFlags, float fTweenDuration);
    void ChangeAnimation(const unsigned int uAnimID, const int iAnimFlags, float fTweenDuration, float fStartPos, float fEndPos);
    bool IsShape() const;
    void SetNewPosAndOri(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOri);
    void CalculateModuleList();
    void InvalidateModuleList();
    bool IsSphereInFrustum();
    bool ShouldNeverBeRendered() const;
    void Render(unsigned int uCamVisFlags);
    void RenderShadow(const unsigned int uCamVisFlags);
    bool LOSTest(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xOrient,
                 const Asura_LOS_InputData *pxInput, Asura_LOS_OutputData *pxOutput) const;
    unsigned int GetShapeOrSkinHashID() const;
    bool GetMarkerLocationFromHash(unsigned int uHash, Asura_Vector_3 *pxPosition,
                                  Asura_Matrix_3x3 *pxOrientation, bool bWorldSpace, int iIndex) const;
    void SetTextureAnimSequence(unsigned int uSequence);
    void SetTextureAnimSpeed(float fSpeed);
    Asura_Animation *GetAnimation();
    Asura_Animation *GetAnimation() const;
    unsigned int m_uShapeHashID;                   // 0x04
    Asura_Shape *m_pxTheShape;                     // 0x08
    Asura_Animation *m_pxAnimation;                // 0x0C
    Asura_Animation *m_pxParentAnimation;          // 0x10
    int m_iLastKnownModule;                        // 0x14
    unsigned short m_ausModuleList[4];             // 0x18
    Asura_Bounding_Box m_xRotatedDisplacedBB;      // 0x20
    Asura_Vector_3 m_xPos;                         // 0x38
    const Asura_Vector_3 &GetPosition() const { return m_xPos; }
    Asura_Matrix_3x3 m_xOri;                       // 0x44
    const Asura_Matrix_3x3 &GetOrientation() const { return m_xOri; }
    unsigned int m_uAmbientARGB;                   // 0x68
    float m_fAlpha;                                // 0x6C
    float GetAlpha() const { return m_fAlpha; }
    float m_fAnimTimestep;                         // 0x70
    unsigned int m_uFlags;                         // 0x74
    unsigned int m_uIgnoreForThisPlayer;           // 0x78
    unsigned int m_uRenderOnlyForThisPlayer;       // 0x7C
    Asura_Lighting_Solution m_xLightingSolution;   // 0x80
};
// Layout checks
typedef char AsuraShapeInstanceSize[sizeof(Asura_Shape_Instance) == 152 ? 1 : -1];
#define ASURA_SHAPE_INSTANCE_OFFSET(member, offset) \
    typedef char AsuraShapeInstance_##member##_offset[(unsigned)&((Asura_Shape_Instance *)0)->member == offset ? 1 : -1]
ASURA_SHAPE_INSTANCE_OFFSET(m_uShapeHashID, 4);
ASURA_SHAPE_INSTANCE_OFFSET(m_pxTheShape, 8);
ASURA_SHAPE_INSTANCE_OFFSET(m_pxAnimation, 12);
ASURA_SHAPE_INSTANCE_OFFSET(m_pxParentAnimation, 16);
ASURA_SHAPE_INSTANCE_OFFSET(m_iLastKnownModule, 20);
ASURA_SHAPE_INSTANCE_OFFSET(m_ausModuleList, 24);
ASURA_SHAPE_INSTANCE_OFFSET(m_xRotatedDisplacedBB, 32);
ASURA_SHAPE_INSTANCE_OFFSET(m_xPos, 56);
ASURA_SHAPE_INSTANCE_OFFSET(m_xOri, 68);
ASURA_SHAPE_INSTANCE_OFFSET(m_uAmbientARGB, 104);
ASURA_SHAPE_INSTANCE_OFFSET(m_fAlpha, 108);
ASURA_SHAPE_INSTANCE_OFFSET(m_fAnimTimestep, 112);
ASURA_SHAPE_INSTANCE_OFFSET(m_uFlags, 116);
ASURA_SHAPE_INSTANCE_OFFSET(m_uIgnoreForThisPlayer, 120);
ASURA_SHAPE_INSTANCE_OFFSET(m_uRenderOnlyForThisPlayer, 124);
ASURA_SHAPE_INSTANCE_OFFSET(m_xLightingSolution, 128);
#undef ASURA_SHAPE_INSTANCE_OFFSET
#endif
