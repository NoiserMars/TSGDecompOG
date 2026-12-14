#ifndef RVL_HBM_H
#define RVL_HBM_H

// Revolution SDK HOME Button Menu (HBM) types: controller data and the menu's set-up info.
#include "RVL_Mtx.h"   // Vec2

struct KPADStatus;
struct MEMAllocator;

extern "C" {
typedef struct HBMKPadData {
    KPADStatus *kpad;                   // 0x00
    Vec2 pos;                           // 0x04
    unsigned long use_devtype;          // 0x0C
} HBMKPadData;

typedef struct HBMControllerData {
    HBMKPadData wiiCon[4];              // 0x00
} HBMControllerData;

typedef struct HBMDataInfo {
    void *layoutBuf;                    // 0x00
    void *spkSeBuf;                     // 0x04
    void *msgBuf;                       // 0x08
    void *configBuf;                    // 0x0C
    void *mem;                          // 0x10
    int (*sound_callback)(int evt, int num);    // 0x14
    int backFlag;                       // 0x18
    int region;                         // 0x1C
    int cursor;                         // 0x20
    int messageFlag;                    // 0x24
    unsigned long configBufSize;        // 0x28
    unsigned long memSize;              // 0x2C
    float frameDelta;                   // 0x30
    Vec2 adjust;                        // 0x34
    MEMAllocator *pAllocator;           // 0x3C
} HBMDataInfo;

// Button reported by HBMCalc: none yet, the HOME button (close), or one of the menu's buttons.
enum HBMSelectBtnNum {
    HBM_SELECT_NULL = -1,
    HBM_SELECT_HOMEBTN = 0,
    HBM_SELECT_BTN1 = 1,
    HBM_SELECT_BTN2 = 2,
    HBM_SELECT_BTN3 = 3,
    HBM_SELECT_BTN4 = 4,
    HBM_SELECT_MAX = 5
};

void HBMCreate(const HBMDataInfo *pxInfo);
void HBMDelete(void);
void HBMInit(void);
int HBMCalc(const HBMControllerData *pxController);
void HBMDraw(void);
void HBMSetAdjustFlag(int iFlag);
void HBMCreateMemorySound(void *pvSoundData, void *pvMemory, unsigned long ulSize);
void HBMUpdateSound(void);
}

typedef char RVLHBMKPadDataSize[sizeof(HBMKPadData) == 16 ? 1 : -1];
typedef char RVLHBMControllerDataSize[sizeof(HBMControllerData) == 64 ? 1 : -1];
typedef char RVLHBMDataInfoSize[sizeof(HBMDataInfo) == 64 ? 1 : -1];

#endif
