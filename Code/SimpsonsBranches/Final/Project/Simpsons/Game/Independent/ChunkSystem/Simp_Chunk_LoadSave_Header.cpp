// Save-file header chunk: date and time (hour and minute clamped), profile name, completion %, level file name,
// returns-to-checkpoint flag. On read, fills in the save slot's name, date and description (localised episode
// name + percentage). Wii Moments have no description.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Chunk_LoadSave_Header.h"
#include "Simp_PlayerProfileLoadAndSave.h"   // Asura_Time, Asura_Time_System, the reading slot
#include "Simp_Settings.h"
#include "Simp_PlayerProfile.h"
#include "Simp_LoadAndSave.h"
#include "Simp_Episode_Descriptions.h"
#include "Asura_HashedLocalisedText.h"

#include "Asura_String.h"   // Asura_PrintfToBfr

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Four-character code "lshd", stored byte-reversed like the game's other chunk codes. Version 6.
const int SIMP_CHUNK_LOADSAVE_HEADER = 0x6468736c;
const int SIMP_CHUNK_LOADSAVE_HEADER_VERSION = 6;

// NOTE: the name loops run to 64 and 128 characters, as in the original.
void Simp_Chunk_LoadSave_Header::WriteToChunkStream(Asura_Chunk_Stream &xChunkStream)
{
    xChunkStream.WriteChunk_Start(SIMP_CHUNK_LOADSAVE_HEADER, SIMP_CHUNK_LOADSAVE_HEADER_VERSION, 0);

    Asura_Time *pxTime = (Asura_Time *)(Asura_Time_System::GetCurrentDateAndTime());
    unsigned short usYear = pxTime->m_usYear;
    unsigned char ucMonth = pxTime->m_ucMonth;
    unsigned char ucDayOfMonth = pxTime->m_ucDayOfMonth;
    unsigned char ucDayOfWeek = pxTime->m_ucDayOfWeek;
    int iHour = pxTime->m_ucHour;
    int iMinute = pxTime->m_ucMinute;
    unsigned char ucSecond = pxTime->m_ucSecond;
    unsigned char ucHour = iHour < 23 ? iHour : 23;
    unsigned char ucMinute = iMinute < 59 ? iMinute : 59;

    xChunkStream << usYear;
    xChunkStream << ucMonth;
    xChunkStream << ucDayOfMonth;
    xChunkStream << ucDayOfWeek;
    xChunkStream << ucHour;
    xChunkStream << ucMinute;
    xChunkStream << ucSecond;

    int i;
    const Simp_PlayerProfile *xProfile = Simp_Settings::GetPlayerProfile(0);
    const wchar_t *pwszName = xProfile->m_wszProfileName;
    for (i = 0; i < 64; i++)
    {
        xChunkStream << pwszName[i];
        if (pwszName[i] == 0)
        {
            break;
        }
    }

    float fPercent = xProfile->GetPercentageComplete();
    xChunkStream << fPercent;

    const char *pszLevelName = Simp_LoadAndSave::s_szLevelFileName;
    for (i = 0; i < 128; i++)
    {
        xChunkStream << pszLevelName[i];
        if (pszLevelName[i] == 0)
        {
            break;
        }
    }

    xChunkStream << Simp_LoadAndSave::s_bSaveReturnsToCheckpoint;

    xChunkStream.WritePadding((4 - xChunkStream.GetChunkSize()) & 3, Asura_Chunk_Stream::s_ucPaddingValue);
    xChunkStream.WriteChunk_End();
}

// Only reads a version-6 header.
void Simp_Chunk_LoadSave_Header::ReadFromChunkStream(Asura_Chunk_Stream &xChunkStream) const
{
    if (Version == SIMP_CHUNK_LOADSAVE_HEADER_VERSION)
    {
        Asura_Time xSavedTime;
        xChunkStream >> xSavedTime.m_usYear;
        xChunkStream >> xSavedTime.m_ucMonth;
        xChunkStream >> xSavedTime.m_ucDayOfMonth;
        xChunkStream >> xSavedTime.m_ucDayOfWeek;
        xChunkStream >> xSavedTime.m_ucHour;
        xChunkStream >> xSavedTime.m_ucMinute;
        xChunkStream >> xSavedTime.m_ucSecond;

        wchar_t wszName[32];
        int i;
        for (i = 0; i < 64; i++)
        {
            xChunkStream >> wszName[i];
            if (wszName[i] == 0)
            {
                break;
            }
        }

        float fPercent;
        xChunkStream >> fPercent;

        char szLevelName[128];
        for (i = 0; i < 128; i++)
        {
            xChunkStream >> szLevelName[i];
            if (szLevelName[i] == 0)
            {
                break;
            }
        }
        Simp_LoadAndSave::SetLevelFileName(szLevelName);

        bool bSaveReturnsToCheckpoint;
        xChunkStream >> bSaveReturnsToCheckpoint;
        Simp_LoadAndSave::s_bSaveReturnsToCheckpoint = bSaveReturnsToCheckpoint;

        if (!Simp_Settings::IsWiiMoment())
        {
            unsigned int uDisplayName = Simp_Episode_Descriptions::GetEpisodeDisplayName(szLevelName);
            wchar_t *pszDisplayName = L"";
            if (uDisplayName)
            {
                pszDisplayName = Asura_HashedLocalisedText::GetString(0x33155f, uDisplayName);
            }
            wchar_t *szSlash = Asura_HashedLocalisedText::GetString(0x33155f, 0x913b32a9);    // "MENU_PROFILE_PERCENT_COMPLETE"
            if (!szSlash)
            {
                szSlash = L"%";
            }

            wchar_t wszDescription[64];
            Asura_PrintfToBfr(wszDescription, L"%s\n%i%s", 64, true, pszDisplayName, (int)fPercent, szSlash);

            unsigned int uProfile = Simp_PlayerProfileLoadAndSave::s_uReadingProfileNumber;
            Simp_LoadAndSave::SetProfileName(uProfile, wszName);
            Simp_LoadAndSave::SetProfileDescription(uProfile, wszDescription);
            Simp_LoadAndSave::SetProfileDateTime(uProfile, xSavedTime);
        }

        xChunkStream.SkipPadding((4 - xChunkStream.GetChunkSize()) & 3);
    }
}
