#ifndef ASURA_DISPLAYLIMITS_H
#define ASURA_DISPLAYLIMITS_H

// Part of the screen the game may draw to.
#include "Asura_Bounding_Rectangle.h"

// Static display-limits service. The platform returns the screen's bounding rectangle.
class Asura_DisplayLimits {
public:
    static Asura_Bounding_Rectangle Platform_GetBoundingRectangle();
};

#endif
