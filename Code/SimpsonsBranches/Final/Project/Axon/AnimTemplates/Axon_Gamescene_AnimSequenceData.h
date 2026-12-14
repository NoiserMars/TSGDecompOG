#ifndef AXON_ANIM_SEQUENCE_DATA_H
#define AXON_ANIM_SEQUENCE_DATA_H
#include "Asura_StreamValueViews.h"
namespace Asura_Maths { extern Asura_Vector_3 ZeroVector3; }
// Gamescene anim sequence start: position, facing, template sequence, start time.
class Axon_Gamescene_AnimSequenceData {
public:
    Asura_Vector_3 m_xStartPosition;            // 0x00
    float m_fStartOrientationY;                 // 0x0C
    unsigned int m_uAnimTemplateSequenceID;     // 0x10
    float m_fStartTimer;                        // 0x14
    Axon_Gamescene_AnimSequenceData();
};
typedef char AxonAnimSequenceSize[sizeof(Axon_Gamescene_AnimSequenceData)==24?1:-1];
#endif
