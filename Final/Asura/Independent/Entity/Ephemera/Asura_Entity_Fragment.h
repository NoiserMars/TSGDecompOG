#ifndef ASURA_ENTITY_FRAGMENT_H
#define ASURA_ENTITY_FRAGMENT_H

// Fragment entities: the fragment factory, and the animated fragment (plays an anim, has a fade timer).
#include "Asura_Entity_Renderable.h"
#include "Asura_Shape_Instance.h"

class Asura_Vector_3;
class Asura_Matrix_3x3;

// Fragment entity. Only the project factory is declared.
class Asura_Entity_Fragment {
public:
    static Asura_Entity_Fragment *Project_Create(unsigned int uSkinHash, const Asura_Vector_3 &xPos,
                                                 const Asura_Matrix_3x3 &xOrient, const Asura_Vector_3 &xVelocity);
};

// Renderable fragment with its own shape instance and anim, plus a fade timer.
class Asura_Entity_AnimatedFragment : public Asura_Entity_Renderable {
public:
    Asura_Entity_AnimatedFragment(unsigned int uSkinHash, unsigned int uAnimHash, const Asura_Vector_3 &xPos,
                                  const Asura_Matrix_3x3 &xOrient);
    virtual ~Asura_Entity_AnimatedFragment();
    virtual void Render();
    virtual void Update();
    static Asura_Entity_AnimatedFragment *Project_Create(unsigned int uSkinHash, unsigned int uAnimHash,
                                                         const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xOrient);

protected:
    Asura_Shape_Instance m_xShapeInstance;                                           // 0x58
    float m_fFadeTimer;                                                              // 0xF0
};

typedef char AsuraEntityAnimatedFragmentSize[sizeof(Asura_Entity_AnimatedFragment) == 260 ? 1 : -1];

#endif
