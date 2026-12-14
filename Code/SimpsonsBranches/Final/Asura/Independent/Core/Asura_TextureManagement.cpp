// Texture manager. Textures are added by name into a hash tree (keyed by name hash, extension ignored) and get an index
// from a handle list. Pending textures load when the reset group changes or on request; destroyed by index, by reset
// group or all at once.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_TextureManagement.h"
#include "Asura_WiiThreadTypes.h"
#include "Asura_TemplateHashTree.h"
#include "Asura_Handle.h"
#include "Asura_String.h"
#include "Asura_Hash.h"
#include "Asura_ChunkLoading_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Texture tree entry: index, hash, file name.
class Asura_TextureTreeData {
public:
    int m_iTextureID;                       // 0x00
    unsigned int m_uInternalHash;           // 0x04
    Asura_String m_xFilename;               // 0x08
    ~Asura_TextureTreeData() {}
};

Asura_Mutex Asura_Texture_Management::s_xMutex;
Asura_TemplateHashTree<Asura_TextureTreeData> *Asura_Texture_Management::s_pxTextureTree;
Asura_Handle_List *Asura_Texture_Management::s_pxTextureHandleList;
int Asura_Texture_Management::NumberOfTextures;
int Asura_Texture_Management::Loaded[350];
int Asura_Texture_Management::TextureFlags[350];
bool Asura_Texture_Management::s_bTexturesAddedSinceLastLoad;
int Asura_Texture_Management::s_iLastAddedTextureID = -1;
int *Asura_Texture_Management::ConversionList;
int Asura_Texture_Management::ConversionListSize;
unsigned int Asura_Texture_Management::s_uCurResetGroup;

// Texture found by GetTextureTreeDataCallback.
static Asura_TextureTreeData *g_pxTextureTreeData;

// Index of the texture with this name (-1 if not added).
inline int Asura_Texture_Management::GetTextureIndex(const char *szName)
{
    return GetIndexFromHashID(Asura_GetHashID_IgnoreExtension(szName));
}

void Asura_Texture_Management::Initialise()
{
    NumberOfTextures = 0;
    s_pxTextureTree = new Asura_TemplateHashTree<Asura_TextureTreeData>;
    s_pxTextureHandleList = new Asura_Handle_List(350);
    ConversionList = 0;
    ConversionListSize = 0;
    s_uCurResetGroup = 3;
    for (int i = 0; i < 350; i++) {
        Loaded[i] = -1;
        TextureFlags[i] = 0;
    }
    Platform_Initialise();
    PlatformProject_Initialise();
}

void Asura_Texture_Management::DestroyTexture(int iTexID)
{
    s_xMutex.Lock();
    if (s_pxTextureTree) {
        Asura_TextureTreeData *pxData = GetTextureTreeDataFromID(iTexID);
        if (pxData) {
            Platform_DestroyTexture(iTexID);
            Loaded[iTexID] = -1;
            s_pxTextureTree->DeleteNodeByHash(pxData->m_uInternalHash);
            s_pxTextureHandleList->ReleaseHandle(iTexID);
            if (s_iLastAddedTextureID == iTexID)
                s_iLastAddedTextureID = -1;
            NumberOfTextures--;
        }
    }
    s_xMutex.Unlock();
}

void Asura_Texture_Management::Reset()
{
    s_xMutex.Lock();
    for (int i = 0; i < 350; i++) {
        if (Loaded[i] >= 2 || Loaded[i] == 0)
            DestroyTexture(i);
    }
    if (ConversionList)
        delete[] ConversionList;
    ConversionList = 0;
    ConversionListSize = 0;
    Platform_Reset();
    s_xMutex.Unlock();
}

void Asura_Texture_Management::Shutdown()
{
    s_xMutex.Lock();
    for (int i = 0; i < 350; i++)
        DestroyTexture(i);
    s_xMutex.Unlock();
    NumberOfTextures = 0;
    if (s_pxTextureTree) {
        delete s_pxTextureTree;
        s_pxTextureTree = 0;
    }
    if (s_pxTextureHandleList) {
        delete s_pxTextureHandleList;
        s_pxTextureHandleList = 0;
    }
    if (ConversionList) {
        delete[] ConversionList;
        ConversionList = 0;
        ConversionListSize = 0;
    }
    Platform_Shutdown();
}

