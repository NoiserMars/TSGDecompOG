#ifndef ASURA_STRINGBUFFER_H
#define ASURA_STRINGBUFFER_H

// Fixed-size narrow string held in place.
#include "Asura_String.h"

// String of at most N - 1 characters stored in the object. Assigning text formats it into the buffer; the last
// character is always a terminator.
template <int N> class Asura_StringBuffer {
public:
    Asura_StringBuffer() { m_acBuffer[0] = 0; }
    const char *GetString() const { return m_acBuffer; }
    bool IsBlank() const { return m_acBuffer[0] == 0; }
    void MakeBlank() { m_acBuffer[0] = 0; }
    Asura_StringBuffer &operator=(const char *pcText)
    {
        Asura_PrintfToBfr(m_acBuffer, "%s", N, true, pcText);
        m_acBuffer[N - 1] = 0;
        return *this;
    }

private:
    char m_acBuffer[N];
};

#endif
