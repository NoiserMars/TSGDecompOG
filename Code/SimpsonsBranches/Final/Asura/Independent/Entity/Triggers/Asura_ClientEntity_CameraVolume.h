#ifndef ASURA_CLIENTENTITY_CAMERAVOLUME_H
#define ASURA_CLIENTENTITY_CAMERAVOLUME_H

// Client camera volume: oriented boxes used by the camera system.
#include "Asura_ClientEntity_Activatable.h"
#include "Asura_HashedList.h"

#include "Asura_OrientedVolume.h"

// Oriented volume list with a priority; read from / written to chunk buffers.
class Asura_CameraMultiVolume {
public:
    Asura_CameraMultiVolume() : m_iNumOBB(0), m_pxVolumes(0), m_iPriority(50) {}
    ~Asura_CameraMultiVolume() { delete[] m_pxVolumes; }
    int GetChunkBufferSize() const;
    void FillInChunkBuffer(char *&pcChunkBuffer);
    void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    static int GetChunkBufferSize_V0();
    static void FillInChunkBuffer_V0(char *&pcChunkBuffer);
    static void SkipChunk(const char *&pcChunkBuffer);
    // True if the pos is inside any of the volumes; a set with no volumes contains everything.
    bool Contains(const Asura_Vector_3 &xPosition) const
    {
        if (m_iNumOBB == 0) return true;
        for (int i = 0; i < m_iNumOBB; i++)
            if (m_pxVolumes[i].Contains(xPosition)) return true;
        return false;
    }
    int m_iNumOBB;                     // 0x00
    Asura_OrientedVolume *m_pxVolumes; // 0x04
    int m_iPriority;                   // 0x08
};

// Client entity with a camera multi-volume and the GUID of the camera that owns it.
class Asura_ClientEntity_CameraVolume : public Asura_ClientEntity_Activatable {
public:
    Asura_ClientEntity_CameraVolume(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ClientEntity_CameraVolume();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    virtual void SetOwnerGuid(const unsigned int uGuid) { m_uOwnerGuid = uGuid; }
    virtual unsigned int GetOwnerGuid() { return m_uOwnerGuid; }
    virtual bool CheckVolume(const Asura_Vector_3 &xPosition, int &iPriority, unsigned int uGuidRequesting) const;
    static Asura_ClientEntity_CameraVolume *FindVolume(const Asura_Vector_3 &xPosition, const unsigned int uPreviousVolume,
                                                       const unsigned int uGuidRequesting);
    static Asura_Hashed_List<Asura_ClientEntity_CameraVolume> s_xList;
    // Finds a live camera volume by GUID (999 is no entity).
    static Asura_ClientEntity_CameraVolume *FindEntity(unsigned int guid)
    {
        Asura_Hashed_Node<Asura_ClientEntity_CameraVolume> *node;
        if (guid == 999) return 0;
        for (node = s_xList.m_ppxHeadOfList[guid & (s_xList.m_uHashSize - 1)]; node; node = node->m_pxNext) {
            if (guid == node->m_pxObject->GetGuid() && !node->m_pxObject->IsDestroyed() && !node->m_bDeleted)
                return node->m_pxObject;
        }
        return 0;
    }

    Asura_CameraMultiVolume m_xVolume;   // 0x0C
    unsigned int m_uOwnerGuid;           // 0x18
};

// Layout checks
typedef char CameraMultiVolumeSize[sizeof(Asura_CameraMultiVolume) == 12 ? 1 : -1];
typedef char CameraVolumeVolumeOffset[(unsigned)&((Asura_ClientEntity_CameraVolume *)0)->m_xVolume == 12 ? 1 : -1];
typedef char CameraVolumeOwnerOffset[(unsigned)&((Asura_ClientEntity_CameraVolume *)0)->m_uOwnerGuid == 24 ? 1 : -1];

#endif
