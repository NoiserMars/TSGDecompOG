#ifndef SIMP_SORTEDRENDER_H
#define SIMP_SORTEDRENDER_H

// Sorted renderer: entities, translucent ones in order, through the engine's sorted render list.
#include "Asura_SortedRender.h"
#include "Asura_Entity_Renderable.h"
#include "Simp_SpecialFX.h"

#include "Asura_Entity_System.h"

// Renders the entities each frame. Translucent ones are drawn early or late from a sorted list.
class Simp_SortedRender {
public:
    static void BeginFrame();
    static void EndFrame();
    static void RenderEntities();
    static void RenderTranslucentEntitiesEarly();
    static void RenderTranslucentEntitiesLate();
    static void End();

    static Asura_SortedRenderItem *s_pxTranslucentRenderList;
};

#endif
