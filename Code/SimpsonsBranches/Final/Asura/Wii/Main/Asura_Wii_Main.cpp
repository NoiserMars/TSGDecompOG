// Wii program entry. main brings up the engine and the game, runs the main loop, shuts down.
// Also the exception handler that dumps the processor context. The final build no longer installs it, so the linker
// strips it, but its messages stay in the file's data.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "RVL_OS.h"
#include "Asura_WiiThreadTypes.h"
#include "Asura_String.h"
#include "Asura_Wii_ROMFont.h"
#include "Asura_Viewport.h"
#include "Asura_Core.h"
#include "Simp_Core.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

extern char *Asura_BuildTimeAndDate;

// FP exceptions the SDK enables: invalid operation, overflow, zero division.
extern "C" {
unsigned long __OSFpscrEnableBits = 0xd0;
}

namespace {

// Dumps the registers, the floating-point status and the call stack.
void MyErrorHandler(OSError error, OSContext *context, unsigned long dsisr, unsigned long dar)
{
    char szDebuggerBuf[2048];
    OSReport("Unhandled exception %d\n", error);
    OSReport("------------------------- Context 0x%08x -------------------------\n", context);
    for (unsigned int i = 0; i < 16; ++i) {
        OSReport("r%-2d  = 0x%08x (%14d)  r%-2d  = 0x%08x (%14d)\n", i, context->gpr[i], context->gpr[i], i + 16,
                 context->gpr[i + 16], context->gpr[i + 16]);
    }
    OSReport("LR   = 0x%08x                   CR   = 0x%08x\n", context->lr, context->cr);
    OSReport("SRR0 = 0x%08x                   SRR1 = 0x%08x\n", context->srr0, context->srr1);
    OSReport("DSISR= 0x%08x                   DAR  = 0x%08x\n", dsisr, dar);
    unsigned int len = Asura_PrintfToBfr(szDebuggerBuf, "Exception %d   [%s]\n", sizeof(szDebuggerBuf), true, error,
                                         szDebuggerBuf);
    switch (error) {
    case OS_ERROR_DSI:
        len += Asura_PrintfToBfr(szDebuggerBuf + len, "DSI (memory access) Error\n", (unsigned int)-1, true);
        break;
    case OS_ERROR_ISI:
        len += Asura_PrintfToBfr(szDebuggerBuf + len, "ISI (instruction access) Error\n", (unsigned int)-1, true);
        break;
    case OS_ERROR_ALIGNMENT:
        len += Asura_PrintfToBfr(szDebuggerBuf + len, "Alignment Error\n", (unsigned int)-1, true);
        break;
    case OS_ERROR_PROTECTION:
        len += Asura_PrintfToBfr(szDebuggerBuf + len, "Protection Error\n", (unsigned int)-1, true);
        break;
    case OS_ERROR_FPE: {
        unsigned long fpscr = context->fpscr;
        fpscr &= ((fpscr << 22) & 0x7c000000) | 0x01f80700;
        if (fpscr & 0x20000000) {
            len += Asura_PrintfToBfr(szDebuggerBuf + len, "FPE: Invalid op: ", (unsigned int)-1, true);
            if (fpscr & 0x00800000)
                len += Asura_PrintfToBfr(szDebuggerBuf + len, "Infinity - Infinity\n", (unsigned int)-1, true);
            if (fpscr & 0x00400000)
                len += Asura_PrintfToBfr(szDebuggerBuf + len, "Infinity / Infinity\n", (unsigned int)-1, true);
            if (fpscr & 0x00100000)
                len += Asura_PrintfToBfr(szDebuggerBuf + len, "Infinity * 0\n", (unsigned int)-1, true);
            if (fpscr & 0x00080000)
                len += Asura_PrintfToBfr(szDebuggerBuf + len, "Invalid compare\n", (unsigned int)-1, true);
            if (fpscr & 0x00000400)
                len += Asura_PrintfToBfr(szDebuggerBuf + len, "Software request\n", (unsigned int)-1, true);
            if (fpscr & 0x00000200)
                len += Asura_PrintfToBfr(szDebuggerBuf + len, "Invalid square root\n", (unsigned int)-1, true);
            if (fpscr & 0x00000100)
                len += Asura_PrintfToBfr(szDebuggerBuf + len, "Invalid integer convert\n", (unsigned int)-1, true);
        }
        if (fpscr & 0x10000000)
            len += Asura_PrintfToBfr(szDebuggerBuf + len, "FPE: Overflow\n", (unsigned int)-1, true);
        if (fpscr & 0x08000000)
            len += Asura_PrintfToBfr(szDebuggerBuf + len, "FPE: Underflow\n", (unsigned int)-1, true);
        if (fpscr & 0x04000000)
            len += Asura_PrintfToBfr(szDebuggerBuf + len, "FPE: Zero division\n", (unsigned int)-1, true);
        if (fpscr & 0x02000000)
            len += Asura_PrintfToBfr(szDebuggerBuf + len, "FPE: Inexact result\n", (unsigned int)-1, true);
        break;
    }
    }
    len += Asura_PrintfToBfr(szDebuggerBuf + len, "IP: 0x%8.8x  Mem: 0x%8.8x", (unsigned int)-1, dar != 0,
                             context->srr0, dar);
    len += Asura_PrintfToBfr(szDebuggerBuf + len, "Address:      Back Chain    LR Save\n", (unsigned int)-1, true);
    OSReport("\nAddress:      Back Chain    LR Save\n");
    unsigned long *p = (unsigned long *)context->gpr[1];
    for (unsigned int i = 0; p != 0 && (unsigned long)p != 0xffffffff && i++ < 16; p = (unsigned long *)*p) {
        if ((unsigned long)p > 0x80000400 && (unsigned long)p < 0x81800000) {
            OSReport("0x%08x:   0x%08x    0x%08x\n", p, p[0], p[1]);
            len += Asura_PrintfToBfr(szDebuggerBuf + len, "0x%08x: 0x%08x 0x%08x\n", (unsigned int)-1, p[0] != 0,
                                     p, p[1]);
        } else {
            OSReport("0x%08x:   BAD PTR\n", p);
            Asura_PrintfToBfr(szDebuggerBuf + len, "0x%08x: BAD PTR\n", (unsigned int)-1, true, p);
            break;
        }
    }
    OSReport("\nInstruction at 0x%x (read from SRR0) attempted to access invalid address 0x%x (read from DAR)\n",
             context->srr0, dar);
}

}

