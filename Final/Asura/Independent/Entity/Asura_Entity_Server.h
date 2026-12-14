#ifndef ASURA_ENTITY_SERVER_H
#define ASURA_ENTITY_SERVER_H

// Server-side base of every game entity.
#include "Asura_Entity.h"

class Asura_Message;
class Asura_Chunk_Stream;
// Server entity event + the static message block it sends.
struct Asura_EventAndMessage {
    unsigned short m_usEventID;                // 0x00
    unsigned short m_usMessageBlockID;         // 0x02
};
template <class T> class Asura_Combined_List;
template <class T> class Asura_Classified_List;

//-----------------------------------------------------------------------------
// Purpose: Base of every server entity.
//-----------------------------------------------------------------------------
// Saves to / loads from chunk buffers and streams, sends client updates (always, never or on request) and its events'
// messages. Kept in a combined list, found by GUID.
class Asura_Entity_Server : public Asura_Entity {
public:
    static Asura_Combined_List<Asura_Entity_Server> s_xList;
    static Asura_Classified_List<Asura_Entity_Server> s_xUpdateableList;
    static Asura_Entity_Server *FindEntity(unsigned int guid);
    static Asura_Classified_List<Asura_Entity_Server> *GetList();
    static void DestroyAllEntities();
    Asura_Entity_Server(unsigned int uGuid);
    virtual ~Asura_Entity_Server();
    static void SkipDataInChunkBuffer(const char *&pcChunkBuffer);
    static void SkipDataInChunkStream(Asura_Chunk_Stream &xStream);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    void SetThisAndClientsAsDestroyed();
    virtual void PostLoadInitialise();
    virtual bool IsFilledFromChunkBuffer() const;
    virtual bool CanBeSavedToChunk() const;
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual bool IsChunkBufferServerOnly() const;
    virtual bool GetCanBeQuicksaved() const;
    virtual bool IsDestroyedOnQuickload() const;
    virtual void MakeClientUpdateMessage();
    void SetNeverUpdateClient();
    void SetAlwaysUpdateClient(bool bEnable);
    void RequestClientUpdate();
    void SetNeverUpdates(bool bNeverUpdates);
    int GetClientUpdateMode() const;
    void ReadEventsFromChunkBuffer(const char *&pcChunkBuffer);
    int GetNumEvents() const { return m_iNumberOfEvents; }
    const Asura_EventAndMessage *GetEvents() const { return m_pxEvents; }
protected:
    void SendMessagesForEvent(int iEventID);
private:
    int m_iNumberOfEvents;             // 0x0C
    Asura_EventAndMessage *m_pxEvents; // 0x10
};
typedef char AttractorServerBaseSize[sizeof(Asura_Entity_Server) == 20 ? 1 : -1];

#endif
