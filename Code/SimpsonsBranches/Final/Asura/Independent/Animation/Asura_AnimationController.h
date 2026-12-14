#ifndef ASURA_ANIMATIONCONTROLLER_H
#define ASURA_ANIMATIONCONTROLLER_H

// The animation controller base and the blend that links two controllers.
class Asura_Animation;
class Asura_AnimationController;
class Asura_Hierarchy_Skin;
class Asura_Hierarchy_Tween;

// Blend between a controller and the one before it. Holds the newer controller's mix-in weight and whether its timer
// syncs to the next controller's.
class Asura_AnimationBlend {
public:
    Asura_AnimationBlend(const float fWeight, const bool bSyncToNext)
        : m_pxNextController(0), m_pxPreviousController(0), m_fWeight(fWeight), m_bSyncToNext(bSyncToNext)
    {
    }
    virtual ~Asura_AnimationBlend();
    virtual void Update(const float fTimeStep, Asura_AnimationController &xPreviousController);
    virtual bool IsTween() const { return false; }
    virtual Asura_AnimationBlend *Duplicate() const;
    void SetWeight(const float fWeight);
    Asura_AnimationController *GetNextController() const { return m_pxNextController; }
    float GetWeight() const { return m_fWeight; }

    Asura_AnimationController *m_pxNextController;      // 0x04
    Asura_AnimationController *m_pxPreviousController;  // 0x08
protected:
    float m_fWeight;                                    // 0x0C
    bool m_bSyncToNext;                                 // 0x10
};
typedef char AnimationBlendSize[sizeof(Asura_AnimationBlend) == 20 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Base of every animation controller (single animations and groups).
//-----------------------------------------------------------------------------
// Has a hash, parent, priority and flags (bit 0: active); blended with its neighbours through Asura_AnimationBlend.
class Asura_AnimationController {
public:
    Asura_AnimationController(const unsigned int uControllerHash, const unsigned int uFlags, const unsigned int uPriority);
    virtual ~Asura_AnimationController();
    virtual void Activate() { m_uFlags |= 1; }
    virtual void Deactivate() { m_uFlags &= ~1; }
    virtual unsigned BlendBoneData(const Asura_Hierarchy_Skin &, unsigned, unsigned, float, Asura_Hierarchy_Tween *) = 0;
    virtual unsigned BlendBoundingBox(const Asura_Hierarchy_Skin &, float, Asura_Hierarchy_Tween *) = 0;
    virtual bool HandleMessage(unsigned, void *) = 0;
    virtual void UpdateTimers(float, bool) = 0;
    virtual bool IsDelta() const = 0;
    virtual bool IsUsingSubsetOfBones() const = 0;
    virtual bool IsFinished() const = 0;
    virtual float GetTimeUntilFinished() const = 0;
    virtual void Duplicate(Asura_Animation *) const = 0;
    void ReplaceBlendToPreviousController(Asura_AnimationBlend *pxNewBlend);
    bool IsActive() const { return m_uFlags & 1; }
    Asura_AnimationBlend *GetBlendToNextController() const { return m_pxBlendToNextController; }
    Asura_AnimationBlend *GetBlendToPreviousController() const { return m_pxBlendToPreviousController; }

    char *m_szName;                                                             // 0x04
    Asura_Animation *m_pxAsuraAnimation;                                        // 0x08
    unsigned m_uControllerHash, m_uParentControllerHash, m_uFlags, m_uPriority; // 0x0C, 0x10, 0x14, 0x18
    Asura_AnimationBlend *m_pxBlendToNextController, *m_pxBlendToPreviousController;   // 0x1C, 0x20
};
typedef char AnimationControllerBaseSize[sizeof(Asura_AnimationController) == 36 ? 1 : -1];

#endif
