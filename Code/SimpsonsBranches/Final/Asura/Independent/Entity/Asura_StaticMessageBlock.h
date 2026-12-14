#ifndef ASURA_STATICMESSAGEBLOCK_H
#define ASURA_STATICMESSAGEBLOCK_H

#include "Asura_StaticMessage.h"

class Asura_Chunk_Stream;
class Asura_StaticMessage_Handler;

// Block of stored messages read from a chunk stream and sent together (e.g. when a line of dialogue plays).
class Asura_StaticMessageBlock {
public:
    Asura_StaticMessageBlock();
    ~Asura_StaticMessageBlock();
    void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    void SendMessagesForDialogueSystem(unsigned int uSpeaker, unsigned short usExtraMessageBlock,
                                       Asura_StaticMessage_Handler *pxHandler) const;

private:
    unsigned int m_uNumMessages;          // 0x00
    Asura_StaticMessage *m_pxMessages;    // 0x04
};
typedef char AsuraStaticMessageBlockSize[sizeof(Asura_StaticMessageBlock) == 8 ? 1 : -1];

#endif
