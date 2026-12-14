// Debug message trigger. Shows a string from its chunk on screen for a while after an optional delay, in its own
// colour; each new message one row (20 units) below the last. Up to 32 messages per frame are queued and drawn by
// Asura_DebugMessageTrigger_Messages::Render. Message 14 cancels the display.
#include "Asura_DebugMessageTrigger.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Chunk_Stream.h"
#include "Asura_CommandConsole.h"
#include "Asura_Font_System.h"
#include "Asura_Message.h"
#include "Asura_Render.h"
#include "Asura_RGBA_Packing.h"
#include "Asura_Timers.h"

// NOTE: raised automatic-inline limit so the (unsigned int) ctor inlines into CreateFromChunkBuffer as in the
// original.
#pragma inline_max_auto_size(100)

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Messages shown or not (the DebugMessageTriggerEnable command), and the running count that picks each message's row.
bool Asura_ServerEntity_DebugMessageTrigger::s_bEnableMessages = true;
unsigned int Asura_ServerEntity_DebugMessageTrigger::m_uStringDisplayCount;

// New trigger: "Text" in white for 10 seconds, no delay, on screen (not in the world).
// NOTE: only ever inlined into CreateFromChunkBuffer; the build drops its own copy.
Asura_ServerEntity_DebugMessageTrigger::Asura_ServerEntity_DebugMessageTrigger(unsigned int uGuid)
    : Asura_ServerEntity_Trigger(uGuid)
{
    Asura_DebugMessageTrigger_Messages::s_iNumDebugMessages = 0;
    Classification = 47;
    m_fR = 255.0f;
    m_fG = 255.0f;
    m_fB = 255.0f;
    m_xStringToDisplay = "Text";
    m_fTimeToDisplayString = 10.0f;
    m_fPreDisplayTime = 0.0f;
    m_bDisplayingString = false;
    m_fPreDisplayTimer = 0.0f;
    m_fTimer = 0.0f;
    m_uDisplayOffset = 0;
    m_iDrawInWorld = 0;
}

// Message 14 stops the display.
bool Asura_ServerEntity_DebugMessageTrigger::HandleMessage(const Asura_Message *pxMessage)
{
    if (IsDestroyed())
        return true;
    if (pxMessage) {
        switch (pxMessage->m_usMsgID) {
        case 14:
            m_bDisplayingString = false;
            m_fTimer = 0.0f;
            return true;
        }
    }
    return Asura_ServerEntity_Trigger::HandleMessage(pxMessage);
}

bool Asura_ServerEntity_DebugMessageTrigger::IsTriggered()
{
    return m_bDisplayingString;
}

// Starts the display on the next row (wraps after 10).
void Asura_ServerEntity_DebugMessageTrigger::OnTrigger()
{
    m_bDisplayingString = true;
    m_fTimer = 0.0f;
    m_fPreDisplayTimer = 0.0f;
    if (++m_uStringDisplayCount > 10)
        m_uStringDisplayCount = 0;
    m_uDisplayOffset = m_uStringDisplayCount;
    Asura_ServerEntity_Trigger::OnTrigger();
}

void Asura_ServerEntity_DebugMessageTrigger::OnUnTrigger()
{
    m_bDisplayingString = false;
    m_fTimer = 0.0f;
    m_fPreDisplayTimer = 0.0f;
    Asura_ServerEntity_Trigger::OnUnTrigger();
}

void Asura_ServerEntity_DebugMessageTrigger::CreateFromChunkBuffer(unsigned int uGuid, const char *&pcChunkBuffer)
{
    Asura_ServerEntity_DebugMessageTrigger *pxTrigger = new Asura_ServerEntity_DebugMessageTrigger(uGuid);
    if (pxTrigger)
        pxTrigger->InitialiseFromChunkBuffer(pcChunkBuffer);
}

void Asura_ServerEntity_DebugMessageTrigger::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    Asura_ServerEntity_DebugMessageTrigger::ReadFromChunkStream(xStream);
}

