#ifndef ASURA_RANDOM_H
#define ASURA_RANDOM_H

// Ranrot RNG. Two words of state, stepped by rotate-and-add.
class Asura_Ranrot {
public:
    // The starting state.
    Asura_Ranrot()
    {
        m_iLow = 0;
        m_iHigh = -1;
    }
    // One step; returns the new high word. Callers treat it as unsigned.
    int GetInt()
    {
        m_iHigh = (m_iHigh << 16) + (m_iHigh >> 16);
        m_iHigh += m_iLow;
        m_iLow += m_iHigh;
        return m_iHigh;
    }
    int m_iHigh;
    int m_iLow;
};
typedef char AsuraRanrotSize[sizeof(Asura_Ranrot) == 8 ? 1 : -1];

// Generator over a Ranrot state; floats in [0, 1) or a range.
class Asura_RandomGenerator {
public:
    Asura_RandomGenerator()
    {
        m_xGenerator.m_iLow = 0;
        m_xGenerator.m_iHigh = -1;
    }
    // Ranrot step, then (high >> 1) / 2^31 -> float in [0, 1).
    float GetFloat()
    {
        return (float)(int)((unsigned int)m_xGenerator.GetInt() >> 1) / 2147483648.0f;
    }
    float GetFloat(float fMin, float fMax)
    {
        return fMin + (fMax - fMin) * GetFloat();
    }
    // A uniform unsigned int from uMin to uMax inclusive.
    unsigned int GetIntU(unsigned int uMin, unsigned int uMax)
    {
        return uMin + ((unsigned int)m_xGenerator.GetInt() >> 1) % (uMax - uMin + 1);
    }
    Asura_Ranrot m_xGenerator;
};

//-----------------------------------------------------------------------------
// Purpose: Game random numbers (static). Shared + seeded generator, ints and floats in a range.
//-----------------------------------------------------------------------------
class Asura_Random {
public:
    static void Initialise();

    // A uniform float from the shared generator, in [0, 1) or [fMin, fMax).
    static float GetFloat()
    {
        return (float)(int)((unsigned int)s_xSharedGenerator.m_xGenerator.GetInt() >> 1) / 2147483648.0f;
    }
    static float GetFloat(float fMin, float fMax)
    {
        return fMin + (fMax - fMin) * GetFloat();
    }

    // A uniform unsigned value in [0, 2^31) from the shared generator.
    static unsigned int GetIntU() { return (unsigned int)s_xSharedGenerator.m_xGenerator.GetInt() >> 1; }

    // A uniform int from iMin to iMax inclusive, from the shared generator.
    static int GetInt(int iMin, int iMax)
    {
        return iMin + ((unsigned int)s_xSharedGenerator.m_xGenerator.GetInt() >> 1) % (unsigned int)(iMax - iMin + 1);
    }

    // The same from the seeded generator.
    static int GetSeededInt(int iMin, int iMax)
    {
        return iMin + ((unsigned int)s_xSeededGenerator.m_xGenerator.GetInt() >> 1) % (unsigned int)(iMax - iMin + 1);
    }

    // GetFloat's forms on the seeded generator.
    static float GetSeededFloat()
    {
        return (float)(int)((unsigned int)s_xSeededGenerator.m_xGenerator.GetInt() >> 1) / 2147483648.0f;
    }
    static float GetSeededFloat(float fMin, float fMax)
    {
        return fMin + (fMax - fMin) * GetSeededFloat();
    }

    // The shared generator itself.
    static Asura_RandomGenerator *GetSharedGenerator() { return &s_xSharedGenerator; }

private:
    static Asura_RandomGenerator s_xSharedGenerator;
public:
    static Asura_RandomGenerator s_xSeededGenerator;
};

#endif
