#ifndef ASURA_ANIMATION_POSABLE_H
#define ASURA_ANIMATION_POSABLE_H

// The posable animation. The definitions are in Asura_Animation_Posable.cpp.
#include "Asura_Animation.h"
#include "Asura_StreamValueViews.h"   // Asura_Euler_3, Asura_Quat

// Animation whose hip and head can be posed over the playing anims. Each game class supplies its posable bone
// indices.
class Asura_Animation_Posable : public Asura_Animation {
public:
    Asura_Animation_Posable(unsigned int uHashSkin);
    Asura_Animation_Posable(const char *pcSkinName);
    virtual ~Asura_Animation_Posable();
    virtual void Copy(const Asura_Animation *pxSrcAnim, bool bCopySkin, bool bCopyOneShotAnims, bool bCopyAttachments);
    void ResetAllOrientations();
    const Asura_Euler_3 &GetHipOrient() const
    {
        return m_xHipOrient;
    }
    const Asura_Euler_3 &GetHeadOrient() const
    {
        return m_xHeadOrient;
    }
    void SetHipOrient(const Asura_Euler_3 &xOrient) { m_xHipOrient = xOrient; }
    void SetHeadOrientation(const Asura_Euler_3 &xOrient) { m_xHeadOrient = xOrient; }
    virtual const int *GetPosableBoneIndexArray() const = 0;
    virtual void UpdatePosableBones();

protected:
    Asura_Quat Asura_Quat_MultiplyByInverse(const Asura_Quat &q1, const Asura_Quat &q2);
    // The conjugate, which is the inverse of a unit quaternion.
    Asura_Quat Asura_Quat_Invert(const Asura_Quat &q)
    {
        return Asura_Quat(-q.x, -q.y, -q.z, q.w);
    }

    Asura_Euler_3 m_xHipOrient;                             // 0x17C
    Asura_Euler_3 m_xHeadOrient;                            // 0x188
};
typedef char AnimationPosableRetailSize[sizeof(Asura_Animation_Posable) == 404 ? 1 : -1];
#endif
