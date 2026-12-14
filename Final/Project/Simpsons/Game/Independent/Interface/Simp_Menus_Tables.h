// Menu data tables. Episodes and their file names, MoH map flags, objective ranges and lines, and the cliche list,
// along with the movie and level-character records.
#ifndef SIMP_MENUS_TABLES_H
#define SIMP_MENUS_TABLES_H
class Asura_GUIMenu_Element_Base;
#include "Asura_GUIMenu_Root.h"   // Asura_GUIMenu_Dims
// Movie on the movies screen: menu element, title, file and episode.
struct Simp_Movie_Item {
    unsigned int elementHash;
    Asura_GUIMenu_Element_Base *element;
    // Hash of the movie title text (MENU_MOVIE_n), worked out at start-up.
    unsigned int uTitleHash;
    Asura_GUIMenu_Dims originalDims;
    const char *filename;
    int episode;
};
// The two characters a level is played with.
struct MenuCharsInLevel { char *filename; int firstCharacter, secondCharacter; };
// NOTE: the level-name and unlocked-movie lists live in Simp_Menus.cpp, after the start-up statics.
#include "Asura_List.h"
// Layout checks
typedef char MenuClicheItemWidth[(unsigned int)&((Simp_Trophy_Item*)0)->fWidth==28?1:-1];
typedef char MenuMovieSize[sizeof(Simp_Movie_Item)==28?1:-1];
typedef char MenuMovieDims[(unsigned int)&((Simp_Movie_Item*)0)->originalDims==12?1:-1];
typedef char MenuCharacterRecordSize[sizeof(MenuCharsInLevel)==12?1:-1];
// An episode's level file and episode number. Each episode's objective tag and count for the objectives screen.
// One objectives-screen text line plus whether it's shown.
struct Simp_Episode { const char *pcFileName; Simp_Menu_Episode eType; };
typedef char EpisodeRecordSize[sizeof(Simp_Episode)==8?1:-1];
struct Simp_Menu_Goal_Ranges { const char *pcLevel; const char *pcTag; unsigned int uMaxRange; };
typedef char GoalRangesSize[sizeof(Simp_Menu_Goal_Ranges)==12?1:-1];
struct MenuObjectiveLine { unsigned int id; bool active; };
typedef char ObjectiveLineSize[sizeof(MenuObjectiveLine)==8?1:-1];
Simp_Episode g_axEpisodes[16] = {
    { "01_LOC", SIMP_MENU_EPISODE_LOC },
    { "02_BMBA", SIMP_MENU_EPISODE_BMB },
    { "03_80B", SIMP_MENU_EPISODE_80B },
    { "04_TREE", SIMP_MENU_EPISODE_TREE },
    { "05_MOBA", SIMP_MENU_EPISODE_MOB },
    { "06_CCPEA", SIMP_MENU_EPISODE_CHEATER },
    { "07_DODA", SIMP_MENU_EPISODE_DOD },
    { "08_SHAD", SIMP_MENU_EPISODE_SHADOW },
    { "09_DSSSA", SIMP_MENU_EPISODE_DSSS },
    { "10_BARG", SIMP_MENU_EPISODE_BBIN },
    { "11_NEVQA", SIMP_MENU_EPISODE_NQUEST },
    { "12_GTS", SIMP_MENU_EPISODE_GTS },
    { "13_MOHA", SIMP_MENU_EPISODE_MOH },
    { "14_BSHA", SIMP_MENU_EPISODE_BSHFF },
    { "15_RWCA", SIMP_MENU_EPISODE_RHYMES },
    { "16_MTPA", SIMP_MENU_EPISODE_MEETPLAYER },
};
unsigned int g_uNumEpisodes = 16;
const char *g_apcEpFileNames[16] = {
    "01_LOC",
    "02_BMB",
    "03_80B",
    "04_TREE",
    "05_MOB",
    "06_CCPE",
    "07_DOD",
    "08_SHAD",
    "09_DSSS",
    "10_BARG",
    "11_NEVQ",
    "12_GTS",
    "13_MOH",
    "14_BSH",
    "15_RWC",
    "16_MTP",
};
unsigned int g_uNumEpFileNames = 16;
unsigned int g_axMohMapFlagID[20] = {
    0x25762de2u,
    0x894f8c9fu,
    0x894f8ca0u,
    0x894f8ca1u,
    0x894f8ca2u,
    0x894f8ca3u,
    0x894f8ca4u,
    0x894f8ca5u,
    0x894f8ca6u,
    0x894f8ca7u,
    0xa0a20771u,
    0xa0a20772u,
    0xa0a20773u,
    0xa0a20774u,
    0xa0a20775u,
    0xa0a20776u,
    0xa0a20777u,
    0xa0a20778u,
    0xa0a20779u,
    0xa0a2077au,
};
Simp_Menu_Goal_Ranges g_axTDDRanges[16] = {
    { "01_LOC", "loc_obj_%02d", 4 },
    { "02_BMB", "bmb_obj_%02d", 6 },
    { "03_80B", "80b_obj_%02d", 4 },
    { "04_TREE", "tre_obj_%02d", 6 },
    { "05_MOB", "mob_obj_%02d", 7 },
    { "06_CCPE", "ccp_obj_%02d", 8 },
    { "07_DOD", "dod_obj_%02d", 3 },
    { "08_SHAD", "scd_obj_%02d", 3 },
    { "09_DSSS", "dss_obj_%02d", 4 },
    { "10_BARG", "geh_obj_%02d", 2 },
    { "11_NEVQ", "nvq_obj_%02d", 7 },
    { "12_GTS", "gts_obj_%02d", 7 },
    { "13_MOH", "moh_obj_%02d", 3 },
    { "14_BSH", "bsh_obj_%02d", 8 },
    { "15_RWC", "rwc_obj_%02d", 3 },
    { "16_MTP", "mtp_obj_%02d", 5 },
};
MenuObjectiveLine g_axTDDLineID[10] = {
    { 0xe312d08bu, false },
    { 0xe312d08cu, false },
    { 0xe312d08du, false },
    { 0xe312d08eu, false },
    { 0xe312d08fu, false },
    { 0xe6f1b0c3u, false },
    { 0xe6f1b0c4u, false },
    { 0xe6f1b0c5u, false },
    { 0xe6f1b0c6u, false },
    { 0xe6f1b0c7u, false },
};
// Cliches. Each row holds the cliche's item, locked and unlocked element IDs; the rest gets filled in when the
// cliche screen opens.
static Simp_Trophy_Item g_axClicheList[31] = {
    {0x263074f6u,0xd0894aa4u,0xe2b2ea7du,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x263074f7u,0xd23e2343u,0x4a94175cu,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x263074f8u,0xd3f2fbe2u,0xb275443bu,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x263074f9u,0xd5a7d481u,0x1a56711au,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x263074fau,0xd75cad20u,0x82379df9u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x263074fbu,0xd91185bfu,0xea18cad8u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x263074fcu,0xdac65e5eu,0x51f9f7b7u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x263074fdu,0xdc7b36fdu,0xb9db2496u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x263074feu,0xde300f9cu,0x21bc5175u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde29fau,0x3ef81820u,0x70a448f9u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde29fbu,0x40acf0bfu,0xd88575d8u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde29fcu,0x4261c95eu,0x4066a2b7u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde29fdu,0x4416a1fdu,0xa847cf96u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde29feu,0x45cb7a9cu,0x1028fc75u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde29ffu,0x4780533bu,0x780a2954u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a00u,0x49352bdau,0xdfeb5633u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a01u,0x4aea0479u,0x47cc8312u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a02u,0x4c9edd18u,0xafadaff1u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a03u,0x4e53b5b7u,0x178edcd0u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a19u,0x73de5361u,0x04e8b7fau,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a1au,0x75932c00u,0x6cc9e4d9u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a1bu,0x7748049fu,0xd4ab11b8u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a1cu,0x78fcdd3eu,0x3c8c3e97u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a1du,0x7ab1b5ddu,0xa46d6b76u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a1eu,0x7c668e7cu,0x0c4e9855u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a1fu,0x7e1b671bu,0x742fc534u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a20u,0x7fd03fbau,0xdc10f213u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a21u,0x81851859u,0x43f21ef2u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a22u,0x8339f0f8u,0xabd34bd1u,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a38u,0xa8c48ea2u,0x992d26fbu,0,0,0,0.0f,0.0f,0.0f,0,0},
    {0x9fde2a39u,0xaa796741u,0x010e53dau,0,0,0,0.0f,0.0f,0.0f,0,0},
};

// g_axMoviesList and g_axCharsInLevel are defined in Simp_Menus.cpp.

#endif
