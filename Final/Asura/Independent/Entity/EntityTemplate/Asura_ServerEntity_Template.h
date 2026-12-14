#ifndef ASURA_SERVERENTITY_TEMPLATE_H
#define ASURA_SERVERENTITY_TEMPLATE_H

#include "Asura_Entity_Server.h"
#include "Asura_HashedList.h"
// Template entity input / output: name hash + its message block.
class Asura_TemplateEntityMessage {
public:
    unsigned int m_uNameHash;                   // 0x00
    unsigned short m_usMessageBlock;            // 0x04
};
typedef char AsuraTemplateEntityMessageSize[sizeof(Asura_TemplateEntityMessage) == 8 ? 1 : -1];

// Template entity: named inputs and outputs, a message block each. Kept in a list keyed by guid.
class Asura_ServerEntity_Template : public Asura_Entity_Server {
public:
    Asura_ServerEntity_Template(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ServerEntity_Template();
    virtual int GetChunkBufferSize();
    virtual void FillInChunkBuffer(char *&pcChunkBuffer);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
protected:
    virtual bool CanBeSavedToChunk() const { return true; }

    int m_iNumInputs;                           // 0x14
    Asura_TemplateEntityMessage *m_pxInputs;    // 0x18
    int m_iNumOutputs;                          // 0x1C
    Asura_TemplateEntityMessage *m_pxOutputs;   // 0x20
    bool m_bMaster;                             // 0x24
private:
    static Asura_Hashed_List<Asura_ServerEntity_Template> s_xList;
};
typedef char AsuraServerEntityTemplateSize[sizeof(Asura_ServerEntity_Template) == 40 ? 1 : -1];

#endif
