// Engine printf into narrow and wide buffers; string utilities (value parsing, whitespace and quote stripping, prefix /
// suffix tests, case changes); Asura_String::TidyFilename.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "MSL_stdarg.h"
#include "MSL_string.h"
#include "MSL_wstring.h"
#include "MSL_ctype.h"

static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

extern "C" {
int stricmp(const char *pcA, const char *pcB) __attribute__((nothrow));
int wcsicmp(const wchar_t *pwszA, const wchar_t *pwszB) __attribute__((nothrow));
char *strstr(const char *pcString, const char *pcSubString) __attribute__((nothrow));
int vsprintf(char *pcBuffer, const char *pcFormat, va_list xArgs) __attribute__((nothrow));
}

// One parsed % specification.
template <class T>
struct FmtSpecInfo {
    enum { DEFAULT_WIDTH_OR_PRECISION = -1 };
    T xSpec;
    int iPrecision;
    int iWidth;
    bool bAlt;
    bool bSpaceForSign;
    bool bLeftAlign;
    bool bShowSign;
    bool bPadWithZeroes;
    bool bIsLongDouble;
    bool bIsShort;
    bool bIsLong;
    bool bIsLongLong;
};

// Copies at most uMaxChars characters, stopping after a terminator. Returns the count copied.
template <class TDst, class TSrc>
inline unsigned int CopyChars(TDst *pxDst, const TSrc *pxSrc, unsigned int uMaxChars)
{
    unsigned int uCharsLeft = uMaxChars;
    while (uCharsLeft) {
        uCharsLeft--;
        TDst xChar = *pxDst++ = *pxSrc++;
        if (!xChar)
            break;
    }
    return uMaxChars - uCharsLeft;
}

// True if a format character is a decimal digit.
template <class T>
inline bool IsFmtDigit(T xChar)
{
    return (T)'0' <= xChar && xChar <= (T)'9';
}

// Text written for a null string argument.
inline const char *NullText(const char *) { return "[NULL]"; }
inline const wchar_t *NullText(const wchar_t *) { return L"[NULL]"; }

// Stores one source char in the output; a wide char outside the narrow range becomes '?'.
inline void StoreChar(char *pcOut, char xChar) { *pcOut = xChar; }
inline void StoreChar(char *pcOut, wchar_t xChar) { *pcOut = xChar <= 0xFF ? (char)xChar : '?'; }
inline void StoreChar(wchar_t *pwcOut, char xChar) { *pwcOut = (unsigned char)xChar; }
inline void StoreChar(wchar_t *pwcOut, wchar_t xChar) { *pwcOut = xChar; }

template <class TOut, class TIn>
static void OutputStr(TOut **ppxOut, unsigned int uMaxChars, const FmtSpecInfo<TOut> &xSpecInfo, const TIn *pxData,
                      unsigned int uLen);
template <class T>
static void ParseFmtSpec(const T *pxSpec, va_list xArgs, FmtSpecInfo<T> *pxSpecInfo, unsigned int *puNumCharsInSpec,
                         unsigned int *puNumIntArgsToSkip);

// Copies a % spec (at most 15 characters) into a narrow, terminated buffer for the C library.
template <class T>
static inline const char *GetNarrowFmtSpec(const T *pxFmtSpec, unsigned int uNumCharsInFmtSpec)
{
    static char szCopy[16];
    if (uNumCharsInFmtSpec >= 16)
        uNumCharsInFmtSpec = 15;
    char *pcCopy = szCopy;
    while (uNumCharsInFmtSpec--)
        *pcCopy++ = *pxFmtSpec++;
    *pcCopy = 0;
    return szCopy;
}

template <class T>
static inline void OutputUsingVsprintf(T **ppxOut, unsigned int uMaxChars, va_list xArgs, const T *pxFmtSpec,
                                unsigned int uNumCharsInFmtSpec);

