#ifndef ASURA_STATICMESSAGE_H
#define ASURA_STATICMESSAGE_H

// Message stored in level data. ID, receiver, optional data block, delay, send chance, flags.
class Asura_StaticMessage {
public:
    Asura_StaticMessage()
        : m_usMsgID(0), m_usDataSize(0), m_uSendTo(0), m_pData(0), m_fDelay(0.0f), m_fProbability(1.0f), m_uFlags(0)
    {
    }
    void DeallocateMessageData();
    // Probability below 1 -> sent at random.
    bool IsRandom() const { return m_fProbability != 1.0f; }

    unsigned short m_usMsgID;      // 0x00
    unsigned short m_usDataSize;   // 0x02
    unsigned int m_uSendTo;        // 0x04
    void *m_pData;                 // 0x08
    float m_fDelay;                // 0x0C
    float m_fProbability;          // 0x10
    unsigned int m_uFlags;         // 0x14
};
typedef char AsuraStaticMessageSize[sizeof(Asura_StaticMessage) == 24 ? 1 : -1];

#endif
