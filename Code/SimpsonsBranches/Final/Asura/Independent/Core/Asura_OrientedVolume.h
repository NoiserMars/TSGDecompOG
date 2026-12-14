#ifndef ASURA_ORIENTEDVOLUME_H
#define ASURA_ORIENTEDVOLUME_H

// Oriented volume: bounding box + orientation.
#include "Asura_Bounding_Box.h"
#include "Asura_StreamValueViews.h"   // Asura_Quat, Asura_Vector_3

// Box with an orientation.
class Asura_OrientedVolume {
public:
    bool Contains(const Asura_Vector_3 &xPosition) const;
    void CalcMinVectorIntoVolume(const Asura_Vector_3 &xPosition, Asura_Vector_3 &xVector) const;
    Asura_Bounding_Box m_xBox;      // 0x00
    Asura_Quat m_xOrient;           // 0x18
};
typedef char AsuraOrientedVolumeSize[sizeof(Asura_OrientedVolume) == 40 ? 1 : -1];

#endif
