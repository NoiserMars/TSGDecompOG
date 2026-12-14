#ifndef SIMP_CLIENTENTITY_CAMERAVOLUME_H
#define SIMP_CLIENTENTITY_CAMERAVOLUME_H

#include "Asura_ClientEntity_CameraVolume.h"
#include "Simp_CameraVolumeData.h"

// Client-side camera volume. The engine camera volume plus the game's camera settings for the mode it selects.
class Simp_ClientEntity_CameraVolume : public Asura_ClientEntity_CameraVolume {
public:
    Simp_ClientEntity_CameraVolume(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Simp_ClientEntity_CameraVolume();
    virtual bool CheckVolume(const Asura_Vector_3 &xPosition, int &iPriority, unsigned int uGuidRequesting) const;
    // Finds a camera volume by its entity GUID.
    static Simp_ClientEntity_CameraVolume *FindEntity(unsigned int guid)
    {
        return static_cast<Simp_ClientEntity_CameraVolume *>(Asura_ClientEntity_CameraVolume::FindEntity(guid));
    }
    const Simp_CameraVolumeData &GetProperty() const { return m_xProperty; }

    Simp_CameraVolumeData m_xProperty;   // 0x1C camera settings
};

typedef char SimpCameraVolumePropertyOffset[(unsigned)&((Simp_ClientEntity_CameraVolume *)0)->m_xProperty == 28 ? 1 : -1];

#endif
