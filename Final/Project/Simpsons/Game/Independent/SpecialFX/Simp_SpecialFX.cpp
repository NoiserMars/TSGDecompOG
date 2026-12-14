// TSG special effects: outline line rendering (switched by Rendering.EnableLines) and the environment, hierarchy
// and skin render hooks. The platform half (Simp_Platform_SpecialFX.cpp) does all the work. Each animation keeps a
// line ID (its low byte) and project flags in one word.
#include "Simp_SpecialFX.h"
#include "Asura_MemoryManagement_System.h"

#include "Asura_Animation.h"

#include "Asura_Module_System.h"
#include "Asura_Hierarchy_System.h"
#include "Asura_CommandConsole.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
// Outline and darken colours. Every file that includes Simp_SpecialFX.h gets its own copy.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);
bool Simp_SpecialFX::s_bLineRenderingEnabled = true;
unsigned int Simp_SpecialFX::s_uDynamicIDCounter = 1;
unsigned int Simp_SpecialFX::s_uTranslucentPass;
Asura_RGBA Simp_SpecialFX::s_xGlowColour(1.0f, 1.0f, 1.0f, 0.5f);

// Retail Simp_SpecialFX.cpp palette, 0x803f63a8: 256 initialized ARGB words.
unsigned int Simp_SpecialFX::s_auPalette[256] = {
    0xff000000u, 0xff181a1du, 0xff43464cu, 0xff494e54u, 0xff65696fu, 0xff8a9197u, 0xff969da3u, 0xffb6bbc2u,
    0xffd2d2d6u, 0xffdbdcddu, 0xffe1e1e5u, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xff033d77u, 0xff1955a3u, 0xff2664deu, 0xff198ad7u, 0xff229bf1u, 0xff51a3e1u, 0xff7dcceeu, 0xff3a84bfu,
    0xff4a80bbu, 0xff5377a1u, 0xff5a799au, 0xff56698fu, 0xff425375u, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xff2d1546u, 0xff1e123fu, 0xff110d44u, 0xff28135du, 0xff260079u, 0xff260079u, 0xff1e2b82u, 0xff283db3u,
    0xff555bcbu, 0xff7583e7u, 0xff7583e7u, 0xffa1c3edu, 0xffb9d0feu, 0xffc9e2feu, 0xffc9e6feu, 0xffffffffu,
    0xff102c31u, 0xff1d4e58u, 0xff3c7089u, 0xff337a95u, 0xff76a8b6u, 0xff8dbfc5u, 0xff94c4c2u, 0xffb1d9d2u,
    0xff83a0a5u, 0xff079994u, 0xff45ccc1u, 0xff99e6e0u, 0xffa3e7f4u, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xff0a1e00u, 0xff001e1du, 0xff072b22u, 0xff003834u, 0xff003b42u, 0xff005149u, 0xff105049u, 0xff3e5654u,
    0xff166e61u, 0xff1c634au, 0xff45742au, 0xff668f44u, 0xffaac081u, 0xffbab022u, 0xff888216u, 0xff565218u,
    0xff1d4200u, 0xff066100u, 0xff188126u, 0xff45ce18u, 0xff82d02fu, 0xffb7d855u, 0xffa9c219u, 0xff197547u,
    0xff348f64u, 0xff4faa7au, 0xff93e2a1u, 0xffcbfcd0u, 0xffdaf8e8u, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xff282400u, 0xff4c3b19u, 0xff634e26u, 0xff6e5c20u, 0xffebcf61u, 0xfff3da73u, 0xfffef3abu, 0xfffffbd0u,
    0xffffee68u, 0xfff5e200u, 0xfffecb18u, 0xfffec824u, 0xffdca300u, 0xffca952bu, 0xffffffffu, 0xffffffffu,
    0xff2f1308u, 0xff3e271du, 0xff523b2au, 0xff543a21u, 0xff553406u, 0xff704a2eu, 0xff978268u, 0xff9a9182u,
    0xffb8ac97u, 0xffbeb5aau, 0xffe1d5c6u, 0xffb7aba8u, 0xff9c868fu, 0xff9c7d79u, 0xff815c5au, 0xff724e55u,
    0xff461a1du, 0xff5a2f0bu, 0xff66341eu, 0xff7f3d00u, 0xff994f00u, 0xffb4795au, 0xffc4957au, 0xffdcaf92u,
    0xffe6a370u, 0xfffdae74u, 0xfff8b887u, 0xfffbc591u, 0xffffcda3u, 0xffffffffu, 0xff906369u, 0xffaf8589u,
    0xff805823u, 0xff926a34u, 0xff945f1au, 0xffa36c28u, 0xffa56e1du, 0xffa56e1du, 0xffa6723au, 0xffab7d4fu,
    0xffc9904fu, 0xffd7a866u, 0xffe8cb88u, 0xfffee2b4u, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffba5207u, 0xffb85b19u, 0xffbb6304u, 0xffc26700u, 0xffe75801u, 0xfff55e00u, 0xffff743du, 0xffff8600u,
    0xffff964bu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffa9583du, 0xffaf4e40u, 0xffdc6f5eu, 0xffe08d6fu, 0xfff98d6cu, 0xfffda28bu, 0xffffa3abu, 0xfff88c93u,
    0xfff58a93u, 0xffee7280u, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xff2a0d08u, 0xff5e1e17u, 0xff792925u, 0xff93321au, 0xff8a2e38u, 0xff791029u, 0xff7a0517u, 0xff830c20u,
    0xffa30036u, 0xffe4395bu, 0xfffa5c84u, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xffc50723u, 0xffca0000u, 0xffef0101u, 0xffe7275du, 0xffe7275du, 0xfff00068u, 0xfffe6db5u, 0xfff17ec1u,
    0xffff8ac1u, 0xffffa3c1u, 0xfffea0beu, 0xfffac3d3u, 0xffd64f90u, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xff3c1f34u, 0xff380036u, 0xff502547u, 0xff54164cu, 0xff610061u, 0xff70386eu, 0xff9b659fu, 0xff93098du,
    0xffba5db4u, 0xffee9be2u, 0xfffacefeu, 0xfff2caeeu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
    0xff6d3fa2u, 0xff8f72b7u, 0xffa69adcu, 0xffbfb6fcu, 0xffdad4fdu, 0xff9fa9d4u, 0xff8786a3u, 0xff73668cu,
    0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0xffffffffu,
};

