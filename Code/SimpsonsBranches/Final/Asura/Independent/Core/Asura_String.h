#ifndef ASURA_STRING_H
#define ASURA_STRING_H

// Engine string class and the printf-to-buffer helpers.
extern "C" void free(void *memory) __attribute__((nothrow));
extern "C" void *malloc(unsigned long size) __attribute__((nothrow));
extern "C" unsigned long strlen(const char *text) __attribute__((nothrow));
extern "C" char *strcpy(char *destination, const char *source) __attribute__((nothrow));
extern "C" int strcmp(const char *pcA, const char *pcB) __attribute__((nothrow));
extern "C" int stricmp(const char *pcA, const char *pcB) __attribute__((nothrow));
//-----------------------------------------------------------------------------
// Purpose: Heap string: buffer, length in characters, bytes allocated. Null buffer = empty string.
//-----------------------------------------------------------------------------
class Asura_String {
public:
    // Orders two strings, null first; bIgnoreCase compares without case.
    int Compare(const Asura_String &xOther, bool bIgnoreCase) const
    {
        const char *pcA = Buffer;
        const char *pcB = xOther.Buffer;
        if (!pcA || pcA[0] == 0)
        {
            if (!pcB || pcB[0] == 0)
                return 0;
            return -1;
        }
        if (!pcB || pcB[0] == 0)
            return 1;
        return bIgnoreCase ? stricmp(pcA, pcB) : strcmp(pcA, pcB);
    }
    // Orders this string against text, null or empty first; bIgnoreCase compares without case.
    int Compare(const char *pcText, bool bIgnoreCase) const
    {
        const char *pcA = Buffer;
        if (!pcA || pcA[0] == 0)
        {
            if (!pcText || pcText[0] == 0)
                return 0;
            return -1;
        }
        if (!pcText || pcText[0] == 0)
            return 1;
        return bIgnoreCase ? stricmp(pcA, pcText) : strcmp(pcA, pcText);
    }
    void TidyFilename();
    Asura_String() : Buffer(0), LengthInCharacters(0), MemoryAllocatedInBytes(0) {}
    Asura_String(const char *pcText)
    {
        if (!pcText) {
            Buffer = 0;
            MemoryAllocatedInBytes = 0;
            LengthInCharacters = 0;
        } else {
            LengthInCharacters = strlen(pcText);
            MemoryAllocatedInBytes = LengthInCharacters + 1;
            Buffer = static_cast<char *>(malloc(MemoryAllocatedInBytes));
            if (Buffer) strcpy(Buffer, pcText);
            else Clear();
        }
    }
    Asura_String(const Asura_String &xOther) : Buffer(0), LengthInCharacters(0), MemoryAllocatedInBytes(0)
    {
        Append(xOther.Buffer, xOther.LengthInCharacters);
    }
    ~Asura_String() { Clear(); }
    void Clear()
    {
        if (Buffer) {
            free(Buffer);
            Buffer = 0;
        }
        MemoryAllocatedInBytes = 0;
        LengthInCharacters = 0;
    }
    // Grows the buffer for iExtra more characters, keeping the text.
    bool Reserve(int iExtra)
    {
        int iSize = LengthInCharacters + iExtra + (LengthInCharacters == 0);
        bool bResult;
        char *pcNew = static_cast<char *>(malloc(iSize));
        if (pcNew) {
            if (Buffer) {
                strcpy(pcNew, Buffer);
                free(Buffer);
            }
            Buffer = pcNew;
            MemoryAllocatedInBytes = iSize;
            bResult = true;
        } else {
            bResult = false;
        }
        return bResult;
    }
    void Append(const char *pcText, int iLength)
    {
        if (iLength) {
            if (Reserve(iLength)) {
                strcpy(Buffer + LengthInCharacters, pcText);
                LengthInCharacters += iLength;
            }
        }
    }
    int IsUnallocated() const { return MemoryAllocatedInBytes == 0; }
    // True when there's no text (no buffer, or an empty one).
    bool IsNull() const { return Buffer ? Buffer[0] == 0 : true; }
    const char *GetString() const { return Buffer; }
    // Size in four-byte words as a chunk stores it (one word for an unallocated string).
    int GetSizeInInts() const { return MemoryAllocatedInBytes == 0 ? 1 : (MemoryAllocatedInBytes + 3) / 4; }
    // Copies the string into zeroed words (unallocated string -> marker word 0x00FFFF00); returns the word after it.
    int *IntCopy(int *dest) const
    {
        int *piCurrent = dest;
        if (Buffer) {
            int iSize = GetSizeInInts();
            for (int i = 0; i < iSize; i++)
                piCurrent[i] = 0;
            strcpy(reinterpret_cast<char *>(piCurrent), Buffer);
            piCurrent += iSize;
        } else {
            *piCurrent++ = 0x00FFFF00;
        }
        return piCurrent;
    }
private:
    // Grows the buffer by the given byte count (one more when nothing is allocated yet), keeping the text.
    bool ExpandBy(int bytes)
    {
        char *pcNew;
        int iSize = MemoryAllocatedInBytes + (bytes + IsUnallocated());
        bool bResult;
        pcNew = static_cast<char *>(malloc(iSize));
        if (pcNew) {
            if (Buffer) {
                strcpy(pcNew, Buffer);
                free(Buffer);
            }
            Buffer = pcNew;
            MemoryAllocatedInBytes = iSize;
            bResult = true;
        } else {
            bResult = false;
        }
        return bResult;
    }
public:
    void operator+=(const Asura_String &xOther)
    {
        const char *pcText = xOther.Buffer;
        int iLength = xOther.LengthInCharacters;
        if (iLength) {
            if (ExpandBy(iLength)) {
                strcpy(Buffer + LengthInCharacters, pcText);
                LengthInCharacters += iLength;
            }
        }
    }
    void operator+=(const char *pcText)
    {
        if (pcText) {
            int iLength = strlen(pcText);
            if (iLength) {
                if (ExpandBy(iLength)) {
                    strcpy(Buffer + LengthInCharacters, pcText);
                    LengthInCharacters += iLength;
                }
            }
        }
    }
    // NOTE: length assigned inside the size expression, as the original writes it.
    Asura_String &operator=(const char *pcText)
    {
        if (!Buffer || pcText != Buffer) {
            Clear();
            if (!pcText) {
                Buffer = 0;
                MemoryAllocatedInBytes = 0;
                LengthInCharacters = 0;
            } else {
                MemoryAllocatedInBytes = (LengthInCharacters = strlen(pcText)) + 1;
                Buffer = static_cast<char *>(malloc(MemoryAllocatedInBytes));
                if (Buffer) strcpy(Buffer, pcText);
                else Clear();
            }
        }
        return *this;
    }
    Asura_String &operator=(const Asura_String &xOther)
    {
        return operator=(xOther.Buffer);
    }
    char *Buffer;                    // 0x00
    int LengthInCharacters;          // 0x04
    int MemoryAllocatedInBytes;      // 0x08
};
typedef char StringSizeCheck[sizeof(Asura_String) == 12 ? 1 : -1];

// printf into a narrow or wide buffer of at most uMaxChars characters; can force a terminator.
unsigned int Asura_PrintfToBfr(char *szBfr, const char *szFormat, unsigned int uMaxChars, bool bForceNul, ...);
unsigned int Asura_PrintfToBfr(wchar_t *wszBfr, const wchar_t *wszFormat, unsigned int uMaxChars, bool bForceNul, ...);

#endif
