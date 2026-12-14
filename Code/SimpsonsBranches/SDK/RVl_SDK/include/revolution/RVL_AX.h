#ifndef RVL_AX_H
#define RVL_AX_H

// Revolution SDK AX. DSP voice and its parameter block, plus the voice functions the game's audio layer calls.
extern "C" {

struct _AXPBMIX {
    unsigned short vL;                  // 0x00
    unsigned short vDeltaL;             // 0x02
    unsigned short vR;                  // 0x04
    unsigned short vDeltaR;             // 0x06
    unsigned short vAuxAL;              // 0x08
    unsigned short vDeltaAuxAL;         // 0x0A
    unsigned short vAuxAR;              // 0x0C
    unsigned short vDeltaAuxAR;         // 0x0E
    unsigned short vAuxBL;              // 0x10
    unsigned short vDeltaAuxBL;         // 0x12
    unsigned short vAuxBR;              // 0x14
    unsigned short vDeltaAuxBR;         // 0x16
    unsigned short vAuxCL;              // 0x18
    unsigned short vDeltaAuxCL;         // 0x1A
    unsigned short vAuxCR;              // 0x1C
    unsigned short vDeltaAuxCR;         // 0x1E
    unsigned short vS;                  // 0x20
    unsigned short vDeltaS;             // 0x22
    unsigned short vAuxAS;              // 0x24
    unsigned short vDeltaAuxAS;         // 0x26
    unsigned short vAuxBS;              // 0x28
    unsigned short vDeltaAuxBS;         // 0x2A
    unsigned short vAuxCS;              // 0x2C
    unsigned short vDeltaAuxCS;         // 0x2E
};

struct _AXPBITD {
    unsigned short flag;                // 0x00
    unsigned short bufferHi;            // 0x02
    unsigned short bufferLo;            // 0x04
    unsigned short shiftL;              // 0x06
    unsigned short shiftR;              // 0x08
    unsigned short targetShiftL;        // 0x0A
    unsigned short targetShiftR;        // 0x0C
};

struct _AXPBDPOP {
    short aL;                           // 0x00
    short aAuxAL;                       // 0x02
    short aAuxBL;                       // 0x04
    short aAuxCL;                       // 0x06
    short aR;                           // 0x08
    short aAuxAR;                       // 0x0A
    short aAuxBR;                       // 0x0C
    short aAuxCR;                       // 0x0E
    short aS;                           // 0x10
    short aAuxAS;                       // 0x12
    short aAuxBS;                       // 0x14
    short aAuxCS;                       // 0x16
};

struct _AXPBVE {
    unsigned short currentVolume;       // 0x00
    short currentDelta;                 // 0x02
};

struct _AXPBADDR {
    unsigned short loopFlag;            // 0x00
    unsigned short format;              // 0x02
    unsigned short loopAddressHi;       // 0x04
    unsigned short loopAddressLo;       // 0x06
    unsigned short endAddressHi;        // 0x08
    unsigned short endAddressLo;        // 0x0A
    unsigned short currentAddressHi;    // 0x0C
    unsigned short currentAddressLo;    // 0x0E
};

struct _AXPBADPCM {
    unsigned short a[8][2];             // 0x00
    unsigned short gain;                // 0x20
    unsigned short pred_scale;          // 0x22
    unsigned short yn1;                 // 0x24
    unsigned short yn2;                 // 0x26
};

struct _AXPBSRC {
    unsigned short ratioHi;             // 0x00
    unsigned short ratioLo;             // 0x02
    unsigned short currentAddressFrac;  // 0x04
    unsigned short last_samples[4];     // 0x06
};

struct _AXPBADPCMLOOP {
    unsigned short loop_pred_scale;     // 0x00
    unsigned short loop_yn1;            // 0x02
    unsigned short loop_yn2;            // 0x04
};

struct _AXPBLPF {
    unsigned short on;                  // 0x00
    unsigned short yn1;                 // 0x02
    unsigned short a0;                  // 0x04
    unsigned short b0;                  // 0x06
};

struct _AXPBBIQUAD {
    unsigned short on;                  // 0x00
    unsigned short xn1;                 // 0x02
    unsigned short xn2;                 // 0x04
    unsigned short yn1;                 // 0x06
    unsigned short yn2;                 // 0x08
    unsigned short b0;                  // 0x0A
    unsigned short b1;                  // 0x0C
    unsigned short b2;                  // 0x0E
    unsigned short a1;                  // 0x10
    unsigned short a2;                  // 0x12
};

struct _AXPBRMTMIX {
    unsigned short vMain0;              // 0x00
    unsigned short vDeltaMain0;         // 0x02
    unsigned short vAux0;               // 0x04
    unsigned short vDeltaAux0;          // 0x06
    unsigned short vMain1;              // 0x08
    unsigned short vDeltaMain1;         // 0x0A
    unsigned short vAux1;               // 0x0C
    unsigned short vDeltaAux1;          // 0x0E
    unsigned short vMain2;              // 0x10
    unsigned short vDeltaMain2;         // 0x12
    unsigned short vAux2;               // 0x14
    unsigned short vDeltaAux2;          // 0x16
    unsigned short vMain3;              // 0x18
    unsigned short vDeltaMain3;         // 0x1A
    unsigned short vAux3;               // 0x1C
    unsigned short vDeltaAux3;          // 0x1E
};

struct _AXPBRMTDPOP {
    short aMain0;                       // 0x00
    short aMain1;                       // 0x02
    short aMain2;                       // 0x04
    short aMain3;                       // 0x06
    short aAux0;                        // 0x08
    short aAux1;                        // 0x0A
    short aAux2;                        // 0x0C
    short aAux3;                        // 0x0E
};

struct _AXPBRMTSRC {
    unsigned short currentAddressFrac;  // 0x00
    unsigned short last_samples[4];     // 0x02
};

union __AXPBRMTIIR {
    _AXPBLPF lpf;                       // 0x00
    _AXPBBIQUAD biquad;                 // 0x00
};

// Voice parameter block as the DSP reads it.
struct _AXPB {
    unsigned short nextHi;              // 0x00
    unsigned short nextLo;              // 0x02
    unsigned short currHi;              // 0x04
    unsigned short currLo;              // 0x06
    unsigned short srcSelect;           // 0x08
    unsigned short coefSelect;          // 0x0A
    unsigned long mixerCtrl;            // 0x0C
    unsigned short state;               // 0x10
    unsigned short type;                // 0x12
    _AXPBMIX mix;                       // 0x14
    _AXPBITD itd;                       // 0x44
    _AXPBDPOP dpop;                     // 0x52
    _AXPBVE ve;                         // 0x6A
    _AXPBADDR addr;                     // 0x6E
    _AXPBADPCM adpcm;                   // 0x7E
    _AXPBSRC src;                       // 0xA6
    _AXPBADPCMLOOP adpcmLoop;           // 0xB4
    _AXPBLPF lpf;                       // 0xBA
    _AXPBBIQUAD biquad;                 // 0xC2
    unsigned short remote;              // 0xD6
    unsigned short rmtMixerCtrl;        // 0xD8
    _AXPBRMTMIX rmtMix;                 // 0xDA
    _AXPBRMTDPOP rmtDpop;               // 0xFA
    _AXPBRMTSRC rmtSrc;                 // 0x10A
    __AXPBRMTIIR rmtIIR;                // 0x114
    unsigned short pad[12];             // 0x128
};

// Voice. The callback gets one void * parameter.
struct _AXVPB {
    void *next;                         // 0x00
    void *prev;                         // 0x04
    void *next1;                        // 0x08
    unsigned long priority;             // 0x0C
    void (*callback)(void *p);          // 0x10
    unsigned long userContext;          // 0x14
    unsigned long index;                // 0x18
    unsigned long sync;                 // 0x1C
    unsigned long depop;                // 0x20
    void *itdBuffer;                    // 0x24
    _AXPB pb;                           // 0x28
};

void AXInit(void);
void AXQuit(void);
void AXSetMode(unsigned long ulMode);
void AXSetCompressor(unsigned long ulCompressor);
void AXRegisterCallback(void (*pfnCallback)(void));
_AXVPB *AXAcquireVoice(unsigned long ulPriority, void (*pfnCallback)(void *p), unsigned long ulUserContext);
void AXFreeVoice(_AXVPB *pxVoice);
void AXSetVoiceState(_AXVPB *pxVoice, unsigned short uState);
void AXSetVoiceType(_AXVPB *pxVoice, unsigned short uType);
void AXSetVoiceSrcType(_AXVPB *pxVoice, unsigned long ulType);
void AXSetVoiceAddr(_AXVPB *pxVoice, _AXPBADDR *pxAddr);
void AXSetVoiceAdpcm(_AXVPB *pxVoice, _AXPBADPCM *pxAdpcm);
void AXSetVoiceAdpcmLoop(_AXVPB *pxVoice, _AXPBADPCMLOOP *pxAdpcmLoop);
void AXSetVoiceSrcRatio(_AXVPB *pxVoice, float fRatio);
}

typedef char AXVPBSize[sizeof(_AXVPB) == 0x168 ? 1 : -1];
typedef char AXPBSize[sizeof(_AXPB) == 0x140 ? 1 : -1];

#endif
