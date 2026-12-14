#ifndef SIMP_SPECIALCHARS_H
#define SIMP_SPECIALCHARS_H

// Special characters: the button and gesture glyphs that text draws from tile textures, and the virtual
// characters standing in for them.
#include "Asura_TiledTextureManagement.h"
#include "Asura_Hash.h"

// One special character: its private-use char code, the tile drawn for it and the gesture icon it shows.
struct Simp_SpecialChar {
    Simp_SpecialChar(wchar_t wcCharacter, const char *pcTileName, unsigned int uGestureIcon)
        : m_wcCharacter(wcCharacter), m_uTileHandle(0), m_pcTileName(pcTileName), m_uGestureIcon(uGestureIcon) {}
    wchar_t m_wcCharacter;   // 0x00 the private-use character code
    unsigned int m_uTileHandle;   // 0x04 the tile's handle, filled by SetupTileHandles
    const char *m_pcTileName;   // 0x08 the tile file name
    unsigned int m_uGestureIcon;   // 0x0C the gesture icon to show (0: draw the tile normally)
};
typedef char SimpSpecialCharSize[sizeof(Simp_SpecialChar) == 16 ? 1 : -1];
typedef char SimpSpecialCharGestureOffset[(unsigned)&((Simp_SpecialChar *)0)->m_uGestureIcon == 12 ? 1 : -1];

// A private-use character the text uses and the special character drawn for it.
struct Simp_VirtualChar {
    Simp_VirtualChar(wchar_t wcVirtual, wchar_t wcReal) : m_wcVirtual(wcVirtual), m_wcReal(wcReal) {}
    wchar_t m_wcVirtual;
    wchar_t m_wcReal;
};
typedef char SimpVirtualCharSize[sizeof(Simp_VirtualChar) == 4 ? 1 : -1];

// Tables of special and virtual characters, plus the tile handle setup.
class Simp_SpecialCharSystem {
public:
    static void SetupTileHandles();

    static Simp_SpecialChar s_axSpecialChars[];
    static const unsigned int s_uNumSpecialChars;
    static Simp_VirtualChar s_axVirtualChars[];
    static const unsigned int s_uNumVirtualChars;
};

#endif
