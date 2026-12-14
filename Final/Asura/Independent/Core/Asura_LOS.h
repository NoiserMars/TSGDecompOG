#ifndef ASURA_LOS_H
#define ASURA_LOS_H

#include "Asura_Vector_3.h"
#include "Asura_LOS_OutputData.h"

// Line-of-sight query. Ray origin and direction, bone scale, entity to ignore, range, test flags, polygon flags to
// ignore or test for.
class Asura_LOS_InputData {
public:
    Asura_LOS_InputData() {}
    Asura_LOS_InputData(const Asura_Vector_3 &xOrigin, const Asura_Vector_3 &xDirection,
                        const unsigned int uEntityToIgnore, const float fRange)
    {
        Initialise(xOrigin, xDirection, uEntityToIgnore, fRange);
    }
    Asura_LOS_InputData(const Asura_Vector_3 &xOrigin, const Asura_Vector_3 &xDirection,
                        const unsigned int uEntityToIgnore, const float fRange, const bool bBoundingBoxOnly,
                        const unsigned int uPolyFlagsToIgnore)
    {
        Initialise(xOrigin, xDirection, uEntityToIgnore, fRange, bBoundingBoxOnly, uPolyFlagsToIgnore);
    }
    void Initialise(const Asura_Vector_3 &xOrigin, const Asura_Vector_3 &xDirection, const unsigned int uEntityToIgnore,
                    const float fRange);
    void Initialise(const Asura_Vector_3 &xOrigin, const Asura_Vector_3 &xDirection, const unsigned int uEntityToIgnore,
                    const float fRange, const bool bBoundingBoxOnly);
    void Initialise(const Asura_Vector_3 &xOrigin, const Asura_Vector_3 &xDirection, const unsigned int uEntityToIgnore,
                    const float fRange, const bool bBoundingBoxOnly, const unsigned int uPolyFlagsToIgnore);

    Asura_Vector_3 m_xOrigin;                   // 0x0
    Asura_Vector_3 m_xDirection;                // 0xC
    Asura_Vector_3 m_xBoneScale;                // 0x18
    unsigned int m_uEntityToIgnore;             // 0x24
    float m_fInitialMaximumRange;               // 0x28
    union {
        unsigned int m_uFlags;                  // 0x2C
        struct {
            unsigned int m_bBoundingBoxOnly : 1;
            unsigned int m_bBoundingSphereOnly : 1;
            unsigned int m_bUseBoneScale : 1;
            unsigned int m_bIncludeBackfacing : 1;
        };
    };
    unsigned int m_uPolyFlagsToIgnore;          // 0x30
    unsigned int m_uPolyFlagsToTestFor;         // 0x34
};
typedef char AsuraLOSInputDataSize[sizeof(Asura_LOS_InputData) == 56 ? 1 : -1];

//-----------------------------------------------------------------------------
// Purpose: Line-of-sight service.
//-----------------------------------------------------------------------------
// Tests a query against the environment, the entities or both; returns the shared result record.
class Asura_LOS {
public:
    static Asura_LOS_OutputData *TestAgainstEverything(const Asura_LOS_InputData *pxInputData);
    static Asura_LOS_OutputData *TestAgainstEnvironment(const Asura_LOS_InputData *pxInputData);
    static Asura_LOS_OutputData *TestAgainstEntities(const Asura_LOS_InputData *pxInputData);
    static unsigned int GetPolyFlagsToIgnore() { return s_uPolyFlagsToIgnore; }
    static unsigned int GetPolyFlagsToTestFor() { return s_uPolyFlagsToTestFor; }

private:
    static Asura_LOS_OutputData s_xData;            // result of the last test
    static unsigned int s_uLOSTestCount;
    static unsigned int s_uPolyFlagsToIgnore;
    static unsigned int s_uPolyFlagsToTestFor;
};

#endif
