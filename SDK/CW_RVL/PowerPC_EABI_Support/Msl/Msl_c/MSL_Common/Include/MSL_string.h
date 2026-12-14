#ifndef MSL_STRING_H
#define MSL_STRING_H

// C runtime string functions the game calls (standard C signatures).
extern "C" {
char *strcpy(char *pcDestination, const char *pcSource) __attribute__((nothrow));
char *strncpy(char *pcDestination, const char *pcSource, unsigned long uCount) __attribute__((nothrow));
char *strcat(char *pcDestination, const char *pcSource) __attribute__((nothrow));
char *strchr(const char *pcString, int iCharacter) __attribute__((nothrow));
char *strrchr(const char *pcString, int iCharacter) __attribute__((nothrow));
int strcmp(const char *pcA, const char *pcB) __attribute__((nothrow));
unsigned long strlen(const char *pcString) __attribute__((nothrow));
int strnicmp(const char *pcA, const char *pcB, unsigned long uCount) __attribute__((nothrow));   // case-insensitive compare (MSL extra)
}

#endif
