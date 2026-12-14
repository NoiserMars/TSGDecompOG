#ifndef ASURA_GUIMENU_ELEMENT_PATH_H
#define ASURA_GUIMENU_ELEMENT_PATH_H

// Element moved along a path (a graph) by a position value.
#include "Asura_GUIMenu_Element_Base.h"

class Asura_Vector_3;
template <class T> class Asura_Graph;

// Placed along a path. Both setting the path position and finding the path value nearest a screen pos are used by
// the slider widget.
class Asura_GUIMenu_Element_Path : public Asura_GUIMenu_Element_Base {
public:
    Asura_GUIMenu_Element_Path();
    virtual ~Asura_GUIMenu_Element_Path();
    virtual void Render(unsigned int uState);
    virtual void Update(float fElapsedTime);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uVersion);
    virtual Asura_Vector_3 GetLocalPos() const;
    virtual void SetLocalPos(float fX, float fY, float fZ);
    virtual void SetLocalPos(Asura_Vector_3 &xPos);
    virtual void SetLocalPos(Asura_Vector_3 *pxPos);
    // Position minus the path's offset.
    virtual Asura_Vector_3 GetNonAnimatedLocalPos() const { return Asura_GUIMenu_Root::GetLocalPos(); }
    virtual bool ContainsPos(const Asura_Vector_2 &xPos) const;
    virtual void Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1);
    void SetCurrentPathValue(float fPosition);
    float GetPathValueNearestPosition(const Asura_Vector_2 &xPos) const;
    Asura_Vector_3 GetCurrentPathPosition(float fPosition) const;

private:
    Asura_Graph<Asura_Vector_3> *m_pxPath;                                   // 0xA0
    float m_fPosition;                                                       // 0xA4
};
typedef char AsuraGUIMenuElement_PathSize[sizeof(Asura_GUIMenu_Element_Path) == 168 ? 1 : -1];

#endif
