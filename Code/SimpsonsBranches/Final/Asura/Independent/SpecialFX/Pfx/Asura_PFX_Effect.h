#ifndef ASURA_PFX_EFFECT_H
#define ASURA_PFX_EFFECT_H

// Particle effects: effect template, effect base, entity effect, effect handler, particle system.
#include "Asura_StreamValueViews.h"
#include "Asura_RandTree.h"
#include "Asura_Graph.h"

class Asura_RGBA;
class Asura_HashTree;

class Asura_PFX_Volume;
class Asura_PFX_Source;
class Asura_Photon;
class Asura_PFX_Effect_SourceProperties;
class Asura_PFX_Effect_SoundProperties;
// Defined in Asura_PFX_Classes.h and Asura_PFX_Templates.h.
class Asura_PFX_Particle;
class Asura_PFX_Particle_Template;
class Asura_PFX_Source_Template;
class Asura_PFX_QueuedRenderCommand;
class Asura_PFX_Entity_Effect;

// Effect template. Sources, photon colour and radius graphs, lifetime, sound, flags (eight of them project flags),
// number of instances.
class Asura_PFX_Effect_Template {
public:
    // Reads the template from a file (defined in Asura_Chunk_PFX.cpp).
    Asura_PFX_Effect_Template(int iFileHandle, int iVersion);
    // Defined in Asura_PFX_Templates.h.
    ~Asura_PFX_Effect_Template();

    unsigned int m_uNumSources;
    Asura_PFX_Effect_SourceProperties *m_pxSources;
    Asura_Graph<Asura_RGBA> m_xPhotonColour;
    Asura_Graph<float> m_xPhotonRadius;
    int m_iPhotonPerParticleSource;
    float m_fLifeTime;
    Asura_PFX_Effect_SoundProperties *m_pxSound;
    unsigned int m_uSoundEvent;
    union {
        struct {
            unsigned int m_bHasPhoton:1, m_bLooping:1, m_bOrderedRender:1, m_bMoveWithEffect:1, m_bAlwaysExport:1,
                m_bHasSound:1, m_bPregenerate:1, m_bSoundLoops:1, m_bParticlePhotons:1, m_bAlwaysOnTop:1,
                m_bUseSoundRadiusAndVolume:1, m_uUnused:13, m_bProjectFlag0:1, m_bProjectFlag1:1, m_bProjectFlag2:1,
                m_bProjectFlag3:1, m_bProjectFlag4:1, m_bProjectFlag5:1, m_bProjectFlag6:1, m_bProjectFlag7:1;
        };
        unsigned int m_uFlags;
    };
    unsigned int m_uNumInstances;
};

enum ASURA_PFX_EFFECT_STATE {
    ASURA_PFX_EFFECT_RUNNING,
    ASURA_PFX_EFFECT_STOPPING,
    ASURA_PFX_EFFECT_STANDBY,
    ASURA_PFX_EFFECT_DESTROYED
};

// Particle render passes.
enum ASURA_PFX_RENDER_TYPE {
    ASURA_PFX_RENDER_TYPE_INVALID = -1,
    ASURA_PFX_RENDER_NORMAL = 0,
    ASURA_PFX_RENDER_HUD = 1,
    ASURA_PFX_RENDER_SKYBOX = 2,
    ASURA_PFX_RENDER_PROJECT = 3,
    ASURA_PFX_RENDER_WATER_DISTORTER = 4,
    NUM_ASURA_PFX_RENDER_TYPES = 5
};

