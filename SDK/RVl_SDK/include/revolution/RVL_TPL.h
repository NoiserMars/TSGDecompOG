#ifndef RVL_TPL_H
#define RVL_TPL_H

// Revolution SDK texture palette (TPL) files: the palette, its texture descriptors, their texture and colour-table
// headers.
#include "RVL_GX.h"

extern "C" {
typedef struct TPLHeader {
    unsigned short height;              // 0x00
    unsigned short width;               // 0x02
    unsigned long format;               // 0x04
    char *data;                         // 0x08
    _GXTexWrapMode wrapS;               // 0x0C
    _GXTexWrapMode wrapT;               // 0x10
    _GXTexFilter minFilter;             // 0x14
    _GXTexFilter magFilter;             // 0x18
    float LODBias;                      // 0x1C
    unsigned char edgeLODEnable;        // 0x20
    unsigned char minLOD;               // 0x21
    unsigned char maxLOD;               // 0x22
    unsigned char unpacked;             // 0x23
} TPLHeader;

typedef struct TPLClutHeader {
    unsigned short numEntries;          // 0x00
    unsigned char unpacked;             // 0x02
    unsigned char pad8;                 // 0x03
    _GXTlutFmt format;                  // 0x04
    char *data;                         // 0x08
} TPLClutHeader;

typedef struct TPLDescriptor {
    TPLHeader *textureHeader;           // 0x00
    TPLClutHeader *CLUTHeader;          // 0x04
} TPLDescriptor;

typedef struct TPLPalette {
    unsigned long versionNumber;        // 0x00
    unsigned long numDescriptors;       // 0x04
    TPLDescriptor *descriptorArray;     // 0x08
} TPLPalette;

void TPLBind(TPLPalette *pxPalette);
TPLDescriptor *TPLGet(TPLPalette *pxPalette, unsigned long ulID);
void TPLGetGXTexObjFromPalette(TPLPalette *pxPalette, GXTexObj *pxTexObj, unsigned long ulID);
}

typedef char RVLTPLHeaderSize[sizeof(TPLHeader) == 36 ? 1 : -1];
typedef char RVLTPLClutHeaderSize[sizeof(TPLClutHeader) == 12 ? 1 : -1];
typedef char RVLTPLPaletteSize[sizeof(TPLPalette) == 12 ? 1 : -1];

#endif
