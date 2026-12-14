#ifndef ASURA_RGBA_PACKING_H
#define ASURA_RGBA_PACKING_H

#include "Asura_RGBA.h"
#include "Asura_RoundToInt.h"

// Colour -> 32-bit ARGB word, each channel scaled to 0..255 and rounded.
// NOTE: one channel per statement (shift, then round the next channel), matching the game.
static inline unsigned int PackColour(const Asura_RGBA &xColour)
{
    unsigned int uPacked = RoundToInt(255.0f * xColour.m_fA) << 8;
    uPacked += RoundToInt(255.0f * xColour.m_fR);
    uPacked <<= 8;
    uPacked += RoundToInt(255.0f * xColour.m_fG);
    uPacked <<= 8;
    uPacked += RoundToInt(255.0f * xColour.m_fB);
    return uPacked;
}

#endif
