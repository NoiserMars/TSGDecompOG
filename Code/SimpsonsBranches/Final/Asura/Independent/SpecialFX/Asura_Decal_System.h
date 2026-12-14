#ifndef ASURA_DECAL_SYSTEM_H
#define ASURA_DECAL_SYSTEM_H

// Decals drawn onto the environment.

class Asura_Decal_Handler;

// Static decal service and its one handler. Decal templates are set up by the project.
class Asura_Decal_System {
public:
    static void Initialise();
    static void Reset();
    static void Shutdown();
    static void Render();
private:
    static void Platform_Initialise();
    static void Platform_Reset();
    static void Platform_Shutdown();
    static void Project_SetupTemplates();

public:
    static Asura_Decal_Handler s_xHandler;
};

#endif
