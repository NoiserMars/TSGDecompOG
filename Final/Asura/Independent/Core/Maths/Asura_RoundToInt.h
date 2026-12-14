#ifndef ASURA_ROUNDTOINT_H
#define ASURA_ROUNDTOINT_H

// Rounds to the nearest int, halves away from zero.
static inline int RoundToInt(float fValue)
{
    return (int)(fValue > 0.0f ? fValue + 0.5f : fValue - 0.5f);
}

#endif
