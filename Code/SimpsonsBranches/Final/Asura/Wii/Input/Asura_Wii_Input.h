#ifndef ASURA_WII_INPUT_H
#define ASURA_WII_INPUT_H

#include "Asura_Vector_2.h"
#include "Asura_Vector_3.h"
#include "RVL_KPAD.h"

#include "Asura_Controller.h"
// Wii Remote (optional Nunchuk). Recent accelerometer samples; spike detectors and counters for flick, shake,
// in / out, up / down, left / right and circle gestures; the KPAD sample buffer.
// Key slots: buttons, Remote and Nunchuk gestures (flicks per axis and direction, shakes, thrusts, swings,
// circles), the Nunchuk stick and the two tilts (each axis split into a positive and a negative slot).
enum ASURA_WII_KEY {
    ASURA_WII_KEY_A = 0, ASURA_WII_KEY_B = 1, ASURA_WII_KEY_C = 2, ASURA_WII_KEY_Z = 3, ASURA_WII_KEY_UP = 4,
    ASURA_WII_KEY_DOWN = 5, ASURA_WII_KEY_LEFT = 6, ASURA_WII_KEY_RIGHT = 7, ASURA_WII_KEY_PLUS = 8,
    ASURA_WII_KEY_MINUS = 9, ASURA_WII_KEY_ONE = 10, ASURA_WII_KEY_TWO = 11, ASURA_WII_KEY_REMOTE_FLICK_X_POS = 12,
    ASURA_WII_KEY_REMOTE_FLICK_X_NEG = 13, ASURA_WII_KEY_REMOTE_FLICK_Y_POS = 14,
    ASURA_WII_KEY_REMOTE_FLICK_Y_NEG = 15, ASURA_WII_KEY_REMOTE_FLICK_Z_POS = 16,
    ASURA_WII_KEY_REMOTE_FLICK_Z_NEG = 17, ASURA_WII_KEY_NUNCHUK_FLICK_X_POS = 18,
    ASURA_WII_KEY_NUNCHUK_FLICK_X_NEG = 19, ASURA_WII_KEY_NUNCHUK_FLICK_Y_POS = 20,
    ASURA_WII_KEY_NUNCHUK_FLICK_Y_NEG = 21, ASURA_WII_KEY_NUNCHUK_FLICK_Z_POS = 22,
    ASURA_WII_KEY_NUNCHUK_FLICK_Z_NEG = 23, ASURA_WII_KEY_HOME = 24, ASURA_WII_KEY_REMOTE_FLICK = 25,
    ASURA_WII_KEY_NUNCHUK_FLICK = 26, ASURA_WII_KEY_REMOTE_SHAKE = 27, ASURA_WII_KEY_NUNCHUK_SHAKE = 28,
    ASURA_WII_KEY_BOTH_SHAKE = 29, ASURA_WII_KEY_REMOTE_THRUST = 30, ASURA_WII_KEY_NUNCHUK_THRUST = 31,
    ASURA_WII_KEY_REMOTE_SWING_UP_DOWN = 32, ASURA_WII_KEY_NUNCHUK_SWING_UP_DOWN = 33,
    ASURA_WII_KEY_REMOTE_SWING_LEFT_RIGHT = 34, ASURA_WII_KEY_NUNCHUK_SWING_LEFT_RIGHT = 35,
    ASURA_WII_KEY_REMOTE_CIRCLE_CLOCKWISE = 36, ASURA_WII_KEY_REMOTE_CIRCLE_ANTICLOCKWISE = 37,
    ASURA_WII_KEY_NUNCHUK_CIRCLE_CLOCKWISE = 38, ASURA_WII_KEY_NUNCHUK_CIRCLE_ANTICLOCKWISE = 39,
    ASURA_WII_KEY_STICK_UP = 40, ASURA_WII_KEY_STICK_DOWN = 41, ASURA_WII_KEY_STICK_LEFT = 42,
    ASURA_WII_KEY_STICK_RIGHT = 43, ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_POS = 44,
    ASURA_WII_KEY_REMOTE_TILT_UP_DOWN_NEG = 45, ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_POS = 46,
    ASURA_WII_KEY_REMOTE_TILT_LEFT_RIGHT_NEG = 47, ASURA_WII_KEY_NUNCHUK_TILT_UP_DOWN_POS = 48,
    ASURA_WII_KEY_NUNCHUK_TILT_UP_DOWN_NEG = 49, ASURA_WII_KEY_NUNCHUK_TILT_LEFT_RIGHT_POS = 50,
    ASURA_WII_KEY_NUNCHUK_TILT_LEFT_RIGHT_NEG = 51,
    ASURA_WII_NUM_KEYS = 52
};
class Asura_Wii_Controller : public Asura_Controller {
public:
    Asura_Wii_Controller(unsigned uControllerIndex);
    Asura_Vector_3 m_axRemoteAccSamples[4];      // 0x14
    Asura_Vector_3 m_axNunchuckAccSamples[4];    // 0x44
    Asura_Vector_3 m_xRemoteIndividualFlickSpikeDetection;   // 0x74
    Asura_Vector_3 m_xNunchuckIndividualFlickSpikeDetection;   // 0x80
    Asura_Vector_3 m_xRemoteFlickSpikeDetection;   // 0x8C
    Asura_Vector_3 m_xNunchuckFlickSpikeDetection;   // 0x98
    Asura_Vector_3 m_xRemoteShakeSpikeDetection;   // 0xA4
    Asura_Vector_3 m_xNunchuckShakeSpikeDetection;   // 0xB0
    Asura_Vector_3 m_xRemoteInOutSpikeDetection;   // 0xBC
    Asura_Vector_3 m_xNunchuckInOutSpikeDetection;   // 0xC8
    Asura_Vector_3 m_xRemoteUpDownSpikeDetection;   // 0xD4
    Asura_Vector_3 m_xNunchuckUpDownSpikeDetection;   // 0xE0
    Asura_Vector_3 m_xRemoteLeftRightSpikeDetection;   // 0xEC
    Asura_Vector_3 m_xNunchuckLeftRightSpikeDetection;   // 0xF8
    Asura_Vector_3 m_xRemoteClockwiseCircleSpikeDetection;   // 0x104
    Asura_Vector_3 m_xRemoteAntiClockwiseCircleSpikeDetection;   // 0x110
    Asura_Vector_3 m_xNunchuckClockwiseCircleSpikeDetection;   // 0x11C
    Asura_Vector_3 m_xNunchuckAntiClockwiseCircleSpikeDetection;   // 0x128
    unsigned int m_uCurrentSample;   // 0x134
    unsigned int m_uNumberOfRemoteSpikes;   // 0x138
    unsigned int m_uNumberOfNunchuckSpikes;   // 0x13C
    unsigned int m_uCurrentRemoteInOutSpike;   // 0x140
    unsigned int m_uNumRemoteInOutSpikes;   // 0x144
    unsigned int m_uCurrentNunchuckInOutSpike;   // 0x148
    unsigned int m_uNumNunchuckInOutSpikes;   // 0x14C
    unsigned int m_uCurrentRemoteUpDownSpike;   // 0x150
    unsigned int m_uNumRemoteUpDownSpikes;   // 0x154
    unsigned int m_uCurrentNunchuckUpDownSpike;   // 0x158
    unsigned int m_uNumNunchuckUpDownSpikes;   // 0x15C
    unsigned int m_uCurrentRemoteLeftRightSpike;   // 0x160
    unsigned int m_uNumRemoteLeftRightSpikes;   // 0x164
    unsigned int m_uCurrentNunchuckLeftRightSpike;   // 0x168
    unsigned int m_uNumNunchuckLeftRightSpikes;   // 0x16C
    unsigned int m_uCurrentRemoteClockwiseCircleSpike;   // 0x170
    unsigned int m_uNumRemoteClockwiseCircleSpikes;   // 0x174
    unsigned int m_uCurrentRemoteAntiClockwiseCircleSpike;   // 0x178
    unsigned int m_uNumRemoteAntiClockwiseCircleSpikes;   // 0x17C
    unsigned int m_uCurrentNunchuckClockwiseCircleSpike;   // 0x180
    unsigned int m_uNumNunchuckClockwiseCircleSpikes;   // 0x184
    unsigned int m_uCurrentNunchuckAntiClockwiseCircleSpike;   // 0x188
    unsigned int m_uNumNunchuckAntiClockwiseCircleSpikes;   // 0x18C
    float m_fRemoteShakeTimer;   // 0x190
    float m_fNunchuckShakeTimer;   // 0x194
    float m_fToggleTimer;   // 0x198
    float m_fLastRemoteInOutSpikeTime;   // 0x19C
    float m_fLastNunchuckInOutSpikeTime;   // 0x1A0
    float m_fLastRemoteUpDownSpikeTime;   // 0x1A4
    float m_fLastNunchuckUpDownSpikeTime;   // 0x1A8
    float m_fLastRemoteLeftRightSpikeTime;   // 0x1AC
    float m_fLastNunchuckLeftRightSpikeTime;   // 0x1B0
    float m_fLastRemoteClockwiseCircleSpikeTime;   // 0x1B4
    float m_fLastRemoteAntiClockwiseCircleSpikeTime;   // 0x1B8
    float m_fLastNunchuckClockwiseCircleSpikeTime;   // 0x1BC
    float m_fLastNunchuckAntiClockwiseCircleSpikeTime;   // 0x1C0
    // The pointer position on screen (zeroed; this game does not use it).
    Asura_Vector_2 m_xCursorPosition;   // 0x1C4
    union {
        unsigned m_uControllerFlags;
        struct {
            unsigned m_bRemoteClockwiseCircleAllowedToSkip : 1;
            unsigned m_bRemoteAntiClockwiseCircleAllowedToSkip : 1;
            unsigned m_bNunchuckClockwiseCircleAllowedToSkip : 1;
            unsigned m_bNunchuckAntiClockwiseCircleAllowedToSkip : 1;
            unsigned m_bExtensionUsable : 1;
            unsigned m_bConnected : 1;
            unsigned m_bNunchuckAttached : 1;
        };
    };
    KPADStatus m_axKpadStatus[16];      // 0x1D0
    bool IsConnected() const { return m_bConnected; }
    bool HasAnyKeyBeenPressed() const;
    bool DebouncedHasAnyKeyBeenPressed() const;
    void Platform_Update();
};
// Layout checks
typedef char WiiInputRetailSizeCheck[sizeof(Asura_Wii_Controller) == 0xa10 ? 1 : -1];
typedef char WiiInputKpadOffset[(unsigned)&((Asura_Wii_Controller *)0)->m_axKpadStatus == 464 ? 1 : -1];
typedef char WiiInputSamplesOffset[(unsigned)&((Asura_Wii_Controller *)0)->m_axRemoteAccSamples == 20 ? 1 : -1];
typedef char WiiInputCountersOffset[(unsigned)&((Asura_Wii_Controller *)0)->m_uCurrentSample == 308 ? 1 : -1];
typedef char WiiInputTimersOffset[(unsigned)&((Asura_Wii_Controller *)0)->m_fLastNunchuckAntiClockwiseCircleSpikeTime == 448 ? 1 : -1];

#include "Asura_Input.h"
#include "Asura_Wii_HomeButtonMenu.h"
#include "Asura_Timers.h"
//-----------------------------------------------------------------------------
// Purpose: Wii input system. Sets up the controllers and the memory the WPAD library uses.
//-----------------------------------------------------------------------------
class Asura_Wii_Input {
public:
    static bool s_bInitialised;
    static unsigned s_uMaxAllowedControllers;
    static void Initialise();
    static void *WPAD_Alloc(unsigned long size);
    static unsigned char WPAD_Free(void *memory);
    static unsigned GetNumConnectedControllers();
};
class Asura_Wii_MEM2 {
public:
    static void *Allocate(unsigned long uSize, bool bOutOfMemoryIsFatal);
    static void Free(void *pvData);
};
#endif
