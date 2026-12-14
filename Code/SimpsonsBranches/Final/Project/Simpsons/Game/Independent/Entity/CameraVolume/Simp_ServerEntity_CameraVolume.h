#ifndef SIMP_SERVERENTITY_CAMERAVOLUME_H
#define SIMP_SERVERENTITY_CAMERAVOLUME_H

#include "Asura_ServerEntity_CameraVolume.h"

// Server-side camera volume. No camera settings of its own: they live on the client volume with the same GUID,
// and the server reads/writes them through it.
class Simp_ServerEntity_CameraVolume : public Asura_ServerEntity_CameraVolume {
public:
    Simp_ServerEntity_CameraVolume(unsigned int uGuid);
    virtual ~Simp_ServerEntity_CameraVolume();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBfr)
    {
        Simp_ServerEntity_CameraVolume *pxEntity = new Simp_ServerEntity_CameraVolume(uGuid);
        if (pxEntity)
        {
            pxEntity->InitialiseFromChunkBuffer(pcChunkBfr);
        }
    }
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
};

typedef char SimpServerCameraVolumeSize[sizeof(Simp_ServerEntity_CameraVolume) == 0x18 ? 1 : -1];

#endif
