#ifndef ASURA_MEM_H
#define ASURA_MEM_H

extern "C" void *memcpy(void *pvDestination, const void *pvSource, unsigned long uSize);
extern "C" void *memset(void *pvDestination, int iValue, unsigned long uSize);

// Platform memory copy / fill; straight to memcpy and memset.
class Asura_Mem {
public:
    static void *Platform_Copy(void *pvDestination, const void *pvSource, unsigned long uSize)
    {
        return memcpy(pvDestination, pvSource, uSize);
    }
    static void *Platform_Set(void *pvDestination, int iValue, unsigned long uSize)
    {
        return memset(pvDestination, iValue, uSize);
    }
    static void Set(void *pvDestination, int iValue, unsigned long uSize)
    {
        memset(pvDestination, iValue, uSize);
    }
};

#endif
