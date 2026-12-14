#ifndef AXON_NATIVE_SUPPORT_H
#define AXON_NATIVE_SUPPORT_H
#include "Asura_StreamValueViews.h"
extern "C" void *malloc(unsigned long);
extern "C" void free(void *);
#include "Asura_Platform_MemoryManagement.h"   // shared global allocators
#endif
