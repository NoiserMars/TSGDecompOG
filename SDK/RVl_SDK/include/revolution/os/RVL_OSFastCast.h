#ifndef RVL_OSFASTCAST_H
#define RVL_OSFASTCAST_H

// Revolution SDK fast integer casts (os/OSFastCast.h).
// Sets the paired-single quantisation registers GQR2..GQR5 for the fast casts: unsigned 8-bit, unsigned 16-bit,
// signed 8-bit, signed 16-bit.
static inline void OSInitFastCast(void)
{
    asm {
        li r3, 4
        oris r3, r3, 4
        mtspr 914, r3
        li r3, 5
        oris r3, r3, 5
        mtspr 915, r3
        li r3, 6
        oris r3, r3, 6
        mtspr 916, r3
        li r3, 7
        oris r3, r3, 7
        mtspr 917, r3
    }
}

#endif
