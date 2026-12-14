#ifndef SIMP_MARGE_PFXDATA_H
#define SIMP_MARGE_PFXDATA_H

// Particle effect positions on Marge's three hair parts, her necklace and her hair band.
// NOTE: the tables are statics defined in the header, so every file that includes it gets its own copies.
#include "Asura_Vector_3.h"

static Asura_Vector_3 axMARGE_HAIR1_PFX_POSITIONS[] = {
    Asura_Vector_3(0.0f, -0.237978f, 0.0f),
    Asura_Vector_3(0.0f, -0.135324f, 0.0f)
};

static Asura_Vector_3 axMARGE_HAIR2_PFX_POSITIONS[] = {
    Asura_Vector_3(0.0f, -0.055447f, 0.0f),
    Asura_Vector_3(0.0f, -0.158579f, 0.0f),
    Asura_Vector_3(0.0f, -0.264975f, 0.0f)
};

static Asura_Vector_3 axMARGE_HAIR3_PFX_POSITIONS[] = {
    Asura_Vector_3(0.0f, -0.0810792f, 0.0f)
};

static Asura_Vector_3 axMARGE_NECKLACE_PFX_POSITIONS[] = {
    Asura_Vector_3(-0.0958976f, -0.260974f, -0.0521636f),
    Asura_Vector_3(-0.0670665f, -0.242969f, -0.0845886f),
    Asura_Vector_3(-0.0252851f, -0.226716f, -0.1020091f),
    Asura_Vector_3(-0.100458f, -0.278509f, -0.0009527f),
    Asura_Vector_3(-0.0751371f, -0.284486f, 0.0505968f),
    Asura_Vector_3(-0.0260721f, -0.274959f, 0.0789197f),
    Asura_Vector_3(0.0959f, -0.260974f, -0.0521636f),
    Asura_Vector_3(0.06707f, -0.242969f, -0.0845886f),
    Asura_Vector_3(0.026285f, -0.226716f, -0.1020091f),
    Asura_Vector_3(0.10046f, -0.278509f, -0.0009527f),
    Asura_Vector_3(0.0727254f, -0.284486f, 0.0505968f),
    Asura_Vector_3(0.02607f, -0.274959f, 0.0789197f)
};

static Asura_Vector_3 axMARGE_HAIRBAND_PFX_POSITIONS[] = {
    Asura_Vector_3(0.0f, -0.173414f, 0.152207f),
    Asura_Vector_3(-0.0712561f, -0.173414f, 0.134638f),
    Asura_Vector_3(-0.127947f, -0.173414f, 0.0833406f),
    Asura_Vector_3(-0.152496f, -0.173414f, 0.0145021f),
    Asura_Vector_3(-0.142113f, -0.173414f, -0.058545f),
    Asura_Vector_3(-0.0993864f, -0.173414f, -0.11779f),
    Asura_Vector_3(-0.0351415f, -0.173414f, -0.150292f),
    Asura_Vector_3(0.121309f, -0.173414f, 0.0904446f),
    Asura_Vector_3(0.0657328f, -0.173414f, 0.136217f),
    Asura_Vector_3(0.150036f, -0.173414f, 0.0232855f),
    Asura_Vector_3(0.0386225f, -0.173414f, -0.149711f),
    Asura_Vector_3(0.105165f, -0.173414f, -0.112061f),
    Asura_Vector_3(0.144182f, -0.173414f, -0.0502632f)
};

#endif
