#ifndef ASURA_STATICMESSAGE_SYSTEM_H
#define ASURA_STATICMESSAGE_SYSTEM_H

// Static-message system. Messages stored in level / cutscene data, sent by block ID, now or after a delay.
class Asura_StaticMessage;
class Asura_StaticMessage_Handler;

// Two message sets: entity messages (block IDs 0..29999), cutscene messages (30000..59999).
enum Asura_StaticMessageSetIndex {
    ASURA_STATICMESSAGE_ENTITYSET = 0,
    ASURA_STATICMESSAGE_CUTSCENESET = 1,
    ASURA_STATICMESSAGE_NUMSETS = 2
};
//-----------------------------------------------------------------------------
// Purpose: Static-message system and its one handler. A filter callback can stop messages being sent.
//-----------------------------------------------------------------------------
class Asura_StaticMessage_System {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Update();
    static void ResetDelayedMessages();
    static bool ShouldSendMessage(const Asura_StaticMessage *pxMessage);
    static void SetMessageFilterCallback(bool (*)(const Asura_StaticMessage *));

    static Asura_StaticMessage_Handler s_xHandler;
};

// One message set: per message block, its messages and their count.
class Asura_StaticMessageSet {
public:
    void Initialise();
    void Shutdown();
    void SetupStorageSpace(unsigned short usNumberOfMessageBlocks);
    void DeleteMessageBlock(unsigned short usBlockIndex);
    int GetNumberOfMessagesInBlock(int iBlockIndex);
    Asura_StaticMessage *GetMessagePointer(int iBlockIndex, int iMessageIndex);

    unsigned short m_usNumberOfMessageBlocks;   // 0x00
    Asura_StaticMessage **m_ppxMessagesInBlock; // 0x04
    unsigned char *m_pucNumberOfMessagesInBlock;   // 0x08
};
typedef char AsuraStaticMessageSetSize[sizeof(Asura_StaticMessageSet) == 12 ? 1 : -1];
// Delayed message: block and index, time left, sender.
class Asura_DelayedStaticMessage {
public:
    unsigned short m_usBlockID;                 // 0x00
    unsigned short m_usMessageIndex;            // 0x02
    float m_fDelay;                             // 0x04
    unsigned int m_uFromGuid;                   // 0x08
};
typedef char AsuraDelayedStaticMessageSize[sizeof(Asura_DelayedStaticMessage) == 12 ? 1 : -1];
// Two message sets plus a queue of up to 100 delayed messages; sends message blocks.
class Asura_StaticMessage_Handler {
public:
    Asura_StaticMessage_Handler();
    ~Asura_StaticMessage_Handler();
    void Initialise();
    void Shutdown();
    void Reset();
    void ResetDelayedMessages();
    bool ConvertIDToIndex(int iBlockID, int *piBlockIndex, Asura_StaticMessageSetIndex *peSet);
    void Update();
private:
    static int DelayedMessageSort(const void *p1, const void *p2);
public:
    void SendMessages(int iBlockID, unsigned int uFrom, float fDelay);
    void QueueMessage(int iBlockID, int iMessageIndex, const Asura_StaticMessage *pxStaticMessage, unsigned int uFrom, float fExtraDelay);
    static void SendMessage(const Asura_StaticMessage *pxStaticMessage, unsigned int uFrom);
    void DeleteMessageBlock(unsigned short usBlockID);
    int GetNumberOfMessagesInBlock(int iBlock);
    Asura_StaticMessage *GetMessagePointer(int iBlock, int iIndex);

    Asura_StaticMessageSet m_xMessageSet[2];                    // 0x00
    int m_iNumDelayedMessages;                                  // 0x18
    int m_iNumDelayedMessagesBeingSent;                         // 0x1C
    Asura_DelayedStaticMessage m_xDelayedMessages[100];         // 0x20
};
typedef char AsuraStaticMessageHandlerSize[sizeof(Asura_StaticMessage_Handler) == 1232 ? 1 : -1];

#endif