// Base of every particle effect. State, flags and ID, bounding box, scales, the modules it was last seen in, camera
// flags. Derived effects render, update and place themselves.
class Asura_PFX_Effect {
public:
    Asura_PFX_Effect(unsigned short usPFXFlags);
    virtual ~Asura_PFX_Effect();
    virtual void Render() = 0;
    virtual void Update() = 0;
    virtual bool GetCollisionPlane(Asura_Vector_3 *pxPosition, Asura_Vector_3 *pxDirection) const;
    virtual bool GetGravityPosition(Asura_Vector_3 *pxPosition) const;
    virtual Asura_Matrix_3x3 *GetOrientation() const;
    virtual Asura_PFX_Source *GetSource(unsigned int uSourceNum) const;
    void SetIgnoreModuleLinking(bool bIgnore);
    void SetSkyboxEffect(bool bSkybox);
    void SetWaterDistorterEffect(bool bWaterDistorter);
    void RenderParticles(const Asura_PFX_Particle *pxParticles, unsigned int uNumParticles,
                         const Asura_PFX_Particle_Template *pxTemplate, const Asura_RGBA &xLightColour,
                         void *pPlatformRenderData);
    void SetBoundingBox(const Asura_Bounding_Box &xBB);
    // Refreshes the list of modules the effect's box touches.
    void UpdateModuleList();
    // Cameras the effect is visible from this frame (one bit per camera), optionally frustum-tested.
    unsigned int GetCameraFlags(bool bFrustumTest);
    ASURA_PFX_RENDER_TYPE GetRenderType() const;
    void UpdateParticles(Asura_PFX_Particle *pxParticles, unsigned int uNumParticles,
                         const Asura_PFX_Source_Template *pxSourceTemplate,
                         const Asura_PFX_Particle_Template *pxParticleTemplate) const;
    void Platform_RenderParticles(const Asura_PFX_Particle *pxParticles, unsigned int uNumParticles,
                                  const Asura_PFX_Particle_Template *pxTemplate, const Asura_RGBA &xLightColour) const;
    ASURA_PFX_EFFECT_STATE GetState() const { return m_eState; }
    bool IsEntityEffect() const { return (m_usPFXFlags & 0x1000) != 0; }
    const Asura_Vector_3 &GetDelta() const { return m_xDelta; }
    float GetSpeedScale() const { return m_fSpeedScale; }
    float GetSizeScale() const { return m_fSizeScale; }
    void SetSizeScale(float fSizeScale) { m_fSizeScale = fSizeScale; }
    float GetReleaseRateScale() const { return m_fReleaseRateScale; }
    bool IsModuleListValid() const { return m_bModuleListValid; }
    // Moves a source's particles for one time slice (defined in Asura_PFX_Effect_UpdateParticles.cpp).
    static void UpdateParticles(Asura_PFX_Particle *pxParticles, unsigned int uNumParticles,
                                const Asura_PFX_Source_Template *pxSourceTemplate, bool bUseCollisionPlane,
                                const Asura_Vector_3 &xCollisionPosition, const Asura_Vector_3 &xCollisionDirection,
                                bool bUsePointGravity, const Asura_Vector_3 &xGravityPosition, float fSizeScale,
                                float fTimeSlice, float fTurbulencePhase, const Asura_PFX_Particle_Template *pxPcleTemp);

    ASURA_PFX_EFFECT_STATE m_eState;
protected:
    Asura_Vector_3 m_xDelta;
public:
    unsigned short m_usPFXFlags;
private:
    unsigned char m_ucCameraFlags;
    unsigned char m_ucCameraFlagsIgnoringFrustum;
public:
    unsigned int m_uEffectID;
private:
    Asura_Bounding_Box m_xBB;
    float m_fBoundingRadius;
    float m_fSpeedScale;
    float m_fSizeScale;
    float m_fReleaseRateScale;
public:
    int m_iLastKnownModule[4];
    unsigned short m_ausModuleList[16];
private:
    unsigned int m_uCameraFlagsFrameStamp;
public:
    unsigned int m_uRestartFrameNumber;
    unsigned int m_uPrevCalcFrameNumber;
    unsigned int m_uCalcInSuccession;
private:
    unsigned int m_bBoundingBoxValid:1, m_bAbandonModuleList:1, m_bModuleListValid:1;
};

