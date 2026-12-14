#ifndef RVL_HIO2_PROTOTYPE_H
#define RVL_HIO2_PROTOTYPE_H

// SDK host-I/O (HIO2), GX and OS calls made by the screenshot server, plus the bus-clock word.
#include "RVL_OS.h"

typedef int BOOL;
typedef long HIO2Handle;
typedef long long OSTime;

enum HIO2DeviceType {
    HIO2_DEVICE_INVALID = -1,
    HIO2_DEVICE_EXI2USB_0 = 0,
    HIO2_DEVICE_EXI2USB_1,
    HIO2_DEVICE_MrEXI
};

typedef BOOL (*HIO2EnumCallback)(HIO2DeviceType type);
typedef void (*HIO2ReceiveCallback)(HIO2Handle handle);
typedef void (*HIO2DisconnectCallback)(HIO2Handle handle);

extern "C" {
BOOL HIO2Init();
BOOL HIO2EnumDevices(HIO2EnumCallback callback);
HIO2Handle HIO2Open(HIO2DeviceType type, HIO2ReceiveCallback receiveCallback, HIO2DisconnectCallback disconnectCallback);
BOOL HIO2ReadMailbox(HIO2Handle handle, unsigned long *mail);
BOOL HIO2WriteMailbox(HIO2Handle handle, unsigned long mail);
BOOL HIO2Write(HIO2Handle handle, unsigned long addr, void *buffer, long size);
void GXPeekARGB(unsigned short x, unsigned short y, unsigned long *color);
OSTime OSGetTime();
}

#define OS_BUS_CLOCK (*(unsigned long *)0x800000F8)
#define OS_TIMER_CLOCK (OS_BUS_CLOCK / 4)
#define OSTicksToSeconds(ticks) ((ticks) / OS_TIMER_CLOCK)

#endif
