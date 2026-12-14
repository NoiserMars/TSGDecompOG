// TSG material types.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Material_System.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Material type = low byte of the material's project flags. An unknown material gets the default type.
SIMP_MATERIAL_TYPE Simp_Material_System::GetMaterialTypeFromMaterialID(short sMaterialID)
{
    Asura_Material *pxMaterial = Asura_Material_System::GetMaterial(sMaterialID);

    if (pxMaterial) return (SIMP_MATERIAL_TYPE)(pxMaterial->m_uProjectFlags & 0xFF);
    return SIMP_MATERIAL_TYPE_DEFAULT;
}
