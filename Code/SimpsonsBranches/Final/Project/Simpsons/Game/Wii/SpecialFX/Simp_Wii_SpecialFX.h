#ifndef SIMP_WII_SPECIALFX_H
#define SIMP_WII_SPECIALFX_H
class Asura_GX_SmoothSkin;
class Asura_GX_Hierarchy;
struct _GXTlutObj;
// Wii side of the special FX: filtered environment render, tagged/translucent skin and hierarchy passes for the
// outlines, tag colours, glow, palette lookup table.
class Simp_Wii_SpecialFX {
public:
    static void Initialize();
    static void RenderFilteredEnvironment();
    static void RenderFilteredModule(unsigned int uModule);
    static void SetupEntityTevStages();
    static void RenderTaggedSmoothSkin(unsigned int uCamVisFlags, int iTexIDOverride);
    static void RenderTranslucentSmoothSkin(unsigned int uCamVisFlags, int iTexIDOverride, unsigned int uPass, float fAlpha);
    static unsigned int GetEncodedTagColour(int id, bool glow);
    static void RenderTaggedSkinStrip(const Asura_GX_SmoothSkin *pxSkin);
    static void RenderTranslucentSkinStrip_FirstPass(const Asura_GX_SmoothSkin *pxSkin);
    static void RenderTranslucentSkinStrip_SecondPass(const Asura_GX_SmoothSkin *skin, float opacity);
    static void RenderTaggedHierarchy(unsigned int uCamVisFlags, int iTexIDOverride);
    static void RenderTranslucentHierarchyStrip_FirstPass(const Asura_GX_Hierarchy *pxHier, int iTexIDOverride);
    static void RenderTranslucentHierarchyStrip_SecondPass(const Asura_GX_Hierarchy *pxHier, float fAlpha, int iTexIDOverride);
    static void RenderTranslucentHierarchy(unsigned int cameras, unsigned int pass, unsigned int flags, float opacity, int texture);
    static void SetDynamicID(unsigned int uDynamicID) { s_uCurrentDynamicID = uDynamicID; }
    static void SetRenderWithGlow(bool bRenderWithGlow) { s_bRenderWithGlow = bRenderWithGlow; }
    static unsigned int s_uCurrentDynamicID;
    static bool s_bRenderWithGlow;
    static _GXTlutObj g_xSimpsonsPaletteTlutObj;
};
#endif
