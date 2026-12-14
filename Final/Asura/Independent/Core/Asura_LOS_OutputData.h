#ifndef ASURA_LOS_OUTPUTDATA_H
#define ASURA_LOS_OUTPUTDATA_H

#include "Asura_Vector_3.h"

// LOS test result. Distance to the hit; entity, bone and attachment hit; polygon flags, material, normal; and
// whether the environment was hit or the ray started inside.
class Asura_LOS_OutputData {
public:
    void Reset(float fMaximumRange);   // defined inline in Asura_LOS.cpp, its only user
    float m_fDistanceToIntersection;            // 0x0
    unsigned int m_uHitEntity;                  // 0x4
    int m_iHitBoneID;                           // 0x8
    int m_iHitAttachmentID;                     // 0xC
    unsigned short m_usPolyFlags;               // 0x10
    short m_sMaterialID;                        // 0x12
    Asura_Vector_3 m_xNormal;                   // 0x14
    bool m_bHitEnvironment;                     // 0x20
    bool m_bStartedInside;                      // 0x21
    unsigned int m_uEnvironmentFaceIndex;       // 0x24
};
typedef char AsuraLOSOutputDataSize[sizeof(Asura_LOS_OutputData) == 40 ? 1 : -1];

#endif
