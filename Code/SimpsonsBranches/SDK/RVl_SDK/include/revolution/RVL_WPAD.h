#ifndef RVL_WPAD_H
#define RVL_WPAD_H
// Revolution SDK WPAD: Wii Remote motor control for the rumble code (channel 0..3, command 0 = off, 1 = on).
extern "C" void WPADControlMotor(int iChannel, unsigned long ulCommand);
// Remote connected or not (-1 when not) and its device type; pointing (DPD) on or off.
extern "C" long WPADProbe(long lChannel, unsigned long *pulType);
extern "C" int WPADIsDpdEnabled(long lChannel);
// Library memory hooks, idle auto-sleep time in minutes, Remote disconnect.
extern "C" void WPADRegisterAllocator(void *(*alloc)(unsigned long), unsigned char (*release)(void *));
extern "C" void WPADSetAutoSleepTime(unsigned char minutes);
extern "C" void WPADDisconnect(int channel);

#endif