template <class T, class TOther>
static unsigned int InternalPrintfToBfr(T *pxBfr, const T *pxFormat, unsigned int uMaxChars, bool bForceNul,
                                        va_list xArgs)
{
    if (!pxBfr || !pxFormat)
        return 0;
    FmtSpecInfo<T> xSpecInfo;
    T *pxOut = pxBfr;
    const T *pxFmt = pxFormat;
    unsigned int uNumCharsLeft = uMaxChars;
    while (uNumCharsLeft) {
        const T *pxFmtStartThisIteration = pxFmt;
        while (*pxFmt && *pxFmt != (T)'%')
            pxFmt++;
        if (pxFmt > pxFmtStartThisIteration) {
            unsigned int uToCopy = uNumCharsLeft;
            if (pxFmt - pxFmtStartThisIteration < uNumCharsLeft)
                uToCopy = pxFmt - pxFmtStartThisIteration;
            unsigned int uCopied = CopyChars(pxOut, pxFmtStartThisIteration, uToCopy);
            uNumCharsLeft -= uCopied;
            pxOut += uCopied;
        }
        if (!*pxFmt || !uNumCharsLeft)
            break;
        unsigned int uNumCharsInSpecification;
        {
            unsigned int uIntArgsToSkip;
            ParseFmtSpec(pxFmt, xArgs, &xSpecInfo, &uNumCharsInSpecification, &uIntArgsToSkip);
            while (uIntArgsToSkip--) {
            }
        }
        {
            T *pxOutBeforeOutput = pxOut;
            switch (xSpecInfo.xSpec) {
            case 'd':
            case 'i':
            case 'o':
            case 'u':
            case 'x':
            case 'X':
                OutputUsingVsprintf(&pxOut, uNumCharsLeft, xArgs, pxFmt, uNumCharsInSpecification);
                break;
            case 'p':
                OutputUsingVsprintf(&pxOut, uNumCharsLeft, xArgs, pxFmt, uNumCharsInSpecification);
                break;
            case 'e':
            case 'E':
            case 'f':
            case 'g':
            case 'G':
                OutputUsingVsprintf(&pxOut, uNumCharsLeft, xArgs, pxFmt, uNumCharsInSpecification);
                break;
            case 'c': {
                T xChar = va_arg(xArgs, int);
                OutputStr(&pxOut, uNumCharsLeft, xSpecInfo, &xChar, 1);
                break;
            }
            case 'C': {
                TOther xChar = va_arg(xArgs, int);
                OutputStr(&pxOut, uNumCharsLeft, xSpecInfo, &xChar, 1);
                break;
            }
            case 's':
                OutputStr(&pxOut, uNumCharsLeft, xSpecInfo, va_arg(xArgs, const T *), 0xFFFFFFFF);
                break;
            case 'S':
                OutputStr(&pxOut, uNumCharsLeft, xSpecInfo, va_arg(xArgs, const TOther *), 0xFFFFFFFF);
                break;
            case 'n': {
                int *piCount = va_arg(xArgs, int *);
                if (piCount)
                    *piCount = uMaxChars - uNumCharsLeft;
                break;
            }
            case '%':
                *pxOut++ = '%';
                break;
            default: {
                unsigned int uToCopy = uNumCharsLeft;
                if (uNumCharsInSpecification < uNumCharsLeft)
                    uToCopy = uNumCharsInSpecification;
                pxOut += CopyChars(pxOut, pxFmt, uToCopy);
                break;
            }
            }
            uNumCharsLeft -= pxOut - pxOutBeforeOutput;
        }
        pxFmt += uNumCharsInSpecification;
    }
    unsigned int uNumCharsWritten = uMaxChars - uNumCharsLeft;
    if (uNumCharsLeft || bForceNul) {
        if (!uNumCharsLeft && uNumCharsWritten) {
            uNumCharsWritten--;
            pxOut--;
        }
        *pxOut = 0;
    }
    return uNumCharsWritten;
}

unsigned int Asura_PrintfToBfr(char *szBfr, const char *szFormat, va_list xArgs, unsigned int uMaxChars, bool bForceNul)
{
    return InternalPrintfToBfr<char, wchar_t>(szBfr, szFormat, uMaxChars, bForceNul, xArgs);
}

