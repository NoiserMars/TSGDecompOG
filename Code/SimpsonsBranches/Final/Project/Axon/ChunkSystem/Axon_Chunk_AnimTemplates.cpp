// Anim template chunk. Resets the template system, then loads every static, looping, rigid and fidget template in
// the level.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Chunk_AnimTemplates.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Axon_Chunk_AnimTemplates::Process(int file) const
{
    Asura_Chunk_File_Stream xStream(file);
    return Process(xStream);
}
bool Axon_Chunk_AnimTemplates::Process(Asura_Chunk_Stream &xStream) const
{
    if (Version == 0) {
        Axon_Gamescene_AnimTemplate_System::Reset();
        unsigned int uNumberOfTemplates;
        xStream >> uNumberOfTemplates;
        // NOTE: the count is read again from memory for the allocation after this test, as in the original.
        if (static_cast<volatile unsigned int &>(uNumberOfTemplates) == 0) return true;
        Axon_Gamescene_AnimTemplate_System::AllocateAnimTemplatePointers(uNumberOfTemplates);
        for (unsigned int uTemplate=0; uTemplate<uNumberOfTemplates; ++uTemplate) {
            int uType;
            xStream >> uType;
            switch (uType) {
            case 0: {
                Axon_Gamescene_AnimTemplate *pxTemplate=new Axon_Gamescene_StaticAnimTemplate;
                if (!pxTemplate) return false;
                pxTemplate->ReadFromChunkStream(xStream);
                Axon_Gamescene_AnimTemplate_System::SetAnimTemplatePointer(uTemplate, pxTemplate);
                break;
            }
            case 1: {
                Axon_Gamescene_AnimTemplate *pxTemplate=new Axon_Gamescene_LoopingAnimTemplate;
                if (!pxTemplate) return false;
                pxTemplate->ReadFromChunkStream(xStream);
                Axon_Gamescene_AnimTemplate_System::SetAnimTemplatePointer(uTemplate, pxTemplate);
                break;
            }
            case 2: {
                Axon_Gamescene_AnimTemplate *pxTemplate=new Axon_Gamescene_RigidAnimTemplate;
                if (!pxTemplate) return false;
                pxTemplate->ReadFromChunkStream(xStream);
                Axon_Gamescene_AnimTemplate_System::SetAnimTemplatePointer(uTemplate, pxTemplate);
                break;
            }
            case 3: {
                Axon_Gamescene_AnimTemplate *pxTemplate=new Axon_Gamescene_FidgetAnimTemplate;
                if (!pxTemplate) return false;
                pxTemplate->ReadFromChunkStream(xStream);
                Axon_Gamescene_AnimTemplate_System::SetAnimTemplatePointer(uTemplate, pxTemplate);
                break;
            }
            default: break;
            }
        }
        return true;
    }
    return false;
}
