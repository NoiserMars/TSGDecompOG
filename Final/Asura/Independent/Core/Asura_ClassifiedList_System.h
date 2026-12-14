#ifndef ASURA_CLASSIFIEDLIST_SYSTEM_H
#define ASURA_CLASSIFIEDLIST_SYSTEM_H

// The classified-list system: the node pools every classified list allocates from.

class Asura_ResizingMempool;

//-----------------------------------------------------------------------------
// Purpose: Static node pools shared by every classified list (classification nodes, classified nodes).
//-----------------------------------------------------------------------------
class Asura_ClassifiedList_System {
public:
    static void Initialise();
    static void Shutdown();
    static void *AllocateClassificationNode();
    static void FreeClassificationNode(void *pNode);
    static void *AllocateClassifiedNode();
    static void FreeClassifiedNode(void *pNode);

private:
    static Asura_ResizingMempool *s_pxClassificationNodePool;
    static Asura_ResizingMempool *s_pxClassifiedNodePool;
};

#endif
