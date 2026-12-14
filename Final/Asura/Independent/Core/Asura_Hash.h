#ifndef ASURA_HASH_H
#define ASURA_HASH_H

// Engine hash IDs: of a name, of a name minus its extension, of a block of bytes.
unsigned int Asura_GetHashID(const char *pcName);
unsigned int Asura_GetHashID_IgnoreExtension(const char *pcName);
unsigned int Asura_GetHashID_Binary(const void *pData, unsigned int uSize);

#endif
