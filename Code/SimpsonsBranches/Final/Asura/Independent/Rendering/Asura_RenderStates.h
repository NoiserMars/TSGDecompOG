#ifndef ASURA_RENDERSTATES_H
#define ASURA_RENDERSTATES_H

#include "Asura_Overlay_Quad.h"

enum ASURA_ZBUFFERCMP_ID {
    ASURA_ZBUFFERCMP_LESSEQUAL, ASURA_ZBUFFERCMP_ALWAYS, ASURA_ZBUFFERCMP_EQUALS, ASURA_ZBUFFERCMP_GREATER
};
enum ASURA_CULLMODE_ID { ASURA_CULLMODE_NONE, ASURA_CULLMODE_CW, ASURA_CULLMODE_CCW };

// Current render states: per-stage textures, wireframe, dithering, z-buffer, alpha blending, translucency, texture
// op, alpha test, dynamic lights, cull mode. Request* only changes a state if it differs from the current one.
class Asura_Render_States {
public:
    int TextureIndex[4];
    bool WireFrameMode, DitheringMode, ZBufferEnabled;
    ASURA_ZBUFFERCMP_ID ZBufferCompareMode;
    bool ZBufferWriteEnabled, AlphaBlendingEnabled;
    ASURA_TRANSLUCENCY_MODE TranslucencyMode;
    ASURA_TEXTUREOP_ID TextureOpMode;
    bool AlphaTest, DynamicLights;
    ASURA_CULLMODE_ID m_eCullMode;
    int m_iAlphaTestRef;

    void SetTextureIndex(int t, int i);
    void SetWireFrameMode(bool bEnabled);
    void SetDitheringMode(bool bEnabled);
    void SetZBufferEnabled(bool b);
    void SetZBufferCompareMode(ASURA_ZBUFFERCMP_ID eMode);
    void SetZBufferWriteEnabled(bool bEnabled);
    void SetAlphaBlending(bool bEnabled);
    void SetTranslucencyMode(ASURA_TRANSLUCENCY_MODE eMode);
    void SetTextureOpMode(ASURA_TEXTUREOP_ID eMode);
    void SetAlphaTest(bool b);
    void SetDynamicLights(bool bEnabled);
    void SetCullMode(ASURA_CULLMODE_ID eMode);

    void RequestTranslucencyMode(ASURA_TRANSLUCENCY_MODE eMode) {
        if (TranslucencyMode != eMode) SetTranslucencyMode(eMode);
    }
    void RequestAlphaTest(bool b, int iRefValue) {
        if (AlphaTest != b || m_iAlphaTestRef != iRefValue) {
            m_iAlphaTestRef = iRefValue; SetAlphaTest(b);
        }
    }
    void RequestZBufferWriteEnabled(bool b) {
        if (ZBufferWriteEnabled != b) SetZBufferWriteEnabled(b);
    }
    void RequestZBufferCompareMode(ASURA_ZBUFFERCMP_ID eMode) {
        if (ZBufferCompareMode != eMode) SetZBufferCompareMode(eMode);
    }
    void RequestZBufferEnabled(bool bEnabled) {
        if (ZBufferEnabled != bEnabled) SetZBufferEnabled(bEnabled);
    }
    void RequestCullMode(ASURA_CULLMODE_ID eMode) {
        if (m_eCullMode != eMode) SetCullMode(eMode);
    }
    // Texture index -2 is stored w/o setting the texture; a stage holding -2 always gets set again.
    void RequestTextureIndex(const int iStage, const int iTexture) {
        if (iTexture == -2)
            TextureIndex[iStage] = -2;
        else if (iTexture != TextureIndex[iStage] || TextureIndex[iStage] == -2)
            SetTextureIndex(iStage, iTexture);
    }
};
typedef char AsuraRenderStatesSize[sizeof(Asura_Render_States) == 48 ? 1 : -1];

#endif
