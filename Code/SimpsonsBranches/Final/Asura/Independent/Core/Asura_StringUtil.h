#ifndef ASURA_STRINGUTIL_H
#define ASURA_STRINGUTIL_H

// Narrow / wide string helpers: value parsing, whitespace and quote stripping, prefix / suffix tests, case changes.

class Asura_StringUtil {
public:
    enum { STRIP_LEADING = 1, STRIP_TRAILING = 2, STRIP_BOTH_ENDS = 3 };
    static bool GetFloatValue(const char *szToConvert, float *pfValue);
    static bool GetIntValue(const char *szToConvert, int *piValue, bool bForceHex);
    static bool GetBoolValue(const char *szToConvert, bool *pbValue);
    static bool GetBoolValue(const wchar_t *szToConvert, bool *pbValue);
    static bool GetFloatValue(const wchar_t *szToConvert, float *pfValue);
    static bool GetIntValue(const wchar_t *szToConvert, int *piValue, bool bForceHex);
    static wchar_t *StripWhitespace(wchar_t *wszBfr, unsigned int uStripFlags);
    static wchar_t *StripWhitespace(const wchar_t *wszBfr, unsigned int uStripFlags, unsigned int *puNewLen);
    static wchar_t *Duplicate(const wchar_t *wszBfr);
    static wchar_t *StripQuotes(const wchar_t *wszBfr, unsigned int *puNewLen);
    static bool StartsWith(const char *pcString, const char *pcPrefix, bool bIgnoreCase);
    static bool EndsWith(const char *szString, const char *szSuffix, bool bIgnoreCase);
    static bool Contains(const char *szString, const char *szSubString, int *piPositionInString = 0);
    static void MakeLowercase(char *pcString);
    static void MakeUppercase(char *pcString);
};

#endif
