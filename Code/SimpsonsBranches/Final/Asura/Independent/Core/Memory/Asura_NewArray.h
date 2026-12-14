#ifndef ASURA_NEWARRAY_H
#define ASURA_NEWARRAY_H

// Allocates an array of iCount elements; stores 0 for an empty one.
template <class T> inline void AsuraNewArray(T *&rpxArray, int iCount)
{
    if (iCount == 0) rpxArray = 0;
    else rpxArray = new T[iCount];
}

#endif
