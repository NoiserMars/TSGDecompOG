#ifndef ASURA_COLLISION_PANE_H
#define ASURA_COLLISION_PANE_H

// Flat collision box, a pane of the given width and height.
#include "Asura_Collision_Box.h"

// Collision box with no depth, sized by width and height.
class Asura_Collision_Pane : public Asura_Collision_Box {
public:
    Asura_Collision_Pane(float fWidth, float fHeight);
    virtual ~Asura_Collision_Pane() {}
    bool SetSize(float fWidth, float fHeight);
};
typedef char AsuraCollisionPaneSize[sizeof(Asura_Collision_Pane) == 0x28 ? 1 : -1];

#endif
