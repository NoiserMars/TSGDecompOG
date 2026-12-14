#ifndef ASURA_GX_SMOOTHSKINRENDERER_H
#define ASURA_GX_SMOOTHSKINRENDERER_H

#include "Asura_TemplateHashTree.h"

class Asura_GX_SmoothSkin;
// Wii smooth-skin renderer (static). Loaded smooth skins kept in a hash tree by name hash; renders them, optionally
// with another texture.
class Asura_GX_SmoothSkinRenderer {
public:
    static void Reset();
    static bool AddSmoothSkin(int fileHandle, unsigned int uChunkVersion, unsigned int uChunkFlags);
    static int GetMaterialIndex(unsigned int uHash);
    static const Asura_GX_SmoothSkin *GetSkin(unsigned int uHash);
    static void RenderSmoothSkin(unsigned int uHashID, unsigned int uCamVisFlags, int iTexIDOverride);

    static Asura_TemplateHashTree<Asura_GX_SmoothSkin> s_xHashTree;
};

#endif
