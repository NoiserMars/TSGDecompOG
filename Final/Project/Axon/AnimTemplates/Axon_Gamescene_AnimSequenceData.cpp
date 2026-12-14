// Scripted anim sequence data: start position, orientation, template sequence, start time.
#include "Asura_MemoryManagement_System.h"
#include "Axon_Gamescene_AnimSequenceData.h"
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Axon_Gamescene_AnimSequenceData::Axon_Gamescene_AnimSequenceData()
{
    m_xStartPosition = Asura_Maths::ZeroVector3;
    m_fStartOrientationY = 0.0f;
    m_uAnimTemplateSequenceID = 0xffffffff;
    m_fStartTimer = -1.0e30f;
}