unsigned int Asura_PrintfToBfr(wchar_t *wszBfr, const wchar_t *wszFormat, va_list xArgs, unsigned int uMaxChars,
                               bool bForceNul)
{
    return InternalPrintfToBfr<wchar_t, char>(wszBfr, wszFormat, uMaxChars, bForceNul, xArgs);
}

unsigned int Asura_PrintfToBfr(char *szBfr, const char *szFormat, unsigned int uMaxChars, bool bForceNul, ...)
{
    va_list xArgs;
    va_start(xArgs, bForceNul);
    unsigned int uNumChars = InternalPrintfToBfr<char, wchar_t>(szBfr, szFormat, uMaxChars, bForceNul, xArgs);
    va_end(xArgs);
    return uNumChars;
}

unsigned int Asura_PrintfToBfr(wchar_t *wszBfr, const wchar_t *wszFormat, unsigned int uMaxChars, bool bForceNul, ...)
{
    va_list xArgs;
    va_start(xArgs, bForceNul);
    unsigned int uNumChars = InternalPrintfToBfr<wchar_t, char>(wszBfr, wszFormat, uMaxChars, bForceNul, xArgs);
    va_end(xArgs);
    return uNumChars;
}

template <class TOut, class TIn>
static void OutputStr(TOut **ppxOut, unsigned int uMaxChars, const FmtSpecInfo<TOut> &xSpecInfo, const TIn *pxData,
                      unsigned int uLen)
{
    TOut *pxOut = *ppxOut;
    unsigned int uCharsLeft = uMaxChars;
    int iWidth = xSpecInfo.iWidth;
    int iPrecision = xSpecInfo.iPrecision;
    if (iWidth == FmtSpecInfo<TOut>::DEFAULT_WIDTH_OR_PRECISION)
        iWidth = 0;
    if (iPrecision == FmtSpecInfo<TOut>::DEFAULT_WIDTH_OR_PRECISION)
        iPrecision = 0x7FFFFFFF;
    unsigned int uNumCharsToUse = 0;
    if (pxData) {
        const TIn *pxSrc = pxData;
        while (uNumCharsToUse < uLen && iPrecision-- && *pxSrc++)
            uNumCharsToUse++;
    } else {
        uNumCharsToUse = 6;
    }
    unsigned int uPadding = 0;
    if (uNumCharsToUse < iWidth)
        uPadding = iWidth - uNumCharsToUse;
    if (!xSpecInfo.bLeftAlign && !xSpecInfo.bPadWithZeroes) {
        while (uPadding && uCharsLeft) {
            *pxOut++ = ' ';
            uPadding--;
            uCharsLeft--;
        }
    }
    if (!pxData)
        pxData = NullText(pxData);
    {
        const TIn *pxSrc = pxData;
        while (uNumCharsToUse && uCharsLeft) {
            StoreChar(pxOut++, *pxSrc++);
            uNumCharsToUse--;
            uCharsLeft--;
        }
    }
    if (xSpecInfo.bLeftAlign || xSpecInfo.bPadWithZeroes) {
        TOut xPad;
        if (xSpecInfo.bPadWithZeroes)
            xPad = '0';
        else
            xPad = ' ';
        while (uPadding && uCharsLeft) {
            *pxOut++ = xPad;
            uPadding--;
            uCharsLeft--;
        }
    }
    *ppxOut = pxOut;
}

// Formats a numeric spec with the C library into a narrow buffer, then copies the result out.
template <class T>
static inline void OutputUsingVsprintf(T **ppxOut, unsigned int uMaxChars, va_list xArgs, const T *pxFmtSpec,
                                unsigned int uNumCharsInFmtSpec)
{
    static char szTempBuffer[64];
    int iNumChars = vsprintf(szTempBuffer, GetNarrowFmtSpec(pxFmtSpec, uNumCharsInFmtSpec), xArgs);
    if (iNumChars > 0) {
        T *pxOut = *ppxOut;
        unsigned int uToCopy = uMaxChars;
        if (iNumChars < uMaxChars)
            uToCopy = iNumChars;
        pxOut += CopyChars(pxOut, szTempBuffer, uToCopy);
        *ppxOut = pxOut;
    }
}

