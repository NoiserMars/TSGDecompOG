// Localised text store: pages of strings in a hash tree by page hash. Each page has its strings in one buffer, an
// array of pointers into it, and a hash tree mapping string hash -> index in the array.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_HashedLocalisedText.h"
#include "Asura_HashTree.h"
#include "Asura_TemplateHashTree.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_TemplateHashTree<Asura_HashedLocalisedText_Page *> Asura_HashedLocalisedText::s_xPageTree;

// Empty page: every pointer cleared, empty hash tree, text buffer.
inline Asura_HashedLocalisedText_Page::Asura_HashedLocalisedText_Page(int iNumEntries, unsigned int uNumBytes)
{
    m_iArraySize = iNumEntries;
    m_pwszStrings = new wchar_t *[iNumEntries];
    m_pxHashTree = new Asura_HashTree;
    for (int i = 0; i < m_iArraySize; i++)
        m_pwszStrings[i] = 0;
    m_pcStringBuffer = new char[uNumBytes];
}

inline Asura_HashedLocalisedText_Page::~Asura_HashedLocalisedText_Page()
{
    delete[] m_pcStringBuffer;
    delete[] m_pwszStrings;
    delete m_pxHashTree;
}

// The string with this hash, or 0.
inline wchar_t *Asura_HashedLocalisedText_Page::GetString(unsigned int uHash)
{
    if (!m_pxHashTree || !m_pwszStrings)
        return 0;
    int iIndex = -1;
    if (m_pxHashTree->FindNodeIndexByHash(uHash, false, iIndex))
        return m_pwszStrings[iIndex];
    return 0;
}

inline bool Asura_HashedLocalisedText_Page::IsValidString(unsigned int uHash)
{
    if (!m_pxHashTree || !m_pwszStrings)
        return false;
    int iIndex = -1;
    return m_pxHashTree->FindNodeIndexByHash(uHash, false, iIndex);
}

void Asura_HashedLocalisedText::Initialise()
{
}

// Deletes every page.
void Asura_HashedLocalisedText::Shutdown()
{
    s_xPageTree.Traverse(DeletePage);
    s_xPageTree.Reset();
}

// Makes a page with room for the strings and their text (replaces any page with this ID).
Asura_HashedLocalisedText_Page *Asura_HashedLocalisedText::AllocateStorage(unsigned int uPageID, int iNumEntries,
                                                                           unsigned int uNumBytes)
{
    if (!iNumEntries)
        return 0;
    Asura_HashedLocalisedText_Page **ppxPage = s_xPageTree.GetDataByHash(uPageID, true);
    if (ppxPage) {
        delete *ppxPage;
        *ppxPage = 0;
    } else {
        ppxPage = s_xPageTree.AddNode(uPageID);
    }
    if (!ppxPage)
        return 0;
    Asura_HashedLocalisedText_Page *pxPage = new Asura_HashedLocalisedText_Page(iNumEntries, uNumBytes);
    *ppxPage = pxPage;
    return pxPage;
}

// The string with this hash in the page with this ID, or 0.
wchar_t *Asura_HashedLocalisedText::GetString(unsigned int uPageID, unsigned int uStringID)
{
    Asura_HashedLocalisedText_Page **ppxPage = s_xPageTree.GetDataByHash(uPageID, true);
    if (ppxPage && *ppxPage)
        return (*ppxPage)->GetString(uStringID);
    return 0;
}

// True if the page with this hash holds a string with this hash.
bool Asura_HashedLocalisedText::IsValidString(unsigned int uPageHash, unsigned int uStringHash)
{
    Asura_HashedLocalisedText_Page **ppxPage = s_xPageTree.GetDataByHash(uPageHash, true);
    if (ppxPage && *ppxPage)
        return (*ppxPage)->IsValidString(uStringHash);
    return false;
}

// Deletes the page with this hash and removes it from the tree.
void Asura_HashedLocalisedText::UnloadPage(unsigned int uPageHash)
{
    Asura_HashedLocalisedText_Page **ppxPage = s_xPageTree.GetDataByHash(uPageHash, true);
    if (ppxPage) {
        delete *ppxPage;
        s_xPageTree.DeleteNodeByHash(uPageHash);
    }
}

void Asura_HashedLocalisedText::DeletePage(unsigned int uHash, Asura_HashedLocalisedText_Page **ppxPage)
{
    delete *ppxPage;
}

// Stores a string under its hash; the hash tree gives (or adds) its index in the string array.
void Asura_HashedLocalisedText_Page::AddString(unsigned int uHash, wchar_t *wszString)
{
    if (!m_pxHashTree || !m_pwszStrings)
        return;
    if (m_pxHashTree->GetNumberOfNodes() >= m_iArraySize)
        return;
    int iIndex;
    if (!m_pxHashTree->FindNodeIndexByHash(uHash, true, iIndex))
        m_pwszStrings[iIndex] = wszString;
}