void Asura_Texture_Management::NewConversionList(int length)
{
    s_xMutex.Lock();
    if (ConversionList)
        delete[] ConversionList;
    ConversionList = new int[length];
    ConversionListSize = length;
    s_xMutex.Unlock();
}

int Asura_Texture_Management::ConvertIndex(int iIndex)
{
    if (iIndex < 0 || iIndex >= ConversionListSize)
        return 0;
    return ConversionList[iIndex];
}

int Asura_Texture_Management::GetLastAddedTexID()
{
    return s_iLastAddedTextureID;
}

int Asura_Texture_Management::AddTexture(const char *szName, int originalIndex)
{
    s_xMutex.Lock();
    int iNewIndex = AddTextureWithResetGroup(szName, s_uCurResetGroup, 0);
    ConversionList[originalIndex] = iNewIndex;
    s_xMutex.Unlock();
    return iNewIndex;
}

int Asura_Texture_Management::AddTextureWithResetGroup(const char *szName, unsigned int uGroup, bool *pbWasNew)
{
    if (!szName || !*szName)
        return -1;
    s_xMutex.Lock();
    unsigned int uOldGroup = GetTextureResetGroup();
    SetTextureResetGroup(uGroup);
    int iID = GetTextureIndex(szName);
    if (pbWasNew)
        *pbWasNew = iID == -1;
    if (iID == -1 && NumberOfTextures < 350) {
        unsigned int uHash = Asura_GetHashID_IgnoreExtension(szName);
        Asura_TextureTreeData *pxData = s_pxTextureTree->AddNode(uHash);
        if (pxData) {
            s_pxTextureHandleList->GetNewHandle(iID);
            pxData->m_iTextureID = iID;
            pxData->m_uInternalHash = uHash;
            pxData->m_xFilename = szName;
            NumberOfTextures++;
            Loaded[iID] = 0;
            TextureFlags[iID] = 0;
            s_bTexturesAddedSinceLastLoad = true;
            s_iLastAddedTextureID = iID;
        }
    }
    SetTextureResetGroup(uOldGroup);
    s_xMutex.Unlock();
    return iID;
}

// Tree data of the texture with this index (0 if none).
Asura_TextureTreeData *Asura_Texture_Management::GetTextureTreeDataFromID(int iTexID)
{
    s_xMutex.Lock();
    g_pxTextureTreeData = 0;
    s_pxTextureTree->Traverse(GetTextureTreeDataCallback, &iTexID);
    s_xMutex.Unlock();
    return g_pxTextureTreeData;
}

void Asura_Texture_Management::LoadTextures()
{
    s_xMutex.Lock();
    if (s_bTexturesAddedSinceLastLoad) {
        s_bTexturesAddedSinceLastLoad = false;
        if (s_pxTextureTree)
            s_pxTextureTree->Traverse(LoadTexturesCallback);
    }
    s_xMutex.Unlock();
}

void Asura_Texture_Management::LoadTexturesCallback(unsigned int uHash, Asura_TextureTreeData *pxData)
{
    Platform_LoadTexture(pxData->m_xFilename, pxData->m_iTextureID);
}

bool Asura_Texture_Management::LoadAsuraFileUsingResetGroup(const char *szFilename, unsigned int uGroup)
{
    unsigned int uOldGroup = GetTextureResetGroup();
    SetTextureResetGroup(uGroup);
    bool bOK = Asura_ChunkLoading_System::LoadAsuraFile(szFilename);
    SetTextureResetGroup(uOldGroup);
    return bOK;
}

int Asura_Texture_Management::GetIndexFromHashID(unsigned int uBaseHash)
{
    if (!uBaseHash)
        return -1;
    unsigned int uHash = uBaseHash;
    Asura_TextureTreeData *pxData = s_pxTextureTree->GetDataByHash(uHash, true);
    return pxData ? pxData->m_iTextureID : -1;
}

bool Asura_Texture_Management::GetTextureTreeDataCallback(unsigned int uHash, Asura_TextureTreeData *pxData,
                                                          void *pIndex)
{
    if (pxData->m_iTextureID == *(int *)pIndex) {
        g_pxTextureTreeData = pxData;
        return false;
    }
    return true;
}
