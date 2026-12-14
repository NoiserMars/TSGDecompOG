#ifndef ASURA_HEAPARRAY_H
#define ASURA_HEAPARRAY_H

// Heap-allocated array of T plus its element count.
template <class T> class Asura_HeapArray {
public:
    unsigned int m_uArraySize;   // 0x0
    Asura_HeapArray() { m_ptArray = 0; m_uArraySize = 0; }
    ~Asura_HeapArray() { delete[] m_ptArray; m_ptArray = 0; m_uArraySize = 0; }
    T &operator[](unsigned int u) { return m_ptArray[u]; }
    const T &operator[](unsigned int u) const { return m_ptArray[u]; }
    // Allocates the elements; a size of zero allocates nothing.
    void SetSize(const unsigned int &uSize)
    {
        unsigned int uNewSize = uSize;
        if (uNewSize) {
            m_uArraySize = uNewSize;
            m_ptArray = new T[uNewSize];
        }
    }
    void Clear() { delete[] m_ptArray; m_ptArray = 0; m_uArraySize = 0; }
    // Lowers the count; an array shrunk to nothing is cleared.
    void Shrink(const unsigned int uNewSize)
    {
        if (m_uArraySize > uNewSize) {
            m_uArraySize = uNewSize;
            if (uNewSize == 0) Clear();
        }
    }
    T *m_ptArray;                // 0x4
};
typedef char AsuraHeapArraySize[sizeof(Asura_HeapArray<int>) == 8 ? 1 : -1];

#endif
