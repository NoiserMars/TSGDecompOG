#ifndef ASURA_PLATFORMFILEACCESSUTILS_H
#define ASURA_PLATFORMFILEACCESSUTILS_H

// Wii disc errors and the message for each.
enum ASURA_WII_DISC_ERROR {
    ASURA_WII_DISC_ERROR_FATAL = 0,         // "An error has occurred ... turn the power off."
    ASURA_WII_DISC_ERROR_NO_DISC = 1,       // "Please insert ... Game Disc."
    ASURA_WII_DISC_ERROR_WRONG_DISC = 2,    // same text as NO_DISC
    ASURA_WII_DISC_ERROR_READ_ERROR = 3,    // "The Game Disc could not be read ..."
    ASURA_WII_NUM_DISC_ERRORS = 4
};

extern "C" unsigned char SCGetLanguage(void);
struct BINK;

// Wii disc checks. Error text for a disc error in the console's language; disc status test (streamed sound passes
// no Bink movie); HOME button allowed or not.
class Asura_PlatformFileAccessUtils {
public:
    static const char *PlatformProject_GetDiscErrorString(ASURA_WII_DISC_ERROR eError);
    static bool CheckDiscStatus(BINK *pxBink);
    static bool s_bAllowHomeButton;
};

// Disc error messages: row per error, column per language.
extern const char *g_aaszErrorMessages[ASURA_WII_NUM_DISC_ERRORS][6];

#endif
