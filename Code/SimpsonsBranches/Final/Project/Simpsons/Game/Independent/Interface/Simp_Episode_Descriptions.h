#ifndef SIMP_EPISODE_DESCRIPTIONS_H
#define SIMP_EPISODE_DESCRIPTIONS_H

// Episode lookup from a level's name. Gives the episode number and the localised text hash of its display name
// (0 for an unknown level).
class Simp_Episode_Descriptions {
public:
    static int GetEpisodeNumber(const char *pcLevelName);
    static unsigned int GetEpisodeDisplayName(const char *pcLevelName);
};

#endif
