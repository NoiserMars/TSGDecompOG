#ifndef ASURA_OVERLAY_QUAD_H
#define ASURA_OVERLAY_QUAD_H
// Overlay blending with what's behind it.
enum ASURA_TRANSLUCENCY_MODE {
    ASURA_TRANSLUCENCY_OFF, ASURA_TRANSLUCENCY_NORMAL, ASURA_TRANSLUCENCY_INVCOLOUR,
    ASURA_TRANSLUCENCY_COLOUR, ASURA_TRANSLUCENCY_DOUBLECOLOUR, ASURA_TRANSLUCENCY_GLOWING,
    ASURA_TRANSLUCENCY_DARKENINGCOLOUR, ASURA_TRANSLUCENCY_JUSTSETZ, ASURA_TRANSLUCENCY_ALPHACOMPARE,
    ASURA_TRANSLUCENCY_UGH, ASURA_TRANSLUCENCY_NOT_SET, ASURA_TRANSLUCENCY_SPECIAL_HEATHAZE,
    ASURA_TRANSLUCENCY_MINIMUM, ASURA_TRANSLUCENCY_ADD
};
// Texture operation; setting it does nothing on the Wii.
enum ASURA_TEXTUREOP_ID { ASURA_TEXTUREOP_SINGLE_PASS };
typedef char OverlayTranslucencySize[sizeof(ASURA_TRANSLUCENCY_MODE) == 4 ? 1 : -1];
typedef char OverlayTextureOpSize[sizeof(ASURA_TEXTUREOP_ID) == 4 ? 1 : -1];
// Screen-space quad. Four corners with texture coords, one colour or four Gouraud colours, texture, translucency mode,
// texture operation. Placed as a plain or rotated rectangle.
class Asura_Overlay_Quad {
public:
    float X[4], Y[4], U[4], V[4];
    union { unsigned int Colour; unsigned int GouraudColour[4]; };
    int TextureIndex;
    ASURA_TRANSLUCENCY_MODE TranslucencyMode;
    ASURA_TEXTUREOP_ID m_eTextureOp;
    bool m_bGouraudShaded;
    bool m_bNonRotated;
    // Clears the texture operation and the two flags.
    Asura_Overlay_Quad() : m_eTextureOp(ASURA_TEXTUREOP_SINGLE_PASS), m_bGouraudShaded(false), m_bNonRotated(false) {}
    // Defined in Asura_Overlay_Quad.cpp.
    void SetRectUV(float fU, float fV, float fWidth, float fHeight);
    void SetRectXY(float fX, float fY, float fWidth, float fHeight);
    void SetRotatedRectXY(float fX, float fY, float fWidth, float fHeight, float fTheta);
    void Render(bool bResetGouraudAndRotated);
    void Platform_Render(); // Asura_Platform_Render.cpp
};
// Layout checks (the last two bytes are padding)
typedef char SharedOverlaySize[sizeof(Asura_Overlay_Quad) == 96 ? 1 : -1];
#define OVERLAY_OFFSET(field, offset) \
    typedef char Overlay_##field[(unsigned)&((Asura_Overlay_Quad *)0)->field == offset ? 1 : -1]
OVERLAY_OFFSET(X, 0);
OVERLAY_OFFSET(Y, 16);
OVERLAY_OFFSET(U, 32);
OVERLAY_OFFSET(V, 48);
OVERLAY_OFFSET(Colour, 64);
OVERLAY_OFFSET(GouraudColour, 64);
OVERLAY_OFFSET(TextureIndex, 80);
OVERLAY_OFFSET(TranslucencyMode, 84);
OVERLAY_OFFSET(m_eTextureOp, 88);
OVERLAY_OFFSET(m_bGouraudShaded, 92);
OVERLAY_OFFSET(m_bNonRotated, 93);
#undef OVERLAY_OFFSET
#endif
