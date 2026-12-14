// TSG dialogue manager + name tables: per-level EA level name and announcers, dialogue action names, character-name
// hash -> EA character name. Events looked up by announcer, or by character + action, then played into a small set
// of prioritised slots.
#include "Asura_MemoryManagement_System.h"
#include "Simp_Dialogue_Name_Mappings.h"

#ifndef NULL
#define NULL 0
#endif
#define SIMP_DIALOGUE_ARRAYCOUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

#if defined(__MWERKS__)
#endif
// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Each level's announcers.
static const char *g_aszAnnouncers_02_Bmb[] = { "Museum Voice Male", "Museum Voice Female", "Voice Of Planetarium", "Museum Guard Wiseguy" };
static const char *g_aszAnnouncers_03_80b[] = { "Duffman" };
static const char *g_aszAnnouncers_04_Tree[] = { "Burns", "Smithers", "Lenny", "Carl" };
static const char *g_aszAnnouncers_05_Mob[] = { "Wiggum" };
static const char *g_aszAnnouncers_06_CCPE[] = { "Ea Sports Announcer" };
static const char *g_aszAnnouncers_08_Shad[] = { "Kent Brockman", "Krusty" };
static const char *g_aszAnnouncers_10_Barg[] = { "Will Wright", "8-Bit Bart", "8-Bit Homer", "8-Bit Marge", "8-Bit Lisa" };
static const char *g_aszAnnouncers_11_Nevq[] = { "Gauntlet Narrator" };
static const char *g_aszAnnouncers_12_Gts[] = { "Poochie" };
static const char *g_aszAnnouncers_13_Moh[] = { "French Pa Announcer", "Grandpa" };
static const char *g_aszAnnouncers_16_Mtp[] = { "Spa Pa Voice", "God" };
static const char *g_aszAnnouncers_WM[] = { "Burns", "Grandpa", "Duffman", "Kent Brockman", "White Chocolate Rabbit", "Akira" };

// Dialogue action names.
static const char *g_Simp_Dialogue_ActionNames[SIMP_DIALOGUE_NUMACTIONNAMES] = {
    "airstate",
    "ambient",
    "ambient_pc",
    "attacked_knockdown",
    "attacked_knockdown_bart",
    "attacked_knockdown_homer",
    "attacked_projectile",
    "brok_scd_hit_billboard_krustyspawn",
    "dragon_flee",
    "enemy_defeated",
    "enemy_defeated_cop",
    "enemy_defeated_kid",
    "from_activepc_char_switch",
    "from_buddypc_positive",
    "hatch1",
    "hatch1_close",
    "hatch1_destroyed",
    "hatch1_open",
    "hatch2_close",
    "hatch2_destroyed",
    "hatch2_open",
    "hatch3_open",
    "hint_cant_damage_ll",
    "krusties_sighted_1st",
    "ll_lazer_windup",
    "LL_search_ends",
    "ll_search_mode_start",
    "ll_stomp_windup",
    "lowcalories",
    "lowhealth_bart",
    "lowhealth_homer",
    "lowhealth_marge",
    "maggie_activated",
    "mobleader_attack_enemy",
    "mobleader_build_object",
    "mobleader_destroy_object",
    "mobleader_gather",
    "mobleader_member_join",
    "mobleader_wait_there",
    "mobmember_currently_attacking_enemy",
    "mobmember_currently_building_object",
    "mobmember_currently_destroying_object",
    "mobmember_currently_waiting",
    "mobmember_follow",
    "mobmember_go_attack_enemy",
    "mobmember_go_build_object",
    "mobmember_go_destroy_object",
    "mobmember_go_wait",
    "mobmember_join",
    "mobmember_task_complete",
    "pc_sighted",
    "react_bartman",
    "react_combat",
    "react_eatfood",
    "react_eatfood_burger",
    "react_eatfood_chocochunk",
    "react_eatfood_chocolate",
    "react_eatfood_croctail",
    "react_eatfood_cupcake",
    "react_eatfood_donut",
    "react_eatfood_escargot",
    "react_eatfood_fortunecookie",
    "react_eatfood_frenchbread",
    "react_eatfood_haggis",
    "react_eatfood_hotdog",
    "react_eatfood_meatball",
    "react_eatfood_nachohat",
    "react_eatfood_pizza",
    "react_eatfood_pretzel",
    "react_eatfood_ricebox",
    "react_eatfood_shrimpskewer",
    "react_eatfood_spaghetti",
    "react_eatfood_taco",
    "react_flee",
    "react_hball",
    "react_hball_initial",
    "react_helium_initial",
    "react_hog_initial",
    "react_other_contestants",
    "selmatty_flee",
    "selmatty_moving_2_hobbits",
    "selmatty_ready_4_attack",
    "selmatty_start_attack",
    "taunt",
    "wire_rip"
};

