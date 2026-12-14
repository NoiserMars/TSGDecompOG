// Material system. Materials live in a 500-entry table handed out by a handle list. Material ID = table index + 1000
// (-1 = no material). s_piLoadGroups records each slot's texture reset group (0 = free). A chunk's original material
// indices map to IDs through the conversion array.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Material.h"
#include "Asura_Handle.h"
#include "Asura_Texture_Management.h"
#include "Asura_TextureAnimation.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Material *Asura_Material_System::s_pxMaterials;
Asura_Handle_List *Asura_Material_System::s_pxHandleList;
int *Asura_Material_System::s_piLoadGroups;
int *Asura_Material_System::s_piConversionArray;
int Asura_Material_System::s_iConversionArraySize;

// Takes a free slot from the handle list, returns its material ID.
inline int Asura_Material_System::CreateMaterial()
{
    int iHandle;
    if (!s_pxHandleList->GetNewHandle(iHandle))
        return -1;

    Asura_Material *pxMaterial = &s_pxMaterials[iHandle];
    s_piLoadGroups[iHandle] = Asura_Texture_Management::s_uCurResetGroup;
    for (int i = 0; i < 2; i++) {
        pxMaterial->m_iTextureID[i] = -1;
        pxMaterial->m_iNormalMapID[i] = -1;
        pxMaterial->m_iSpecularMapID[i] = -1;
    }
    pxMaterial->m_uMaterialFlags = 0;
    pxMaterial->m_uProjectFlags = 0;
    pxMaterial->m_uAnimHash = 0;
    return iHandle + 1000;
}

void Asura_Material_System::Initialise()
{
    s_pxMaterials = new Asura_Material[500];
    s_pxHandleList = new Asura_Handle_List(500);
    s_piLoadGroups = new int[500];
    for (int i = 0; i < 500; i++)
        s_piLoadGroups[i] = 0;
}

void Asura_Material_System::Shutdown()
{
    delete[] s_pxMaterials;
    s_pxMaterials = 0;

    delete s_pxHandleList;
    s_pxHandleList = 0;

    delete[] s_piLoadGroups;
    s_piLoadGroups = 0;

    delete[] s_piConversionArray;
    s_piConversionArray = 0;
    s_iConversionArraySize = 0;
}

void Asura_Material_System::Reset()
{
    s_pxHandleList->Reset();

    for (int i = 0; i < 500; i++)
        s_piLoadGroups[i] = 0;

    delete[] s_piConversionArray;
    s_piConversionArray = 0;
    s_iConversionArraySize = 0;
}

Asura_Material *Asura_Material_System::GetMaterial(int iMaterialID)
{
    if (iMaterialID == -1)
        return 0;

    int iIndex = iMaterialID - 1000;

    if (iIndex >= 0 && iIndex < 500) {
        if (s_piLoadGroups[iIndex])
            return &s_pxMaterials[iIndex];
    }

    return 0;
}

int Asura_Material_System::GetTextureID(int iMaterialID, int iIndex)
{
    if (iMaterialID == -1)
        return -1;

    const Asura_Material *pxMaterial = GetMaterial(iMaterialID);
    if (pxMaterial)
        return pxMaterial->m_iTextureID[iIndex];

    return -1;
}

int Asura_Material_System::CreateMaterial(int iOriginalIndex)
{
    int iMaterialIndex = CreateMaterial();

    s_piConversionArray[iOriginalIndex] = iMaterialIndex;
    return iMaterialIndex;
}

void Asura_Material_System::NewConversionList(int iLength)
{
    delete[] s_piConversionArray;
    s_iConversionArraySize = iLength;
    s_piConversionArray = new int[iLength];
}

int Asura_Material_System::ConvertIndex(int iIndex)
{
    if (iIndex == -1)
        return -1;

    if (iIndex >= 0 && iIndex < s_iConversionArraySize)
        return s_piConversionArray[iIndex];

    return -1;
}

bool Asura_Material_System::GetTextureAnimationState(int iMaterialID,
                                                     const Asura_TextureAnimationController *pxController,
                                                     Asura_TextureAnimationOutput *pxOutput)
{
    const Asura_Material *pxMaterial = GetMaterial(iMaterialID);
    if (!pxMaterial)
        return false;

    if (pxMaterial->m_uAnimHash == 0)
        return false;

    return Asura_TextureAnimation_System::s_xHandler.GetAnimationState(pxMaterial->m_uAnimHash, pxController, pxOutput);
}

unsigned int Asura_Material_System::GetAnimatedMaterialFlags(const Asura_Material *pxMaterial)
{
    return Asura_TextureAnimation_System::s_xHandler.GetMaterialFlags(pxMaterial->m_uAnimHash, 0,
                                                                      pxMaterial->m_uMaterialFlags);
}