// Effect created from a template at a position and direction. Sources, photons, sound, age, optional collision
// plane, bounding boxes of its movement.
class Asura_PFX_Entity_Effect : public Asura_PFX_Effect {
public:
    Asura_PFX_Entity_Effect(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection, unsigned int uTemplate, const Asura_PFX_Volume *pxVolumeOverride,
                            unsigned short usPFXFlags);
    // Creates an effect and returns its ID.
    static unsigned int Create(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection, unsigned int uTemplate,
                               const Asura_PFX_Volume *pxVolumeOverride, unsigned short usPFXFlags);
    static unsigned int Create(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xDirection, unsigned int uTemplate,
                               const Asura_PFX_Volume *pxVolumeOverride, unsigned short usPFXFlags);
    void Start();
    void Stop(bool bImmediate);
    void SetAge(float fAge);
    void SetCollisionPlane(const Asura_Vector_3 &xPosition, const Asura_Vector_3 &xDirection)
    {
        m_xCollisionPosition = xPosition;
        m_xCollisionDirection = xDirection;
        m_bHasCollisionPlane = true;
    }
    virtual ~Asura_PFX_Entity_Effect();
    virtual void Render();
    virtual void Update();
    virtual bool GetCollisionPlane(Asura_Vector_3 *pxPosition, Asura_Vector_3 *pxDirection) const
    {
        if (pxPosition && pxDirection && m_bHasCollisionPlane) {
            *pxPosition = m_xCollisionPosition;
            *pxDirection = m_xCollisionDirection;
            return true;
        }
        return false;
    }
    virtual bool GetGravityPosition(Asura_Vector_3 *pxPosition) const
    {
        if (pxPosition) {
            *pxPosition = m_xPosition;
            return true;
        }
        return false;
    }
    virtual Asura_Matrix_3x3 *GetOrientation() const { return (Asura_Matrix_3x3 *)&m_xDirection; }
    virtual Asura_PFX_Source *GetSource(unsigned int uSourceNum) const;
    virtual void SetPosition(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 &xDirection, bool bTeleport);
    // NOTE: this overload must stay declared after the virtual SetPosition.
    void SetPosition(const Asura_Vector_3 &xPosition, bool bTeleport);
    void SetOrientation(const Asura_Matrix_3x3 &xOrientation, int iOrientationID);
    // Box every source's particles can reach, relative to the effect (defined in Asura_PFX_Entity_Effect.cpp).
    inline void CalculateBoundingBox();
    void InitialisePhotons(unsigned int uMaxTotalParticles);
    inline void ShutdownPhotons();
    void UpdatePhotons();
    void UpdateSound(float fTimeSlice);
private:
    void SetPosAndOri(const Asura_Vector_3 &xPosition, const Asura_Matrix_3x3 *pxOri, bool bTeleport);
    void OnStart();
    inline void OnFinish();
    void CreateSound();
public:

    Asura_PFX_Effect_Template *m_pxTemplate;
    Asura_Vector_3 m_xPosition;
    Asura_Matrix_3x3 m_xDirection;
    Asura_Vector_3 m_xCollisionPosition;
    Asura_Vector_3 m_xCollisionDirection;
    Asura_Photon **m_ppxPhotons;
    unsigned int m_uCurrentNumberOfPhotons;
    int m_iSoundID;
    float m_fSoundDelay;
    int m_iSoundEventHandle;
    float m_fAge;
    Asura_Bounding_Box m_xRelativeStaticBB;
    Asura_Bounding_Box m_xMovementBB;
    Asura_Bounding_Box m_xPrevMovementBB;
    float m_fMaxParticleLifespan;
    float m_fMovementBBTimer;
    union {
        unsigned int m_uFlags;
        struct {
            unsigned int m_bSourceVolumeOverridden:1, m_bHasCollisionPlane:1, m_bPreserveWhileInactive:1,
                m_bUsingMovementBBs:1, m_bNeedToPregenerate:1;
        };
    };
    Asura_PFX_Source **m_ppxSources;
};