unsigned int Simp_Dialogue_Manager::s_uTauntedPlayerGuid = 999;

// Maps a level-file prefix to its EA level name and announcers, and a character-name hash to its EA name.
// NOTE: their inline constructors make the game build both tables at startup rather than as static data.
class Simp_Dialogue_NameMapping {
public:
    Simp_Dialogue_NameMapping(const char *szAsuraName, const char *szEAName,
                              const char **ppszAnnouncerNames, int iAnnouncerCount)
        : m_szAsuraName(szAsuraName), m_szEAName(szEAName),
          m_ppszAnnouncerNames(ppszAnnouncerNames), m_iAnnouncerCount(iAnnouncerCount) {}
    const char *m_szAsuraName;
    const char *m_szEAName;
    const char **m_ppszAnnouncerNames;
    int m_iAnnouncerCount;
};
class Simp_Dialogue_NameHashMapping {
public:
    Simp_Dialogue_NameHashMapping(unsigned int uAsuraNameHash, const char *szEAName)
        : m_uAsuraNameHash(uAsuraNameHash), m_szEAName(szEAName) {}
    unsigned int m_uAsuraNameHash;
    const char *m_szEAName;
};
typedef char DialogueNameMappingSize[sizeof(Simp_Dialogue_NameMapping) == 16 ? 1 : -1];
typedef char DialogueNameHashMappingSize[sizeof(Simp_Dialogue_NameHashMapping) == 8 ? 1 : -1];

// Level-file prefixes -> EA level names and announcers.
static Simp_Dialogue_NameMapping g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS[] = {
    Simp_Dialogue_NameMapping("01_LOC", "eps_loc", NULL, 0),
    Simp_Dialogue_NameMapping("02_BMB", "eps_brt", g_aszAnnouncers_02_Bmb, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_02_Bmb)),
    Simp_Dialogue_NameMapping("03_80B", "eps_80b", g_aszAnnouncers_03_80b, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_03_80b)),
    Simp_Dialogue_NameMapping("04_TREE", "eps_hug", g_aszAnnouncers_04_Tree, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_04_Tree)),
    Simp_Dialogue_NameMapping("05_MOB", "eps_mob", g_aszAnnouncers_05_Mob, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_05_Mob)),
    Simp_Dialogue_NameMapping("06_CCPE", "eps_che", g_aszAnnouncers_06_CCPE, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_06_CCPE)),
    Simp_Dialogue_NameMapping("07_DOD", "eps_dod", NULL, 0),
    Simp_Dialogue_NameMapping("08_SHAD", "eps_scd", g_aszAnnouncers_08_Shad, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_08_Shad)),
    Simp_Dialogue_NameMapping("09_DSSS", "eps_sss", NULL, 0),
    Simp_Dialogue_NameMapping("10_BARG", "eps_bin", g_aszAnnouncers_10_Barg, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_10_Barg)),
    Simp_Dialogue_NameMapping("11_NEVQ", "eps_nvq", g_aszAnnouncers_11_Nevq, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_11_Nevq)),
    Simp_Dialogue_NameMapping("12_GTS", "eps_gts", g_aszAnnouncers_12_Gts, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_12_Gts)),
    Simp_Dialogue_NameMapping("13_MOH", "eps_moh", g_aszAnnouncers_13_Moh, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_13_Moh)),
    Simp_Dialogue_NameMapping("14_BSH", "eps_bsh", NULL, 0),
    Simp_Dialogue_NameMapping("15_RWC", "eps_rwc", NULL, 0),
    Simp_Dialogue_NameMapping("16_MTP", "eps_mtp", g_aszAnnouncers_16_Mtp, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_16_Mtp)),
    Simp_Dialogue_NameMapping("WM", "eps_wii", g_aszAnnouncers_WM, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_WM)),
    Simp_Dialogue_NameMapping("TEST_GUY", "eps_hug", g_aszAnnouncers_04_Tree, SIMP_DIALOGUE_ARRAYCOUNT(g_aszAnnouncers_04_Tree)),
    Simp_Dialogue_NameMapping("MARGEMOB", "eps_mob", NULL, 0),
    Simp_Dialogue_NameMapping("METRICS", "*DUMMY*", NULL, 0),
    Simp_Dialogue_NameMapping("M_AND_L", "*DUMMY*", NULL, 0),
    Simp_Dialogue_NameMapping("FRONTEND", "*DUMMY*", NULL, 0)
};

