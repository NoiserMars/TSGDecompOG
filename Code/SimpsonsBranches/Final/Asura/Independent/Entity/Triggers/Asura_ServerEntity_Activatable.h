#ifndef ASURA_SERVERENTITY_ACTIVATABLE_H
#define ASURA_SERVERENTITY_ACTIVATABLE_H

#include "Asura_Entity_Server.h"

// Server entity that messages can activate / deactivate and trigger / untrigger. Inactive = never updates. The
// active flag is saved with it.
class Asura_ServerEntity_Activatable : public Asura_Entity_Server {
public:
    Asura_ServerEntity_Activatable(unsigned int uGuid, const char *&pcChunkBuffer);
    Asura_ServerEntity_Activatable(unsigned int uGuid);
    virtual ~Asura_ServerEntity_Activatable() {}
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void OnActivation();
    virtual void OnDeactivation();
    virtual void OnTrigger() {}
    virtual void OnUnTrigger() {}
    virtual void OnDestruction();
public:
    bool IsActive() const { return m_bActive; }
    // On a state change calls OnActivation / OnDeactivation, then sets the flag.
    void SetActive(const bool bActive)
    {
        if (!m_bActive && bActive)
            OnActivation();
        else if (m_bActive && !bActive)
            OnDeactivation();
        SetInternalActiveFlag(bActive);
    }
protected:
    // Sets the flag; an inactive entity never updates.
    void SetInternalActiveFlag(const bool bActive)
    {
        m_bActive = bActive;
        if (bActive)
            SetNeverUpdates(false);
        else
            SetNeverUpdates(true);
    }
public:
    static void ParseChunkBuffer(const char *&pcChunkBuffer, bool *pbActive, Asura_Entity_Server *pxServerEntity);

    unsigned char m_bActive:1;                                                        // 0x14
};

typedef char AsuraServerActivatableSize[sizeof(Asura_ServerEntity_Activatable) == 0x18 ? 1 : -1];

#endif
