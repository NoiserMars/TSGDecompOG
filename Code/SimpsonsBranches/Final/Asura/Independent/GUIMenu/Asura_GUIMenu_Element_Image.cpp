// GUI image element: textured, coloured quad with two UV corners, drawn with its animators' changes applied.
// NOTE: GetUV / SetUV / GetTextureName are defined after Copy / Render, which inline them.
#include "Asura_MemoryManagement_System.h"
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_RGBA_Packing.h"   // RoundToInt and PackColour

const int Asura_GUIMenu_Element_Image::s_iDefaultTextureFlags = 0x30006028;

Asura_GUIMenu_Element_Image::Asura_GUIMenu_Element_Image()
    : m_iTextureID(-1), m_uHashTextureName(0)
{
    m_uType = 1001;
    m_axUV[0].u = m_axUV[0].v = 0.0f;
    m_axUV[1].u = m_axUV[1].v = 1.0f;
}

Asura_GUIMenu_Element_Image::~Asura_GUIMenu_Element_Image()
{
}

// Sets the texture by name (Copy and ReadFromChunkStream both use it). Copies the caller's string first.
inline void Asura_GUIMenu_Element_Image::SetTexture(const Asura_String &xName)
{
    Asura_String xTextureName(xName);
    m_iTextureID = Asura_Texture_Management::AddTextureWithResetGroup(
        xTextureName.Buffer, Asura_Texture_Management::s_uCurResetGroup, 0);
    if ((unsigned int)m_iTextureID <= 349) {
        Asura_Texture_Management::TextureFlags[m_iTextureID] = s_iDefaultTextureFlags;
    }
    m_xTextureName = xTextureName.Buffer;
    m_uHashTextureName = Asura_GetHashID_IgnoreExtension(m_xTextureName.Buffer);
}

void Asura_GUIMenu_Element_Image::Copy(const Asura_GUIMenu_Root *pxSource)
{
    Asura_GUIMenu_Element_Base::Copy(pxSource);
    const Asura_GUIMenu_Element_Image *pxSourceImage = static_cast<const Asura_GUIMenu_Element_Image *>(pxSource);
    SetTexture(pxSourceImage->GetTextureName());
    SetUV(0, pxSourceImage->GetUV(0));
    SetUV(1, pxSourceImage->GetUV(1));
}

int Asura_GUIMenu_Element_Image::GetTexture() const
{
    return m_iTextureID;
}

void Asura_GUIMenu_Element_Image::Render(unsigned int uState)
{
    Asura_GUIMenu_Element_Base::Render(uState);
}

void Asura_GUIMenu_Element_Image::Render(unsigned int uState, float fX0, float fY0, float fX1, float fY1)
{
    float fWidth, fHeight;
    Asura_RGBA col = GetColour();
    Asura_Render::Overlay.Colour = PackColour(col);
    Asura_Render::Overlay.m_bNonRotated = true;
    Asura_Render::Overlay.m_bGouraudShaded = false;
    Asura_Render::Overlay.TextureIndex = m_iTextureID;
    Asura_Render::Overlay.TranslucencyMode = GetTranslucencyMode();
    Asura_GUIMenu_UV xUV0 = GetUV(0);
    Asura_GUIMenu_UV xUV1 = GetUV(1);
    fWidth = fX1 - fX0;
    fHeight = fY1 - fY0;
    ApplyModifierChanges(uState, fX0, fY0, fWidth, fHeight, Asura_Render::Overlay.Colour,
                         Asura_Render::Overlay.TranslucencyMode, Asura_Render::Overlay.TextureIndex, xUV0, xUV1);
    Asura_Render::Overlay.SetRectXY(fX0 - 0.5f, fY0 - 0.5f, fWidth, fHeight);
    Asura_Render::Overlay.U[0] = xUV0.u;
    Asura_Render::Overlay.V[0] = xUV0.v;
    Asura_Render::Overlay.U[1] = xUV1.u;
    Asura_Render::Overlay.V[1] = xUV0.v;
    Asura_Render::Overlay.U[2] = xUV1.u;
    Asura_Render::Overlay.V[2] = xUV1.v;
    Asura_Render::Overlay.U[3] = xUV0.u;
    Asura_Render::Overlay.V[3] = xUV1.v;
    Asura_Render::Overlay.Render(true);
}

Asura_GUIMenu_UV Asura_GUIMenu_Element_Image::GetUV(unsigned int uIndex) const
{
    Asura_GUIMenu_UV xUV;
    xUV.u = xUV.v = 0.0f;
    if (uIndex < 2) xUV = m_axUV[uIndex];
    return xUV;
}

// Sets one UV corner from its two components; the reference form calls it.
void Asura_GUIMenu_Element_Image::SetUV(unsigned int uIndex, float fU, float fV)
{
    m_axUV[uIndex].u = fU;
    m_axUV[uIndex].v = fV;
}

void Asura_GUIMenu_Element_Image::SetUV(unsigned int uIndex, const Asura_GUIMenu_UV &xUV)
{
    SetUV(uIndex, xUV.u, xUV.v);
}

Asura_String Asura_GUIMenu_Element_Image::GetTextureName() const
{
    return Asura_String(m_xTextureName.Buffer);
}

unsigned int Asura_GUIMenu_Element_Image::GetTextureNameHash() const
{
    return m_uHashTextureName;
}