// Asura character-name hashes (lowercase, h = h * 31 + c) -> EA names. Names are only given where a simple
// spelling reproduces the hash.
static Simp_Dialogue_NameHashMapping g_axSIMP_DIALOGUE_CHARACTERNAMEMAPPINGS[] = {
    Simp_Dialogue_NameHashMapping(0x00000000U, "Nameless"), // empty name
    Simp_Dialogue_NameHashMapping(0x05eda773U, "Homer"), // hash of "homer"
    Simp_Dialogue_NameHashMapping(0x002e06c1U, "Bart"), // hash of "bart"
    Simp_Dialogue_NameHashMapping(0x0032b08bU, "Lisa"), // hash of "lisa"
    Simp_Dialogue_NameHashMapping(0x062dd2bcU, "Marge"), // hash of "marge"
    Simp_Dialogue_NameHashMapping(0xc97f0cb9U, "Alien 1"), // hash of "alien_1"
    Simp_Dialogue_NameHashMapping(0xc97f0cbaU, "Alien 2"), // hash of "alien_2"
    Simp_Dialogue_NameHashMapping(0x00017a26U, "Apu"), // hash of "apu"
    Simp_Dialogue_NameHashMapping(0xacc750afU, "Barney"), // hash of "barney"
    Simp_Dialogue_NameHashMapping(0xec256720U, "Bart"),   // "bart_Gi"
    Simp_Dialogue_NameHashMapping(0xacfdb7a6U, "Futurama - Bender"), // hash of "bender"
    Simp_Dialogue_NameHashMapping(0x4b3458f3U, "Ben Franklin"), // hash of "ben_franklin"
    Simp_Dialogue_NameHashMapping(0x22ccb979U, "Bumblebee Man"), // hash of "bumblebeeman"
    Simp_Dialogue_NameHashMapping(0xba388a7dU, "Burns"),   // "burns_gi"
    Simp_Dialogue_NameHashMapping(0x20ef7b24U, "Captain Mccallister"), // hash of "captain"
    Simp_Dialogue_NameHashMapping(0x6785d553U, "Carl"),   // "carl_carlson"
    Simp_Dialogue_NameHashMapping(0xa04ddbc1U, "Chocolate Bunnies"),   // "Choc_Bunny_High"
    Simp_Dialogue_NameHashMapping(0x5cdc335bU, "Chocolate Bunnies"),   // "choc_bunny_high_shatter"
    Simp_Dialogue_NameHashMapping(0x894ce555U, "Chocolate Bunnies"),
    Simp_Dialogue_NameHashMapping(0x6a4091eaU, "White Chocolate Rabbit"),   // "choc_bunny_white"
    Simp_Dialogue_NameHashMapping(0xaf115b76U, "Cletus"), // hash of "cletus"
    Simp_Dialogue_NameHashMapping(0x8c228307U, "Comic Book Guy"), // hash of "comicbookguy"; "ComicBookGuy"
    Simp_Dialogue_NameHashMapping(0x05b546f9U, "Dolph"), // hash of "dolph"
    Simp_Dialogue_NameHashMapping(0x6be58a8fU, "Dolphin Grunt"), // hash of "dolphin_grunt"
    Simp_Dialogue_NameHashMapping(0x721367abU, "Dolphin Shooter"), // hash of "dolphin_shooter"
    Simp_Dialogue_NameHashMapping(0x250ae4edU, "King Snorky"),   // "dolphin_snorky"
    Simp_Dialogue_NameHashMapping(0x216e9559U, "Futurama - Zoidberg"),   // "dr_zoidberg"
    Simp_Dialogue_NameHashMapping(0xb145bd9eU, "Old Game Character Slave 1 - Digger"),   // "Dugger"
    Simp_Dialogue_NameHashMapping(0x05be3f81U, "Eddie"), // hash of "eddie"
    Simp_Dialogue_NameHashMapping(0x9ad01e53U, "Edna Krabappel"), // hash of "edna_krabappel"
    Simp_Dialogue_NameHashMapping(0xf9d227f3U, "Guard - Football Player"),   // "Football_player"
    Simp_Dialogue_NameHashMapping(0xc77aa89dU, "French Woman"), // hash of "french_woman"; "French_Woman"
    Simp_Dialogue_NameHashMapping(0x6a435932U, "French Guy 1"),   // "Frenchman_1"
    Simp_Dialogue_NameHashMapping(0x6a435933U, "French Guy 2"),   // "frenchman_2"
    Simp_Dialogue_NameHashMapping(0x0001907cU, "God"), // hash of "god"
    Simp_Dialogue_NameHashMapping(0xb56325f9U, "Grandpa"),   // "grampa_gi"
    Simp_Dialogue_NameHashMapping(0xaac93637U, "Grandpa"),   // "grandpa_simpson"
    Simp_Dialogue_NameHashMapping(0xe312b12eU, "Homer"),   // "homer_gi"
    Simp_Dialogue_NameHashMapping(0x97d43383U, "Homer"),   // "Homer_GI_Helium"
    Simp_Dialogue_NameHashMapping(0xbc3fb34fU, "Homer"),   // "homer_gummi"
    Simp_Dialogue_NameHashMapping(0xcc89959eU, "Homer"),   // "homer_Helium"
    Simp_Dialogue_NameHashMapping(0xbc60ec3aU, "Homer"),   // "homer_japan"
    Simp_Dialogue_NameHashMapping(0x692d7146U, "Homer"),   // "homer_link"
    Simp_Dialogue_NameHashMapping(0x7f44bbf2U, "Homer"),   // "homerball"
    Simp_Dialogue_NameHashMapping(0x5facd84fU, "Homer"),   // "homerball_GI"
    Simp_Dialogue_NameHashMapping(0xb7d26297U, "Gangsta Itchy"),   // "itchy_gangsta"
    Simp_Dialogue_NameHashMapping(0xb7d26297U, "Gangsta Itchy Ranged"),   // "itchy_gangsta"
    Simp_Dialogue_NameHashMapping(0xdea7bc32U, "Pimp Itchy"),   // "itchy_pimp"
    Simp_Dialogue_NameHashMapping(0x91156501U, "Janey"),   // "janey_powell"
    Simp_Dialogue_NameHashMapping(0x5621c8d3U, "Jimbo"),   // "jimbo_jones"
    Simp_Dialogue_NameHashMapping(0xce209eb7U, "Kearney"), // hash of "kearney"
    Simp_Dialogue_NameHashMapping(0xfd1ca1c8U, "Lard Lad"), // hash of "lardlad"; "Lardlad"
    Simp_Dialogue_NameHashMapping(0xbdda3604U, "Lawyer"), // hash of "lawyer"
    Simp_Dialogue_NameHashMapping(0x06217ea0U, "Lenny"), // hash of "lenny"
    Simp_Dialogue_NameHashMapping(0x06219fc8U, "Lewis"), // hash of "lewis"
    Simp_Dialogue_NameHashMapping(0x3c90c352U, "Lisa"),   // "Lisa_Japan"
    Simp_Dialogue_NameHashMapping(0xf1d97a05U, "Logger 1"),   // "Logger_Melee"
    Simp_Dialogue_NameHashMapping(0x51a69456U, "Logger 2"),   // "Logger_Ranged"
    Simp_Dialogue_NameHashMapping(0x0001a352U, "Lou"), // hash of "lou"
    Simp_Dialogue_NameHashMapping(0x0e7fd626U, "Marge"),   // "marge_nq"
    Simp_Dialogue_NameHashMapping(0xbf8cb67bU, "Martin"), // hash of "martin"
    Simp_Dialogue_NameHashMapping(0xc3b31d00U, "Matt Groening"), // hash of "matt_groening"; "Matt_Groening"
    Simp_Dialogue_NameHashMapping(0xcbd8d484U, "Milhouse"),   // "millhouse"
    Simp_Dialogue_NameHashMapping(0x46c68872U, "Mini Krusty"), // hash of "mini_krusty"; "Mini_Krusty"
    Simp_Dialogue_NameHashMapping(0x0001a703U, "Moe"), // hash of "moe"
    Simp_Dialogue_NameHashMapping(0xf5c824a6U, "Hans Moleman"),
    Simp_Dialogue_NameHashMapping(0xc1327d56U, "Burns"),
    Simp_Dialogue_NameHashMapping(0x00333b53U, "Moe Orc"),   // "morc"
    Simp_Dialogue_NameHashMapping(0x00333b53U, "Moe Orc Ranged"),   // "morc"
    Simp_Dialogue_NameHashMapping(0x4df977e1U, "Milhouse Mr. Dirt"),   // "Mr_dirt"
    Simp_Dialogue_NameHashMapping(0x3715f638U, "Museum Guard"), // hash of "museum_guard"; "Museum_Guard"
    Simp_Dialogue_NameHashMapping(0xdf4102e7U, "Ned"),   // "ned_flanders"
    Simp_Dialogue_NameHashMapping(0xc1772fddU, "Nelson"), // hash of "nelson"
    Simp_Dialogue_NameHashMapping(0x248da00fU, "Nelson Troll"), // hash of "nelson_troll"
    Simp_Dialogue_NameHashMapping(0x00343720U, "Otto"), // hash of "otto"
    Simp_Dialogue_NameHashMapping(0xc4af2cb0U, "Otto Ghost"), // hash of "otto_ghost"
    Simp_Dialogue_NameHashMapping(0x7eb80927U, "Police Enemy"), // hash of "police_enemy"
    Simp_Dialogue_NameHashMapping(0xe86e9e91U, "Poochie"), // hash of "poochie"
    Simp_Dialogue_NameHashMapping(0xb76831caU, "Prof. Frink"),   // "professor_frink"
    Simp_Dialogue_NameHashMapping(0x067432d5U, "Ralph"), // hash of "ralph"
    Simp_Dialogue_NameHashMapping(0x515c1b9cU, "Ralph"),   // "Ralph_Hobbit"
    Simp_Dialogue_NameHashMapping(0xff88406aU, "Rod Hobbit"), // hash of "rod_hobbit"
    Simp_Dialogue_NameHashMapping(0xecdeb9adU, "Gangsta Scratchy"),   // "Scratchy_Gangsta"
    Simp_Dialogue_NameHashMapping(0xecdeb9adU, "Gangsta Scratchy Ranged"),   // "Scratchy_Gangsta"
    Simp_Dialogue_NameHashMapping(0x65231887U, "Scratchy Ho"), // hash of "scratchy_ho"
    Simp_Dialogue_NameHashMapping(0x4775c7cbU, "Selmatty Dragon"), // hash of "selmatty"
    Simp_Dialogue_NameHashMapping(0xc4648465U, "Skinner"),   // "seymour_skinner"
    Simp_Dialogue_NameHashMapping(0x630a6e32U, "Shakespeare"), // hash of "shakespeare"
    Simp_Dialogue_NameHashMapping(0xf68bedd2U, "Sherri"),   // "sherri_terri"
    Simp_Dialogue_NameHashMapping(0xf68bedd2U, "Terri"),   // "sherri_terri"
    Simp_Dialogue_NameHashMapping(0x5e1d7fe9U, "Museum Guard Sideshow Mel"),   // "sideshow_mel"
    Simp_Dialogue_NameHashMapping(0x76a62861U, "Sideshow Bob"), // hash of "sideshowbob"
    Simp_Dialogue_NameHashMapping(0xe9eeb283U, "Smithers"), // hash of "smithers"
    Simp_Dialogue_NameHashMapping(0xd2f496d0U, "Smithers"),   // "smithers_sailor"
    Simp_Dialogue_NameHashMapping(0x06880940U, "Snake"), // hash of "snake"
    Simp_Dialogue_NameHashMapping(0xca8f0bc2U, "Old Game Character Slave 2 - Plumber"),   // "sorrio"
    Simp_Dialogue_NameHashMapping(0x9ea73481U, "Guard - Street Fighter"),   // "street_fighter"
    Simp_Dialogue_NameHashMapping(0x8523d7ecU, "Old Game Character Slave 3 - Hedgehog"),   // "subsonic"
    Simp_Dialogue_NameHashMapping(0x5d833611U, "Lava Sumo"),   // "Sumo_Fire"
    Simp_Dialogue_NameHashMapping(0x97a96f50U, "Ice Sumo"),   // "Sumo_Ice"
    Simp_Dialogue_NameHashMapping(0x97a995e6U, "Sky Sumo"),   // "Sumo_Sky"
    Simp_Dialogue_NameHashMapping(0x5d8aefe3U, "Dirt Sumo"),   // "Sumo_Wind"
    Simp_Dialogue_NameHashMapping(0x3b5c2776U, "Todd Hobbit"), // hash of "todd_hobbit"; "Todd_Hobbit"
    Simp_Dialogue_NameHashMapping(0xcc6cc34fU, "Old Game Character Slave 5 - Turtle"),   // "troopa"
    Simp_Dialogue_NameHashMapping(0xcc983d2cU, "Old Game Character Slave 5 - Turtle"),   // "turdle"
    Simp_Dialogue_NameHashMapping(0x0036ef8cU, "Uter"), // hash of "uter"
    Simp_Dialogue_NameHashMapping(0xd108b94aU, "Wiggum"), // hash of "wiggum"
    Simp_Dialogue_NameHashMapping(0x06be4ae7U, "Groundskeeper Willie"),   // "Willy"
};
#define SIMP_DIALOGUE_NUMLEVELNAMEMAPPINGS SIMP_DIALOGUE_ARRAYCOUNT(g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS)
#define SIMP_DIALOGUE_NUMCHARACTERNAMEMAPPINGS SIMP_DIALOGUE_ARRAYCOUNT(g_axSIMP_DIALOGUE_CHARACTERNAMEMAPPINGS)

