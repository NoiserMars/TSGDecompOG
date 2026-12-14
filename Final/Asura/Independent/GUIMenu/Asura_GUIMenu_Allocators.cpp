// GUI menu allocators. Seventeen functions, each returning a new element, widget or menu page as its Asura_GUIMenu_Root
// base.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_GUIMenu_Allocators.h"
#include "Asura_GUIMenu_Element_Animation.h"
#include "Asura_GUIMenu_Element_Image.h"
#include "Asura_GUIMenu_Element_Path.h"
#include "Asura_GUIMenu_Element_StatusText.h"
#include "Asura_GUIMenu_Element_Text.h"
#include "Asura_GUIMenu_Menu_Page.h"
#include "Asura_GUIMenu_Widget_AnimatingImage.h"
#include "Asura_GUIMenu_Widget_Button.h"
#include "Asura_GUIMenu_Widget_Carousel.h"
#include "Asura_GUIMenu_Widget_CheckBox.h"
#include "Asura_GUIMenu_Widget_Group.h"
#include "Asura_GUIMenu_Widget_ListBox.h"
#include "Asura_GUIMenu_Widget_Numeric.h"
#include "Asura_GUIMenu_Widget_ProgressBar.h"
#include "Asura_GUIMenu_Widget_Slider.h"
#include "Asura_GUIMenu_Widget_TextBox.h"
#include "Asura_GUIMenu_Widget_TextListBox.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_GUIMenu_Root *Asura_GUIMenu_CreateMenuPage()
{
    return new Asura_GUIMenu_Menu_Page;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateTextElement()
{
    return new Asura_GUIMenu_Element_Text;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateStatusTextElement()
{
    return new Asura_GUIMenu_Element_StatusText;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateImageElement()
{
    return new Asura_GUIMenu_Element_Image;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreatePathElement()
{
    return new Asura_GUIMenu_Element_Path;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateAnimationElement()
{
    return new Asura_GUIMenu_Element_Animation;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateButtonWidget()
{
    return new Asura_GUIMenu_Widget_Button;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateCheckBoxWidget()
{
    return new Asura_GUIMenu_Widget_CheckBox;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateAnimImageWidget()
{
    return new Asura_GUIMenu_Widget_AnimatingImage;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateGroupWidget()
{
    return new Asura_GUIMenu_Widget_Group;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateTextListBoxWidget()
{
    return new Asura_GUIMenu_Widget_TextListBox;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateNumericWidget()
{
    return new Asura_GUIMenu_Widget_Numeric;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateProgressBarWidget()
{
    return new Asura_GUIMenu_Widget_ProgressBar;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateSliderWidget()
{
    return new Asura_GUIMenu_Widget_Slider;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateTextBoxWidget()
{
    return new Asura_GUIMenu_Widget_TextBox;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateListBoxWidget()
{
    return new Asura_GUIMenu_Widget_ListBox;
}

Asura_GUIMenu_Root *Asura_GUIMenu_CreateCarouselWidget()
{
    return new Asura_GUIMenu_Widget_Carousel;
}
