#ifndef MSL_STDLIB_H
#define MSL_STDLIB_H

// C runtime stdlib functions the game calls (standard C signatures).
extern "C" {
void qsort(void *pvBase, unsigned long uCount, unsigned long uSize, int (*pfnCompare)(const void *, const void *));
int atexit(void (*pfnFunction)(void));
}

#endif
