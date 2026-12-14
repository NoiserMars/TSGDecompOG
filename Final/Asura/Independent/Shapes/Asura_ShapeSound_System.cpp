// Shape-sound system: hash tree of each shape's sound sets, keyed by shape hash. PlayDestroyedSound plays a shape's
// destroyed sound as a one-shot positional sound at a random pitch.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Shape_System.h"
#include "Asura_Sound_System.h"
#include "Asura_Random.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ShapeSound_Handler Asura_ShapeSound_System::s_xHandler;

// Frees every shape-sound node; Shutdown and Reset inline it.
void Asura_ShapeSound_Handler::Reset()
{
    m_xShapeSoundTree.Reset();
}

void Asura_ShapeSound_Handler::AddShapeSounds(const Asura_ShapeSounds &xShapeSounds)
{
    m_xShapeSoundTree.AddNode(xShapeSounds.m_uShapeHash, xShapeSounds);
}

void Asura_ShapeSound_Handler::PlayDestroyedSound(unsigned int uShapeHash, const Asura_Vector_3 &xPosition)
{
    Asura_Sound_ID eSound = GetDestroyedSound(uShapeHash);
    if (eSound != ASURA_SID_NO_SOUND)
    {
        PlaySound(eSound, xPosition);
    }
}

inline Asura_Sound_ID Asura_ShapeSound_Handler::GetDestroyedSound(unsigned int uShapeHash)
{
    const Asura_ShapeSounds *pxShapeSounds = GetShapeSounds(uShapeHash);
    if (pxShapeSounds) return (Asura_Sound_ID)pxShapeSounds->m_iDestroyedSound;
    return ASURA_SID_NO_SOUND;
}

// One-shot positional sound at a random pitch between 0.9 and 1.1.
inline void Asura_ShapeSound_Handler::PlaySound(Asura_Sound_ID eSound, const Asura_Vector_3 &xPosition)
{
    int iSoundHandle = Asura_Sound_System::Create3dSound(eSound, &xPosition, -1.0f, -1.0f);
    if (iSoundHandle != -1)
    {
        Asura_Sound_System::SetSoundPitch(iSoundHandle, Asura_Random::GetFloat(0.9f, 1.1f));
        Asura_Sound_System::PlaySound(iSoundHandle, false);
        Asura_Sound_System::FinishedWithSoundHandle(iSoundHandle);
    }
}

inline const Asura_ShapeSounds *Asura_ShapeSound_Handler::GetShapeSounds(unsigned int uShapeHash)
{
    return m_xShapeSoundTree.GetDataByHash(uShapeHash, true);
}

void Asura_ShapeSound_System::Initialise()
{
}

void Asura_ShapeSound_System::Shutdown()
{
    s_xHandler.Reset();
}

void Asura_ShapeSound_System::Reset()
{
    s_xHandler.Reset();
}