template <class T>
static void ParseFmtSpec(const T *pxSpec, va_list xArgs, FmtSpecInfo<T> *pxSpecInfo, unsigned int *puNumCharsInSpec,
                         unsigned int *puNumIntArgsToSkip)
{
    pxSpecInfo->iPrecision = FmtSpecInfo<T>::DEFAULT_WIDTH_OR_PRECISION;
    pxSpecInfo->iWidth = FmtSpecInfo<T>::DEFAULT_WIDTH_OR_PRECISION;
    pxSpecInfo->xSpec = 0;
    pxSpecInfo->bAlt = false;
    pxSpecInfo->bSpaceForSign = false;
    pxSpecInfo->bLeftAlign = false;
    pxSpecInfo->bShowSign = false;
    pxSpecInfo->bPadWithZeroes = false;
    pxSpecInfo->bIsLongDouble = false;
    pxSpecInfo->bIsShort = false;
    pxSpecInfo->bIsLong = false;
    pxSpecInfo->bIsLongLong = false;
    const T *pxNext = pxSpec + 1;
    {
        bool bWasFlag = true;
        while (bWasFlag) {
            switch (*pxNext) {
            case '#':
                pxSpecInfo->bAlt = true;
                break;
            case '-':
                pxSpecInfo->bLeftAlign = true;
                break;
            case '+':
                pxSpecInfo->bShowSign = true;
                break;
            case ' ':
                pxSpecInfo->bSpaceForSign = true;
                break;
            case '0':
                pxSpecInfo->bPadWithZeroes = true;
                break;
            default:
                bWasFlag = false;
                break;
            }
            if (bWasFlag)
                pxNext++;
        }
    }
    unsigned int uNumIntArgsToSkip = 0;
    if (*pxNext == (T)'*') {
        pxSpecInfo->iWidth = va_arg(xArgs, int);
        uNumIntArgsToSkip = 1;
        pxNext++;
    } else if (IsFmtDigit(*pxNext)) {
        pxSpecInfo->iWidth = 0;
        do {
            pxSpecInfo->iWidth = 10 * pxSpecInfo->iWidth + *pxNext++ - '0';
        } while (IsFmtDigit(*pxNext));
    }
    if (*pxNext == (T)'.') {
        pxNext++;
        if (*pxNext == (T)'*') {
            pxSpecInfo->iPrecision = va_arg(xArgs, int);
            pxNext++;
            uNumIntArgsToSkip++;
        } else if (IsFmtDigit(*pxNext)) {
            pxSpecInfo->iPrecision = 0;
            do {
                pxSpecInfo->iPrecision = 10 * pxSpecInfo->iPrecision + *pxNext++ - '0';
            } while (IsFmtDigit(*pxNext));
        }
    }
    {
        bool bWasModifier = true;
        while (bWasModifier) {
            switch (*pxNext) {
            case 'h':
                pxSpecInfo->bIsShort = true;
                break;
            case 'l':
                if (pxNext[1] == (T)'l') {
                    pxSpecInfo->bIsLong = true;
                    pxNext++;
                } else {
                    pxSpecInfo->bIsLong = true;
                }
                break;
            case 'L':
                pxSpecInfo->bIsLongDouble = true;
                break;
            default:
                bWasModifier = false;
                break;
            }
            if (bWasModifier)
                pxNext++;
        }
    }
    pxSpecInfo->xSpec = *pxNext++;
    *puNumCharsInSpec = pxNext - pxSpec;
    *puNumIntArgsToSkip = uNumIntArgsToSkip;
}

