#ifndef ASURA_GX_HIERARCHYRENDERER_H
#define ASURA_GX_HIERARCHYRENDERER_H

#include "Asura_TemplateHashTree.h"

class Asura_GX_Hierarchy;
//-----------------------------------------------------------------------------
// Purpose: Wii hierarchy renderer; loaded hierarchies kept in a hash tree by name hash.
//-----------------------------------------------------------------------------
class Asura_GX_HierarchyRenderer {
public:
    static void Reset();
    static bool AddHierarchy(int fileHandle, int iChunkVersion);
    static int GetMaterialIndex(unsigned int uHash);
    static Asura_GX_Hierarchy *GetHierarchy(unsigned int uHash);
    static void RenderHierarchy(unsigned int uHashID, unsigned int uCamVisFlags);

    static Asura_TemplateHashTree<Asura_GX_Hierarchy> s_xHashTree;
};

#endif
