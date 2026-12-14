#ifndef ASURA_NAMELIST_H
#define ASURA_NAMELIST_H

#include "Asura_StringView.h"

class Asura_Chunk_Stream;

// Growable name list, starts with room for eight. A cutscene has four.
class Asura_NameList {
public:
    Asura_NameList() : NumEntries(0), NumEntriesAllocated(8) { List = new Asura_String[8]; }
    ~Asura_NameList() { delete[] List; }
    // Out-of-range index -> first entry.
    const Asura_String &GetName(int iIndex) const
    {
        if (iIndex >= 0 && iIndex < NumEntriesAllocated)
            return List[iIndex];
        return List[0];
    }
    Asura_String &GetName(int iIndex)
    {
        if (iIndex >= 0 && iIndex < NumEntriesAllocated)
            return List[iIndex];
        return List[0];
    }
    // Frees one entry's name; the entry stays in the list, empty.
    void RemoveName(int index)
    {
        if (index >= 0 && index < NumEntriesAllocated) {
            Asura_String &xName = List[index];
            if (xName.MemoryAllocatedInBytes) {
                xName.Clear();
                NumEntries--;
            }
        }
    }

    // Chunk storage: size, buffer and stream forms, load from a file (each entry = its index + its name).
    // TidyFilenames tidies every entry of a list of file names.
    // Adds a name in the first free entry, doubling the list when full; -1 for an empty name.
    int AddName(const Asura_String &xName);
    int GetChunkSize();
    void SaveToChunk(char *&pcChunkBuffer);
    void WriteToChunkStream(Asura_Chunk_Stream &xStream) const;
    void LoadFromChunk(int iFileHandle);
    void TidyFilenames();
    Asura_String *List;
    int NumEntries;
    int NumEntriesAllocated;
};
typedef char AsuraNameListSize[sizeof(Asura_NameList) == 12 ? 1 : -1];

#endif
