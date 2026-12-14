#ifndef SIMP_HUD_HASHPAIR_H
#define SIMP_HUD_HASHPAIR_H

// Pair of hashes. Entries of the Wii HUD ID tables.
class HashPair {
public:
    HashPair(unsigned int uHash1, unsigned int uHash2) : m_uHash1(uHash1), m_uHash2(uHash2) {}
    unsigned int m_uHash1;      // 0x00
    unsigned int m_uHash2;      // 0x04
};
typedef char HUDIDsHashPairSize[sizeof(HashPair) == 8 ? 1 : -1];

#endif
