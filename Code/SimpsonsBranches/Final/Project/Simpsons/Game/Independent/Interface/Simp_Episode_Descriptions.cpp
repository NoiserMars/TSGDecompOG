// Episode descriptions. Level file short name -> episode, plus the hash of the episode's (or hub level's)
// localised display name.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Simp_Episode_Descriptions.h"
#include "Asura_StringView.h"
#include "Asura_StringUtil.h"

extern "C" char *strrchr(const char *, int);
unsigned int Asura_GetHashID(const char *);

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// One entry per episode: number, identifying short level name, localised display name hash. Entry 16 ends the
// table.
struct Simp_Episode_Description {
    int iEpisode;
    const char *pcShortName;
    unsigned int uDisplayNameHash;
};

const int SIMP_NUM_EPISODES = 16;

Simp_Episode_Description s_xEpisodeDescriptions[] = {
    { 0, "01_LOC", 0x4fb9e430 },   // "MENU_EPISODE_NAME_LOC"
    { 1, "02_BMB", 0x4fb9be67 },   // "MENU_EPISODE_NAME_BMB"
    { 2, "03_80B", 0x4fb9195a },   // "MENU_EPISODE_NAME_80B"
    { 3, "04_TREE", 0xa78650ae },   // "MENU_EPISODE_NAME_TREE"
    { 4, "05_MOB", 0x4fb9e7f0 },   // "MENU_EPISODE_NAME_MOB"
    { 5, "06_CCPE", 0x730c51b0 },   // "MENU_EPISODE_NAME_CHEATER"
    { 6, "07_DOD", 0x4fb9c629 },   // "MENU_EPISODE_NAME_DOD"
    { 7, "08_SHAD", 0xa785b648 },   // "MENU_EPISODE_NAME_SHAD"
    { 8, "09_DSSS", 0xa77f103f },   // "MENU_EPISODE_NAME_DSSS"
    { 9, "10_BARG", 0xa77de675 },   // "MENU_EPISODE_NAME_BBIN"
    { 10, "11_NEVQ", 0xd4f10644 },   // "MENU_EPISODE_NAME_NQUEST"
    { 11, "12_GTS", 0x4fb9d216 },   // "MENU_EPISODE_NAME_GTS"
    { 12, "13_MOH", 0x4fb9e7f6 },   // "MENU_EPISODE_NAME_MOH"
    { 13, "14_BSH", 0x48469e27 },   // "MENU_EPISODE_NAME_BSHFF"
    { 14, "15_RWC", 0xdb478308 },   // "MENU_EPISODE_NAME_RHYMES"
    { 15, "16_MTP", 0xfb46eef8 },   // "MENU_EPISODE_NAME_MEETPLAYER"
    { SIMP_NUM_EPISODES, "", 0 },
};

// Hub levels as (short name, display text name) pairs.
static const char *const s_xEpisodeDescriptionsHUB[] = {
    "GARDEN", "SIMP_LOCATION_GARDEN",
    "GAMEHUB", "SIMP_LOCATION_GAMEHUB",
    "01_HOUSE", "SIMP_LOCATION_HOUSE",
};

// Level file name w/o directory or extension (8 chars max), in upper case.
static Asura_String GetShortName(const char *pcLevelName)
{
    const char *pcFileName = strrchr(pcLevelName, '\\');
    if (pcFileName)
    {
        pcLevelName = pcFileName + 1;
    }

    char acShortName[16];
    int i;
    for (i = 0; i < 8; i++)
    {
        if (pcLevelName[i] == 0 || pcLevelName[i] == '.')
        {
            acShortName[i] = 0;
            break;
        }
        acShortName[i] = pcLevelName[i];
        acShortName[i + 1] = 0;
    }

    Asura_String xShortName(acShortName);
    Asura_StringUtil::MakeUppercase(xShortName.Buffer);
    return xShortName;
}

// Episode whose short name appears in the level's name, or SIMP_NUM_EPISODES if there isn't one.
int Simp_Episode_Descriptions::GetEpisodeNumber(const char *pcLevelName)
{
    Asura_String xShortName = GetShortName(pcLevelName);

    for (int i = 0; s_xEpisodeDescriptions[i].iEpisode != SIMP_NUM_EPISODES; i++)
    {
        if (Asura_StringUtil::Contains(xShortName.Buffer, s_xEpisodeDescriptions[i].pcShortName, 0))
        {
            return s_xEpisodeDescriptions[i].iEpisode;
        }
    }

    return SIMP_NUM_EPISODES;
}

// Display name hash for a hub level or an episode. 0 if the level is neither.
unsigned int Simp_Episode_Descriptions::GetEpisodeDisplayName(const char *pcLevelName)
{
    Asura_String xShortName = GetShortName(pcLevelName);

    for (int i = 0; i < 6; i += 2)
    {
        if (Asura_StringUtil::Contains(xShortName.Buffer, s_xEpisodeDescriptionsHUB[i], 0))
        {
            // NOTE: the hash goes through a local before it's returned, same as the original.
            unsigned int uHash = Asura_GetHashID(s_xEpisodeDescriptionsHUB[i + 1]);
            return uHash;
        }
    }

    int iEpisode = GetEpisodeNumber(pcLevelName);
    if (iEpisode < SIMP_NUM_EPISODES)
    {
        return s_xEpisodeDescriptions[iEpisode].uDisplayNameHash;
    }

    return 0;
}
