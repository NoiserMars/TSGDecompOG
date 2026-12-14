#ifndef ASURA_SERVERENTITY_CAMERAVOLUME_H
#define ASURA_SERVERENTITY_CAMERAVOLUME_H

#include "Asura_ServerEntity_Activatable.h"
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Guid.h"

// Camera volume. Activatable entity with no data of its own; (de)activation sends a guaranteed activate /
// deactivate message to address 2.
class Asura_ServerEntity_CameraVolume : public Asura_ServerEntity_Activatable {
public:
    Asura_ServerEntity_CameraVolume(unsigned int uGuid);
    virtual ~Asura_ServerEntity_CameraVolume();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void OnActivation()
    {
        m_bActive = true;
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_ACTIVATE, 0, 0, 0);
        if (pxMessage) {
            pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxMessage->From = Guid;
            pxMessage->m_bGuaranteed = true;
            Asura_Network::Send(pxMessage, true, true);
        }
    }
    virtual void OnDeactivation()
    {
        m_bActive = false;
        Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_DEACTIVATE, 0, 0, 0);
        if (pxMessage) {
            pxMessage->To = ASURA_GUID_MY_CLIENT_ENTITIES;
            pxMessage->From = Guid;
            pxMessage->m_bGuaranteed = true;
            Asura_Network::Send(pxMessage, true, true);
        }
    }
};

typedef char AsuraServerCameraVolumeSize[sizeof(Asura_ServerEntity_CameraVolume) == 0x18 ? 1 : -1];

#endif
