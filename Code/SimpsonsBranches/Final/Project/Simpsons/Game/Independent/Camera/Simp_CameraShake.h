#ifndef SIMP_CAMERASHAKE_H
#define SIMP_CAMERASHAKE_H

#include "Asura_Vector_3.h"
class Asura_Matrix_3x3;

// One camera shake (game camera keeps four). Source is an entity or a position; applied to the camera
// orientation. Fades over its duration and with camera distance from the source.
class Simp_CameraShake {
public:
    Simp_CameraShake() : m_bActive(false) {}
    void Start(float fAmplitude, float fFrequency, float fDuration, unsigned int uSourceGuid, float fMaxDist);
    void Start(float fAmplitude, float fFrequency, float fDuration, const Asura_Vector_3 &xSourcePosition, float fMaxDist);
    void Update(const Asura_Vector_3 *pxCameraPos);
    void Apply(Asura_Matrix_3x3 *pxOrientation);

    bool m_bActive;                                        // 0x00
    float m_fAmplitude;                                    // 0x04
    float m_fInitialAmplitude;                             // 0x08
    float m_fFrequency;                                    // 0x0C
    float m_fPreviousLocalScaledTime;                      // 0x10
    float m_fDuration;                                     // 0x14
    float m_fMaxDist;                                      // 0x18 distance where the shake is no longer felt
    unsigned int m_uSourceGuid;                            // 0x1C entity the shake comes from
    Asura_Vector_3 m_xPosition;                            // 0x20 source position
    unsigned char m_aucUnused2C[4];             // 0x2C
};
// Layout checks
#define SIMP_CAMERASHAKE_OFFSET(member, offset) \
    typedef char SimpCameraShake_##member##_offset[(unsigned)&((Simp_CameraShake *)0)->member == offset ? 1 : -1]
SIMP_CAMERASHAKE_OFFSET(m_fAmplitude, 4);
SIMP_CAMERASHAKE_OFFSET(m_fInitialAmplitude, 8);
SIMP_CAMERASHAKE_OFFSET(m_fFrequency, 12);
SIMP_CAMERASHAKE_OFFSET(m_fPreviousLocalScaledTime, 16);
SIMP_CAMERASHAKE_OFFSET(m_fDuration, 20);
SIMP_CAMERASHAKE_OFFSET(m_fMaxDist, 24);
SIMP_CAMERASHAKE_OFFSET(m_uSourceGuid, 28);
SIMP_CAMERASHAKE_OFFSET(m_xPosition, 32);
#undef SIMP_CAMERASHAKE_OFFSET
typedef char SimpCameraShakeSize[sizeof(Simp_CameraShake) == 48 ? 1 : -1];

#endif
