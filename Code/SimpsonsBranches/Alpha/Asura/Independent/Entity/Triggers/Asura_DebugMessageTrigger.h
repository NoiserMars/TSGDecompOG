#ifndef ASURA_DEBUGMESSAGETRIGGER_H
#define ASURA_DEBUGMESSAGETRIGGER_H

// Debug message trigger plus its per-frame message queue. Entity classification 47 is the debug message trigger's.
#include "Asura_ServerEntity_Trigger.h"
#include "Asura_String.h"

// Queued debug message: screen position, colour, text.
class Asura_DebugMessageTrigger_Message {
public:
    float fX;                                       // 0x00 screen x
    float fY;                                       // 0x04 screen y
    unsigned int uColor;                            // 0x08 packed colour
    char *szString;                                 // 0x0C the text
};

// Queue of up to 32 debug messages drawn this frame.
class Asura_DebugMessageTrigger_Messages {
public:
    static void Render(int iFont);
    // Queues one message if there's room.
    static void AddMessage(char *szString, float fX, float fY, unsigned int uColor)
    {
        if (s_iNumDebugMessages < 32) {
            Asura_DebugMessageTrigger_Message &xMessage = s_axDebugMessages[s_iNumDebugMessages];
            xMessage.fX = fX;
            xMessage.fY = fY;
            xMessage.uColor = uColor;
            s_iNumDebugMessages++;
            xMessage.szString = szString;
        }
    }
    static int s_iNumDebugMessages;
    static Asura_DebugMessageTrigger_Message s_axDebugMessages[32];
};

// Trigger that shows a string from its chunk on screen for a while after an optional delay, in its own colour.
class Asura_ServerEntity_DebugMessageTrigger : public Asura_ServerEntity_Trigger {
public:
    Asura_ServerEntity_DebugMessageTrigger(unsigned int uGuid);
    virtual bool IsFilledFromChunkBuffer() const { return false; }
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual bool IsTriggered();
    virtual void OnTrigger();
    virtual void OnUnTrigger();
    static void CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer);
    virtual void InitialiseFromChunkBuffer(const char *&pcChunkBuffer);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream);
    virtual void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    virtual void Update();
    static void AddConsoleCommands();
    static bool ConsoleCmd_DebugMessageTriggerEnable(bool bEnable, bool bQuery, bool bHelp);

    static bool s_bEnableMessages;                  // whether messages are shown
    static unsigned int m_uStringDisplayCount;      // the running count that picks each message's row

    Asura_String m_xStringToDisplay;                // 0x20 the string to show
    float m_fPreDisplayTime;                        // 0x2C delay before it shows
    float m_fTimeToDisplayString;                   // 0x30 how long it shows (negative: for ever)
    unsigned int m_uDisplayOffset;                  // 0x34 screen row
    float m_fTimer;                                 // 0x38 time shown so far
    float m_fPreDisplayTimer;                       // 0x3C time waited so far
    bool m_bDisplayingString;                       // 0x40 showing (or waiting to show)
    float m_fR;                                     // 0x44 colour, red (0..255)
    float m_fG;                                     // 0x48 colour, green (0..255)
    float m_fB;                                     // 0x4C colour, blue (0..255)
    int m_iDrawInWorld;                             // 0x50 draw in the world rather than on screen
};

#endif
