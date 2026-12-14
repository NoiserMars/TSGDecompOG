#ifndef SIMP_PLAYER_METRICS_H
#define SIMP_PLAYER_METRICS_H

// Player character tuning. Jumps (incl. double and strafe), falls, turning, health levels; damage, range,
// height and angle per punch type, radial attack and jump attack.
class Simp_Player_Metrics {
public:
    float m_fJumpHeight;                            // 0x00
    float m_fJumpDistance;                          // 0x04
    float m_fRunningJumpMinFraction;                // 0x08
    float m_fStandingJumpAdjustment;                // 0x0C
    float m_fStandingRunningJumpTransitionPoint;    // 0x10
    float m_fDoubleJumpHeight;                      // 0x14
    float m_fDoubleJumpDistance;                    // 0x18
    float m_fDoubleJumpWindow;                      // 0x1C
    float m_fStrafeJumpHeight;                      // 0x20
    float m_fStrafeJumpVelocity;                    // 0x24
    float m_fMaximumFallSpeed;                      // 0x28
    float m_fIgnoreFallTimeThreshold;               // 0x2C
    float m_fBigFallTimeThreshold;                  // 0x30
    float m_fFallAdjustment;                        // 0x34
    float m_fFallTurnRate;                          // 0x38
    float m_fSmallFallHorzVelMultiplier;            // 0x3C
    float m_fSmallFallHorzVelReduceTime;            // 0x40
    float m_fPlayerTurnSpeed;                       // 0x44
    float m_afHealthValues[4];                      // 0x48
    float m_fNormalPunchDamage;                     // 0x58
    float m_fNormalPunchRange;                      // 0x5C
    float m_fNormalPunchHeight;                     // 0x60
    float m_fNormalPunchHalfAngle;                  // 0x64
    float m_fComboEndPunchDamage;                   // 0x68
    float m_fComboEndPunchRange;                    // 0x6C
    float m_fComboEndPunchHeight;                   // 0x70
    float m_fComboEndPunchHalfAngle;                // 0x74
    float m_fComboEndJumpDamage;                    // 0x78
    float m_fComboEndJumpRange;                     // 0x7C
    float m_fComboEndJumpHeight;                    // 0x80
    float m_fComboEndJumpHalfAngle;                 // 0x84
    float m_fRadialAttackDamage;                    // 0x88
    float m_fRadialAttackRange;                     // 0x8C
    float m_fRadialAttackHeight;                    // 0x90
    float m_fRadialAttackPowerCost;                 // 0x94
    float m_fJumpAttackDamage;                      // 0x98
    float m_fJumpAttackRange;                       // 0x9C
    float m_fJumpAttackHeight;                      // 0xA0
    float m_fJumpAttackHalfAngle;                   // 0xA4
};
typedef char SimpPlayerMetricsSize[sizeof(Simp_Player_Metrics) == 0xa8 ? 1 : -1];

#endif
