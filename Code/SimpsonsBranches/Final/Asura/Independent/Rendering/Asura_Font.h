#ifndef ASURA_FONT_H
#define ASURA_FONT_H

// Fonts: glyph pages (each a texture with a range of characters), glyphs, kerning data.
// Glyph: texture pos and width, character, index of its kerning entries.
class Asura_Font_Glyph {
public:
    float u;                                    // 0x00
    float v;                                    // 0x04
    float width;                                // 0x08
    wchar_t wcThisChar;                         // 0x0C
    unsigned short usKerningIndex;              // 0x0E
};
typedef char AsuraFontGlyphSize[sizeof(Asura_Font_Glyph) == 16 ? 1 : -1];

// Font texture page and the character range it holds.
class Asura_Font_GlyphPage {
public:
    Asura_Font_GlyphPage() : m_pxGlyphArray(0) {}
    ~Asura_Font_GlyphPage()
    {
        if (m_pxGlyphArray)
            delete[] m_pxGlyphArray;
    }
    char m_acTextureFileName[100];              // 0x00
    int m_iFontTextureIndex;                    // 0x64
    Asura_Font_Glyph *m_pxGlyphArray;           // 0x68
    wchar_t m_wcRangeMin;                       // 0x6C
    wchar_t m_wcRangeMax;                       // 0x6E
    unsigned int m_uTexWidth;                   // 0x70
    unsigned int m_uTexHeight;                  // 0x74
    unsigned int m_uNumChars;                   // 0x78
};
typedef char AsuraFontGlyphPageSize[sizeof(Asura_Font_GlyphPage) == 124 ? 1 : -1];

// Kerning entry: a count, a following character, or a kerning amount.
union Asura_Font_KerningData {
    unsigned short usCount;
    wchar_t wFollowingChar;
    short sKernAmount;
};
typedef char AsuraFontKerningDataSize[sizeof(Asura_Font_KerningData) == 2 ? 1 : -1];

// Loaded font: height and scale, glyph pages, file name, kerning data.
class Asura_Font {
public:
    Asura_Font();
    ~Asura_Font();
    float GetFontHeight() const;
    const Asura_Font_Glyph *GetGlyphData(wchar_t wcThisChar, unsigned int uFormat,
                                         const Asura_Font_GlyphPage **ppxGlyphPage) const;

    float m_fFontHeight;                        // 0x00
    Asura_Font_GlyphPage *m_pxGlyphPages;       // 0x04
    unsigned int m_uNumGlyphPages;              // 0x08
    char m_szFileName[100];                     // 0x0C
    float m_fFontScale;                         // 0x70
    Asura_Font_KerningData *m_pxKerningData;    // 0x74
};
typedef char AsuraFontSize[sizeof(Asura_Font) == 120 ? 1 : -1];

#endif
