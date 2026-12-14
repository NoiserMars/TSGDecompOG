// Engine string hashes: case-insensitive, back and forward slashes alike (h = h * 31 + c), with or without the
// extension. Binary hash: same multiplier over raw bytes, seed 0x9E3779B9.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Hash.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Asura_GetHashID(const char *pcName)
{
    unsigned int uHash;
    char cThisChar;
    if (!pcName)
        return 0;
    uHash = 0;
    while (*pcName) {
        cThisChar = *pcName;
        if (cThisChar >= 'A' && cThisChar <= 'Z')
            cThisChar = cThisChar - 'A' + 'a';
        else if (cThisChar == '\\')
            cThisChar = '/';
        uHash = uHash * 31 + cThisChar;
        pcName++;
    }
    return uHash;
}

unsigned int Asura_GetHashID_IgnoreExtension(const char *pcName)
{
    const char *pcFinalDot;
    const char *pcStringIter;
    unsigned int uHash;
    char cThisChar;
    if (!pcName)
        return 0;
    pcFinalDot = 0;
    for (pcStringIter = pcName; *pcStringIter; pcStringIter++) {
        if (*pcStringIter == '.')
            pcFinalDot = pcStringIter;
    }
    uHash = 0;
    while (*pcName && pcName != pcFinalDot) {
        cThisChar = *pcName;
        if (cThisChar >= 'A' && cThisChar <= 'Z')
            cThisChar = cThisChar - 'A' + 'a';
        else if (cThisChar == '\\')
            cThisChar = '/';
        uHash = uHash * 31 + cThisChar;
        pcName++;
    }
    return uHash;
}

unsigned int Asura_GetHashID_Binary(const void *pData, unsigned int uSize)
{
    unsigned int uHash = 0x9e3779b9;
    if (pData && uSize) {
        const unsigned char *pucData = (const unsigned char *)pData;
        while (uSize--)
            uHash = uHash * 31 + *pucData++;
    }
    return uHash;
}