// Current level's EA name, plus the dialogue slots (each one's priority, sound handle and source Guid).
static const char *g_szCurEALevelName;
float Simp_Dialogue_Manager::s_fEventPriorities[SIMP_DIALOGUE_MAX_EVENTS];
int Simp_Dialogue_Manager::s_iEventHandles[SIMP_DIALOGUE_MAX_EVENTS];
unsigned int Simp_Dialogue_Manager::s_uEventGuids[SIMP_DIALOGUE_MAX_EVENTS];

// Frees every dialogue slot for a new level.
void Simp_Dialogue_Manager::ResetForNewLevel()
{
    g_szCurEALevelName = NULL;
    for (int i = 0; i < SIMP_DIALOGUE_MAX_EVENTS; ++i) {
        s_iEventHandles[i] = -1;
        s_fEventPriorities[i] = 0.0f;
        s_uEventGuids[i] = 999;
    }
}

// Stops every playing dialogue.
void Simp_Dialogue_Manager::Shutdown()
{
    for (int i = 0; i < SIMP_DIALOGUE_MAX_EVENTS; ++i) {
        if (s_iEventHandles[i] != -1) Asura_Dialogue_System::Stop(s_iEventHandles[i]);
    }
}

// The current level's file name without its folders.
const char *Simp_Dialogue_Manager::GetCurrentLevelFilename()
{
    const char *szLoadedFile = DefaultFileToLoad ? DefaultFileToLoad : Simp_Settings::s_acLevelName;
    if (szLoadedFile) {
        const char *szSlash = strrchr(szLoadedFile, '\\');
        if (szSlash) szLoadedFile = szSlash + 1;
        szSlash = strrchr(szLoadedFile, '/');
        if (szSlash) szLoadedFile = szSlash + 1;
    }
    return szLoadedFile;
}