// Effect handler: every live effect, found by ID through a tree, plus the heat-haze sources.
class Asura_PFX_Handler {
public:
    Asura_PFX_Handler();
    ~Asura_PFX_Handler();
    // Empties the tree and forgets the heat-haze sources.
    inline void Reset();
    // Destroys every effect, then resets.
    inline void ClearAllEffects();
    // Updates every effect still running.
    inline void Update();
    // Draws one render pass's effects, destroying finished ones, then the heat haze.
    void Render(ASURA_PFX_RENDER_TYPE eRenderType);
    // Adds a heat-haze source for this frame; false while the sources are being drawn.
    inline bool AddHeatHazeSource(Asura_PFX_Source *pxHeatHazeSource);
    // Draws, then forgets, this frame's heat-haze sources.
    inline void RenderHeatHaze();
    // False once the maximum number of effects is live.
    bool CanCreateEffect() const { return m_uNumEffects < 1024; }
    Asura_PFX_Effect *GetEffect(unsigned int uEffectID);
    // Adds an effect under its ID.
    void RegisterEffect(Asura_PFX_Effect *pxEffect, unsigned int uEffectID);
    // Destroys the effect with this ID.
    void DestroyEffect(unsigned int &uEffectID);
    Asura_PFX_Entity_Effect *GetEntityEffect(unsigned int uEffectID);
    // Stops the entity effect with this ID.
    bool StopEntityEffect(unsigned int uEffectID, bool bImmediate);

private:
    Asura_RandTree<unsigned int> m_xEffectTree;            // 0x0
    unsigned int m_uNumEffects;                            // 0x10
    Asura_PFX_Effect **m_ppxEffects;                       // 0x14
    Asura_PFX_Source *m_apxHeatHazeSources[16];            // 0x18
    unsigned int m_uNumHeatHazeSources;                    // 0x58
};
typedef char AsuraPFXHandlerSize[sizeof(Asura_PFX_Handler) == 0x5c ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Particle system (static service).
//-----------------------------------------------------------------------------
// Effect handler, per-render-pass effect update and render, heat haze, and the effect / source / particle
// templates found by hash.
class Asura_PFX_System {
public:
    static bool CanCreateEffect();
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Update();
    static void Render(ASURA_PFX_RENDER_TYPE eRenderType);
    static void RenderHeatHaze();
    static void ClearAllEffects();
    // Draws every template's queued particles in sorted template order, then empties the queue.
    static void FlushQueue();
    // Platform part: its set-up, render states around the particle passes, and whether it draws heat haze.
    static void Platform_BeginRender();
    static void Platform_EndRender();
    static bool Platform_SupportsHeatHaze();
    static void Platform_Initialise();
    static void Platform_Reset();
    static void Platform_Shutdown();
    static Asura_PFX_Effect_Template *GetEffectTempByHash(unsigned int uHash);
    static Asura_PFX_Particle_Template *GetParticleTempByHash(unsigned int uHash);
    static Asura_PFX_Source_Template *GetSourceTempByHash(unsigned int uHash);
    // Queues a source's particles for the sorted render of their template.
    static void QueueParticles(Asura_PFX_Particle_Template *pxParticleTemp, const Asura_PFX_Particle *pxParticles,
                               unsigned int uNumParticles, const Asura_RGBA &xLightColour, Asura_PFX_Effect *pxEffect,
                               void *pPlatformRenderData);
    // Adds a heat-haze source to the list RenderHeatHaze draws; false if the list is full.
    static bool AddHeatHazeSource(Asura_PFX_Source *pxHeatHazeSource);
    static bool DoesSourceHashExist(unsigned int uNameHash);
    // Number of effect sounds updated this frame.
    static unsigned int s_uNumPFXSounds;
    // Texture for particle templates saved before they named their own.
    static const char *GetParticleTextureName();
    // Each adds a template under its name hash and returns its index, or -1 if it can't be added.
    static int AddParticleTemplate(unsigned int uNameHash, Asura_PFX_Particle_Template *pxTemplate);
    static int AddSourceTemplate(unsigned int uNameHash, Asura_PFX_Source_Template *pxTemplate);
    static int AddEffectTemplate(unsigned int uNameHash, Asura_PFX_Effect_Template *pxTemplate);
    static void ClearAllTemplates();
    static bool CanParticleTemplateBeAdded(unsigned int uNameHash);
    static bool CanSourceTemplateBeAdded(unsigned int uNameHash);
    static bool CanEffectTemplateBeAdded(unsigned int uNameHash);
    static Asura_PFX_Handler s_xHandler;
    // Set while the heat-haze sources are being drawn.
    static bool s_bIsRenderingHeatHazeSources;
    // Render pass being drawn (ASURA_PFX_RENDER_TYPE_INVALID between passes).
    static ASURA_PFX_RENDER_TYPE s_eCurrentRenderType;
    // Queued particle draws (128 commands) and how many are in use.
    static int s_iNumRenderQueueEntries;
    static Asura_PFX_QueuedRenderCommand *s_pxRenderQueue;
    // ID the next effect is registered under.
    static unsigned int s_uNextEffectID;
    // Templates, found by name hash through the trees. Particle templates are also kept sorted: opaque first, grouped by
    // texture.
    static Asura_HashTree s_xParticleTempTree;
    static Asura_HashTree s_xSourceTempTree;
    static Asura_HashTree s_xEffectTempTree;
    static Asura_PFX_Particle_Template **s_ppxParticleTempStorage;
    static Asura_PFX_Source_Template **s_ppxSourceTempStorage;
    static Asura_PFX_Effect_Template **s_ppxEffectTempStorage;
    static Asura_PFX_Particle_Template **s_ppxParticleTempStorageSorted;
    static unsigned int s_uFirstSortedTranslucentTemp;
    static unsigned int s_uNumParticleTemps;
    static unsigned int s_uNumSourceTemps;
    static unsigned int s_uNumEffectTemps;
};

// Layout checks
#define ASURA_PFX_EFFECT_OFFSET(type, member, offset) \
    typedef char AsuraPFXEffect_##member##_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
ASURA_PFX_EFFECT_OFFSET(Asura_PFX_Effect, m_eState, 4);
ASURA_PFX_EFFECT_OFFSET(Asura_PFX_Effect, m_usPFXFlags, 20);
ASURA_PFX_EFFECT_OFFSET(Asura_PFX_Effect, m_uEffectID, 24);
ASURA_PFX_EFFECT_OFFSET(Asura_PFX_Effect, m_uCalcInSuccession, 128);
ASURA_PFX_EFFECT_OFFSET(Asura_PFX_Entity_Effect, m_pxTemplate, 136);
ASURA_PFX_EFFECT_OFFSET(Asura_PFX_Entity_Effect, m_fMovementBBTimer, 312);
ASURA_PFX_EFFECT_OFFSET(Asura_PFX_Entity_Effect, m_ppxSources, 320);
ASURA_PFX_EFFECT_OFFSET(Asura_PFX_Effect_Template, m_uNumInstances, 68);
#undef ASURA_PFX_EFFECT_OFFSET
typedef char AsuraPFXEffectSize[sizeof(Asura_PFX_Effect) == 0x88 ? 1 : -1];
typedef char AsuraPFXEntityEffectSize[sizeof(Asura_PFX_Entity_Effect) == 0x144 ? 1 : -1];
typedef char AsuraPFXEffectTemplateSize[sizeof(Asura_PFX_Effect_Template) == 0x48 ? 1 : -1];

#endif
