#ifndef ASURA_LOADANDSAVE_H
#define ASURA_LOADANDSAVE_H

class Asura_ProtoSaveBlock;
class Asura_Chunk_Header;

// Game state save / load to and from a save block, with project hooks for its own header and data.
class Asura_LoadAndSave {
public:
    static bool SaveToBuffer(Asura_ProtoSaveBlock &xSaveBlock);
    static bool LoadFromBuffer(const Asura_ProtoSaveBlock &xSaveBlock, bool bResetBeforeLoad);
private:
    static bool Project_AddHeader(Asura_ProtoSaveBlock &xBlock);
    static bool Project_SaveToBuffer(Asura_ProtoSaveBlock &xBlock);
    static bool Project_LoadFromBuffer(const Asura_Chunk_Header *pxHeader, const char *&pcData);
public:
    static void Project_ResetBeforeLoad();
};

#endif
