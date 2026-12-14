#ifndef ASURA_GUIMENU_ELEMENT_IMAGE_H
#define ASURA_GUIMENU_ELEMENT_IMAGE_H
#include "Asura_Overlay_Quad.h"

// Textured quad between two UV corners, changed by the element's modifiers and animators.

extern "C" void *malloc(unsigned long);
extern "C" void free(void *);
extern "C" unsigned long strlen(const char *);
extern "C" char *strcpy(char *, const char *);
#include "Asura_Platform_MemoryManagement.h"

#include "Asura_StringView.h"

#include "Asura_Vector_2.h"
#include "Asura_GUIMenu_Element_Base.h"


typedef char OverlayQuadSize[sizeof(Asura_Overlay_Quad) == 96 ? 1 : -1];
#include "Asura_Render.h"
#include "Asura_Texture_Management.h"
unsigned int Asura_GetHashID_IgnoreExtension(const char *pcName);

#include "Asura_Chunk_Stream.h"
class Asura_GUIMenu_Input;
class Asura_Message_GUIMenu_Notify;

// Draws a texture between two UV corners. The current state's modifiers and animators can change pos, size, colour,
// translucency, texture and UVs.
class Asura_GUIMenu_Element_Image : public Asura_GUIMenu_Element_Base {
public:
    Asura_GUIMenu_Element_Image();
    virtual ~Asura_GUIMenu_Element_Image();
    virtual void Render(unsigned int uState);
    virtual void Copy(const Asura_GUIMenu_Root *pxSource);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uVersion);
    virtual void Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1);

    int GetTexture() const;
    void SetTexture(int iTextureID) { m_iTextureID = iTextureID; }
    void SetTexture(const Asura_String &xName);
    Asura_GUIMenu_UV GetUV(unsigned int uIndex) const;
    void SetUV(unsigned int uIndex, float fU, float fV);
    void SetUV(unsigned int uIndex, const Asura_GUIMenu_UV &xUV);
    Asura_String GetTextureName() const;
    unsigned int GetTextureNameHash() const;
private:
    void ApplyModifierChanges(unsigned int uStateToMatch, float &fPosX, float &fPosY, float &fWidth, float &fHeight,
                              unsigned int &uColour, ASURA_TRANSLUCENCY_MODE &eTranslucencyMode, int &iTextureID,
                              Asura_GUIMenu_UV &xUV0, Asura_GUIMenu_UV &xUV1);
    // NOTE: member function even though it doesn't use the object.
    void ApplyAnimatorChanges(Asura_GUIMenu_Animator *pxAnim, unsigned int uState, float &fPosX, float &fPosY,
                                     float &fWidth, float &fHeight, unsigned int &uColour,
                                     ASURA_TRANSLUCENCY_MODE &eTranslucencyMode, int &iTextureID,
                                     Asura_GUIMenu_UV &xUV0, Asura_GUIMenu_UV &xUV1);

public:
    static const int s_iDefaultTextureFlags;

private:
    int m_iTextureID;                // 0xA0
    unsigned int m_uHashTextureName; // 0xA4
public:
    Asura_String m_xTextureName; // 0xA8
private:
    Asura_GUIMenu_UV m_axUV[2]; // 0xB4
};
typedef char GUIMenuElementImageSize[sizeof(Asura_GUIMenu_Element_Image) == 0xc4 ? 1 : -1];

#endif
