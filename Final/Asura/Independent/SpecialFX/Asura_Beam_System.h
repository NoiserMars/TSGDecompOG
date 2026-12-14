#ifndef ASURA_BEAM_SYSTEM_H
#define ASURA_BEAM_SYSTEM_H

// Beam system. Fixed pool of 64 beams, created by message, updated and rendered each frame.
class Asura_Message;
class Asura_Vector_3;
class Asura_Beam;
class Asura_Beam_Template;

//-----------------------------------------------------------------------------
// Purpose: Static beam service; owns the 64-beam pool, the active beam list and the beam texture.
//-----------------------------------------------------------------------------
class Asura_Beam_System {
    static void Platform_Initialise();
    static void Platform_Shutdown();
public:
    static void Initialise();
    static void Shutdown();
private:
    static void Project_Initialise();
public:
    static void Reset();
private:
    static void Project_Reset();
    static void Project_Shutdown();
public:
    static void SetupTemplates(Asura_Beam_Template *pxTemplates, unsigned int uCount);
    static void DeallocateBeam(unsigned int uBeamID);
    static void Render();
    static void HandleMessage(const Asura_Message *pxMessage);
    static Asura_Beam *CreateBeam(const Asura_Vector_3 &xInitialNearPos, const Asura_Vector_3 &xInitialFarPos,
                                  const Asura_Beam_Template &xTemplate);
    static void Update();
private:
    static void Platform_RenderStart();
public:
    static void SetTimesliceForBeam(unsigned int uBeamID, float fTimeslice);
private:
    static void Platform_RenderEnd();
    static void Platform_Render();
public:
    static Asura_Beam *GetBeamByID(unsigned int uBeamID);

private:
    static Asura_Beam s_axBeams[64];
public:
    static Asura_Beam *s_apxBeamPtrs[64];
    static unsigned int s_uNumActiveBeams;
private:
    static unsigned int s_uNextBeamID;
    static int s_iTiledTextureTextureID;
};

#endif
