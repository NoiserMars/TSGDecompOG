// Project shape render hook. Shapes render through the platform.
#include "Asura_MemoryManagement_System.h"

#if defined(__MWERKS__)
#endif
// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Only the two render methods of the shape class this file needs.
class Asura_Shape_Instance;
class Asura_Shape {
public:
    void Project_Render(const Asura_Shape_Instance *instance, unsigned int cameraVisibilityFlags, unsigned int renderFlags) const;
    void Platform_Render(const Asura_Shape_Instance *, unsigned int, unsigned int) const;
};
void Asura_Shape::Project_Render(const Asura_Shape_Instance *instance,
                                unsigned int cameraVisibilityFlags,
                                unsigned int renderFlags) const
{
    Platform_Render(instance, cameraVisibilityFlags, renderFlags);
}
