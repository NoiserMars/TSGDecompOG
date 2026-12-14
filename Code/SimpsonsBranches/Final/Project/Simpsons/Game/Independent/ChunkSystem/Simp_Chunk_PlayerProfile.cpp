// Player-profile chunk of a save (version 11). Per player: profile name, collections, level words, then in version
// order 4, 8, 9, 10, 5, 6, 7, 11:
// menu settings (brightness, the three audio volumes, autosave), display and player-1 control settings (subtitles,
// video offsets, vibration / inversion / sensitivity), replay flag, player-2 control settings, the two extra
// collection bytes, the Wii Moment level word, the 17 least-death counts and the 17 best times. Padded per player.
// Reader takes versions 1..11; menu settings only applied during the game-loaded callback (replay flag always);
// unlocked interiors updated after each player.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Chunk_PlayerProfile.h"
#include "Simp_Settings.h"
#include "Simp_PlayerProfile.h"
#include "Simp_Menus.h"
#include "Simp_LoadAndSave.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Gathers each player's menu settings into locals before writing them. The player-2 control settings are gathered
// and written as a second group.
void Simp_Chunk_PlayerProfile::WriteToChunkStream(Asura_Chunk_Stream &xChunkStream)
{
    xChunkStream.WriteChunk_Start(SIMP_CHUNK_PLAYERPROFILE, 11, 0);

    for (unsigned int uPlayer = 0; uPlayer < 2; uPlayer++)
    {
        Simp_PlayerProfile &xProfile = *Simp_Settings::GetPlayerProfile(uPlayer);

        const wchar_t *pwszName = xProfile.m_wszProfileName;
        for (unsigned int uIndex = 0; uIndex < 16; uIndex++)
        {
            xChunkStream << pwszName[uIndex];
            if (pwszName[uIndex] == 0)
            {
                break;
            }
        }

        for (unsigned int uIndex = 0; uIndex < 9; uIndex++)
        {
            xChunkStream << xProfile.m_aucHomer[uIndex];
        }

        for (unsigned int uIndex = 0; uIndex < 4; uIndex++)
        {
            xChunkStream << xProfile.m_aucMarge[uIndex];
        }

        for (unsigned int uIndex = 0; uIndex < 10; uIndex++)
        {
            xChunkStream << xProfile.m_aucBart[uIndex];
        }

        for (unsigned int uIndex = 0; uIndex < 7; uIndex++)
        {
            xChunkStream << xProfile.m_aucLisa[uIndex];
        }

        for (unsigned int uIndex = 0; uIndex < 5; uIndex++)
        {
            xChunkStream << xProfile.m_aucCliche[uIndex];
        }

        xChunkStream << xProfile.m_uLevelsComplete;
        xChunkStream << xProfile.m_uTutorialsComplete;
        xChunkStream << xProfile.m_uLastLevel;

        // Versions 4, 8 and 9.
        float fVideoBrightness = Simp_Menus::s_fVideoBrightness;
        float fAudioSfxVolume = Simp_Menus::s_fAudioSfxVolume;
        float fAudioMusicVolume = Simp_Menus::s_fAudioMusicVolume;
        float fAudioVoiceVolume = Simp_Menus::s_fAudioVoiceVolume;
        float fVideoOffsetX = Simp_Menus::s_fVideoOffsetX;
        float fVideoOffsetY = Simp_Menus::s_fVideoOffsetY;
        bool bAutosaveOn = Simp_Menus::s_bAutosaveOn;
        bool bSubtitlesOn = Simp_Menus::s_bSubtitlesOn;
        bool bVibrateOn = Simp_Menus::IsVibrateOn(1);
        bool bInvertXOn = Simp_Menus::IsInvertXOn(1);
        bool bInvertYOn = Simp_Menus::IsInvertYOn(1);
        float fControlSensiX = Simp_Menus::GetControlSensiX(1);
        float fControlSensiY = Simp_Menus::GetControlSensiY(1);
        bool bReplayingEpisode = Simp_Menus::s_bReplayingEpisode;

        xChunkStream << fVideoBrightness;
        xChunkStream << fAudioSfxVolume;
        xChunkStream << fAudioMusicVolume;
        xChunkStream << fAudioVoiceVolume;
        xChunkStream << bAutosaveOn;
        xChunkStream << bSubtitlesOn;
        xChunkStream << fVideoOffsetX;
        xChunkStream << fVideoOffsetY;
        xChunkStream << bVibrateOn;
        xChunkStream << bInvertXOn;
        xChunkStream << bInvertYOn;
        xChunkStream << fControlSensiX;
        xChunkStream << fControlSensiY;
        xChunkStream << bReplayingEpisode;

        // Version 10: player 2's control settings.
        bool bVibrateOn2 = Simp_Menus::IsVibrateOn(2);
        bool bInvertXOn2 = Simp_Menus::IsInvertXOn(2);
        bool bInvertYOn2 = Simp_Menus::IsInvertYOn(2);
        float fControlSensiX2 = Simp_Menus::GetControlSensiX(2);
        float fControlSensiY2 = Simp_Menus::GetControlSensiY(2);

        xChunkStream << bVibrateOn2;
        xChunkStream << bInvertXOn2;
        xChunkStream << bInvertYOn2;
        xChunkStream << fControlSensiX2;
        xChunkStream << fControlSensiY2;

        // Version 5.
        for (unsigned int uIndex = 0; uIndex < 2; uIndex++)
        {
            xChunkStream << xProfile.m_aucExtraCollection[uIndex];
        }

        // Version 6.
        xChunkStream << xProfile.m_uWiiMomentLevels;

        // Version 7.
        for (unsigned int uIndex = 0; uIndex < 17; uIndex++)
        {
            xChunkStream << xProfile.m_iLeastDeaths[uIndex];
        }

        // Version 11.
        for (unsigned int uIndex = 0; uIndex < 17; uIndex++)
        {
            xChunkStream << xProfile.m_fLevelBestTime[uIndex];
        }

        // Each player's record gets padded.
        xChunkStream.WritePadding((4 - xChunkStream.GetChunkSize()) & 3, Asura_Chunk_Stream::s_ucPaddingValue);
    }

    xChunkStream.WriteChunk_End();
}