bool Asura_StringUtil::GetFloatValue(const char *szToConvert, float *pfValue)
{
    if (!szToConvert || !*szToConvert)
        return false;
    const char *nptr = szToConvert;
    int c;
    float total = 0.0f;
    while (isspace(*nptr))
        nptr++;
    c = *nptr++;
    char sign = c;
    if (c == '-' || c == '+')
        c = *nptr++;
    if (!isdigit(c) && c != '.')
        return false;
    while (isdigit(c)) {
        total = 10.0f * total + (c - '0');
        c = *nptr++;
    }
    if (c == '.') {
        float fOneOverDecimalPlace = 0.1f;
        c = *nptr++;
        while (isdigit(c)) {
            total += (c - '0') * fOneOverDecimalPlace;
            fOneOverDecimalPlace *= 0.1f;
            c = *nptr++;
        }
    }
    if (c == 'f')
        c = *nptr++;
    if (c && !isspace(c))
        return false;
    if (sign == '-')
        total = -total;
    *pfValue = total;
    return true;
}

bool Asura_StringUtil::GetIntValue(const char *szToConvert, int *piValue, bool bForceHex)
{
    if (!szToConvert || !*szToConvert)
        return false;
    const char *nptr = szToConvert;
    char c;
    int total = 0;
    while (isspace(*nptr))
        nptr++;
    c = *nptr++;
    char sign = c;
    if (c == '-' || c == '+')
        c = *nptr++;
    bool bHex = bForceHex;
    if (c == '0') {
        char c2 = *nptr;
        if (c2) {
            if (c2 == 'X' || c2 == 'x') {
                c = nptr[1];
                bHex = true;
                nptr += 2;
            } else if (isdigit(c2) && !bHex) {
                return false;
            }
        }
    }
    if (bHex) {
        const char *pcStartPos = nptr;
        while (isdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) {
            if (c >= 'a' && c <= 'f')
                total = 16 * total + c - 'a' + 10;
            else if (c >= 'A' && c <= 'F')
                total = 16 * total + c - 'A' + 10;
            else
                total = 16 * total + c - '0';
            c = *nptr++;
        }
        if (nptr == pcStartPos)
            return false;
    } else {
        if (!isdigit(c))
            return false;
        while (isdigit(c)) {
            total = 10 * total + c - '0';
            c = *nptr++;
        }
    }
    if (c && !isspace(c))
        return false;
    if (sign == '-')
        total = -total;
    *piValue = total;
    return true;
}

bool Asura_StringUtil::GetBoolValue(const char *szToConvert, bool *pbValue)
{
    if (!szToConvert || !*szToConvert)
        return false;
    while (*szToConvert && isspace(*szToConvert))
        szToConvert++;
    if (!stricmp(szToConvert, "1") || !stricmp(szToConvert, "true")) {
        *pbValue = true;
        return true;
    }
    if (!stricmp(szToConvert, "0") || !stricmp(szToConvert, "false")) {
        *pbValue = false;
        return true;
    }
    return false;
}

bool Asura_StringUtil::GetBoolValue(const wchar_t *szToConvert, bool *pbValue)
{
    if (!szToConvert || !*szToConvert)
        return false;
    while (*szToConvert && iswspace(*szToConvert))
        szToConvert++;
    if (!wcsicmp(szToConvert, L"1") || !wcsicmp(szToConvert, L"true")) {
        *pbValue = true;
        return true;
    }
    if (!wcsicmp(szToConvert, L"0") || !wcsicmp(szToConvert, L"false")) {
        *pbValue = false;
        return true;
    }
    return false;
}

