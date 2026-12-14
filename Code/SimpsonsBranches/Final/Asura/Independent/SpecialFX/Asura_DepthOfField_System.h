#ifndef ASURA_DEPTHOFFIELD_SYSTEM_H
#define ASURA_DEPTHOFFIELD_SYSTEM_H

// Depth of field.
// Static service: current near / far Z, strength, size, plus an optional entity to follow with distances in front of
// and behind it.
class Asura_DepthOfField_System {
public:
    static void Initialise();
    static void Update();
    static void Shutdown();
    static void Reset();
    static void Render();
    static void SetFollowEntity(unsigned int uEntityGuid, float fDistInFront, float fDistBehind);
    static unsigned int GetFollowEntity() { return s_uFollowEntity; }
    static float GetFollowEntityDistInFront() { return s_fFollowEntityDistInFront; }
    static float GetFollowEntityDistBehind() { return s_fFollowEntityDistBehind; }
    static void SetNearAndFarZ(float fNearZ, float fFarZ);
    static float GetCurrentNearZ() { return s_fCurrentNearZ; }
    static float GetCurrentFarZ() { return s_fCurrentFarZ; }
private:
    static void Platform_Initialise();
    static void Platform_Shutdown();
    static void Platform_Render();

    static unsigned int s_uFollowEntity;            // starts as 999 (none)
    static float s_fFollowEntityDistInFront;        // starts as 1
    static float s_fFollowEntityDistBehind;         // starts as 1
    static float s_fCurrentNearZ;
    static float s_fCurrentFarZ;
    static float s_fCurrentStrength;                // starts as 0.5
    static float s_fCurrentSize;                    // starts as 4
};

#endif