// Reads versions 1..11. Each block is only read from the version that added it on.
// NOTE: the address-taken locals are declared in this order, as the original build needs.
void Simp_Chunk_PlayerProfile::ReadFromChunkStream(Asura_Chunk_Stream &xChunkStream) const
{
    if (Version >= 1 && Version <= 11)
    {
        for (unsigned int uPlayer = 0; uPlayer < 2; uPlayer++)
        {
            Simp_PlayerProfile &xProfile = *Simp_Settings::GetPlayerProfile(uPlayer);

            if (Version >= 2)
            {
                wchar_t pwszPlayerName[16];
                for (unsigned int uIndex = 0; uIndex < 16; uIndex++)
                {
                    xChunkStream >> pwszPlayerName[uIndex];
                    if (pwszPlayerName[uIndex] == 0)
                    {
                        break;
                    }
                }
                xProfile.SetProfileName(pwszPlayerName);
            }

            for (unsigned int uIndex = 0; uIndex < 9; uIndex++)
            {
                xChunkStream >> xProfile.m_aucHomer[uIndex];
            }

            for (unsigned int uIndex = 0; uIndex < 4; uIndex++)
            {
                xChunkStream >> xProfile.m_aucMarge[uIndex];
            }

            for (unsigned int uIndex = 0; uIndex < 10; uIndex++)
            {
                xChunkStream >> xProfile.m_aucBart[uIndex];
            }

            for (unsigned int uIndex = 0; uIndex < 7; uIndex++)
            {
                xChunkStream >> xProfile.m_aucLisa[uIndex];
            }

            for (unsigned int uIndex = 0; uIndex < 5; uIndex++)
            {
                xChunkStream >> xProfile.m_aucCliche[uIndex];
            }

            if (Version >= 3)
            {
                xChunkStream >> xProfile.m_uLevelsComplete;
                xChunkStream >> xProfile.m_uTutorialsComplete;
                xChunkStream >> xProfile.m_uLastLevel;
            }

            // Version 4 on.
            if (Version >= 4)
            {
                float fVideoBrightness;
                float fAudioSfxVolume;
                float fAudioMusicVolume;
                float fAudioVoiceVolume;
                bool bAutosaveOn;
                xChunkStream >> fVideoBrightness;
                xChunkStream >> fAudioSfxVolume;
                xChunkStream >> fAudioMusicVolume;
                xChunkStream >> fAudioVoiceVolume;
                xChunkStream >> bAutosaveOn;
                if (Simp_LoadAndSave::s_bIsGameLoadedCallback)
                {
                    Simp_Menus::s_fVideoBrightness = fVideoBrightness;
                    Simp_Menus::SetAudioVolumes(fAudioSfxVolume, fAudioMusicVolume, fAudioVoiceVolume);
                    Simp_Menus::s_bAutosaveOn = bAutosaveOn;
                }
            }

            if (Version >= 8)
            {
                bool bSubtitlesOn;
                float fVideoOffsetX;
                float fVideoOffsetY;
                bool bVibrateOn;
                bool bInvertXOn;
                bool bInvertYOn;
                float fControlSensiX;
                float fControlSensiY;
                xChunkStream >> bSubtitlesOn;
                xChunkStream >> fVideoOffsetX;
                xChunkStream >> fVideoOffsetY;
                xChunkStream >> bVibrateOn;
                xChunkStream >> bInvertXOn;
                xChunkStream >> bInvertYOn;
                xChunkStream >> fControlSensiX;
                xChunkStream >> fControlSensiY;
                if (Simp_LoadAndSave::s_bIsGameLoadedCallback)
                {
                    Simp_Menus::s_bSubtitlesOn = bSubtitlesOn;
                    Simp_Menus::s_fVideoOffsetX = fVideoOffsetX;
                    Simp_Menus::s_fVideoOffsetY = fVideoOffsetY;
                    Simp_Menus::SetVibrateOn(1, bVibrateOn);
                    Simp_Menus::SetInvertXOn(1, bInvertXOn);
                    Simp_Menus::SetInvertYOn(1, bInvertYOn);
                    Simp_Menus::SetControlSensiX(1, fControlSensiX);
                    Simp_Menus::SetControlSensiY(1, fControlSensiY);
                }
            }

            // Replay flag gets stored whatever the callback state (false for chunks before version 9).
            bool bReplayingEpisode = false;
            if (Version >= 9)
            {
                xChunkStream >> bReplayingEpisode;
            }
            Simp_Menus::s_bReplayingEpisode = bReplayingEpisode;

            if (Version >= 10)
            {
                bool bVibrateOn2;
                bool bInvertXOn2;
                bool bInvertYOn2;
                float fControlSensiX2;
                float fControlSensiY2;
                xChunkStream >> bVibrateOn2;
                xChunkStream >> bInvertXOn2;
                xChunkStream >> bInvertYOn2;
                xChunkStream >> fControlSensiX2;
                xChunkStream >> fControlSensiY2;
                if (Simp_LoadAndSave::s_bIsGameLoadedCallback)
                {
                    Simp_Menus::SetVibrateOn(2, bVibrateOn2);
                    Simp_Menus::SetInvertXOn(2, bInvertXOn2);
                    Simp_Menus::SetInvertYOn(2, bInvertYOn2);
                    Simp_Menus::SetControlSensiX(2, fControlSensiX2);
                    Simp_Menus::SetControlSensiY(2, fControlSensiY2);
                }
            }

            if (Version >= 5)
            {
                for (unsigned int uIndex = 0; uIndex < 2; uIndex++)
                {
                    xChunkStream >> xProfile.m_aucExtraCollection[uIndex];
                }
            }

            if (Version >= 6)
            {
                xChunkStream >> xProfile.m_uWiiMomentLevels;
            }

            if (Version >= 7)
            {
                for (unsigned int uIndex = 0; uIndex < 17; uIndex++)
                {
                    xChunkStream >> xProfile.m_iLeastDeaths[uIndex];
                }
            }

            if (Version >= 11)
            {
                for (unsigned int uIndex = 0; uIndex < 17; uIndex++)
                {
                    xChunkStream >> xProfile.m_fLevelBestTime[uIndex];
                }
            }

            xChunkStream.SkipPadding((4 - xChunkStream.GetChunkSize()) & 3);
            Simp_Menus::UpdateInteriorUnlockedFlags();
        }
    }
}