// The current level's entry in the level table.
static inline int GetCurLevelNameMappingIndex()
{
    const char *szLoadedFile = Simp_Dialogue_Manager::GetCurrentLevelFilename();
    if (szLoadedFile) {
        for (int i = 0; i < SIMP_DIALOGUE_NUMLEVELNAMEMAPPINGS; ++i) {
            if (Asura_StringUtil::StartsWith(szLoadedFile, g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS[i].m_szAsuraName, true))
                return i;
        }
    }
    return -1;
}

const char *Simp_Dialogue_Manager::GetActionString(SIMP_DIALOGUE_ACTIONNAMES eAction)
{
    if (eAction < SIMP_DIALOGUE_NUMACTIONNAMES) return g_Simp_Dialogue_ActionNames[eAction];
    return "";
}

int Simp_Dialogue_Manager::GetMappingIndexForChar(unsigned int uHash)
{
    for (int i = 0; i < SIMP_DIALOGUE_NUMCHARACTERNAMEMAPPINGS; ++i) {
        if (g_axSIMP_DIALOGUE_CHARACTERNAMEMAPPINGS[i].m_uAsuraNameHash == uHash) return i;
    }
    return -1;
}

// True if a name is one of the current level's announcers.
// NOTE: both announcer queries search the level table in place rather than going through
// GetCurLevelNameMappingIndex, and the locals are declared in this order, as the build needs.
bool Simp_Dialogue_Manager::IsAnnouncer(const char *szName)
{
    if (!szName) return false;
    const char *szLoadedFile = GetCurrentLevelFilename();
    int iMappingIndex;
    int i;
    const Simp_Dialogue_NameMapping *pxMapping;
    if (szLoadedFile) {
        for (i = 0, pxMapping = g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS; i < SIMP_DIALOGUE_NUMLEVELNAMEMAPPINGS; ++i, ++pxMapping) {
            if (Asura_StringUtil::StartsWith(szLoadedFile, pxMapping->m_szAsuraName, true)) {
                iMappingIndex = i;
                goto found;
            }
        }
    }
    iMappingIndex = -1;
found:
    if (iMappingIndex < 0) return false;
    if (!g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS[iMappingIndex].m_ppszAnnouncerNames) return false;
    int iAnnouncerCount = g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS[iMappingIndex].m_iAnnouncerCount;
    for (int j = 0; j < iAnnouncerCount; ++j) {
        if (!strcmp(szName, g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS[iMappingIndex].m_ppszAnnouncerNames[j])) return true;
    }
    return false;
}

