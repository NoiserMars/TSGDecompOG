#ifndef ASURA_SERVERENTITY_CONSOLEVAR_H
#define ASURA_SERVERENTITY_CONSOLEVAR_H

#include "Asura_Entity_Server.h"
#include "Asura_HashedList.h"
#include "Asura_CommandConsole_VarRepository.h"

// Entity bound to a console variable. Messages change the variable; can follow a tracked entity and send a change
// message. All of them live in one hashed list.
class Asura_ServerEntity_ConsoleVar : public Asura_Entity_Server {
public:
    Asura_ServerEntity_ConsoleVar(unsigned int uGuid);
    virtual ~Asura_ServerEntity_ConsoleVar();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
protected:
    void UpdateFromTrackedEntity();
    void SetData(int iData);
    void SetData(float fData, bool bChangesEveryFrame);
    void SendChangeMessage(float fData, bool bGuarantee);

private:
    static Asura_Hashed_List<Asura_ServerEntity_ConsoleVar> s_xList;

    Asura_CommandConsole_VarRepository::Var::TYPE m_eType;  // 0x14
    unsigned int m_uEntityToTrackGuid;                      // 0x18
    unsigned int m_uFlags;                                  // 0x1C
    float m_fTimeOfLastChangeMessage;                       // 0x20
};
typedef char AsuraServerEntityConsoleVarSize[sizeof(Asura_ServerEntity_ConsoleVar) == 36 ? 1 : -1];

#endif
