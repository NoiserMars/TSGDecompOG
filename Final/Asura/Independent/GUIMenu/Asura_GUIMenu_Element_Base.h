#ifndef ASURA_GUIMENU_ELEMENT_BASE_H
#define ASURA_GUIMENU_ELEMENT_BASE_H

// Base of every drawn menu element (text, images, paths, animations).
#include "Asura_GUIMenu_Root.h"

// Menu element with a size; adds a Render that draws into a given rectangle.
class Asura_GUIMenu_Element_Base : public Asura_GUIMenu_Root {
public:
    Asura_GUIMenu_Element_Base();
    virtual ~Asura_GUIMenu_Element_Base();
    virtual void Render(unsigned int uState);
    virtual void Update(float fElapsedTime);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual bool ContainsPos(const Asura_Vector_2 &xPos) const;
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uVersion);
    virtual bool Whisper(const Asura_Message_GUIMenu_Notify *pxNotify);
    virtual void Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1);

    Asura_GUIMenu_Dims GetDims() const;
    void SetDims(float fWidth, float fHeight);
    void SetDims(const Asura_GUIMenu_Dims &xDims);
    void SetDims(const Asura_GUIMenu_Dims *pxDims);

    Asura_GUIMenu_Dims m_xDims; // 0x98
};
typedef char GUIMenuElementBaseSize[sizeof(Asura_GUIMenu_Element_Base) == 0xa0 ? 1 : -1];

#endif
