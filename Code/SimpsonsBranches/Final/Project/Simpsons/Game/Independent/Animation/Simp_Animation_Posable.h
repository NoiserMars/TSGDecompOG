#ifndef SIMP_ANIMATION_POSABLE_H
#define SIMP_ANIMATION_POSABLE_H

#include "Asura_Animation_Posable.h"

// TSG posable animation. Turns the hip and head bones of the family's skeletons (and Maggie's smaller one) by the
// base class's hip and head orientations.
class Simp_Animation_Posable : public Asura_Animation_Posable {
public:
    Simp_Animation_Posable(unsigned int uHashSkin) : Asura_Animation_Posable(uHashSkin) {}
    Simp_Animation_Posable(const char *pcSkinName) : Asura_Animation_Posable(pcSkinName) {}
    virtual const int *GetPosableBoneIndexArray() const { return 0; }
    virtual void UpdatePosableBones();
};
typedef char SimpAnimationPosableRetailSize[sizeof(Simp_Animation_Posable) == 404 ? 1 : -1];
#endif
