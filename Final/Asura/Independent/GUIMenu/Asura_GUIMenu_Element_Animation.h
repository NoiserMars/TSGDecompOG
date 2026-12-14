#ifndef ASURA_GUIMENU_ELEMENT_ANIMATION_H
#define ASURA_GUIMENU_ELEMENT_ANIMATION_H

// 3D animated model drawn inside a menu.
#include "Asura_GUIMenu_Element_Base.h"
#include "Asura_StreamValueViews.h"

class Asura_Animation;

// Draws an animated model. Skin and anim, camera FOV / zoom / offset, model orientation and rotation speed.
class Asura_GUIMenu_Element_Animation : public Asura_GUIMenu_Element_Base {
public:
    Asura_GUIMenu_Element_Animation();
    virtual ~Asura_GUIMenu_Element_Animation();
    virtual void Update(float fElapsedTime);
    virtual void Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1);
    virtual void Render(unsigned int uState) { Asura_GUIMenu_Element_Base::Render(uState); }
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    void SetupAnimation();
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParentObject,
                                     unsigned int uChunkVersion);
    void SetSkin(unsigned int uSkinID);
    unsigned int GetSkinID() const { return m_uSkinID; }
    unsigned int GetAnimID() const { return m_uAnimID; }
    unsigned int GetAnimFlags() const { return m_uAnimFlags; }
    void SetAnim(unsigned int uAnimID, unsigned int uAnimFlags);

protected:
    void PlayAnim(unsigned int uAnimID, unsigned int uAnimFlags);

    Asura_Animation *m_pxAnimation;                                          // 0xA0
    unsigned int m_uSkinID;                                                  // 0xA4
    unsigned int m_uAnimID;                                                  // 0xA8
    unsigned int m_uAnimFlags;                                               // 0xAC
    float m_fFOVAngle;                                                       // 0xB0
    float m_fZoomLevel;                                                      // 0xB4
    Asura_Vector_3 m_xCameraOffset;                                          // 0xB8
    Asura_Euler_3 m_xRenderOrient;                                           // 0xC4
    Asura_Euler_3 m_xRotationSpeed;                                          // 0xD0
};
typedef char AsuraGUIMenuElement_AnimationSize[sizeof(Asura_GUIMenu_Element_Animation) == 220 ? 1 : -1];

#endif