unsigned int Simp_Dialogue_Manager::FindDialogueEventHashForAnnouncerAction(const char *szAction)
{
    const char *szLoadedFile = GetCurrentLevelFilename();
    int iMappingIndex;
    int i;
    const Simp_Dialogue_NameMapping *pxMapping;
    if (szLoadedFile) {
        for (i = 0, pxMapping = g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS; i < SIMP_DIALOGUE_NUMLEVELNAMEMAPPINGS; ++i, ++pxMapping) {
            if (Asura_StringUtil::StartsWith(szLoadedFile, pxMapping->m_szAsuraName, true)) {
                iMappingIndex = i;
                goto found;
            }
        }
    }
    iMappingIndex = -1;
found:
    if (iMappingIndex < 0) return 0;
    if (!g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS[iMappingIndex].m_ppszAnnouncerNames) return 0;
    int iAnnouncerCount = g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS[iMappingIndex].m_iAnnouncerCount;
    unsigned int uFoundHash = 0;
    for (int j = 0; j < iAnnouncerCount; ++j) {
        uFoundHash = FindDialogueEventHashForCharacterAction(g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS[iMappingIndex].m_ppszAnnouncerNames[j], szAction);
        if (uFoundHash) return uFoundHash;
    }
    return uFoundHash;
}

