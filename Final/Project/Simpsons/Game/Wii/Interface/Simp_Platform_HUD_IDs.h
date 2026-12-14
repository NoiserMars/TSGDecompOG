#ifndef SIMP_PLATFORM_HUD_IDS_H
#define SIMP_PLATFORM_HUD_IDS_H

// Wii HUD menu and element IDs: thought bubble menu, bubbles, sizes and images, plus the HUD element pairs
// repositioned for the shared HUD and for each character's HUD.
// NOTE: the tables are statics defined in the header, so every file that includes it gets its own copies.
#include "Asura_Vector_2.h"
#include "Simp_HUD_HashPair.h"

static HashPair uTHOUGHTBUBBLES_MENU_ID = HashPair(0x40214217u, 0xBCD91C69u);   // "Thought Bubbles Wii 2"
static HashPair uTHOUGHTBUBBLES_BUBBLE_IDS[3] = {
    HashPair(0x0D914E95u, 0xB894F083u),
    HashPair(0x0D914E96u, 0xB894F084u),
    HashPair(0x0D914E97u, 0xB894F085u)
};
static Asura_Vector_2 xTHOUGHTBUBBLESIZES[3] = {
    Asura_Vector_2(10.0f, 10.0f),
    Asura_Vector_2(20.0f, 20.0f),
    Asura_Vector_2(100.0f, 100.0f)
};
static HashPair uTHOUGHTBUBBLES_IMAGE_IDS[19] = {
    HashPair(0x00000000u, 0x00000000u),
    HashPair(0x6B95DAC5u, 0x17C2D117u),
    HashPair(0x7D1CC8B1u, 0x98D5B803u),
    HashPair(0xFF367B0Du, 0xD8A84EFBu),
    HashPair(0x99ABB9E8u, 0x731D8DD6u),
    HashPair(0xA24A1046u, 0xF712BA18u),
    HashPair(0x50526EB2u, 0x29C442A0u),
    HashPair(0x3BC70EB7u, 0x80139F25u),
    HashPair(0xE4816F0Fu, 0x394A18E1u),
    HashPair(0xA2483FE8u, 0xF710E9BAu),
    HashPair(0x4705A46Fu, 0xF3329AC1u),
    HashPair(0x9CF48CE7u, 0xE1411D55u),
    HashPair(0xEFA8A281u, 0x9BD598D3u),
    HashPair(0x71F0E757u, 0x8DA9D6A9u),
    HashPair(0x7213F625u, 0x8825ED93u),
    HashPair(0x07DBC20Cu, 0xB2DF63FAu),
    HashPair(0xD0A6B80Fu, 0x2C0BB2FDu),
    HashPair(0xC30BF42Du, 0xCCE764FFu),
    HashPair(0xC304FB7Au, 0xCCE06C4Cu)
};
static HashPair axGLOBAL_REPOSITIONS[3] = {
    HashPair(0x91697AC9u, 0x0B663792u),
    HashPair(0x6194954Eu, 0xA9C95910u),
    HashPair(0x533E0427u, 0xBD508129u)
};
static HashPair axBART_REPOSITIONS[6] = {
    HashPair(0xBFA746A0u, 0xD95D6F5Bu),
    HashPair(0x166A50ACu, 0x166A50ACu),
    HashPair(0xD6A8C60Au, 0xF05E9152u),
    HashPair(0x41909D91u, 0x279F07CAu),
    HashPair(0x5BA1D77Fu, 0x7DE7ED1Cu),
    HashPair(0x9358A5A3u, 0x807FA078u)
};
static HashPair axHOMER_REPOSITIONS[7] = {
    HashPair(0x2813BBF5u, 0xF401C2E6u),
    HashPair(0x0850B56Du, 0x3B64AE6Eu),
    HashPair(0xBA38AAF8u, 0x53D66403u),
    HashPair(0x8C9F04EFu, 0x5494F9ACu),
    HashPair(0x20515FDDu, 0x78EE1DFEu),
    HashPair(0x1A46D885u, 0x75F22C56u),
    HashPair(0x3D9B6E38u, 0x7C9518C3u)
};
static HashPair axLISA_REPOSITIONS[5] = {
    HashPair(0x17768A46u, 0x1DBD5827u),
    HashPair(0xF4F23322u, 0xFE7CFD99u),
    HashPair(0xABE5FF25u, 0x2886A1B6u),
    HashPair(0xF2844F13u, 0x2C58B108u),
    HashPair(0x2F92158Fu, 0x551F450Cu)
};
static HashPair axMARGE_REPOSITIONS[7] = {
    HashPair(0xA98D9ACFu, 0x9797F7CCu),
    HashPair(0x20D72AADu, 0xD01C712Eu),
    HashPair(0x57D5C2A6u, 0x32B35395u),
    HashPair(0x165A484Eu, 0x512E34EDu),
    HashPair(0x36E14B8Fu, 0x6F524F0Cu),
    HashPair(0xBCCF567Du, 0xA041C35Eu),
    HashPair(0x40C5DDE5u, 0xF4EC0AF6u)
};

#endif
