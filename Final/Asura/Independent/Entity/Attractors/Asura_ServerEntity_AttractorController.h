#ifndef ASURA_SERVERENTITY_ATTRACTORCONTROLLER_H
#define ASURA_SERVERENTITY_ATTRACTORCONTROLLER_H

#include "Asura_Entity_Server.h"
#include "Asura_Entity_Classification.h"

class Asura_Chunk_Stream;

// Attractor flags message: flags to change, new values, count of attractor IDs that follow.
class Asura_Message_AttractorFlags {
public:
    unsigned int m_uFlagsToSet;                 // 0x0
    unsigned int m_uFlags;                      // 0x4
    unsigned int m_uNumAttractorIDs;            // 0x8
};
typedef char AsuraMessageAttractorFlagsSize[sizeof(Asura_Message_AttractorFlags) == 12 ? 1 : -1];

// Sets / clears flags on a group of attractors (the tools' attractor ID and its compiled attractor IDs). Never
// updates; no client.
class Asura_ServerEntity_AttractorController : public Asura_Entity_Server {
public:
    Asura_ServerEntity_AttractorController(unsigned int uGuid)
        : Asura_Entity_Server(uGuid), m_uToolsAttractorID(0), m_uNumCompiledAttractorIDs(0), m_puCompiledAttractorIDs(0)
    {
        Classification = AsuraEntityClass_AttractorController;
        SetNeverUpdateClient();
        SetNeverUpdates(true);
    }
    virtual ~Asura_ServerEntity_AttractorController();
    static void Create(unsigned int uGuid, Asura_Chunk_Stream &xStream);
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
private:
    void SendAttractorFlagMessage(unsigned int uFlagsToSet, unsigned int uFlags);

    unsigned int m_uToolsAttractorID;           // 0x14
    unsigned int m_uNumCompiledAttractorIDs;    // 0x18
    unsigned int *m_puCompiledAttractorIDs;     // 0x1C
};
typedef char AsuraServerEntityAttractorControllerSize[sizeof(Asura_ServerEntity_AttractorController) == 32 ? 1 : -1];

#endif
