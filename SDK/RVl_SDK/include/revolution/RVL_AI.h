#ifndef RVL_AI_H
#define RVL_AI_H

// Revolution SDK audio interface: start-up, DSP sample rate. The game passes a null stack to AIInit.
extern "C" {
void AIInit(unsigned char *pucStack);
void AISetDSPSampleRate(unsigned long ulRate);
}

#endif
