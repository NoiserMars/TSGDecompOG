#ifndef RVL_KPAD_H
#define RVL_KPAD_H
// Remote and Nunchuk buttons in a status's hold / trig / release words (the SDK's wpad.h and kpad.h).
#define WPAD_BUTTON_LEFT   0x0001
#define WPAD_BUTTON_RIGHT  0x0002
#define WPAD_BUTTON_DOWN   0x0004
#define WPAD_BUTTON_UP     0x0008
#define WPAD_BUTTON_PLUS   0x0010
#define WPAD_BUTTON_2      0x0100
#define WPAD_BUTTON_1      0x0200
#define WPAD_BUTTON_B      0x0400
#define WPAD_BUTTON_A      0x0800
#define WPAD_BUTTON_MINUS  0x1000
#define WPAD_BUTTON_Z      0x2000
#define WPAD_BUTTON_C      0x4000
#define WPAD_BUTTON_HOME   0x8000
#define KPAD_BUTTON_LEFT   WPAD_BUTTON_LEFT
#define KPAD_BUTTON_RIGHT  WPAD_BUTTON_RIGHT
#define KPAD_BUTTON_DOWN   WPAD_BUTTON_DOWN
#define KPAD_BUTTON_UP     WPAD_BUTTON_UP
#define KPAD_BUTTON_PLUS   WPAD_BUTTON_PLUS
#define KPAD_BUTTON_2      WPAD_BUTTON_2
#define KPAD_BUTTON_1      WPAD_BUTTON_1
#define KPAD_BUTTON_B      WPAD_BUTTON_B
#define KPAD_BUTTON_A      WPAD_BUTTON_A
#define KPAD_BUTTON_MINUS  WPAD_BUTTON_MINUS
#define KPAD_BUTTON_Z      WPAD_BUTTON_Z
#define KPAD_BUTTON_C      WPAD_BUTTON_C
#define KPAD_BUTTON_HOME   WPAD_BUTTON_HOME

// Revolution SDK KPAD: Wii Remote sample record with the Nunchuk and Classic Controller extension data.
#include "RVL_Mtx.h"   // Vec, Vec2
extern "C" {
typedef union KPADEXStatus {
    struct {
        Vec2 stick;
        Vec acc;
        float acc_value;
        float acc_speed;
    } fs;
    struct {
        unsigned long hold;
        unsigned long trig;
        unsigned long release;
        Vec2 lstick;
        Vec2 rstick;
        float ltrigger;
        float rtrigger;
    } cl;
} KPADEXStatus;
typedef struct KPADStatus {
    unsigned long hold;
    unsigned long trig;
    unsigned long release;
    Vec acc;
    float acc_value;
    float acc_speed;
    Vec2 pos;
    Vec2 vec;
    float speed;
    Vec2 horizon;
    Vec2 hori_vec;
    float hori_speed;
    float dist;
    float dist_vec;
    float dist_speed;
    Vec2 acc_vertical;
    unsigned char dev_type;          // 0x5C
    signed char wpad_err;
    signed char dpd_valid_fg;
    unsigned char data_format;
    KPADEXStatus ex_status;          // 0x60
} KPADStatus;
}
// Turns a Remote's pointing (DPD) on or off.
extern "C" void KPADEnableDPD(long lChannel);
extern "C" void KPADDisableDPD(long lChannel);
// Reads up to ulLength buffered samples for a Remote; returns the count read.
extern "C" long KPADRead(long lChannel, KPADStatus *pxSamples, unsigned long ulLength);
// Library start-up; per-Remote pointer, horizon, distance and accelerometer smoothing, button repeat.
extern "C" void KPADInit();
extern "C" void KPADReset();
extern "C" void KPADSetPosParam(long channel, float playRadius, float sensitivity);
extern "C" void KPADSetHoriParam(long channel, float playRadius, float sensitivity);
extern "C" void KPADSetDistParam(long channel, float playRadius, float sensitivity);
extern "C" void KPADSetAccParam(long channel, float playRadius, float sensitivity);
extern "C" void KPADSetBtnRepeat(long channel, float delay, float pulse);
typedef char KPADStatusSize[sizeof(KPADStatus) == 132 ? 1 : -1];
typedef char KPADEXStatusSize[sizeof(KPADEXStatus) == 36 ? 1 : -1];
#endif