// Installs the exception handler for the memory, alignment, protection and floating-point exceptions.
void InstallErrorHandlers()
{
    OSSetErrorHandler(OS_ERROR_DSI, MyErrorHandler);
    OSSetErrorHandler(OS_ERROR_ISI, MyErrorHandler);
    OSSetErrorHandler(OS_ERROR_ALIGNMENT, MyErrorHandler);
    OSSetErrorHandler(OS_ERROR_PROTECTION, MyErrorHandler);
    OSSetErrorHandler(OS_ERROR_FPE, MyErrorHandler);
    OSReport("Registered error handlers\n");
}

int main()
{
    OSReport("Build timestamp: %s\n", Asura_BuildTimeAndDate);
    Asura_Wii_ROMFont::Initialise();
    Asura_Viewport::Height = 480;
    Asura_Viewport::Width = 640;
    Asura_Viewport::CentreX = 320.0f;
    Asura_Viewport::CentreY = 240.0f;
    Asura_Core::EarlyInitialise();
    Simp_Core::EarlyInitialise();
    Asura_Core::LateInitialise();
    Simp_Core::LateInitialise();
    while (Simp_Core::MainLoop()) {
    }
    Simp_Core::Shutdown();
    Asura_Core::Shutdown();
    OSPanic(__FILE__, 182, "Finished\n");
    return 0;
}
