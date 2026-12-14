#ifndef ASURA_LOCALISEDTEXT_H
#define ASURA_LOCALISEDTEXT_H

#include "Asura_LocalisedText_Language.h"

// Localised text service. Current language and its two-letter code; the string buffer and string table the text is
// loaded into.
class Asura_LocalisedText {
public:
    static void Initialise(unsigned int uLanguage);
    static void Shutdown();
    static Asura_LocalisedText_Language GetCurrentLanguage();
    static const char *GetTwoCharCodeForCurLang();
    static const char *GetTwoCharCodeForLang(Asura_LocalisedText_Language eLanguage);
    static char *AllocateStringBuffer(unsigned int uSize);
    static bool AllocateStringPtrArray(unsigned int uSizeReqd);
    static bool AddString(int iIndex, wchar_t *pwszString);
private:
    static bool s_bLocalisedTextOperational;
};

#endif
