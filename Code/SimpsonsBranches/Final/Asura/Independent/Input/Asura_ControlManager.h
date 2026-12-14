#ifndef ASURA_CONTROLMANAGER_H
#define ASURA_CONTROLMANAGER_H

// Stack of control maps that turn controller input into game values.
class Asura_ControlMap;
template <class T> class Asura_List;
template <class T> class Asura_TemplateHashTree;

//-----------------------------------------------------------------------------
// Purpose: Static control-map service.
//-----------------------------------------------------------------------------
// Default controls are always active; override maps get pushed on top and popped again.
class Asura_ControlManager {
public:
    static void Initialise();
    static void Shutdown();
    static void Reset();
    static void Update();
    static void ResetAllControlMapValues();
    static void AddDefaultControls(Asura_ControlMap *pxGameControlMap);
    static bool AddDefaultControls(const unsigned int uStackHash, Asura_ControlMap *pxGameControlMap);
    static void RemoveDefaultControls(Asura_ControlMap *pxControlMap);
    static Asura_ControlMap *PushOverrideControls(Asura_ControlMap *pxControlMap);
    static Asura_ControlMap *PopOverrideControls(Asura_ControlMap *pxControlMap);

private:
    static void Reset(Asura_List<Asura_ControlMap> &xStack);
    static void Update(Asura_List<Asura_ControlMap> &xStack);
    static void Activate(Asura_List<Asura_ControlMap> &xStack);
    static void Deactivate(Asura_List<Asura_ControlMap> &xStack);
    static void Traverse_FindControlMap(unsigned int uHash, Asura_List<Asura_ControlMap> *pxStack);
    static void Traverse_Reset(unsigned int uHash, Asura_List<Asura_ControlMap> *pxStack);
    static void Traverse_Activate(unsigned int uDefaultControlMapHash, Asura_List<Asura_ControlMap> *pxStack);
    static void Traverse_Update(unsigned int uDefaultControlMapHash, Asura_List<Asura_ControlMap> *pxStack);
    static void Traverse_Deactivate(unsigned int uDefaultControlMapHash, Asura_List<Asura_ControlMap> *pxStack);

    static bool s_bCommandConsoleDown;
    static unsigned int s_uDefaultControlsUniqueHash;
    static Asura_TemplateHashTree<Asura_List<Asura_ControlMap> > s_xDefaultStackTree;
    static Asura_List<Asura_ControlMap> s_xOverrideControlMapStack;
    static Asura_ControlMap *s_pxControlMapToFind;
    static unsigned int s_uFoundStackHash;
};

#endif
