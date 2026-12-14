// Prime-step permutation of the indices below a maximum. Random skip and start, stepped modulo the first table prime
// not below the maximum, so each index comes up once before GetNext returns -1.
#include "Asura_MemoryManagement_System.h"
#include "Asura_PrimeSearch.h"
#include "Asura_Random.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

const int Asura_PrimeSearch::s_aiPrimeArray[59] = {
    2, 3, 5, 7, 11, 13, 17, 19, 23, 29, 31, 37, 41, 43, 47, 53, 59, 61, 67, 71, 73, 79, 83, 89, 97, 101, 103, 107, 109,
    113, 127, 131, 137, 149, 151, 157, 163, 167, 173, 179, 181, 191, 193, 197, 199, 211, 223, 227, 229, 233, 241, 251,
    509, 1009, 2099, 5003, 7411, 9901, 13001
};

// Ctor keeps the random generator's intermediate stores that Regenerate drops.
#pragma recon_keep_overwritten_stores on
Asura_PrimeSearch::Asura_PrimeSearch(int iMaxElements)
{
    m_iMaxElements = iMaxElements;
    Regenerate();
}
#pragma recon_keep_overwritten_stores reset

// Current table prime.
static inline int GetPrime(const int *const &rpiPrime) { return *rpiPrime; }

// New random skip (a*n*n + b*n + c, kept below 2^30 and off a multiple of the prime) and start position.
void Asura_PrimeSearch::Regenerate()
{
    int iA = Asura_Random::GetInt(1, 13);
    int iB = Asura_Random::GetInt(1, 7);
    int iC = Asura_Random::GetInt(1, 5);
    m_iSkip = (iA * m_iMaxElements * m_iMaxElements + iB * m_iMaxElements + iC) & 0x3fffffff;
    m_iCurrentPosition = Asura_Random::GetInt(0, m_iMaxElements - 1);
    m_iSearches = 0;
    m_piCurrentPrime = s_aiPrimeArray;
    while (*m_piCurrentPrime < m_iMaxElements)
        m_piCurrentPrime++;
    if (m_iSkip % *m_piCurrentPrime == 0)
        m_iSkip++;
}

// Next index of the permutation; -1 once every index has been returned.
int Asura_PrimeSearch::GetNext()
{
    if (m_iSearches == *m_piCurrentPrime)
        return -1;
    int iNextMember = m_iCurrentPosition;
    do {
        iNextMember += m_iSkip;
        iNextMember %= GetPrime(m_piCurrentPrime);
        m_iSearches++;
        if (iNextMember < m_iMaxElements) {
            m_iCurrentPosition = iNextMember;
            return iNextMember;
        }
    } while (m_iSearches != *m_piCurrentPrime);
    return -1;
}
