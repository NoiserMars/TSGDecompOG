// Network client engine message handler. Takes the engine messages the project lets through; everything else goes to
// the platform handler, then the project's. Music volumes are bytes in 1/128 steps.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_Timers.h"
#include "Asura_Beam_System.h"
#include "Asura_Music_System.h"
#include "Asura_MetaMusic_System.h"
#include "Asura_TextureAnimation.h"
#include "Asura_Sound_Mixer_System.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Dialogue_System.h"
#include "Asura_Teleport_System.h"
#include "Asura_Chunk_Attractors.h"   // Asura_Attractor_System
#include "Asura_StreamingBackgroundSound_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

void Asura_Network::ClientMessageHandler(const Asura_Message *pxMessage)
{
    if (!Project_ShouldMessageBeHandledOnClient(pxMessage))
        return;
    switch (pxMessage->m_usMsgID) {
    case 118:
        break;
    case ASURA_MSG_VALIDCLIENTGUID: {
        const Asura_MsgData_ValidClientGuid *data = (const Asura_MsgData_ValidClientGuid *)pxMessage->m_pData;
        s_uNextClientGuid = data->Guid;
        s_uInitialClientGuid = data->Guid;
        s_bReceivedValidClientGuids = true;
        float fSentTime = pxMessage->SentTime;   // read before the latency call
        Asura_Timers::UpdateServerAbsoluteTime(fSentTime, GetLatency(), true);
        break;
    }
    case ASURA_MSG_CREATE_BEAM:
        Asura_Beam_System::HandleMessage(pxMessage);
        break;
    case ASURA_MSG_MUSICSYSTEM_PLAY: {
        const Asura_MsgData_MusicSystem_Play *pxData = (const Asura_MsgData_MusicSystem_Play *)pxMessage->m_pData;
        if (pxData->m_ucMusicTrack != Asura_Music_System::GetCurrentTrack()) {
            if (pxData->m_ucMusicTrack == ASURA_MUSIC_TRACK_NONE) {
                Asura_Music_System::Stop(pxData->m_fFadeTime);
            } else {
                float fVolume = pxData->m_ucVolume / 128.0f;
                Asura_Music_System::Play((Asura_Music_TrackID)pxData->m_ucMusicTrack, fVolume, pxData->m_ucLooping != 0,
                                         pxData->m_fFadeTime);
            }
        }
        break;
    }
    case ASURA_MSG_METAMUSIC_PLAY:
    case ASURA_MSG_METAMUSIC_CHANGESTATE:
    case ASURA_MSG_METAMUSIC_RESTARTLASTTRACK:
        Asura_MetaMusic_System::HandleMessage(pxMessage);
        break;
    case ASURA_MSG_ENVTEXTUREANIMATION:
        Asura_TextureAnimation_System::HandleMessage(pxMessage);
        break;
    case ASURA_MSG_PLAYERDISCONNECTED: {
        const Asura_MsgData_PlayerDisconnected *pxData = (const Asura_MsgData_PlayerDisconnected *)pxMessage->m_pData;
        if (pxData)
            s_eReasonForDisconnection = pxData->m_eReason;
        s_bConnectionOkay = false;
        break;
    }
    case ASURA_MSG_SOUND_MIXER_PRESET: {
        const Asura_Message_SoundMixerPreset *pxMsg = (const Asura_Message_SoundMixerPreset *)pxMessage->m_pData;
        Asura_Sound_Mixer_System::SetPreset(pxMsg->m_uHashID, pxMsg->m_fFadeTime);
        break;
    }
    case ASURA_MSG_SKIP_CUTSCENES:
        Asura_Cutscene_System::RequestSkipCutscenes();
        break;
    case ASURA_MSG_DIALOGUE_PLAYLINE:
    case ASURA_MSG_DIALOGUE_PLAYLINEONENTITY:
    case ASURA_MSG_DIALOGUE_CANCELSUBTITLE:
    case ASURA_MSG_DIALOGUE_TRIGGER:
        Asura_Dialogue_System::HandleMessage(pxMessage);
        break;
    case ASURA_MSGID_BEGIN_PLAYER_TELEPORT:
        Asura_Teleport_System::HandleClientMessages(pxMessage);
        break;
    case ASURA_MSG_ATTRACTOR_FLAGS:
        Asura_Attractor_System::s_pxInstance->HandleMessage(pxMessage);
        break;
    case ASURA_MSG_STREAMINGBACKGROUNDSOUND_FLAGS:
        Asura_StreamingBackgroundSound_System::HandleMessage(pxMessage);
        break;
    case ASURA_MSG_PLAYSOUNDEVENT:
    default:
        if (!Platform_ClientMessageHandler(pxMessage) && s_pfnProject_ClientMessageHandler)
            s_pfnProject_ClientMessageHandler(pxMessage);
        break;
    }
}
