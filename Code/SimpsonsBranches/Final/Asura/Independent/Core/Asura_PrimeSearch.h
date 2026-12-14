#ifndef ASURA_PRIMESEARCH_H
#define ASURA_PRIMESEARCH_H

// Prime-step permutation. GetNext visits every index below the maximum once in random order, then returns -1.
// Step is a prime from a fixed table of 59.
class Asura_PrimeSearch {
public:
    Asura_PrimeSearch(int iMaxElements);
    void Regenerate();
    int GetNext();

private:
    int m_iSkip;                                // 0x0
    int m_iCurrentPosition;                     // 0x4
    int m_iMaxElements;                         // 0x8
public:
    const int *m_piCurrentPrime;                // 0xC
    int m_iSearches;                            // 0x10

private:
    static const int s_aiPrimeArray[59];
};
typedef char AsuraPrimeSearchSize[sizeof(Asura_PrimeSearch) == 20 ? 1 : -1];

#endif
