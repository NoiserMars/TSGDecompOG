#ifndef ASURA_GUIMENU_WIDGET_GROUP_H
#define ASURA_GUIMENU_WIDGET_GROUP_H

#include "Asura_GUIMenu_Widget_Base.h"

// Groups other widgets. No data of its own.
class Asura_GUIMenu_Widget_Group : public Asura_GUIMenu_Widget_Base {
public:
    Asura_GUIMenu_Widget_Group();
    virtual ~Asura_GUIMenu_Widget_Group();
    virtual void Render(unsigned int uState);
    virtual bool OnDeInit(const Asura_Message_GUIMenu_Notify *pxMessage) { return false; }
    virtual Asura_GUIMenu_Root *FindSelectableWidgetAtPos(const Asura_Vector_2 &xPos);
    virtual void ReadFromChunkStream(Asura_Chunk_Stream &xStream, Asura_GUIMenu_Root *pxParent, unsigned int uVersion);
protected:
    virtual void SetupDefaultElements();
};

#endif
