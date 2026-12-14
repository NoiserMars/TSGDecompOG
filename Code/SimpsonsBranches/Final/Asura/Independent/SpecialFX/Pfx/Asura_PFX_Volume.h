#ifndef ASURA_PFX_VOLUME_H
#define ASURA_PFX_VOLUME_H
#include "Asura_StreamValueViews.h"

// Particle volume shape; cuboid, sphere and spheroid store 24, 4 and 12 bytes of description.
enum Asura_Volume_Type {
    Asura_Volume_Point = 0, Asura_Volume_Cuboid = 1,
    Asura_Volume_Sphere = 2, Asura_Volume_Spheroid = 3
};
class Asura_Volume_Cuboid_Desc { public: Asura_Bounding_Box m_xBB; };
class Asura_Volume_Sphere_Desc { public: float m_fRadius; };
class Asura_Volume_Spheroid_Desc { public: float m_fExtentX, m_fExtentY, m_fExtentZ; };
class Asura_Chunk_Stream;
class Asura_RandomGenerator;
// Particle emission volume: point, cuboid, sphere or spheroid. Generates random points in it (or on its surface);
// read from / written to files and chunk buffers.
class Asura_PFX_Volume {
public:
    // Point volume, no flags.
    Asura_PFX_Volume() : m_eType(Asura_Volume_Point), m_uFlags(0) {}
    void ProcessFromFileHandle(int iFileHandle);
    void ProcessFromChunkBuffer(const char *&pcChunkBuffer);
    void FillInChunkBuffer(char *&pcChunkBuffer) const;
    void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    unsigned int GetChunkBufferSize() const;
    Asura_Vector_3 GeneratePointInVolume(Asura_RandomGenerator *pxRNG) const;
    Asura_Volume_Type m_eType;
    union {
        Asura_Volume_Cuboid_Desc m_xCuboidDesc;
        Asura_Volume_Sphere_Desc m_xSphereDesc;
        Asura_Volume_Spheroid_Desc m_xSpheroidDesc;
    };
    union {
        unsigned int m_uFlags;
        struct {
            // Spawn on the surface; rotate the generated point by the source's orientation.
            unsigned int m_bSpawnOnSurface:1, m_bUseOrientation:1;
        };
    };
};
// Layout checks
typedef char AsuraVolumeTypeSize[sizeof(Asura_Volume_Type) == 4 ? 1 : -1];
typedef char AsuraVolumeCuboidSize[sizeof(Asura_Volume_Cuboid_Desc) == 24 ? 1 : -1];
typedef char AsuraVolumeSphereSize[sizeof(Asura_Volume_Sphere_Desc) == 4 ? 1 : -1];
typedef char AsuraVolumeSpheroidSize[sizeof(Asura_Volume_Spheroid_Desc) == 12 ? 1 : -1];
typedef char AsuraPFXVolumeSize[sizeof(Asura_PFX_Volume) == 32 ? 1 : -1];
#define ASURA_VOLUME_OFFSET(type, member, offset) \
    typedef char type##_##member##_offset[(unsigned)&((type *)0)->member == offset ? 1 : -1]
ASURA_VOLUME_OFFSET(Asura_Volume_Cuboid_Desc, m_xBB, 0);
ASURA_VOLUME_OFFSET(Asura_Volume_Sphere_Desc, m_fRadius, 0);
ASURA_VOLUME_OFFSET(Asura_Volume_Spheroid_Desc, m_fExtentX, 0);
ASURA_VOLUME_OFFSET(Asura_Volume_Spheroid_Desc, m_fExtentY, 4);
ASURA_VOLUME_OFFSET(Asura_Volume_Spheroid_Desc, m_fExtentZ, 8);
ASURA_VOLUME_OFFSET(Asura_PFX_Volume, m_eType, 0);
ASURA_VOLUME_OFFSET(Asura_PFX_Volume, m_xCuboidDesc, 4);
ASURA_VOLUME_OFFSET(Asura_PFX_Volume, m_xSphereDesc, 4);
ASURA_VOLUME_OFFSET(Asura_PFX_Volume, m_xSpheroidDesc, 4);
ASURA_VOLUME_OFFSET(Asura_PFX_Volume, m_uFlags, 28);
#undef ASURA_VOLUME_OFFSET
#endif
