#ifndef ASURA_HASHEDLOCALISEDTEXT_H
#define ASURA_HASHEDLOCALISEDTEXT_H
class Asura_HashTree;
template <class T> class Asura_TemplateHashTree;
// Page of localised text: its strings, the buffer holding them, a hash tree of the string hashes.
class Asura_HashedLocalisedText_Page {
public:
    Asura_HashedLocalisedText_Page(int iNumEntries, unsigned int uNumBytes);
    ~Asura_HashedLocalisedText_Page();
    void AddString(unsigned int uHash, wchar_t *wszString);
    wchar_t *GetString(unsigned int uHash);
    bool IsValidString(unsigned int uHash);

private:
    int m_iArraySize;
    wchar_t **m_pwszStrings;
public:
    char *m_pcStringBuffer;
private:
    Asura_HashTree *m_pxHashTree;
};
//-----------------------------------------------------------------------------
// Purpose: Localised text store (static); string pages found by page and string hash.
//-----------------------------------------------------------------------------
class Asura_HashedLocalisedText {
public:
    static Asura_TemplateHashTree<Asura_HashedLocalisedText_Page *> s_xPageTree;
    static void Initialise();
    static void Shutdown();
    static Asura_HashedLocalisedText_Page *AllocateStorage(unsigned int uPageID, int iNumEntries, unsigned int uNumBytes);
    static wchar_t *GetString(unsigned int uPageID, unsigned int uStringID);
private:
    static void DeletePage(unsigned int uHash, Asura_HashedLocalisedText_Page **ppxPage);
public:
    static void UnloadPage(unsigned int uPageHash);
    static bool IsValidString(unsigned int uPageHash, unsigned int uStringHash);
};
#endif
