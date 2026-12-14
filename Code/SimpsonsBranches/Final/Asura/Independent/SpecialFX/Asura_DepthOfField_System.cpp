// Depth of field. Followed pos = the entity's, else the cutscene actor's sound position, else the camera's. Its
// projected depth minus / plus the follow distances gives the near / far focus depth, clamped at 0.
// No rendering while both depths or the strength are zero.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Maths.h"
#include "Asura_CombinedList.h"   // Asura_Entity_Renderable::FindEntity
#include "Asura_Cutscene.h"
#include "Asura_Cutscene_System.h"
#include "Asura_Camera.h"
#include "Asura_DepthOfField_System.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

unsigned int Asura_DepthOfField_System::s_uFollowEntity = 999;
float Asura_DepthOfField_System::s_fFollowEntityDistInFront = 1.0f;
float Asura_DepthOfField_System::s_fFollowEntityDistBehind = 1.0f;
float Asura_DepthOfField_System::s_fCurrentNearZ;
float Asura_DepthOfField_System::s_fCurrentFarZ;
float Asura_DepthOfField_System::s_fCurrentStrength = 0.5f;
float Asura_DepthOfField_System::s_fCurrentSize = 4.0f;

void Asura_DepthOfField_System::Initialise()
{
    Platform_Initialise();
}

void Asura_DepthOfField_System::Update()
{
    if (s_uFollowEntity != 999) {
        Asura_Vector_3 xPosition;
        Asura_Entity_Renderable *pxEntity = Asura_Entity_Renderable::FindEntity(s_uFollowEntity);
        if (pxEntity) {
            xPosition = *pxEntity->GetCurrentPosition();
        } else {
            Asura_Cutscene_Actor *pxActor = Asura_Cutscene_System::s_xHandler.FindCutsceneActor(s_uFollowEntity);
            if (pxActor)
                pxActor->GetSoundPosition(xPosition);
            else
                xPosition = Asura_Camera::GetPosition();
        }
        Asura_Camera::ProjectWorldCoordsToScreenSpace(xPosition, false);
        float fActorZ = xPosition.z;
        s_fCurrentNearZ = Asura_Maths::Max(0.0f, fActorZ - s_fFollowEntityDistInFront);
        s_fCurrentFarZ = Asura_Maths::Max(0.0f, fActorZ + s_fFollowEntityDistBehind);
    }
}

void Asura_DepthOfField_System::Shutdown()
{
    Platform_Shutdown();
}

void Asura_DepthOfField_System::Reset()
{
    s_uFollowEntity = 999;
    s_fFollowEntityDistInFront = 1.0f;
    s_fFollowEntityDistBehind = 1.0f;
    s_fCurrentNearZ = 0.0f;
    s_fCurrentFarZ = 0.0f;
    s_fCurrentSize = 4.0f;
    s_fCurrentStrength = 0.5f;
}

void Asura_DepthOfField_System::Render()
{
    if (s_fCurrentNearZ == 0.0f && s_fCurrentFarZ == 0.0f)
        return;
    if (s_fCurrentStrength == 0.0f)
        return;
    Platform_Render();
}

void Asura_DepthOfField_System::SetFollowEntity(unsigned int uEntityGuid, float fDistInFront, float fDistBehind)
{
    s_uFollowEntity = uEntityGuid;
    s_fFollowEntityDistInFront = fDistInFront;
    s_fFollowEntityDistBehind = fDistBehind;
}

void Asura_DepthOfField_System::SetNearAndFarZ(float fNearZ, float fFarZ)
{
    s_fCurrentNearZ = fNearZ;
    s_fCurrentFarZ = fFarZ;
}
