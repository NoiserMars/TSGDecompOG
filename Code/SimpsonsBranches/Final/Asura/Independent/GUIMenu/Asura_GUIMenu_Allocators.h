#ifndef ASURA_GUIMENU_ALLOCATORS_H
#define ASURA_GUIMENU_ALLOCATORS_H

// One factory per menu page, element and widget type; each returns the new object as an Asura_GUIMenu_Root.
class Asura_GUIMenu_Root;

Asura_GUIMenu_Root *Asura_GUIMenu_CreateMenuPage();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateTextElement();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateStatusTextElement();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateImageElement();
Asura_GUIMenu_Root *Asura_GUIMenu_CreatePathElement();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateAnimationElement();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateButtonWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateCheckBoxWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateAnimImageWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateGroupWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateTextListBoxWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateNumericWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateProgressBarWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateSliderWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateTextBoxWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateListBoxWidget();
Asura_GUIMenu_Root *Asura_GUIMenu_CreateCarouselWidget();

#endif