bool Asura_StringUtil::GetFloatValue(const wchar_t *szToConvert, float *pfValue)
{
    if (!szToConvert || !*szToConvert)
        return false;
    const wchar_t *nptr = szToConvert;
    unsigned int c;
    float total = 0.0f;
    while (iswspace(*nptr))
        nptr++;
    c = *nptr++;
    wchar_t sign = c;
    if (c == '-' || c == '+')
        c = *nptr++;
    if (!iswdigit(c) && c != '.')
        return false;
    while (iswdigit(c)) {
        total = 10.0f * total + (int)(c - '0');
        c = *nptr++;
    }
    if (c == '.') {
        float fOneOverDecimalPlace = 0.1f;
        c = *nptr++;
        while (iswdigit(c)) {
            total += fOneOverDecimalPlace * (int)(c - '0');
            fOneOverDecimalPlace *= 0.1f;
            c = *nptr++;
        }
    }
    if (c == 'f')
        c = *nptr;
    if (c && !iswspace(c))
        return false;
    if (sign == L'-')
        total = -total;
    *pfValue = total;
    return true;
}

bool Asura_StringUtil::GetIntValue(const wchar_t *szToConvert, int *piValue, bool bForceHex)
{
    if (!szToConvert || !*szToConvert)
        return false;
    const wchar_t *nptr = szToConvert;
    wchar_t c;
    int total = 0;
    while (iswspace(*nptr))
        nptr++;
    c = *nptr++;
    wchar_t sign = c;
    if (c == L'-' || c == L'+')
        c = *nptr++;
    bool bHex = bForceHex;
    if (c == L'0') {
        wchar_t c2 = *nptr;
        if (c2) {
            if (c2 == L'X' || c2 == L'x') {
                c = nptr[1];
                bHex = true;
                nptr += 2;
            } else if (iswdigit(c2) && !bHex) {
                return false;
            }
        }
    }
    if (bHex) {
        const wchar_t *pwcStartPosition = nptr;
        while (iswdigit(c) || (c >= L'a' && c <= L'f') || (c >= L'A' && c <= L'F')) {
            if (c >= L'a' && c <= L'f')
                total = 16 * total + c - L'a' + 10;
            else if (c >= L'A' && c <= L'F')
                total = 16 * total + c - L'A' + 10;
            else
                total = 16 * total + c - L'0';
            c = *nptr++;
        }
        if (nptr == pwcStartPosition)
            return false;
    } else {
        if (!iswdigit(c))
            return false;
        while (iswdigit(c)) {
            total = 10 * total + c - L'0';
            c = *nptr++;
        }
    }
    if (c && !iswspace(c))
        return false;
    if (sign == L'-')
        total = -total;
    *piValue = total;
    return true;
}

wchar_t *Asura_StringUtil::StripWhitespace(wchar_t *wszBfr, unsigned int uStripFlags)
{
    unsigned int uNewLen;
    const wchar_t *wszNewBfr = StripWhitespace(static_cast<const wchar_t *>(wszBfr), uStripFlags, &uNewLen);
    if (!wszNewBfr)
        return 0;
    wszBfr += wszNewBfr - wszBfr;
    wszBfr[uNewLen] = 0;
    return wszBfr;
}

wchar_t *Asura_StringUtil::StripWhitespace(const wchar_t *wszBfr, unsigned int uStripFlags, unsigned int *puNewLen)
{
    if (!wszBfr)
        return 0;
    if (uStripFlags & STRIP_LEADING) {
        while (*wszBfr && iswspace(*wszBfr))
            wszBfr++;
    }
    const wchar_t *wszEnd = wszBfr;
    while (*wszEnd)
        wszEnd++;
    if (uStripFlags & STRIP_TRAILING) {
        while (wszEnd > wszBfr && iswspace(wszEnd[-1]))
            wszEnd--;
    }
    if (puNewLen)
        *puNewLen = wszEnd - wszBfr;
    return const_cast<wchar_t *>(wszBfr);
}

wchar_t *Asura_StringUtil::Duplicate(const wchar_t *wszBfr)
{
    wchar_t *wszCopy = wszBfr ? new wchar_t[wcslen(wszBfr) + 1] : 0;
    if (wszCopy)
        wcscpy(wszCopy, wszBfr);
    return wszCopy;
}

