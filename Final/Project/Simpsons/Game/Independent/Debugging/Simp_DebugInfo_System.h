#ifndef SIMP_DEBUGINFO_SYSTEM_H
#define SIMP_DEBUGINFO_SYSTEM_H

// On-screen debug info display.
class Simp_DebugInfo_System {
public:
    // DOES_NOTHING: the debug display is compiled out of the release build.
    static void Update() {}
};

#endif
