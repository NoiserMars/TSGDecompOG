#ifndef ASURA_PLATFORM_MEMORYMANAGEMENT_H
#define ASURA_PLATFORM_MEMORYMANAGEMENT_H

// Global operator new / delete, straight to malloc / free.
extern "C" void *malloc(unsigned long size) __attribute__((nothrow));
extern "C" void free(void *memory) __attribute__((nothrow));

// NOTE: two statements, because that's the shape of the game's code at its callers.
inline void *operator new(unsigned long size)
{
    void *memory = malloc(size);
    return memory;
}
inline void *operator new[](unsigned long size) { return malloc(size); }
inline void operator delete(void *memory) { free(memory); }
inline void operator delete[](void *memory) { free(memory); }

#endif
