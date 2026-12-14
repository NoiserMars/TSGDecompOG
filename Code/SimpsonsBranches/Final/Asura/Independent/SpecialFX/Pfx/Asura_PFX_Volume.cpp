// Particle emission volume: point, axis-aligned box, sphere or spheroid (radius per axis). Loaded from a file or a
// chunk and written back; the point type has nothing to read or write.
// GeneratePointInVolume: a point inside the volume, or on its surface with the spawn-on-surface flag (a box picks one
// of its six faces with the shared generator).
#include "Asura_MemoryManagement_System.h"
#include "Asura_PFX_Volume.h"
#include "Asura_FileAccess.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_Maths.h"
#include "Asura_Vector_3_Random.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_PFX_Volume::ProcessFromFileHandle(int iFileHandle)
{
    Asura_FileAccess::ReadData(iFileHandle, &m_eType, sizeof(m_eType), false);
    Asura_FileAccess::ReadData(iFileHandle, &m_uFlags, sizeof(m_uFlags), false);
    switch (m_eType) {
    case Asura_Volume_Cuboid:
        Asura_FileAccess::ReadData(iFileHandle, &m_xCuboidDesc, sizeof(m_xCuboidDesc), false);
        break;
    case Asura_Volume_Sphere:
        Asura_FileAccess::ReadData(iFileHandle, &m_xSphereDesc, sizeof(m_xSphereDesc), false);
        break;
    case Asura_Volume_Spheroid:
        Asura_FileAccess::ReadData(iFileHandle, &m_xSpheroidDesc, sizeof(m_xSpheroidDesc), false);
        break;
    }
}

void Asura_PFX_Volume::ProcessFromChunkBuffer(const char *&pcChunkBuffer)
{
    m_eType = *(const Asura_Volume_Type *)pcChunkBuffer;
    pcChunkBuffer += sizeof(Asura_Volume_Type);
    m_uFlags = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    switch (m_eType) {
    case Asura_Volume_Cuboid:
        m_xCuboidDesc = *(const Asura_Volume_Cuboid_Desc *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Volume_Cuboid_Desc);
        break;
    case Asura_Volume_Sphere:
        m_xSphereDesc = *(const Asura_Volume_Sphere_Desc *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Volume_Sphere_Desc);
        break;
    case Asura_Volume_Spheroid:
        m_xSpheroidDesc = *(const Asura_Volume_Spheroid_Desc *)pcChunkBuffer;
        pcChunkBuffer += sizeof(Asura_Volume_Spheroid_Desc);
        break;
    }
}

void Asura_PFX_Volume::FillInChunkBuffer(char *&pcChunkBuffer) const
{
    *(Asura_Volume_Type *)pcChunkBuffer = m_eType;
    pcChunkBuffer += sizeof(Asura_Volume_Type);
    *(unsigned int *)pcChunkBuffer = m_uFlags;
    pcChunkBuffer += sizeof(unsigned int);
    switch (m_eType) {
    case Asura_Volume_Cuboid:
        *(Asura_Volume_Cuboid_Desc *)pcChunkBuffer = m_xCuboidDesc;
        pcChunkBuffer += sizeof(Asura_Volume_Cuboid_Desc);
        break;
    case Asura_Volume_Sphere:
        *(Asura_Volume_Sphere_Desc *)pcChunkBuffer = m_xSphereDesc;
        pcChunkBuffer += sizeof(Asura_Volume_Sphere_Desc);
        break;
    case Asura_Volume_Spheroid:
        *(Asura_Volume_Spheroid_Desc *)pcChunkBuffer = m_xSpheroidDesc;
        pcChunkBuffer += sizeof(Asura_Volume_Spheroid_Desc);
        break;
    }
}

