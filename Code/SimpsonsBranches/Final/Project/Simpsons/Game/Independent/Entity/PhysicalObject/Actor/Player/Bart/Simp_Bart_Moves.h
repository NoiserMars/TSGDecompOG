#ifndef SIMP_BART_MOVES_H
#define SIMP_BART_MOVES_H

// Bartman moves: cape glide, and the flight for the Bart Wings Wii moment.
#include "Simp_Moves.h"

class Asura_Sound_Event;

// Bartman cape glide. Slow fall, stick steers and turns him. Upgrade level sets fall rate and travel speed. Ends
// once he stops asking to glide.
class Simp_Bart_Move_Glide : public Simp_Move {
public:
    Simp_Bart_Move_Glide(Simp_Movement_System *pxParentSystem);
    static unsigned int GetClassHash() { return 0xbe6f402fu; }
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxMsg);
    virtual void Abort();
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    virtual bool HasFinished() const;
    virtual bool CanBeAborted() const { return true; }
    virtual void Finish();
    // Clears the grab flag, then sets it again while the grab animation is still playing.
    virtual void CheckForGrabComplete();
    virtual void PlayReleaseAnim();

    int m_iBartmanGlideSoundLoopHandle;                  // 0x94
    float m_fForwardSpeed;                               // 0x98
    float m_fPreviousVerticalSpeed;                      // 0x9C
    float m_fOrientY;                                    // 0xA0
    bool m_bGrabbing;                                    // 0xA4 cape still catching the updraft

    static Asura_Sound_Event *s_pxBartmanGlideSoundLoop;
};
typedef char SimpBartMoveGlideSize[sizeof(Simp_Bart_Move_Glide) == 0xa8 ? 1 : -1];

// Bart Wings flight (Wii moment). Forward at a set speed, tilts with the stick. Boost = brief speed-up with sound
// and trail effect; flak hit slows him. Holds the glide sound loop, the wings boost sound and the speed boost
// exposed by the "HUD.BartWings.Boosting" console variable.
class Simp_Bart_Move_Wings : public Simp_Move {
public:
    Simp_Bart_Move_Wings(Simp_Movement_System *pxParentSystem);
    virtual Simp_Move *Update();
    virtual bool ShouldStart(const Simp_Msg_Move_Start *pxMsg);
    virtual bool Start(const Simp_Msg_Move_Start *pxMsg);
    virtual void GetVelocity(Asura_Vector_3 &xVelocity) const;
    virtual void GetOrient(Asura_Matrix_3x3 &xOrient) const;
    virtual bool HasFinished() const;

    int m_iBartmanGlideSoundLoopHandle;                  // 0x94
    int m_iBoostSoundHandle;                             // 0x98
    float m_fForwardSpeed;                               // 0x9C
    float m_fInitialOrientY;                             // 0xA0
    float m_fPitch;                                      // 0xA4
    float m_fYaw;                                        // 0xA8
    float m_fSpeedBoostTimer;                            // 0xAC
    float m_fSpeedBoostInterval;                         // 0xB0 time until the next boost is allowed
    bool m_bFlakHitFirstTimeHit;                         // 0xB4
    unsigned int m_uBoostPfx;                            // 0xB8 boost trail effect
    float m_fBoostPfxTimer;                              // 0xBC

    static Asura_Sound_Event *s_pxBartmanGlideSoundLoop;
    static Asura_Sound_Event *s_pxBartWingsBoostSound;
    static float s_fStaticSpeedBoost;
};
typedef char SimpBartMoveWingsSize[sizeof(Simp_Bart_Move_Wings) == 0xc0 ? 1 : -1];

#endif
