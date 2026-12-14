#ifndef ASURA_MESSAGEHEADER_H
#define ASURA_MESSAGEHEADER_H

class Asura_Message;

// Packed message header: ID, entity classification, recipient / sender GUIDs, sent time, payload size.
class Asura_MessageHeader {
public:
    unsigned short m_usMsgID;                   // 0x0
    unsigned short m_usEntityClassification;    // 0x2
    unsigned int m_uToGuid;                     // 0x4
    unsigned int m_uFromGuid;                   // 0x8
    float m_fSentTime;                          // 0xC
    unsigned int m_uDataSize;                   // 0x10
};
typedef char AsuraMessageHeaderSize[sizeof(Asura_MessageHeader) == 20 ? 1 : -1];

// A word read as an int or a float.
union Asura_IntOrFloat {
    int I;
    float F;
};

// Packs a message into a buffer; unpacks a message header from one.
class Asura_MessagePacking {
public:
    static unsigned int PackMessageToBuffer(unsigned char *pucBuffer, unsigned int uBufferSize, const Asura_Message &xMsg);
    static const void *UnpackBufferToMessageHeader(const void *pData, Asura_MessageHeader &xMsgHeader);
};

#endif
