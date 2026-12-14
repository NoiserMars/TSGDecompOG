// Third-person camera. Only its collision box (a 0.3-unit cube around the camera) is kept in this build.
// NOTE: 0.15 pooled before -0.15 because the camera code (no longer built) used 0.15 first.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Collision_Box.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

static Asura_Collision_Box g_xCameraCollBox(-0.15f, 0.15f, -0.15f, 0.15f, -0.15f, 0.15f);
