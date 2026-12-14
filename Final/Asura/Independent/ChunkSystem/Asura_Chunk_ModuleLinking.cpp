// Module linking chunk. Version 1 gives each module's list of visible modules. If the level's module count differs
// from the chunk's, indices are converted (via a conversion array loaded beforehand); modules or entries that don't
// convert are skipped. The module index conversion itself is here too.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_ModuleLinking.h"
#include "Asura_FileAccess.h"
#include "Asura_ChunkLoading_System.h"
#include "Asura_ResourceAllocator.h"
#include "Asura_Module_System.h"
#include "Asura_ModuleReverb_System.h"   // Asura_ModuleIndex_Conversion

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_ModuleLinking::Process(int fileHandle) const
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    {
        Asura_Module_Handler &xHandler = Asura_Module_System::s_xHandler;
        xHandler.PreLoad();
        if (Version == 1) {
            Asura_ModuleIndex_Conversion::CheckNumberOfModules(NumberOfModules, xHandler.NumberOfModules);
            for (int i = 0; i < NumberOfModules; i++) {
                int numberOfVisibleModules;
                Asura_FileAccess::ReadData(fileHandle, &numberOfVisibleModules, 4, false);
                if (numberOfVisibleModules) {
                    int iModule = Asura_ModuleIndex_Conversion::ConvertIndex(i);
                    if (iModule < 0) {
                        Asura_FileAccess::SkipData(fileHandle, numberOfVisibleModules * 4);
                    } else {
                        Asura_Module &xModule = xHandler.ModuleStorage[iModule];
                        xModule.NumberOfVisibleModules = 0;
                        xModule.VisibleModulesArraySize = numberOfVisibleModules;
                        if (!xModule.VisibleModulesArraySize)
                            xModule.VisibleModules = 0;
                        else
                            xModule.VisibleModules = new int[xModule.VisibleModulesArraySize];
                        for (int m = 0; m < numberOfVisibleModules; m++) {
                            int index;
                            Asura_FileAccess::ReadData(fileHandle, &index, 4, false);
                            index = Asura_ModuleIndex_Conversion::ConvertIndex(index);
                            if (index >= 0)
                                xModule.VisibleModules[xModule.NumberOfVisibleModules++] = index;
                        }
                    }
                    Asura_ChunkLoading_System::YieldBackgroundProcessing();
                }
            }
        }
        xHandler.ModuleLinkingLoaded = true;
        Asura_ModuleIndex_Conversion::ClearArray();
    }
    Asura_ResourceAllocator::PopResource();
    return true;
}

int Asura_ModuleIndex_Conversion::NumberOfModules;
int *Asura_ModuleIndex_Conversion::ConversionArray;
bool Asura_ModuleIndex_Conversion::ConversionValid;

// Frees the conversion array.
void Asura_ModuleIndex_Conversion::ClearArray()
{
    Asura_ResourceAllocator::PushResource(ASURA_RESOURCE_MODULE);
    NumberOfModules = 0;
    if (ConversionArray)
        delete[] ConversionArray;
    ConversionArray = 0;
    ConversionValid = false;
    Asura_ResourceAllocator::PopResource();
}

void Asura_ModuleIndex_Conversion::CheckNumberOfModules(int iNumberInChunk, int iNumberOfModules)
{
    if (NumberOfModules)
        ConversionValid = NumberOfModules == iNumberInChunk;
    else
        ConversionValid = iNumberInChunk == iNumberOfModules;
}

// Module index through the conversion array. -1 if the conversion isn't valid; index unchanged if it has high bits set
// or there's no array.
int Asura_ModuleIndex_Conversion::ConvertIndex(int iIndex)
{
    if (!ConversionValid)
        return -1;
    if (iIndex & 0xffff0000)
        return iIndex;
    if (!NumberOfModules)
        return iIndex;
    return ConversionArray[iIndex];
}
