#ifndef ASURA_LIGHT_H
#define ASURA_LIGHT_H

#include "Asura_StreamValueViews.h"   // Asura_Vector_3
#include "Asura_Bounding_Box.h"

// Light. Position, direction, colour, brightness, ranges, angle, shadow strength, bounding box, flags; also the
// previous position and range and a changed mark.
class Asura_Light {
public:
    Asura_Light() {}
    // Saves the previous position and range, copies everything up to the flags (except BrightnessOverRange), marks the
    // light changed.
    Asura_Light &operator=(const Asura_Light &xLight)
    {
        OldPosition.x = Position.x;
        OldPosition.y = Position.y;
        OldPosition.z = Position.z;
        OldRange = Range;
        Position.x = xLight.Position.x;
        Position.y = xLight.Position.y;
        Position.z = xLight.Position.z;
        Direction.x = xLight.Direction.x;
        Direction.y = xLight.Direction.y;
        Direction.z = xLight.Direction.z;
        R = xLight.R;
        G = xLight.G;
        B = xLight.B;
        Brightness = xLight.Brightness;
        Range = xLight.Range;
        m_fInnerRange = xLight.m_fInnerRange;
        Angle = xLight.Angle;
        ShadowStrength = xLight.ShadowStrength;
        m_xBoundingBox = xLight.m_xBoundingBox;
        m_uFlags = xLight.m_uFlags;
        HasChanged = true;
        return *this;
    }

    Asura_Vector_3 Position;                    // 0x0
    Asura_Vector_3 Direction;                   // 0xC
    float R;                                    // 0x18
    float G;                                    // 0x1C
    float B;                                    // 0x20
    float Brightness;                           // 0x24
    float Range;                                // 0x28
    float m_fInnerRange;                        // 0x2C
    float Angle;                                // 0x30
    float ShadowStrength;                       // 0x34
    Asura_Bounding_Box m_xBoundingBox;          // 0x38
    union {                                     // 0x50
        struct {
            unsigned int HasCorona : 1;
            unsigned int InfiniteLight : 1;
            unsigned int AffectsEntities : 1;
            unsigned int AffectsEnvironment : 1;
            unsigned int IsVolumetric : 1;
            unsigned int UseBoundingBox : 1;
            unsigned int m_bIsShadowVolume : 1;
            unsigned int SpareBits : 25;
        };
        unsigned int m_uFlags;
    };
    float BrightnessOverRange;                  // 0x54
    Asura_Vector_3 OldPosition;                 // 0x58
    float OldRange;                             // 0x64
    bool HasChanged;                            // 0x68
};
typedef char AsuraLightSize[sizeof(Asura_Light) == 108 ? 1 : -1];

#endif
