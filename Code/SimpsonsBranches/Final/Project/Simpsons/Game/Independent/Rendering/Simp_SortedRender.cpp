// TSG sorted render. End draws the queued items in sort-key order. Translucent items get their own
// list.
#include "Asura_MemoryManagement_System.h"
#include "Simp_SortedRender.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Outline and darken colours from Simp_SpecialFX.h. Every file that includes it gets its own copy.
static Asura_RGBA SIMP_OUTLINE_COLOUR(0.0f, 0.0f, 0.0f, 1.0f);
static Asura_RGBA SIMP_DARKEN_COLOUR(0.0f, 0.0f, 0.0f, 0.25f);

Asura_SortedRenderItem *Simp_SortedRender::s_pxTranslucentRenderList;

void Simp_SortedRender::BeginFrame()
{
    s_pxTranslucentRenderList = 0;
}

void Simp_SortedRender::EndFrame()
{
    s_pxTranslucentRenderList = 0;
}

void Simp_SortedRender::RenderEntities()
{
    Asura_Entity_System::BeginRender();
    Asura_Entity_System::Render(Asura_Entity_Renderable::s_xRenderableList);
    End();
}

void Simp_SortedRender::RenderTranslucentEntitiesEarly()
{
    if (!Asura_SortedRender::m_bActive)
    {
        if (s_pxTranslucentRenderList)
        {
            Simp_SpecialFX::s_uTranslucentPass = 0;
            s_pxTranslucentRenderList->RenderRecursive();
        }
    }
}

void Simp_SortedRender::RenderTranslucentEntitiesLate()
{
    if (!Asura_SortedRender::m_bActive)
    {
        if (s_pxTranslucentRenderList)
        {
            Simp_SpecialFX::s_uTranslucentPass = 1;
            s_pxTranslucentRenderList->RenderRecursive();
        }
    }
}

// Builds two binary trees from the queued items, keyed on the sort key. Translucent items (top key bit set)
// go into s_pxTranslucentRenderList, the rest into a local tree that's rendered here.
// Equal keys go lower or higher by successive bits of the queue index.
void Simp_SortedRender::End()
{
    if (Asura_SortedRender::m_bActive)
    {
        Asura_SortedRender::m_bActive = false;

        if (Asura_SortedRender::s_iQueueSize)
        {
            Asura_SortedRenderItem *pxRoot = 0;
            s_pxTranslucentRenderList = 0;

            for (int i = 0; i < Asura_SortedRender::s_iQueueSize; i++)
            {
                Asura_SortedRenderItem *pxToAdd = Asura_SortedRender::s_apxRenderQueue[i];
                Asura_SortedRenderItem **ppxInsertionPoint;

                if (pxToAdd->m_uSortKey & 0x80000000)
                {
                    if (!s_pxTranslucentRenderList)
                    {
                        s_pxTranslucentRenderList = pxToAdd;
                        continue;
                    }
                    ppxInsertionPoint = &s_pxTranslucentRenderList;
                }
                else
                {
                    if (!pxRoot)
                    {
                        pxRoot = pxToAdd;
                        continue;
                    }
                    ppxInsertionPoint = &pxRoot;
                }

                int iDepthSinceEqual = 0;
                while (*ppxInsertionPoint)
                {
                    bool bHigher;
                    if (pxToAdd->m_uSortKey > (*ppxInsertionPoint)->m_uSortKey)
                    {
                        bHigher = true;
                    }
                    else if (pxToAdd->m_uSortKey < (*ppxInsertionPoint)->m_uSortKey)
                    {
                        bHigher = false;
                    }
                    else
                    {
                        bHigher = (i & (1 << iDepthSinceEqual)) != 0;
                        iDepthSinceEqual++;
                    }
                    ppxInsertionPoint = bHigher ? &(*ppxInsertionPoint)->m_pxHigher
                                                : &(*ppxInsertionPoint)->m_pxLower;
                }
                *ppxInsertionPoint = pxToAdd;
            }

            if (pxRoot)
            {
                pxRoot->RenderRecursive();
            }
        }
    }
}
