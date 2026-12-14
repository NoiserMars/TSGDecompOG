// Wii streaming background sound layer; file names are used as is.
#include "Asura_MemoryManagement_System.h"

#if defined(__MWERKS__)
#endif
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;
#if defined(__MWERKS__)
#endif

// Only the platform hook of the streaming background sound system is defined here.
class Asura_StreamingBackgroundSound_System {
public:
    static const char *Platform_ConvertFilename(const char *filename);
};
const char *Asura_StreamingBackgroundSound_System::Platform_ConvertFilename(const char *filename)
{
    return filename;
}