unsigned int Simp_Dialogue_Manager::FindDialogueEventHashForCharacterAction(const char *szCharName, const char *szAction)
{
    char szEventName[64];
    unsigned int uFoundHash = 0;
    if (!g_szCurEALevelName) {
        int iMappingIndex = GetCurLevelNameMappingIndex();
        if (iMappingIndex >= 0) g_szCurEALevelName = g_axSIMP_DIALOGUE_LEVELNAMEMAPPINGS[iMappingIndex].m_szEAName;
    }
    if (g_szCurEALevelName) {
        Asura_PrintfToBfr(szEventName, "%s_%s_%s", 64, true, szCharName, g_szCurEALevelName, szAction);
        unsigned int uHash = Asura_GetHashID(szEventName);
        if (Asura_Dialogue_Storage::s_xHandler.FindEvent(uHash)) uFoundHash = uHash;
    }
    if (!uFoundHash) {
        Asura_PrintfToBfr(szEventName, "%s_global_%s", 64, true, szCharName, szAction);
        unsigned int uHash = Asura_GetHashID(szEventName);
        if (Asura_Dialogue_Storage::s_xHandler.FindEvent(uHash)) uFoundHash = uHash;
    }
    return uFoundHash;
}

bool Simp_Dialogue_Manager::IsDialogueEventStillPlaying(unsigned int uGuid)
{
    for (int i = 0; i < SIMP_DIALOGUE_MAX_EVENTS; ++i) {
        if (s_uEventGuids[i] == uGuid) {
            if (s_iEventHandles[i] == -1) return false;
            return Asura_Dialogue_System::IsPlaying(s_iEventHandles[i]);
        }
    }
    return false;
}

