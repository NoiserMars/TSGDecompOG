#ifndef ASURA_HANDLE_H
#define ASURA_HANDLE_H

#include "Asura_Platform_MemoryManagement.h"

// Pool of integer handles 0..Size-1. Given out from Position onwards, handed back with ReleaseHandle; Reset frees
// them all.
class Asura_Tracking_Handle_List_Iterator;

class Asura_Handle_List {
public:
    virtual ~Asura_Handle_List();
    virtual void ReleaseHandle(int handle);
    int *List; int Size,Position;
    Asura_Handle_List(int size) {
        List=new int[size]; Position=0; Size=size;
        for (int i=0;i<size;++i) List[i]=i;
    }
    void Reset() {
        Position=0;
        for (int i=0;i<Size;++i) List[i]=i;
    }
    bool GetNewHandle(int &handle) {
        if (Position<Size) { handle=List[Position++]; return true; }
        handle=-1; return false;
    }
    // The number of handles in use (Position); defined inline in Asura_Sound_Event_System.cpp.
    int GetNumberOfActiveHandles() const;
};
// Handle list that can also say whether a handle is in use and visit every active handle.
class Asura_Tracking_Handle_List : public Asura_Handle_List {
public:
    Asura_Tracking_Handle_List(int size):Asura_Handle_List(size) {}
    virtual ~Asura_Tracking_Handle_List();
    virtual void ReleaseHandle(int handle);
    bool IsActiveHandle(int handle) {
        for (int i=0;i<Position;++i) if (List[i]==handle) return true;
        return false;
    }
    // Calls the function for every active handle, from the last down; defined inline in Asura_Sound_Event_System.cpp.
    void Traverse(void (*function)(int));
    inline Asura_Tracking_Handle_List_Iterator GetIterator();
};

// Walks a tracking handle list's used handles from the last one to the first.
class Asura_Tracking_Handle_List_Iterator {
public:
    Asura_Tracking_Handle_List_Iterator() : m_pxObjectToIterate(0), m_iIterationIndex(0) {}
    Asura_Tracking_Handle_List_Iterator(Asura_Tracking_Handle_List *pxList)
        : m_pxObjectToIterate(pxList), m_iIterationIndex(0)
    {
    }
    void Begin() { m_iIterationIndex = m_pxObjectToIterate->Position - 1; }
    bool End() const { return m_iIterationIndex < 0; }
    void Next() { m_iIterationIndex--; }
    int GetCurrentHandle() const { return m_pxObjectToIterate->List[m_iIterationIndex]; }

private:
    Asura_Tracking_Handle_List *m_pxObjectToIterate;   // 0x0
    int m_iIterationIndex;                             // 0x4
};

inline Asura_Tracking_Handle_List_Iterator Asura_Tracking_Handle_List::GetIterator()
{
    return Asura_Tracking_Handle_List_Iterator(this);
}

#endif