void Asura_PFX_Volume::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream.Write(sizeof(m_eType), &m_eType);
    xStream << m_uFlags;
    switch (m_eType) {
    case Asura_Volume_Cuboid:
        xStream << m_xCuboidDesc.m_xBB;
        break;
    case Asura_Volume_Sphere:
        xStream << m_xSphereDesc.m_fRadius;
        break;
    case Asura_Volume_Spheroid:
        xStream << m_xSpheroidDesc.m_fExtentX << m_xSpheroidDesc.m_fExtentY << m_xSpheroidDesc.m_fExtentZ;
        break;
    }
}

unsigned int Asura_PFX_Volume::GetChunkBufferSize() const
{
    switch (m_eType) {
    case Asura_Volume_Point:
        return 2 * sizeof(unsigned int);
    case Asura_Volume_Cuboid:
        return 2 * sizeof(unsigned int) + sizeof(Asura_Volume_Cuboid_Desc);
    case Asura_Volume_Sphere:
        return 2 * sizeof(unsigned int) + sizeof(Asura_Volume_Sphere_Desc);
    case Asura_Volume_Spheroid:
        return 2 * sizeof(unsigned int) + sizeof(Asura_Volume_Spheroid_Desc);
    }
    return 0;
}

Asura_Vector_3 Asura_PFX_Volume::GeneratePointInVolume(Asura_RandomGenerator *pxRNG) const
{
    switch (m_eType) {
    case Asura_Volume_Point:
        return Asura_Maths::ZeroVector3;
    case Asura_Volume_Cuboid:
        if (m_bSpawnOnSurface) {
            Asura_Vector_3 xPos;
            int iFace = Asura_Random::GetInt(0, 5);
            if (iFace == 0)
                xPos.x = m_xCuboidDesc.m_xBB.MinX;
            else if (iFace == 1)
                xPos.x = m_xCuboidDesc.m_xBB.MaxX;
            else
                xPos.x = pxRNG->GetFloat(m_xCuboidDesc.m_xBB.MinX, m_xCuboidDesc.m_xBB.MaxX);
            if (iFace == 2)
                xPos.y = m_xCuboidDesc.m_xBB.MinY;
            else if (iFace == 3)
                xPos.y = m_xCuboidDesc.m_xBB.MaxY;
            else
                xPos.y = pxRNG->GetFloat(m_xCuboidDesc.m_xBB.MinY, m_xCuboidDesc.m_xBB.MaxY);
            if (iFace == 4)
                xPos.z = m_xCuboidDesc.m_xBB.MinZ;
            else if (iFace == 5)
                xPos.z = m_xCuboidDesc.m_xBB.MaxZ;
            else
                xPos.z = pxRNG->GetFloat(m_xCuboidDesc.m_xBB.MinZ, m_xCuboidDesc.m_xBB.MaxZ);
            return xPos;
        } else {
            Asura_Vector_3 xPos;
            xPos.x = pxRNG->GetFloat(m_xCuboidDesc.m_xBB.MinX, m_xCuboidDesc.m_xBB.MaxX);
            xPos.y = pxRNG->GetFloat(m_xCuboidDesc.m_xBB.MinY, m_xCuboidDesc.m_xBB.MaxY);
            xPos.z = pxRNG->GetFloat(m_xCuboidDesc.m_xBB.MinZ, m_xCuboidDesc.m_xBB.MaxZ);
            return xPos;
        }
    case Asura_Volume_Sphere: {
        Asura_Vector_3 xPos;
        if (m_bSpawnOnSurface)
            xPos.RandomDirection(pxRNG);
        else
            xPos.RandomVector(pxRNG);
        xPos *= m_xSphereDesc.m_fRadius;
        return xPos;
    }
    case Asura_Volume_Spheroid: {
        Asura_Vector_3 xPos;
        if (m_bSpawnOnSurface)
            xPos.RandomDirection(pxRNG);
        else
            xPos.RandomVector(pxRNG);
        xPos.x *= m_xSpheroidDesc.m_fExtentX;
        xPos.y *= m_xSpheroidDesc.m_fExtentY;
        xPos.z *= m_xSpheroidDesc.m_fExtentZ;
        return xPos;
    }
    }
    return Asura_Maths::ZeroVector3;
}