wchar_t *Asura_StringUtil::StripQuotes(const wchar_t *wszBfr, unsigned int *puNewLen)
{
    unsigned int uLen = wszBfr ? wcslen(wszBfr) : 0;
    if (uLen >= 2 && wszBfr[0] == L'"') {
        if (wszBfr[uLen - 1] == L'"' && wcschr(wszBfr + 1, L'"') == &wszBfr[uLen - 1]) {
            wszBfr++;
            uLen -= 2;
        }
    }
    if (puNewLen)
        *puNewLen = uLen;
    return const_cast<wchar_t *>(wszBfr);
}

bool Asura_StringUtil::StartsWith(const char *pcString, const char *pcPrefix, bool bIgnoreCase)
{
    if (!pcString || !pcPrefix)
        return false;
    if (bIgnoreCase) {
        for (;;) {
            char cNextString = *pcString++;
            char cNextPrefix = *pcPrefix++;
            if (isupper(cNextString))
                cNextString = tolower(cNextString);
            if (isupper(cNextPrefix))
                cNextPrefix = tolower(cNextPrefix);
            if (!cNextPrefix)
                break;
            if (cNextString != cNextPrefix)
                return false;
        }
    } else {
        for (;;) {
            char cNextString = *pcString++;
            char cNextPrefix = *pcPrefix++;
            if (!cNextPrefix)
                break;
            if (cNextString != cNextPrefix)
                return false;
        }
    }
    return true;
}

bool Asura_StringUtil::EndsWith(const char *szString, const char *szSuffix, bool bIgnoreCase)
{
    if (!szString || !szSuffix)
        return false;
    unsigned int uStringLen = strlen(szString);
    unsigned int uSuffixLen = strlen(szSuffix);
    if (uSuffixLen > uStringLen)
        return false;
    const char *szOffsetString = szString + (uStringLen - uSuffixLen);
    return (bIgnoreCase ? stricmp(szOffsetString, szSuffix) : strcmp(szOffsetString, szSuffix)) == 0;
}

bool Asura_StringUtil::Contains(const char *szString, const char *szSubString, int *piPositionInString)
{
    if (!szString)
        return false;
    const char *szFound = strstr(szString, szSubString);
    if (!szFound)
        return false;
    if (piPositionInString)
        *piPositionInString = szFound - szString;
    return true;
}

void Asura_StringUtil::MakeLowercase(char *pcString)
{
    if (pcString) {
        for (;;) {
            char cNext = *pcString;
            if (!cNext)
                break;
            if (isupper(cNext))
                *pcString = tolower(cNext);
            pcString++;
        }
    }
}

void Asura_StringUtil::MakeUppercase(char *pcString)
{
    if (pcString) {
        for (;;) {
            char cNext = *pcString;
            if (!cNext)
                break;
            if (islower(cNext))
                *pcString = toupper(cNext);
            pcString++;
        }
    }
}

// All directory delimiters -> backslash; leading and repeated delimiters dropped. Result kept only if it differs from
// the current text.
void Asura_String::TidyFilename()
{
    Asura_String xTidied;
    bool bLastCharacterWasDirectoryDelimiter = false;
    unsigned int uSrcSize = LengthInCharacters;
    for (unsigned int uSrcIndex = 0; uSrcIndex < uSrcSize; uSrcIndex++) {
        char cSrcCharacter = Buffer[uSrcIndex];
        if (cSrcCharacter == '/')
            cSrcCharacter = '\\';
        if (cSrcCharacter == '\\') {
            if (uSrcIndex == 0) {
                bLastCharacterWasDirectoryDelimiter = true;
                continue;
            }
            if (bLastCharacterWasDirectoryDelimiter == true)
                continue;
            bLastCharacterWasDirectoryDelimiter = true;
        } else {
            bLastCharacterWasDirectoryDelimiter = false;
        }
        if (xTidied.ExpandBy(1)) {
            xTidied.Buffer[xTidied.LengthInCharacters] = cSrcCharacter;
            xTidied.Buffer[xTidied.LengthInCharacters + 1] = 0;
            xTidied.LengthInCharacters++;
        }
    }
    if (Compare(xTidied, true))
        *this = xTidied;
}