void Asura_GUIMenu_Element_Image::ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent,
                                                      unsigned int uVersion)
{
    char acName[256];
    Asura_GUIMenu_Element_Base::ReadFromChunkStream(xStream, pxParent, 0xFFFFFFFF);
    xStream >> m_axUV[0].u;
    xStream >> m_axUV[0].v;
    xStream >> m_axUV[1].u;
    xStream >> m_axUV[1].v;
    xStream >> m_uHashTextureName;
    xStream.ReadString(acName, sizeof(acName));
    m_xTextureName = acName;
    SetTexture(m_xTextureName);
    ReadAllChildObjects(xStream, this);
}

void Asura_GUIMenu_Element_Image::ApplyModifierChanges(unsigned int uStateToMatch, float &fPosX, float &fPosY,
                                                       float &fWidth, float &fHeight, unsigned int &uColour,
                                                       ASURA_TRANSLUCENCY_MODE &eTranslucencyMode, int &iTextureID,
                                                       Asura_GUIMenu_UV &xUV0, Asura_GUIMenu_UV &xUV1)
{
    Asura_GUIMenu_Root *pxParent;
    unsigned int u;
    unsigned int uModifierCount = GetModifierCount();
    Asura_GUIMenu_Modifier *pxMod;
    unsigned int uParentAnim;
    for (u = 0; u < uModifierCount; ++u) {
        pxMod = GetModifier(u);
        if (pxMod && (pxMod->m_uModifyState & uStateToMatch)) {
            switch (pxMod->m_uModifyType) {
            case 1: {
                Asura_Vector_3 xDeltaPos = pxMod->GetVector3Data();
                fPosX += xDeltaPos.x;
                fPosY += xDeltaPos.y;
                break;
            }
            case 2:
                uColour = PackColour(pxMod->GetColourData());
                break;
            case 3:
                eTranslucencyMode = (ASURA_TRANSLUCENCY_MODE)pxMod->GetIntData();
                break;
            case 4:
                fWidth = pxMod->GetFloatData();
                break;
            case 5:
                fHeight = pxMod->GetFloatData();
                break;
            case 13:
                iTextureID = pxMod->GetTextureIndexData();
                break;
            case 14: {
                Asura_GUIMenu_UV_Set *pxUVSet = pxMod->GetUVSetData();
                if (pxUVSet) {
                    xUV0 = pxUVSet->xUV0;
                    xUV1 = pxUVSet->xUV1;
                }
                break;
            }
            case 15: {
                int iAlpha = uColour >> 24;
                float fAlphaScale = pxMod->GetFloatData();
                float fNewAlpha = fAlphaScale * iAlpha;
                uColour = (uColour & 0x00FFFFFF) | (RoundToInt(fNewAlpha) << 24);
                break;
            }
            }
        }
    }
    for (u = 0; u < m_uAnimatorCount; ++u) {
        Asura_GUIMenu_Animator *pxAnim = GetAnimator(u);
        ApplyAnimatorChanges(pxAnim, uStateToMatch, fPosX, fPosY, fWidth, fHeight, uColour, eTranslucencyMode,
                             iTextureID, xUV0, xUV1);
    }
    pxParent = m_pxParent;
    if (pxParent) {
        for (uParentAnim = 0; uParentAnim < pxParent->m_uAnimatorCount; ++uParentAnim) {
            Asura_GUIMenu_Animator *pxAnim = pxParent->GetAnimator(uParentAnim);
            ApplyAnimatorChanges(pxAnim, uStateToMatch, fPosX, fPosY, fWidth, fHeight, uColour, eTranslucencyMode,
                                 iTextureID, xUV0, xUV1);
        }
    }
}

void Asura_GUIMenu_Element_Image::ApplyAnimatorChanges(Asura_GUIMenu_Animator *pxAnim, unsigned int uState,
                                                       float &fPosX, float &fPosY, float &fWidth, float &fHeight,
                                                       unsigned int &uColour, ASURA_TRANSLUCENCY_MODE &,
                                                       int &, Asura_GUIMenu_UV &xUV0, Asura_GUIMenu_UV &xUV1)
{
    if (pxAnim->ShouldUseAnimator(uState)) {
        switch (pxAnim->GetModifyType()) {
        case 1: {
            Asura_Vector_2 xDelta = pxAnim->GetVector2Data();
            fPosX += xDelta.x;
            fPosY += xDelta.y;
            break;
        }
        case 2:
            uColour = (uColour & 0xFF000000) | (PackColour(pxAnim->GetRGBAData()) & 0x00FFFFFF);
            break;
        case 15: {
            int iAlpha = uColour >> 24;
            float fAlphaScale = pxAnim->GetFloatData();
            float fNewAlpha = fAlphaScale * iAlpha;
            uColour = (uColour & 0x00FFFFFF) | (RoundToInt(fNewAlpha) << 24);
            break;
        }
        case 16:
            fWidth *= pxAnim->GetFloatData();
            break;
        case 17:
            fHeight *= pxAnim->GetFloatData();
            break;
        case 14: {
            Asura_GUIMenu_UV_Set xUVSet = pxAnim->GetUVSetData();
            xUV0 = xUVSet.xUV0;
            xUV1 = xUVSet.xUV1;
            break;
        }
        }
    } else {
        pxAnim->Reset();
    }
}
