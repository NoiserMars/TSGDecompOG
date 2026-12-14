// Start position chunk: orientation, position, start-position index (version 2), team number (version 3). If the index
// is past the current environment's table, the table is made one larger than the index and every entry reset
// (identity orientation, position just below the origin, team 0) before the entry is filled.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_StartPosition.h"
#include "Asura_FileAccess.h"
#include "Asura_Environment_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_StartPosition::Process(int fileHandle) const
{
    int index = 0;
    Asura_Environment *pxEnvironment = Asura_Environment_System::s_pxCurrentEnvironment;
    if (Version >= 2)
        Asura_FileAccess::ReadData(fileHandle, &index, 4, false);
    if (index >= pxEnvironment->NumberOfStartPositions) {
        pxEnvironment->NumberOfStartPositions = index + 1;
        delete[] pxEnvironment->StartPositions;
        pxEnvironment->StartPositions = new Asura_Environment_StartPosition[pxEnvironment->NumberOfStartPositions];
        for (int i = 0; i < pxEnvironment->NumberOfStartPositions; i++) {
            pxEnvironment->StartPositions[i].Orientation.Identity();
            pxEnvironment->StartPositions[i].Position.Zero();
            pxEnvironment->StartPositions[i].Position.y -= 0.2f;
            pxEnvironment->StartPositions[i].TeamNumber = 0;
        }
    }
    pxEnvironment->StartPositions[index].Orientation = Orientation;
    pxEnvironment->StartPositions[index].Position = Position;
    if (Version >= 3) {
        int iTemp;
        Asura_FileAccess::ReadData(fileHandle, &iTemp, 4, false);
        pxEnvironment->StartPositions[index].TeamNumber = iTemp;
    }
    return true;
}
