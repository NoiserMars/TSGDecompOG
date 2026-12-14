#ifndef ASURA_BEAM_H
#define ASURA_BEAM_H

// Beams. Textured strips between a near and a far point; they grow, change colour and fade over their life.
#include "Asura_Vector_3.h"
#include "Asura_Overlay_Quad.h"   // ASURA_TRANSLUCENCY_MODE
class Asura_RGBA;

// Beam colour, four float channels.
class Asura_Beam_Colour {
public:
    float m_afChannels[4]; // 0x00
};

// Shared settings for a kind of beam: start / end radius, move speed per end, decay speed, texture tile, and start
// and end colours at each end.
class Asura_Beam_Template {
public:
    float fInitialRadius;                       // 0x00
    float fEndRadius;                           // 0x04
    float fNearSpeed;                           // 0x08
    float fFarSpeed;                            // 0x0C
    float fDecayRate;                           // 0x10
    unsigned int uTileHashID;                   // 0x14
    int iTileHandle;                            // 0x18
    Asura_Beam_Colour xInitialNearColour;       // 0x1C
    Asura_Beam_Colour xInitialFarColour;        // 0x2C
    Asura_Beam_Colour xEndNearColour;           // 0x3C
    Asura_Beam_Colour xEndFarColour;            // 0x4C
};
typedef char AsuraBeamTemplateSize[sizeof(Asura_Beam_Template) == 92 ? 1 : -1];

// Live beam. Template, applied scales, age and decay, current near pos, dir and length.
class Asura_Beam {
public:
    void CalcCurColours(Asura_RGBA *pxNear, Asura_RGBA *pxFar) const;
    Asura_Vector_3 CalcCurFarPos() const;
    void CalcCurRadii(float *pfNear, float *pfFar) const;
    void SetPositions(const Asura_Vector_3 &xNearPos, const Asura_Vector_3 &xFarPos);

    Asura_Beam_Template *m_pxTemplate;          // 0x00
    unsigned int m_uID;                         // 0x04
    float m_fNearRadiusScale;                   // 0x08
    float m_fFarRadiusScale;                    // 0x0C
    float m_fSpeedScale;                        // 0x10
    float m_fNearAlphaScale;                    // 0x14
    float m_fFarAlphaScale;                     // 0x18
    float m_fLifeTime;                          // 0x1C
    float m_fDecayRate;                         // 0x20
    float m_fTimesliceOverride;                 // 0x24
    ASURA_TRANSLUCENCY_MODE m_eTranslucencyMode;    // 0x28
    Asura_Vector_3 m_xNearPosition;             // 0x2C
    Asura_Vector_3 m_xDirection;                // 0x38
    float m_fLength;                            // 0x44
    union {
        struct {
            unsigned int m_bInvisible : 1;
            unsigned int m_bDontUpdateUntilRenderedOnce : 1;
            unsigned int _BEAM_FLAGS_UNUSED : 30;
        };
        unsigned int m_uBeamFlags;              // 0x48
    };
};
typedef char AsuraBeamSize[sizeof(Asura_Beam) == 76 ? 1 : -1];

// Create-beam message: both start positions, template to copy, decay rate (used when positive).
class Asura_Msg_Create_Beam {
public:
    Asura_Vector_3 m_xInitialNearPos;           // 0x00
    Asura_Vector_3 m_xInitialFarPos;            // 0x0C
    Asura_Beam_Template m_xTemplate;            // 0x18
    float m_fDecayRate;                         // 0x74
};
typedef char AsuraMsgCreateBeamSize[sizeof(Asura_Msg_Create_Beam) == 120 ? 1 : -1];

#endif
