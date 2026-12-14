#ifndef ASURA_SERVERENTITY_DIALOGUETRIGGER_H
#define ASURA_SERVERENTITY_DIALOGUETRIGGER_H

#include "Asura_ServerEntity_Activatable.h"
#include "Asura_HeapArray.h"
#include "Asura_Platform_MemoryManagement.h"

class Asura_Dialogue_Event;

// Dialogue character -> GUID of the entity speaking for it.
class Asura_Dialogue_CharacterMapping {
public:
    unsigned int m_uCharacterHashID;            // 0x0
    unsigned int m_uCharacterGuid;              // 0x4
};
typedef char AsuraDialogueCharacterMappingSize[sizeof(Asura_Dialogue_CharacterMapping) == 8 ? 1 : -1];

// The character mappings of a dialogue trigger.
class Asura_Dialogue_CharacterMappingList {
public:
    Asura_HeapArray<Asura_Dialogue_CharacterMapping> m_xMappings;   // 0x0
};
typedef char AsuraDialogueCharacterMappingListSize[sizeof(Asura_Dialogue_CharacterMappingList) == 8 ? 1 : -1];

// Dialogue trigger. On trigger, plays its dialogue event with the characters mapped to entities. Has its own
// message block too.
class Asura_ServerEntity_DialogueTrigger : public Asura_ServerEntity_Activatable {
public:
    Asura_ServerEntity_DialogueTrigger(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual ~Asura_ServerEntity_DialogueTrigger();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
protected:
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void OnTrigger();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool CanBeSavedToChunk() const { return true; }
    virtual bool IsFilledFromChunkBuffer() const { return false; }

    unsigned int m_uEventHash;                          // 0x18
    Asura_Dialogue_Event *m_pxEvent;                    // 0x1C
    Asura_Dialogue_CharacterMappingList *m_pxMappings;  // 0x20
    unsigned short m_usMessageBlock;                    // 0x24
};
typedef char AsuraServerEntityDialogueTriggerSize[sizeof(Asura_ServerEntity_DialogueTrigger) == 40 ? 1 : -1];

#endif
