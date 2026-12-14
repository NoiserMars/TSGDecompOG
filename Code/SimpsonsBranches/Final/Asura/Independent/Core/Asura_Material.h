#ifndef ASURA_MATERIAL_H
#define ASURA_MATERIAL_H

// Material. Textures, normal maps, specular maps, material and project flags, and its texture animation's hash (zero
// if none).
class Asura_Material {
public:
    int m_iTextureID[2];
    int m_iNormalMapID[2];
    int m_iSpecularMapID[2];
    unsigned int m_uMaterialFlags;
    unsigned int m_uProjectFlags;
    unsigned int m_uAnimHash;
};
typedef char AsuraMaterialSize[sizeof(Asura_Material) == 36 ? 1 : -1];

class Asura_TextureAnimationController;
class Asura_TextureAnimationOutput;
class Asura_Handle_List;

//-----------------------------------------------------------------------------
// Purpose: Material system (static service).
//-----------------------------------------------------------------------------
// Material table (new materials take a handle), the conversion list mapping a level file's material indices into
// the table, and material lookups.
class Asura_Material_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static Asura_Material *GetMaterial(int iMaterialID);
    static int CreateMaterial(int iOriginalIndex);
    static void NewConversionList(int iLength);
    static int ConvertIndex(int iIndex);
    // New material from the handle list. Returns its ID, -1 if the table is full. Defined inline in
    // Asura_Material_System.cpp.
    static int CreateMaterial();
    static int GetTextureID(int iMaterialID, int iIndex);
    static bool GetTextureAnimationState(int iMaterialID, const Asura_TextureAnimationController *pxController,
                                         Asura_TextureAnimationOutput *pxOutput);
private:
    static unsigned int GetAnimatedMaterialFlags(const Asura_Material *pxMaterial);
public:
    // Material flags (an animated material takes its animation's); 0 for no material.
    static unsigned int GetMaterialFlags(int iMaterialID) {
        const Asura_Material *pxMaterial = GetMaterial(iMaterialID);
        if (!pxMaterial) return 0;
        if (pxMaterial->m_uAnimHash) return GetAnimatedMaterialFlags(pxMaterial);
        return pxMaterial->m_uMaterialFlags;
    }
    static unsigned int GetProjectFlags(int iMaterialID) {
        const Asura_Material *pxMaterial = GetMaterial(iMaterialID);
        return pxMaterial ? pxMaterial->m_uProjectFlags : 0;
    }
    // Material flag 0x2 marks a transparent material.
    static bool IsMaterialTransparent(int iMaterialID) {
        const Asura_Material *pxMaterial = GetMaterial(iMaterialID);
        unsigned int uFlags = pxMaterial ? pxMaterial->m_uMaterialFlags : 0;
        return (uFlags & 2) != 0;
    }

private:
    static Asura_Material *s_pxMaterials;
    static Asura_Handle_List *s_pxHandleList;
    static int *s_piLoadGroups;
    static int *s_piConversionArray;
    static int s_iConversionArraySize;
};

#endif
