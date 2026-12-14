#ifndef MSL_NEW_H
#define MSL_NEW_H

// Placement operator new from MSL's <new>. The allocating operators are in Asura_Platform_MemoryManagement.h.
// NOTE: declared here because the project builds with -nodefaults and cannot include the MSL header directly.
inline void *operator new(unsigned long, void *ptr) { return ptr; }

#endif
