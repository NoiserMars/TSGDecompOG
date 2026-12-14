#ifndef ASURA_MEM_H
#define ASURA_MEM_H

// Prototype Asura_Mem; copy and set helpers are out-of-line functions here.
// NOTE: uses the retail header's include guard, so a file never sees both.
extern "C" void *memcpy(void *pvDestination, const void *pvSource, unsigned long uSize);
extern "C" void *memset(void *pvDestination, int iValue, unsigned long uSize);

// Platform memory helpers.
class Asura_Mem {
public:
    static void *Platform_Copy(void *pvDestination, const void *pvSource, unsigned long uSize);
    static void *Platform_Set(void *pvDestination, int iValue, unsigned long uSize);
};

#endif
