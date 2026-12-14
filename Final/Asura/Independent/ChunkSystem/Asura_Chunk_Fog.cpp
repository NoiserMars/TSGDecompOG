// Fog chunk. Header flag bit 0 enables fog, bit 1 graph fog; version 1 chunks carry the fog parameters.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Chunk_Fog.h"
#include "Asura_FileAccess.h"
#include "Asura_Fog.h"
#include "Asura_RGBA.h"
#include "Asura_Vector_2.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_Fog::Process(int iFileHandle) const
{
    Asura_Fog::EnableFog(Flags & 1);
    Asura_Fog::EnableGraphFog((Flags >> 1) & 1);
    if (Version == 1) {
        ChunkData xData;
        Asura_FileAccess::ReadData(iFileHandle, &xData, sizeof(xData), false);
        Asura_Fog::SetFogColour(xData.xColour);
        Asura_Fog::SetFogNearPlane(xData.fNearPlane);
        Asura_Fog::SetFogFarPlane(xData.fFarPlane);
        Asura_Fog::SetFogValueAtFarPlane(xData.fValueAtFarPlane);
        Asura_Fog::SetSkyboxFogBlendFactor(xData.fSkyboxValue);
        Asura_Fog::SetGraphFogPoint(xData.xGraphFogExtraPoint);
    }
    return true;
}
