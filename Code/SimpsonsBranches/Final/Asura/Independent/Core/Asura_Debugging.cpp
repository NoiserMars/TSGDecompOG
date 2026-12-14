// Engine debug render switches (curve highlighting, graphic novel looks, wireframe, wolf vision).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Debugging.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Debugging::HighlightCurves;
bool Asura_Debugging::GraphicNovel;
bool Asura_Debugging::GraphicNovel2;
bool Asura_Debugging::Wireframe;
bool Asura_Debugging::WolfVision;

void Asura_Debugging::Initialise()
{
    HighlightCurves = false;
    GraphicNovel = false;
    GraphicNovel2 = false;
    Wireframe = false;
    WolfVision = false;
}