// Registers the line switch and the render hooks. New animations get a line ID.
void Simp_SpecialFX::Initialise()
{
    Asura_CommandConsole::AddVar(L"Rendering.EnableLines", &s_bLineRenderingEnabled, Asura_CommandConsole::REMOVE_AT_SHUTDOWN, 0);
    Platform_Initialise();
    Asura_Module_Handler::s_pfnRenderFunction = RenderEnvironment;
    Asura_Hierarchy_System::s_pfnHierarchyRenderFunction = RenderHierarchy;
    Asura_Hierarchy_System::s_pfnSkinRenderFunction = RenderSkin;
    Asura_Animation::s_pfnProjectInitialiseCallback = GenerateUniqueLineID;
}
void Simp_SpecialFX::Shutdown() { Platform_Shutdown(); }
void Simp_SpecialFX::BeginGeometryLineRendering() { Platform_BeginGeometryLineRendering(); }
void Simp_SpecialFX::RenderLines()
{
    if (s_bLineRenderingEnabled) Platform_RenderLines();
    Platform_PostLineRender();
}
void Simp_SpecialFX::RenderEnvironment(const Asura_Module_Handler *module) { Platform_RenderEnvironment(module); }
void Simp_SpecialFX::RenderHierarchy(const Asura_Animation *animation, unsigned int a, unsigned int b, const Asura_Vector_3 &position, float scale)
{
    Platform_RenderHierarchy(animation, a, b, position, scale);
}
void Simp_SpecialFX::RenderSkin(const Asura_Animation *animation, unsigned int a, unsigned int b, const Asura_Vector_3 &position, float scale)
{
    Platform_RenderSkin(animation, a, b, position, scale);
}
// Line IDs for particle effects: counter in the upper bits, 1 in the low byte. The counter runs 1..255.
unsigned int Simp_SpecialFX::GetUniqueLineIDForPFX()
{
    unsigned int uID = (s_uDynamicIDCounter << 8) | 1;
    ++s_uDynamicIDCounter;
    if (s_uDynamicIDCounter > 255) s_uDynamicIDCounter = 1;
    return uID;
}
// Gives an animation the next line ID and clears its palette callback.
void Simp_SpecialFX::GenerateUniqueLineID(Asura_Animation *animation)
{
    animation->m_pPaletteOverride = (void *)s_uDynamicIDCounter;
    animation->m_pfnPaletteDeallocateCallback = 0;
    ++s_uDynamicIDCounter;
    if (s_uDynamicIDCounter > 255) s_uDynamicIDCounter = 1;
}
unsigned int Simp_SpecialFX::GetLineID(const Asura_Animation *animation)
{
    return (unsigned int)animation->m_pPaletteOverride & 255;
}
void Simp_SpecialFX::CopyLineID(Asura_Animation *destination, const Asura_Animation *source)
{
    destination->m_pPaletteOverride = source->m_pPaletteOverride;
    destination->m_pfnPaletteDeallocateCallback = 0;
}
// Sets or clears project flags in the animation's line word.
void Simp_SpecialFX::SetAnimationProjectFlag(Asura_Animation *animation, unsigned int mask, bool enabled)
{
    unsigned int uData = (unsigned int)animation->m_pPaletteOverride;
    animation->m_pPaletteOverride = (void *)(enabled ? uData | mask : uData & ~mask);
    animation->m_pfnPaletteDeallocateCallback = 0;
}
bool Simp_SpecialFX::GetAnimationProjectFlag(const Asura_Animation *animation, unsigned int mask)
{
    return ((unsigned int)animation->m_pPaletteOverride & mask) != 0;
}
