#ifndef ASURA_TEXTUREANIMATION_H
#define ASURA_TEXTUREANIMATION_H

// Texture animations: sequences of texture frames (UV offsets, material flags) played by controllers.
#include "Asura_StringView.h"
#include "Asura_TemplateHashTree.h"

class Asura_Message;
class Asura_Message_EnvironmentTextureAnimation;
// UV offset a texture animation gives a material's first texture.
class Asura_TextureAnimationOutput {
public:
    Asura_TextureAnimationOutput() : m_fUOffset(0.0f), m_fVOffset(0.0f) {}
    float m_fUOffset;                   // 0x00
    float m_fVOffset;                   // 0x04
};
// Texture animation state for a material: UV offset plus the material flags the frame adds and removes.
class Asura_TextureAnimationOutputComplete {
public:
    float m_fUOffset;                           // 0x00
    float m_fVOffset;                           // 0x04
    unsigned int m_uAddedMaterialFlags;         // 0x08
    unsigned int m_uRemovedMaterialFlags;       // 0x0C
};

// Texture animation player: current sequence, its timer and frame stamp, speed.
class Asura_TextureAnimationController {
    friend class Asura_TextureAnimation;
public:
    Asura_TextureAnimationController();
    void SetSequence(unsigned int uSequence);
    void SetSpeed(float fSpeed) { m_fSpeed = fSpeed; }
    void UpdateTimer(const float fTimeDelta) { m_fTimer += m_fSpeed * fTimeDelta; }

private:
    float m_fTimer;                     // 0x00
    unsigned int m_uFrameStamp;         // 0x04
    unsigned int m_uSequence;           // 0x08
public:
    float m_fSpeed;                     // 0x0C
};
// Texture animation frame: UV offset, time, material flags added and removed.
class Asura_TextureAnimationFrame {
public:
    float m_fU;                                 // 0x00
    float m_fV;                                 // 0x04
    float m_fTime;                              // 0x08
    unsigned int m_uAddedMaterialFlags;         // 0x0C
    unsigned int m_uRemovedMaterialFlags;       // 0x10
};
typedef char AsuraTextureAnimationFrameSize[sizeof(Asura_TextureAnimationFrame) == 20 ? 1 : -1];
// Frame sequence + duration. Can loop, ping-pong, interpolate or play at random.
class Asura_TextureAnimationSequence {
public:
    Asura_TextureAnimationSequence();
    ~Asura_TextureAnimationSequence();

    unsigned int m_uNumberOfFrames;             // 0x00
    Asura_TextureAnimationFrame *m_pxFrames;    // 0x04
    float m_fDuration;                          // 0x08
    union {
        unsigned int m_uFlags;                  // 0x0C
        struct {
            unsigned int m_bLoop : 1;
            unsigned int m_bInterpolate : 1;
            unsigned int m_bRandom : 1;
            unsigned int m_bLoopBackAndForth : 1;
        };
    };
};
typedef char AsuraTextureAnimationSequenceSize[sizeof(Asura_TextureAnimationSequence) == 16 ? 1 : -1];

// Named texture animation with its sequences and its own controller.
class Asura_TextureAnimation {
public:
    Asura_TextureAnimation()
    {
        m_uNumberOfSequences = 0;
        m_pxSequences = 0;
    }
    ~Asura_TextureAnimation();
    bool GetAnimationState(const Asura_TextureAnimationController *pxController, Asura_TextureAnimationOutputComplete *pxOutput) const;
    void SetSequence(unsigned int uSequence) { m_xAnimController.SetSequence(uSequence); }
    void SetSpeed(float fSpeed) { m_xAnimController.SetSpeed(fSpeed); }
    void UpdateGlobalControllerTimer();

    Asura_String m_xName;                                   // 0x00
    unsigned int m_uNumberOfSequences;                      // 0x0C
    Asura_TextureAnimationSequence *m_pxSequences;          // 0x10
private:
    Asura_TextureAnimationController m_xAnimController;     // 0x14
};
typedef char AsuraTextureAnimationSize[sizeof(Asura_TextureAnimation) == 36 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Every texture animation, in a hash tree keyed by name hash; updates their controllers.
//-----------------------------------------------------------------------------
class Asura_TextureAnimation_Handler {
public:
    ~Asura_TextureAnimation_Handler();
    void Reset();
    void Update();
    void Update(const Asura_Message_EnvironmentTextureAnimation *pxData);
private:
    bool UpdateCachedAnimationState(unsigned int uAnimHash, const Asura_TextureAnimationController *pxController);
    static void UpdateAnimationControllersCallback(unsigned int uHash, Asura_TextureAnimation *pxAnim);
public:
    Asura_TextureAnimation *GetAnimationByHash(unsigned int uHash) { return m_xAnimTree.GetDataByHash(uHash, true); }
    bool NewAnimation(const char *pszName, Asura_TextureAnimation *&pxOutputAnim);
    bool GetAnimationState(unsigned int uAnimHash, const Asura_TextureAnimationController *pxController, Asura_TextureAnimationOutput *pxOutput);
    unsigned int GetMaterialFlags(unsigned int uAnimHash, const Asura_TextureAnimationController *pxController, unsigned int uInitialFlags);

private:
    Asura_TemplateHashTree<Asura_TextureAnimation> m_xAnimTree;   // 0x00
};
// Texture-animation system and its one handler.
class Asura_TextureAnimation_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void HandleMessage(const Asura_Message *pxMessage);

    static Asura_TextureAnimation_Handler s_xHandler;
};
// Texture-animation message; optionally changes an animation's sequence and its speed.
class Asura_Message_TextureAnimation {
public:
    union {
        unsigned int m_uFlags;                  // 0x00
        struct {
            unsigned int m_bChangeSequence : 1;
            unsigned int m_bChangeSpeed : 1;
        };
    };
    unsigned int m_uSequence;                   // 0x04
    float m_fSpeed;                             // 0x08
};
typedef char AsuraMessageTextureAnimationSize[sizeof(Asura_Message_TextureAnimation) == 12 ? 1 : -1];

#endif
