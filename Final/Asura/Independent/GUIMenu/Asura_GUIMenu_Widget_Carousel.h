#ifndef ASURA_GUIMENU_WIDGET_CAROUSEL_H
#define ASURA_GUIMENU_WIDGET_CAROUSEL_H

#include "Asura_GUIMenu_Widget_ListBox.h"

// List box drawn as a carousel. Only the list rendering changes.
class Asura_GUIMenu_Widget_Carousel : public Asura_GUIMenu_Widget_ListBox {
public:
    Asura_GUIMenu_Widget_Carousel();
    virtual ~Asura_GUIMenu_Widget_Carousel() {}
protected:
    virtual void Render(unsigned int uState);

};
typedef char AsuraGUIMenuWidget_CarouselSize[sizeof(Asura_GUIMenu_Widget_Carousel) == 456 ? 1 : -1];

#endif
