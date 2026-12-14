#ifndef ASURA_TEXTUREMANAGEMENT_H
#define ASURA_TEXTUREMANAGEMENT_H

// The texture manager.

class Asura_Mutex;
template <class T> class Asura_TemplateHashTree;
class Asura_Handle_List;
class Asura_String;
class Asura_TextureTreeData;

//-----------------------------------------------------------------------------
// Purpose: Loads and tracks the game's textures (up to 350). Adds them by name and reset group, converts loaded
//          indices, loads the pending ones. Platform_ members are the Wii side.
//-----------------------------------------------------------------------------
class Asura_Texture_Management {
public:
    static void Initialise();
    static void DestroyTexture(int iTexID);
    static void Reset();
    static void Shutdown();
    static void NewConversionList(int length);
    static int ConvertIndex(int iIndex);
    static int GetLastAddedTexID();
    static int AddTexture(const char *szName, int originalIndex);
    static int AddTextureWithResetGroup(const char *szName, unsigned int uGroup, bool *pbWasNew);
    static int GetTextureFlags(int iIndex);
    static void AddTextureFlags(int iIndex, int iFlags);
    static bool IsTextureLoaded(int iIndex);
    static void LoadTextureFromResourceFile(int fileHandle, int fileSize, const char *szFileName, int iTextureFlagsToAdd,
                                            unsigned int uChunkFlags);
    static void LoadTextures();
    static unsigned int GetTextureResetGroup() { return s_uCurResetGroup; }
    static inline void SetTextureResetGroup(unsigned int uGroup);
    static inline int GetTextureIndex(const char *szName);
private:
    static void LoadTexturesCallback(unsigned int uHash, Asura_TextureTreeData *pxData);
public:
    static bool LoadAsuraFileUsingResetGroup(const char *szFilename, unsigned int uGroup);
    static int GetIndexFromHashID(unsigned int uBaseHash);
private:
    static bool GetTextureTreeDataCallback(unsigned int uHash, Asura_TextureTreeData *pxData, void *pIndex);
    static Asura_TextureTreeData *GetTextureTreeDataFromID(int iTexID);
    static void PlatformProject_Initialise();
    static void Platform_LoadTexture(const Asura_String &xName, int index);
    static void Platform_LoadTextureFromResource(int fileHandle, int fileSize, int index, unsigned int uFlags);
    static void Platform_DestroyTexture(int iTexID);
    static void Platform_Reset();
    static void Platform_Initialise();
    static void Platform_Shutdown();

    static Asura_Mutex s_xMutex;
    static Asura_TemplateHashTree<Asura_TextureTreeData> *s_pxTextureTree;
    static Asura_Handle_List *s_pxTextureHandleList;
    static int NumberOfTextures;
public:
    static int Loaded[350];
    static int TextureFlags[350];
private:
    static bool s_bTexturesAddedSinceLastLoad;
    static int s_iLastAddedTextureID;
    static int *ConversionList;
    static int ConversionListSize;
public:
    static unsigned int s_uCurResetGroup;
};

// Texture's flags; an unset index (-1) has none.
inline int Asura_Texture_Management::GetTextureFlags(int iIndex)
{
    return iIndex == -1 ? 0 : TextureFlags[iIndex];
}

// Adds flags to a texture's flags when the index is in the table.
inline void Asura_Texture_Management::AddTextureFlags(int iIndex, int iFlags)
{
    int iOldFlags = GetTextureFlags(iIndex);
    if (0 <= iIndex && iIndex < 350)
        TextureFlags[iIndex] = iOldFlags | iFlags;
}

// Loads the pending textures, then makes the group the current reset group.
inline void Asura_Texture_Management::SetTextureResetGroup(unsigned int uGroup)
{
    if (uGroup != s_uCurResetGroup) {
        LoadTextures();
        s_uCurResetGroup = uGroup;
    }
}

// True if a texture is loaded (reset group set); never for an unset index (-1).
inline bool Asura_Texture_Management::IsTextureLoaded(int iIndex)
{
    return iIndex == -1 ? false : Loaded[iIndex] > 0;
}

#endif
