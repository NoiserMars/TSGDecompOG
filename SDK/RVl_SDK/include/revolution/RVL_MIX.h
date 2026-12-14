#ifndef RVL_MIX_H
#define RVL_MIX_H

// Revolution SDK AX mixer: per-voice input level, pan, surround pan, mute; the mixer's sound mode.
#include "RVL_AX.h"

extern "C" {
void MIXInit(void);
void MIXQuit(void);
void MIXSetSoundMode(unsigned long ulMode);
void MIXInitChannel(_AXVPB *pxVoice, unsigned long ulMode, int iInput, int iAuxA, int iAuxB, int iAuxC, int iPan,
                    int iSPan, int iFader);
void MIXReleaseChannel(_AXVPB *pxVoice);
void MIXSetInput(_AXVPB *pxVoice, int iDecibels);
void MIXSetPan(_AXVPB *pxVoice, int iPan);
void MIXSetSPan(_AXVPB *pxVoice, int iSPan);
void MIXMute(_AXVPB *pxVoice);
void MIXUnMute(_AXVPB *pxVoice);
void MIXUpdateSettings(void);
}

#endif
