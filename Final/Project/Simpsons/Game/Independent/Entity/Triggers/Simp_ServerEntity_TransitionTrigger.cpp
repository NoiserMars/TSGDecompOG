// Transition trigger: loads another level on firing. A "wm" (Wii Moment) target opens the Wii Moment dialog
// instead; a single-player transition to another episode clears both players' last character types.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_ServerEntity_TransitionTrigger.h"
#include "Asura_Message.h"
#include "Asura_StringUtil.h"
#include "Simp_Settings.h"
#include "Simp_Core.h"
#include "Simp_Menus.h"
#include "Simp_ServerEntity_Player.h"

extern "C" int strncmp(const char *, const char *, unsigned long);

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// A new trigger starts with an empty level name.
Simp_ServerEntity_TransitionTrigger::Simp_ServerEntity_TransitionTrigger(unsigned int uGUID)
    : Asura_ServerEntity_Trigger(uGUID), m_xLevelName("")
{
    Classification = SIMP_ENTITYCLASS_TRANSITIONTRIGGER;
}

// Compares the level names' first two chars after the "envs\" dir (episode number). New episode -> fresh
// transition data; same episode -> current players' data carried over.
// NOTE: the transition data is cleared field by field, as its constructor does.
bool Simp_ServerEntity_TransitionTrigger::HandleMessage(const Asura_Message *pxMsg)
{
    if (pxMsg && (int)pxMsg->m_usMsgID == ASURA_MSG_TRIGGER)
    {
        Simp_Settings::SetPendingLevelName(m_xLevelName.Buffer);
        if (Asura_StringUtil::StartsWith(m_xLevelName.Buffer, "wm", true))
        {
            Simp_Menus::StartWiiMomentDialog();
        }
        else
        {
            const char *pcCurrentLevel = Simp_Settings::s_acLevelName;
            pcCurrentLevel += strlen("envs\\");
            if (strncmp(pcCurrentLevel, m_xLevelName.Buffer, 2))
            {
                if (Simp_Settings::s_uNumberOfLocalPlayers == 1)
                {
                    Simp_ServerEntity_Player::s_uPlayer0LastCharacterType =
                        Simp_ServerEntity_Player::s_uPlayer1LastCharacterType = 0;
                }
                Simp_Settings::s_xTransitionData.m_uFlags = 0;
                for (int i = 0; i < 6; ++i) Simp_Settings::s_xTransitionData.m_afPlayerResources[i] = 0.0f;
                for (int j = 0; j < 46; ++j) Simp_Settings::s_xTransitionData.m_auPlayerInventory[j] = 0;
                Simp_Settings::s_xTransitionData.m_fLevelTimer = 0.0f;
                Simp_Settings::s_xTransitionData.m_uNumDeaths = 0;
            }
            else
            {
                Simp_Settings::s_xTransitionData.SaveData();
            }
            Simp_Core::RequestState(SIMP_GAMESTATE_TRANSITION);
        }
        return true;
    }
    return false;
}

// Saves version (1), the trigger's own record, then the level name.
void Simp_ServerEntity_TransitionTrigger::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 1;
    Asura_ServerEntity_Trigger::WriteToChunkStream(xStream);
    xStream << m_xLevelName;
}

// Creates a trigger for the GUID and reads it from the level chunk. Never updates, on the server or the client.
void Simp_ServerEntity_TransitionTrigger::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_TransitionTrigger *pxTrigger = new Simp_ServerEntity_TransitionTrigger(uGUID);

    if (pxTrigger)
    {
        Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBfr);
        pxTrigger->ReadFromChunkStream(xStream);
        pxTrigger->SetNeverUpdates(true);
        pxTrigger->SetNeverUpdateClient();
    }
}

// Reads the version word, the trigger's record, then the level name.
void Simp_ServerEntity_TransitionTrigger::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    unsigned int uVersion;
    xStream >> uVersion;
    Asura_ServerEntity_Trigger::ReadFromChunkStream(xStream);
    xStream.ReadString(&m_xLevelName);
}
