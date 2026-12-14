// GUI message pump. 128-message queue; reading past the last posted message empties it. DeleteMessagesForMenu closes
// the gap left by each message to the menu, then rescans from the second entry.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_MessagePump.h"

extern "C" void *memcpy(void *pvDestination, const void *pvSource, unsigned long uSize);
extern "C" void *memset(void *pvDestination, int iValue, unsigned long uSize);

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_Message_GUIMenu_Notify *Asura_GUIMenu_MessagePump::m_pucMessage;
unsigned int Asura_GUIMenu_MessagePump::m_uMessageIndexToProcess;
unsigned int Asura_GUIMenu_MessagePump::m_uMessageIndexCanPostTo;

void Asura_GUIMenu_MessagePump::Initialise()
{
    m_uMessageIndexToProcess = 0;
    m_uMessageIndexCanPostTo = 0;
    m_pucMessage = new Asura_Message_GUIMenu_Notify[128];
}

void Asura_GUIMenu_MessagePump::Reset()
{
    m_uMessageIndexToProcess = 0;
    m_uMessageIndexCanPostTo = 0;
}

void Asura_GUIMenu_MessagePump::Shutdown()
{
    if (m_pucMessage) {
        delete[] m_pucMessage;
        m_pucMessage = 0;
    }
}

Asura_Message_GUIMenu_Notify *Asura_GUIMenu_MessagePump::GetNextMessage()
{
    Asura_Message_GUIMenu_Notify *pxMessage = 0;
    if (m_uMessageIndexToProcess < m_uMessageIndexCanPostTo) {
        pxMessage = &m_pucMessage[m_uMessageIndexToProcess];
        m_uMessageIndexToProcess++;
    } else {
        Reset();
    }
    return pxMessage;
}

bool Asura_GUIMenu_MessagePump::PostMessage(unsigned int uTo, unsigned int uFrom, unsigned int uActionType,
                                            unsigned int uWidgetType, unsigned int uData)
{
    bool bPosted = false;
    if (m_uMessageIndexCanPostTo < 128 && m_pucMessage) {
        bPosted = true;
        m_pucMessage[m_uMessageIndexCanPostTo].uToID = uTo;
        m_pucMessage[m_uMessageIndexCanPostTo].uFromID = uFrom;
        m_pucMessage[m_uMessageIndexCanPostTo].uActionType = uActionType;
        m_pucMessage[m_uMessageIndexCanPostTo].WidgetType = uWidgetType;
        m_pucMessage[m_uMessageIndexCanPostTo].uData = uData;
        m_uMessageIndexCanPostTo++;
    }
    return bPosted;
}

void Asura_GUIMenu_MessagePump::DeleteMessagesForMenu(unsigned int uMenuHash)
{
    if (m_pucMessage) {
        for (unsigned int u = 0; u < m_uMessageIndexCanPostTo; u++) {
            if (uMenuHash == m_pucMessage[u].uToID) {
                for (; u < m_uMessageIndexCanPostTo - 1; u++) {
                    memcpy(&m_pucMessage[u], &m_pucMessage[u + 1], sizeof(Asura_Message_GUIMenu_Notify));
                    memset(&m_pucMessage[u + 1], 0, sizeof(Asura_Message_GUIMenu_Notify));
                    if (m_uMessageIndexCanPostTo < m_uMessageIndexToProcess)
                        m_uMessageIndexToProcess = m_uMessageIndexCanPostTo;
                }
                m_uMessageIndexCanPostTo--;
                u = 0;
            }
        }
    }
}
