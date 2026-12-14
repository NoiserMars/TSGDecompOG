#ifndef ASURA_RUMBLE_SYSTEM_H
#define ASURA_RUMBLE_SYSTEM_H

// Controller rumble. Templates, active HUD (per-player) and world (positional) rumbles, pooled rumble definitions
// with their steps, and the rumble system.
#include "Asura_Vector_3.h"
class Asura_Platform_Rumble;

// HUD rumble template. Platform rumble, strength at full and at zero envelope, time scale, play count. Create
// fills it in place.
class Asura_HUDRumble_Template {
public:
    void Create(Asura_Platform_Rumble *pxRumble, float fFullStrength, float fBaseStrength, float fTimeScale,
                int iPlayCount);
    float m_fFullStrength;                    // 0x0
    float m_fBaseStrength;                    // 0x4
    float m_fTimeScale;                       // 0x8
    int m_iPlayCount;                         // 0xC
    Asura_Platform_Rumble *m_pxPlatformRumble;   // 0x10
};

// World rumble template = HUD template fields + outer radius (no rumble beyond) + inner radius (full strength
// inside).
class Asura_WorldRumble_Template {
public:
    void Create(Asura_Platform_Rumble *pxRumble, float fFullStrength, float fBaseStrength, float fTimeScale,
                int iPlayCount, float fOuterRadius, float fInnerRadius);
    float m_fFullStrength;                    // 0x0
    float m_fBaseStrength;                    // 0x4
    float m_fTimeScale;                       // 0x8
    int m_iPlayCount;                         // 0xC
    Asura_Platform_Rumble *m_pxPlatformRumble;   // 0x10
    float m_fOuterRadius;                     // 0x14
    float m_fInnerRadius;                     // 0x18
};

typedef char AsuraHUDRumbleTemplateSize[sizeof(Asura_HUDRumble_Template) == 20 ? 1 : -1];
typedef char AsuraWorldRumbleTemplateSize[sizeof(Asura_WorldRumble_Template) == 28 ? 1 : -1];

// Rumble definition step: shape, invert-before / invert-after flags, strength range, time scale, tick count, next
// step.
class Asura_Rumble_Step {
public:
    int m_eBaseEffect;                          // 0x0 shape (1 linear, 2 squared, 3 sine, 4 cosine bump)
    union {
        unsigned int m_uAdjust;                 // 0x4
        struct {
            unsigned int m_uAdjustUnusedBits:30, m_bInvertAfter:1, m_bInvertBefore:1;
        };
    };
    float m_fMax;                               // 0x8
    float m_fMin;                               // 0xC
    float m_fTimeScale;                         // 0x10
    int m_iTicks;                               // 0x14
    Asura_Rumble_Step *m_pxNextStep;            // 0x18
};
typedef char AsuraRumbleStepSize[sizeof(Asura_Rumble_Step) == 28 ? 1 : -1];

// Step state for one motor of an active rumble.
class Asura_ActiveRumble_Motor {
public:
    float m_fStepFraction;                      // 0x0
    int m_iStepTicksRemaining;                  // 0x4
    Asura_Rumble_Step *m_pxCurrentStep;         // 0x8
};

// Playing rumble, made from a template. Strengths, time scale, suspended / started flags, plays remaining, pool
// handle, current step. Update returns the motor strength.
class Asura_ActiveRumble {
public:
    float Update(float fElapsedTime, int iMotor);
    void Restart();

    Asura_Platform_Rumble *m_pxPlatformRumble;  // 0x0
    float m_fFullStrength;                      // 0x4
    float m_fBaseStrength;                      // 0x8
    float m_fTimeScale;                         // 0xC
    bool m_bSuspended;                          // 0x10 a suspended rumble is skipped
    bool m_bStarted;                            // 0x11 set on the first update
    int m_iPlaysRemaining;                      // 0x14 counted down each time the rumble completes
    int m_iHandle;                              // 0x18
    int m_iRumbleKind;                       // 0x1C 0 at creation
    Asura_ActiveRumble_Motor m_axMotor[1];      // 0x20
};
typedef char AsuraActiveRumbleSize[sizeof(Asura_ActiveRumble) == 44 ? 1 : -1];

// A HUD rumble, for one player's controller.
class Asura_HUDRumble : public Asura_ActiveRumble {
public:
    int m_iPlayerIndex;                         // 0x2C motor magnitude slot
};
typedef char AsuraHUDRumbleSize[sizeof(Asura_HUDRumble) == 48 ? 1 : -1];

// World rumble; strength depends on distance from its source pos.
class Asura_WorldRumble : public Asura_ActiveRumble {
public:
    Asura_WorldRumble() {}
    Asura_Vector_3 m_xPosition;                 // 0x2C
    float m_fOuterRadius;                       // 0x38
    float m_fInnerRadius;                       // 0x3C
};
typedef char AsuraWorldRumbleSize[sizeof(Asura_WorldRumble) == 64 ? 1 : -1];

