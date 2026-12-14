#ifndef ASURA_LINKLIST_H
#define ASURA_LINKLIST_H

// Linked-list element; its ctor links it between its neighbours.
template <class T> class Asura_ListElt {
public:
    Asura_ListElt(const T &xData, Asura_ListElt *pxNext, Asura_ListElt *pxPrev)
    {
        m_xData = xData;
        m_pxNext = pxNext;
        m_pxPrev = pxPrev;
        if (m_pxNext)
            m_pxNext->m_pxPrev = this;
        if (m_pxPrev)
            m_pxPrev->m_pxNext = this;
    }

    Asura_ListElt *m_pxNext;
    Asura_ListElt *m_pxPrev;
    T m_xData;
};

// Doubly linked list. Iterates from the back along m_pxNext; the front is the oldest element.
template <class T> class Asura_LinkList {
public:
    Asura_LinkList() : m_pxFront(0), m_pxBack(0) {}
    ~Asura_LinkList() { Clear(); }

    void Clear()
    {
        Asura_ListElt<T> *pxElt = m_pxBack;
        while (pxElt) {
            Asura_ListElt<T> *pxNext = pxElt->m_pxNext;
            delete pxElt;
            pxElt = pxNext;
        }
        m_pxFront = 0;
        m_pxBack = 0;
    }
    void AddToBack(const T &xData)
    {
        m_pxFront = new Asura_ListElt<T>(xData, 0, m_pxFront);
        if (!m_pxBack)
            m_pxBack = m_pxFront;
    }
    Asura_ListElt<T> *Find(const T &xData) const
    {
        for (Asura_ListElt<T> *pxElt = m_pxBack; pxElt; pxElt = pxElt->m_pxNext)
            if (xData == pxElt->m_xData)
                return pxElt;
        return 0;
    }
    void Remove(Asura_ListElt<T> *pxElt)
    {
        if (pxElt) {
            if (pxElt->m_pxNext)
                pxElt->m_pxNext->m_pxPrev = pxElt->m_pxPrev;
            else
                m_pxFront = pxElt->m_pxPrev;
            if (pxElt->m_pxPrev)
                pxElt->m_pxPrev->m_pxNext = pxElt->m_pxNext;
            else
                m_pxBack = pxElt->m_pxNext;
            delete pxElt;
        }
    }
    // Adds at the back: new element links to the old back and becomes the back.
    Asura_ListElt<T> *Push_Back(const T &xData)
    {
        m_pxBack = new Asura_ListElt<T>(xData, m_pxBack, 0);
        if (!m_pxFront)
            m_pxFront = m_pxBack;
        return m_pxBack;
    }
    Asura_ListElt<T> *Front() const { return m_pxFront; }
    unsigned int GetSize() const
    {
        unsigned int uSize = 0;
        for (Asura_ListElt<T> *pxElt = m_pxBack; pxElt; pxElt = pxElt->m_pxNext)
            uSize++;
        return uSize;
    }

    Asura_ListElt<T> *m_pxFront;                // 0x0
    Asura_ListElt<T> *m_pxBack;                 // 0x4
};

#endif