// Plays a dialogue event for a source, interrupting the source's own dialogue if asked. One loop frees finished
// slots and takes a free one. None free: replaces the lowest-priority slot (the source's own if still talking) if
// the event's priority is higher. Global events are recorded under Guid 1.
bool Simp_Dialogue_Manager::PlayDialogueEvent(unsigned int uHash, unsigned int uGuid, bool bInterrupt, bool bGlobal)
{
    const Asura_Dialogue_Event *pxEvent = Asura_Dialogue_Storage::s_xHandler.FindEvent(uHash);
    if (pxEvent) {
        if (bInterrupt && IsDialogueEventStillPlaying(uGuid)) {
            for (int i = 0; i < SIMP_DIALOGUE_MAX_EVENTS; ++i) {
                if (s_uEventGuids[i] == uGuid) {
                    Asura_Dialogue_System::Stop(s_iEventHandles[i]);
                    s_iEventHandles[i] = -1;
                    s_fEventPriorities[i] = -1.0f;
                    s_uEventGuids[i] = 999;
                }
            }
        }
        for (int i = 0; i < SIMP_DIALOGUE_MAX_EVENTS; ++i) {
            if (s_iEventHandles[i] != -1 && !Asura_Dialogue_System::IsPlaying(s_iEventHandles[i])) {
                Asura_Dialogue_System::Stop(s_iEventHandles[i]);
                s_iEventHandles[i] = -1;
                s_fEventPriorities[i] = -1.0f;
                s_uEventGuids[i] = 999;
            }
            if (s_iEventHandles[i] == -1 && !IsDialogueEventStillPlaying(uGuid)) {
                if (PlayDialogueEventIfInRange(pxEvent, uGuid, &s_iEventHandles[i])) {
                    s_fEventPriorities[i] = pxEvent->m_cPriority;
                    s_uEventGuids[i] = bGlobal ? 1 : uGuid;
                    return true;
                }
                return false;
            }
        }
        float fLowestPriority = 100.0f;
        int iIndexOfLowestPriority = -1;
        if (IsDialogueEventStillPlaying(uGuid)) {
            for (int i = 0; i < SIMP_DIALOGUE_MAX_EVENTS; ++i) {
                if (s_uEventGuids[i] == uGuid && s_fEventPriorities[i] < fLowestPriority) {
                    iIndexOfLowestPriority = i;
                    fLowestPriority = s_fEventPriorities[i];
                }
            }
        } else {
            for (int i = 0; i < SIMP_DIALOGUE_MAX_EVENTS; ++i) {
                if (s_fEventPriorities[i] < fLowestPriority) {
                    iIndexOfLowestPriority = i;
                    fLowestPriority = s_fEventPriorities[i];
                }
            }
        }
        if ((float)pxEvent->m_cPriority > fLowestPriority) {
            Asura_Dialogue_System::Stop(s_iEventHandles[iIndexOfLowestPriority]);
            s_iEventHandles[iIndexOfLowestPriority] = -1;
            if (PlayDialogueEventIfInRange(pxEvent, uGuid, &s_iEventHandles[iIndexOfLowestPriority])) {
                s_fEventPriorities[iIndexOfLowestPriority] = pxEvent->m_cPriority;
                s_uEventGuids[iIndexOfLowestPriority] = bGlobal ? 1 : uGuid;
                return true;
            }
            return false;
        }
    }
    return false;
}

// Plays straight away if the source isn't a client physical object; otherwise only if a player is within 30 units.
bool Simp_Dialogue_Manager::PlayDialogueEventIfInRange(const Asura_Dialogue_Event *pxEvent, unsigned int uGuid, int *piHandle)
{
    bool bInRange = false;
    Simp_ClientEntity_PhysicalObject *pxObject = Simp_ClientEntity_PhysicalObject::FindEntity(uGuid);
    if (!pxObject) {
        Asura_Dialogue_System::PlayEvent(pxEvent, uGuid, piHandle);
        return true;
    }
    for (Asura_Hashed_List_It<Simp_ClientEntity_Player> it(&Simp_ClientEntity_Player::s_xList); !it.Done(); it.Next()) {
        Simp_ClientEntity_Player *pxPlayer = it.GetCurrent();
        if (pxPlayer) {
            Vec xDelta;
            PSVECSubtract((const Vec *)pxObject->GetCurrentPosition(), (const Vec *)pxPlayer->GetCurrentPosition(), &xDelta);
            if (PSVECSquareMag(&xDelta) < 900.0f) {
                bInRange = true;
                break;
            }
        }
    }
    if (bInRange) {
        Asura_Dialogue_System::PlayEvent(pxEvent, uGuid, piHandle);
        return true;
    }
    return false;
}

const char *Simp_Dialogue_Manager::GetDialogueEACharacterName(const int iIndex)
{
    if (iIndex >= 0) return g_axSIMP_DIALOGUE_CHARACTERNAMEMAPPINGS[iIndex].m_szEAName;
    return NULL;
}
