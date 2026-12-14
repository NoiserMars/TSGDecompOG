#ifndef MSL_WSTRING_H
#define MSL_WSTRING_H

// Wide-string functions from MSL's <wstring.h> that the game calls.
extern "C" {
unsigned long wcslen(const wchar_t *pwszString) __attribute__((nothrow));
wchar_t *wcscpy(wchar_t *pwszDestination, const wchar_t *pwszSource) __attribute__((nothrow));
wchar_t *wcsncpy(wchar_t *pwszDestination, const wchar_t *pwszSource, unsigned long uCount) __attribute__((nothrow));
wchar_t *wcscat(wchar_t *pwszDestination, const wchar_t *pwszSource) __attribute__((nothrow));
int wcscmp(const wchar_t *pwszString1, const wchar_t *pwszString2) __attribute__((nothrow));
wchar_t *wcschr(const wchar_t *pwszString, wchar_t wcCharacter) __attribute__((nothrow));
}

#endif
