#ifndef SIMP_MATERIAL_SYSTEM_H
#define SIMP_MATERIAL_SYSTEM_H

#include "Asura_Material.h"
#include "Simp_Material_Enums.h"

// Maps a collision material ID to the game's material type.
class Simp_Material_System {
public:
    static SIMP_MATERIAL_TYPE GetMaterialTypeFromMaterialID(short sMaterialID);
};

#endif