template<class T> class Asura_TrackingHandlePool;

// Rumble effect types; values unnamed.
enum RUMBLE_BASE_EFFECT {
};

enum RUMBLE_ADJUST {
};

// Pooled rumble definition: three values + first step. Rumbles and steps live in tracking handle pools, looked up
// by handle.
class Asura_Rumble {
public:
    Asura_Rumble() {}
    static int CreateAsuraRumble(RUMBLE_BASE_EFFECT eBaseEffect, RUMBLE_ADJUST eAdjust, float fMax, float fMin,
                                 float fTimeScale, int iTicks);
    static void AddRumbleStep(int iRumble, RUMBLE_BASE_EFFECT eBaseEffect, RUMBLE_ADJUST eAdjust, float fMax,
                              float fMin, float fTimeScale, int iTicks);
    static Asura_Rumble *GetRumblePointer(int iRumble);

    static Asura_TrackingHandlePool<Asura_Rumble> *s_pxDynamicRumbleList;
    static Asura_TrackingHandlePool<Asura_Rumble_Step> *s_pxDynamicRumbleStepList;

    float m_fFullStrength;                       // 0x0
    float m_fBaseStrength;                       // 0x4
    float m_fTimeScale;                       // 0x8
    Asura_Rumble_Step *m_pxFirstStep;            // 0xC
};
typedef char AsuraRumbleSize[sizeof(Asura_Rumble) == 16 ? 1 : -1];

// Platform handle on a rumble.
class Asura_Platform_Rumble {
public:
    Asura_Rumble *m_pxRumble;                    // 0x0
};
typedef char AsuraPlatformRumbleSize[sizeof(Asura_Platform_Rumble) == 4 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Rumble system (static).
//-----------------------------------------------------------------------------
// Plays / stops HUD and world rumbles from templates, drives the motors each frame (one magnitude per controller).
// Also the standard platform rumbles and the project hooks.
class Asura_Rumble_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Update();
    static void StopAllRumbling();
    static void PlatformProject_Initialise();         // Simp_Platform_Rumble.cpp
    static void PlatformProject_Shutdown();           // Simp_Platform_Rumble.cpp
    // Project hooks (Simp_Rumble.cpp); each calls its PlatformProject_ hook.
    static void Project_Initialise();
    static void Project_Shutdown();
    // Start a rumble and return its handle, or -1.
    static int AddHUDRumble(int iPlayer, const Asura_HUDRumble_Template &xTemplate, bool bSuspended);
    static int AddWorldRumble(const Asura_Vector_3 &xPosition, Asura_WorldRumble_Template &xTemplate, bool bSuspended);
    static void StopRumble(int iRumbleHandle);
    // Add / remove a local player's controller (index + Guid) for rumbling.
    static void AddPlayer(int iPlayer, unsigned int uGuid);
    static void RemovePlayer(int iPlayer);
    // Wii back end (Asura_Platform_Rumble.cpp) and platform rumble pool.
    static void Platform_PlayCurrentRumbles();
    static void Platform_Initialise();
    static void Platform_StopAllRumbles();
    static void Platform_Shutdown();
    static Asura_TrackingHandlePool<Asura_Platform_Rumble> *s_pxDynamicPlatformRumbleList;
    // Local player's controller: Guid (999 when free), controller index, player's rumble scale.
    class Asura_Rumble_User {
    public:
        unsigned int m_uGuid;                   // 0x0
        int m_iIndex;                           // 0x4
        float m_fScale;                         // 0x8
    };
    static void Update2();
    static void CheckHUDRumbleCallback(Asura_HUDRumble *pxRumble);
    static void CheckWorldRumbleCallback(Asura_WorldRumble *pxRumble);
    static Asura_TrackingHandlePool<Asura_HUDRumble> *s_pxHUDRumbleList;
    static Asura_TrackingHandlePool<Asura_WorldRumble> *s_pxWorldRumbleList;
    static Asura_Rumble_User s_axCurrentUsers[4];
    static float s_fCurrentTimeSlice;
    static float s_fCurrentMotorMagnitudes[4];        // one per controller

    static bool s_bPaused;
    static bool s_bIsInitialised;
    static Asura_Platform_Rumble *ASURA_STANDARD_RUMBLE_EXPLOSION;
    static Asura_Platform_Rumble *ASURA_STANDARD_RUMBLE_SINGLESHOT;
    static Asura_Platform_Rumble *ASURA_STANDARD_RUMBLE_HEARTBEAT;
    static Asura_Platform_Rumble *ASURA_STANDARD_RUMBLE_HIT;
    // Project rumble queries; Simp_Core installs them at start-up.
    static bool (*s_pfnProjectIsRumbleActive)(unsigned int);
    static bool (*s_pfnProjectGetRumblerPosition)(unsigned int, Asura_Vector_3 &);
};

#endif
