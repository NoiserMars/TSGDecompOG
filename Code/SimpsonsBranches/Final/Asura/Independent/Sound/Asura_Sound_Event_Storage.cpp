// Sound-event storage: loaded events and samples, each in a hash tree. Events are ref counted by their mappings
// (one event can be reached through several hashes). Reset deletes everything added since the reset point; shutdown
// deletes everything.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Sound_Event.h"
#include "Asura_Sound_Event_Storage.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Set during shutdown so the samples deleted then don't remove themselves from the tree being freed.
static bool g_bShuttingDown;
// The handler being reset, for the traversal callbacks.
static Asura_Sound_Event_Handler *g_pxHandlerForTraversal;

Asura_Sound_Event_Handler Asura_Sound_Event_Storage::s_xHandler;

void Asura_Sound_Event_Storage::Shutdown()
{
    Asura_Sound_Event_Handler &xHandler = s_xHandler;
    xHandler.Shutdown();
}

void Asura_Sound_Event_Storage::Reset()
{
    Asura_Sound_Event_Handler &xHandler = s_xHandler;
    xHandler.Reset();
}

// Deletes every event and sample.
void Asura_Sound_Event_Handler::Shutdown()
{
    g_bShuttingDown = true;
    m_xEventTree.Traverse(DeleteEvent);
    m_xEventTree.Reset();
    m_xSampleTree.Traverse(DeleteSample);
    m_xSampleTree.Reset();
    g_bShuttingDown = false;
}

// Deletes the events and samples that are not permanent.
void Asura_Sound_Event_Handler::Reset()
{
    g_pxHandlerForTraversal = this;
    m_xEventTree.Traverse(DeleteNonPermanentEvent);
    m_xSampleTree.Traverse(DeleteNonPermanentSample);
    g_pxHandlerForTraversal = 0;
}

// Flags every event and sample present now as permanent.
void Asura_Sound_Event_Handler::SetResetPoint()
{
    m_xEventTree.Traverse(FlagEventAsPermanent);
    m_xSampleTree.Traverse(FlagSampleAsPermanent);
}

// Releases the mapping's event, deleting it with its last mapping.
void Asura_Sound_Event_Handler::DeleteEvent(unsigned int uHash, Asura_Sound_Event_Mapping *pxEventMapping)
{
    Asura_Sound_Event *pxEvent = pxEventMapping->m_pxEvent;
    if (--pxEvent->m_uMappingCount == 0)
        delete pxEvent;
}

void Asura_Sound_Event_Handler::DeleteSample(unsigned int uHash, Asura_Sound_Sample **ppxSample)
{
    delete *ppxSample;
}

// Releases a non-permanent mapping's event and removes the mapping.
void Asura_Sound_Event_Handler::DeleteNonPermanentEvent(unsigned int uHash, Asura_Sound_Event_Mapping *pxEventMapping)
{
    if (!pxEventMapping->m_bPermanent) {
        Asura_Sound_Event *pxEvent = pxEventMapping->m_pxEvent;
        if (--pxEvent->m_uMappingCount == 0)
            delete pxEvent;
        g_pxHandlerForTraversal->m_xEventTree.DeleteNodeByHash(uHash);
    }
}

// Deletes a non-permanent sample; its destructor removes it from the tree.
void Asura_Sound_Event_Handler::DeleteNonPermanentSample(unsigned int uHash, Asura_Sound_Sample **ppxSample)
{
    if (!(*ppxSample)->m_bPermanent)
        delete *ppxSample;
}

void Asura_Sound_Event_Handler::FlagEventAsPermanent(unsigned int uHash, Asura_Sound_Event_Mapping *pxEventMapping)
{
    pxEventMapping->m_bPermanent = true;
}

void Asura_Sound_Event_Handler::FlagSampleAsPermanent(unsigned int uHash, Asura_Sound_Sample **ppxSample)
{
    (*ppxSample)->m_bPermanent = true;
}

Asura_Sound_Event *Asura_Sound_Event_Handler::FindEvent(unsigned int uHash)
{
    Asura_Sound_Event_Mapping *pxMapping = m_xEventTree.GetDataByHash(uHash, true);
    return pxMapping ? pxMapping->m_pxEvent : 0;
}

// Adds the event under its own hash.
void Asura_Sound_Event_Handler::AddEventToTree(Asura_Sound_Event &xEvent)
{
    unsigned int uHash = xEvent.m_uHashID;
    Asura_Sound_Event_Mapping *pxMapping = m_xEventTree.AddNode(uHash);
    if (pxMapping) {
        xEvent.m_uMappingCount++;
        pxMapping->m_pxEvent = &xEvent;
    }
}

// Makes uHash a second name of the event named uNewHashID.
void Asura_Sound_Event_Handler::AddEventMappingToTree(unsigned int uHash, unsigned int uNewHashID)
{
    Asura_Sound_Event_Mapping *pxExisting = m_xEventTree.GetDataByHash(uNewHashID, true);
    if (pxExisting) {
        Asura_Sound_Event *pxEvent = pxExisting->m_pxEvent;
        Asura_Sound_Event_Mapping *pxMapping = m_xEventTree.AddNode(uHash);
        if (pxMapping) {
            pxEvent->m_uMappingCount++;
            pxMapping->m_pxEvent = pxEvent;
        }
    }
}

Asura_Sound_Sample *Asura_Sound_Event_Handler::FindSample(unsigned int uHash)
{
    Asura_Sound_Sample **ppxSample = m_xSampleTree.GetDataByHash(uHash, true);
    return ppxSample ? *ppxSample : 0;
}

void Asura_Sound_Event_Handler::AddSampleToTree(Asura_Sound_Sample &xSample)
{
    unsigned int uHash = xSample.m_uHashID;
    m_xSampleTree.AddNode(uHash, &xSample);
}

// Called by the sample's destructor; nothing to do while shutting down, when the whole tree is freed.
void Asura_Sound_Event_Handler::RemoveSampleFromTree(const Asura_Sound_Sample &xSample)
{
    if (!g_bShuttingDown)
        m_xSampleTree.DeleteNodeByHash(xSample.m_uHashID);
}
