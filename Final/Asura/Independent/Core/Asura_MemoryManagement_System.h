#ifndef ASURA_MMS_H
#define ASURA_MMS_H
// Memory manager start-up object. One static instance per engine file; the ctor sets up the platform memory
// manager once and registers its shutdown at exit.
class Asura_MemoryManagement_System {
public:
    Asura_MemoryManagement_System();
    static void Platform_Initialise();
    static void Platform_Shutdown();
};
typedef char MMSSizeCheck[sizeof(Asura_MemoryManagement_System) == 1 ? 1 : -1];
#endif