// Reads the trigger's record, then by version: display time and string (1), delay (2), colour (3), draw in the
// world (4).
void Asura_ServerEntity_DebugMessageTrigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    Asura_ServerEntity_Trigger::ReadFromChunkStream(xStream);
    int iVersion;
    xStream >> iVersion;
    if (iVersion >= 1) {
        xStream >> m_fTimeToDisplayString;
        xStream.ReadString(&m_xStringToDisplay);
    }
    if (iVersion >= 2)
        xStream >> m_fPreDisplayTime;
    if (iVersion >= 3) {
        xStream >> m_fR;
        xStream >> m_fG;
        xStream >> m_fB;
    }
    if (iVersion >= 4)
        xStream >> m_iDrawInWorld;
}

void Asura_ServerEntity_DebugMessageTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    Asura_ServerEntity_Trigger::WriteToChunkStream(xStream);
    xStream << 4;
    xStream << m_fTimeToDisplayString;
    xStream << m_xStringToDisplay;
    xStream << m_fPreDisplayTime;
    xStream << m_fR;
    xStream << m_fG;
    xStream << m_fB;
    xStream << m_iDrawInWorld;
}

// Waits out the delay, then shows the string until its time runs out (negative time = for ever).
void Asura_ServerEntity_DebugMessageTrigger::Update()
{
    if (IsDestroyed())
        return;
    if (!m_bDisplayingString)
        return;
    if (m_fPreDisplayTimer < m_fPreDisplayTime) {
        m_fPreDisplayTimer += Asura_Timers::GetGameTimeSlice();
        return;
    }
    m_fTimer += Asura_Timers::GetGameTimeSlice();
    if (m_fTimer >= m_fTimeToDisplayString)
        m_bDisplayingString = false;
    if (m_fTimeToDisplayString < 0.0f)
        m_bDisplayingString = true;
    if (!s_bEnableMessages)
        return;
    Asura_RGBA xColour(m_fR / 255.0f, m_fG / 255.0f, m_fB / 255.0f, 1.0f);
    Asura_DebugMessageTrigger_Messages::AddMessage(m_xStringToDisplay.Buffer, 100.0f, 100.0f + (float)(m_uDisplayOffset * 20),
                                                   PackColour(xColour));
}

void Asura_ServerEntity_DebugMessageTrigger::AddConsoleCommands()
{
    Asura_CommandConsole::AddCmd(L"DebugMessageTriggerEnable", ConsoleCmd_DebugMessageTriggerEnable,
                                 Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
}

bool Asura_ServerEntity_DebugMessageTrigger::ConsoleCmd_DebugMessageTriggerEnable(bool bEnable, bool bQuery, bool bHelp)
{
    if (bHelp) {
        Asura_CommandConsole::Printf(L"Sets whether debug message trigger text should be displayed");
        Asura_CommandConsole::Printf(L"Syntax: DebugMessageTriggerEnable <true | false>");
    } else {
        if (!bQuery)
            s_bEnableMessages = bEnable;
        Asura_CommandConsole::Printf(L"Debug Message Trigger: %ls.", s_bEnableMessages ? L"enabled" : L"disabled");
    }
    return true;
}

// This frame's queued messages.
int Asura_DebugMessageTrigger_Messages::s_iNumDebugMessages;
Asura_DebugMessageTrigger_Message Asura_DebugMessageTrigger_Messages::s_axDebugMessages[32];

// Draws and empties the queued messages.
void Asura_DebugMessageTrigger_Messages::Render(int iFont)
{
    if (s_iNumDebugMessages > 0) {
        Asura_Font_System::SetFont(iFont);
        for (int i = 0; i < s_iNumDebugMessages; i++) {
            Asura_Font_System::Print(s_axDebugMessages[i].fX, s_axDebugMessages[i].fY, 1.0f, s_axDebugMessages[i].uColor, 0,
                                     s_axDebugMessages[i].szString);
        }
        Asura_Render::Platform_FlushDisplay();
        s_iNumDebugMessages = 0;
    }
}
