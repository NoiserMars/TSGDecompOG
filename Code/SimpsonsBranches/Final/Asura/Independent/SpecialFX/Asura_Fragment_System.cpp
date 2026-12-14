// Fragments. Types live in a table indexed by the hash tree's node numbers; freeing a type's fragments is accounted
// to the fragment resource (the type's dtor).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Fragment_System.h"
#include "Asura_HashTree.h"
#include "Asura_ResourceAllocator.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_HashTree *Asura_Fragment_System::s_pxFragmentTree;
int Asura_Fragment_System::s_iNumberOfFragmentTypes;
Asura_FragmentType *Asura_Fragment_System::s_apxFragmentTypes[100];

void Asura_Fragment_System::Initialise()
{
    s_iNumberOfFragmentTypes = 0;
    s_pxFragmentTree = new Asura_HashTree;
}

void Asura_Fragment_System::Shutdown()
{
    for (int i = 0; i < s_iNumberOfFragmentTypes; i++)
    {
        delete s_apxFragmentTypes[i];
    }
    delete s_pxFragmentTree;
    s_iNumberOfFragmentTypes = 0;
    s_pxFragmentTree = 0;
}

void Asura_Fragment_System::Reset()
{
    for (int i = 0; i < s_iNumberOfFragmentTypes; i++)
    {
        delete s_apxFragmentTypes[i];
        s_apxFragmentTypes[i] = 0;
    }
    s_iNumberOfFragmentTypes = 0;
    s_pxFragmentTree->Reset();
}

bool Asura_Fragment_System::NewFragmentType(unsigned int uHash, Asura_FragmentType *&pxFragmentType)
{
    int iIndex;
    if (!s_pxFragmentTree->FindNodeIndexByHash(uHash, true, iIndex))
    {
        s_iNumberOfFragmentTypes++;
        pxFragmentType = s_apxFragmentTypes[iIndex] = new Asura_FragmentType(uHash);
        return true;
    }
    pxFragmentType = s_apxFragmentTypes[iIndex];
    return false;
}

Asura_FragmentType *Asura_Fragment_System::GetFragmentType(unsigned int uHash)
{
    int iIndex = -1;
    if (s_pxFragmentTree->FindNodeIndexByHash(uHash, false, iIndex))
    {
        return s_apxFragmentTypes[iIndex];
    }
    return 0;
}

Asura_Fragment::Asura_Fragment()
{
    m_uShapeHash = 0;
    m_uFlags = 0;
    m_iQuantity = 1;
}
