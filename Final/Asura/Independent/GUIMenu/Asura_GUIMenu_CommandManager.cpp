// GUI command manager. A button runs every console command whose action mask matches the accepted button, optionally
// playing the accept sound (any success) or the fail sound.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_CommandManager.h"
#include "Asura_GUIMenu_Audio.h"
#include "Asura_Chunk_Stream.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_CommandManager::Asura_GUIMenu_CommandManager()
{
    m_uNumActionButtonCommands = 0;
    m_pxActionButtonCommand = 0;
}

Asura_GUIMenu_CommandManager::~Asura_GUIMenu_CommandManager()
{
    if (m_pxActionButtonCommand) {
        delete[] m_pxActionButtonCommand;
        m_pxActionButtonCommand = 0;
    }
    m_uNumActionButtonCommands = 0;
}

// Frees the old command array and allocates uMaxCommands new entries, action mask 16 each.
void Asura_GUIMenu_CommandManager::Initialise(unsigned int uMaxCommands)
{
    if (m_pxActionButtonCommand) {
        delete[] m_pxActionButtonCommand;
        m_pxActionButtonCommand = 0;
    }
    if (!m_pxActionButtonCommand) {
        m_pxActionButtonCommand = new Asura_GUIMenu_ActionButtonCommand[uMaxCommands];
        for (unsigned int u = 0; u < uMaxCommands; ++u)
            m_pxActionButtonCommand[u].m_uButtonAction = 16;
    }
}

void Asura_GUIMenu_CommandManager::Execute(unsigned int uButtonAcceptType, bool bPlaySound) const
{
    unsigned int u;
    unsigned int uSucceeded = 0;
    unsigned int uFailed = 0;
    for (u = 0; u < m_uNumActionButtonCommands; ++u) {
        if (uButtonAcceptType & m_pxActionButtonCommand[u].m_uButtonAction) {
            const Asura_GUIMenu_ConsoleCmd &xCommand = m_pxActionButtonCommand[u].m_xCommand;
            if (xCommand.m_xConsoleCmdName.LengthInCharacters) {
                bool bResult = xCommand.Execute(0, 0);
                if (bResult)
                    ++uSucceeded;
                if (!bResult)
                    ++uFailed;
            }
        }
    }
    if (bPlaySound) {
        if (uSucceeded)
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_ACCEPT);
        else if (uFailed)
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
    }
}

void Asura_GUIMenu_CommandManager::Execute(unsigned int uButtonAcceptType, int iArgument, bool bPlaySound) const
{
    unsigned int u;
    unsigned int uSucceeded = 0;
    unsigned int uFailed = 0;
    for (u = 0; u < m_uNumActionButtonCommands; ++u) {
        if (uButtonAcceptType & m_pxActionButtonCommand[u].m_uButtonAction) {
            const Asura_GUIMenu_ConsoleCmd &xCommand = m_pxActionButtonCommand[u].m_xCommand;
            if (xCommand.m_xConsoleCmdName.LengthInCharacters) {
                char acBuffer[12];
                Asura_PrintfToBfr(acBuffer, "%d", 12, true, iArgument);
                bool bResult = xCommand.Execute(acBuffer, 0);
                if (bResult)
                    ++uSucceeded;
                if (!bResult)
                    ++uFailed;
            }
        }
    }
    if (bPlaySound) {
        if (uSucceeded)
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_ON_ACCEPT);
        else if (uFailed)
            Asura_GUIMenu_Audio::Play(ASURA_GUIMENU_AUDIO_TYPE_FAILURE);
    }
}

bool Asura_GUIMenu_CommandManager::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion, u;
    xStream >> uVersion;
    if (uVersion != 0)
        return false;
    xStream >> m_uNumActionButtonCommands;
    Initialise(m_uNumActionButtonCommands);
    for (u = 0; u < m_uNumActionButtonCommands; ++u) {
        xStream >> m_pxActionButtonCommand[u].m_uButtonAction;
        m_pxActionButtonCommand[u].m_xCommand.ReadFromChunkStream(xStream);
    }
    return true;
}

void Asura_GUIMenu_CommandManager::Copy(const Asura_GUIMenu_CommandManager *pxCmdManager)
{
    m_uNumActionButtonCommands = pxCmdManager->m_uNumActionButtonCommands;
    for (unsigned int u = 0; u < m_uNumActionButtonCommands; ++u) {
        m_pxActionButtonCommand[u].m_uButtonAction = pxCmdManager->m_pxActionButtonCommand[u].m_uButtonAction;
        m_pxActionButtonCommand[u].m_xCommand.Copy(&pxCmdManager->m_pxActionButtonCommand[u].m_xCommand);
    }
}

void Asura_GUIMenu_CommandManager::SetActionButtonCount(unsigned int uCount)
{
    if (uCount < 4)
        m_uNumActionButtonCommands = uCount;
}

Asura_GUIMenu_ActionButtonCommand *Asura_GUIMenu_CommandManager::GetActionButtonCommandData(unsigned int uIndex)
{
    if (uIndex < m_uNumActionButtonCommands)
        return &m_pxActionButtonCommand[uIndex];
    return 0;
}
