// Wii half of the development front end. No network mode; FMV-list building is compiled out. The level-file
// search walks folders and passes the extension down to subfolders.
#include "Simp_DevelopmentFrontEnd.h"
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Asura_Bounding_Rectangle.h"
#include "Asura_Overlay_Quad.h"
#include "Asura_Render.h"
#include "Asura_Viewport.h"
#include "Asura_String.h"
#include "Asura_StringUtil.h"
#include "RVL_DVD.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

int Simp_DevelopmentFrontEnd::s_aiDFEControls[8] = { 4, 5, 6, 7, 0, 1, 3, 10 };

bool Simp_DevelopmentFrontEnd::Platform_NeedToStartNetworkMode()
{
    return false;
}

void Simp_DevelopmentFrontEnd::Platform_RenderStartingNetworkMode()
{
}

bool Simp_DevelopmentFrontEnd::Platform_UpdateStartingNetworkMode()
{
    return false;
}

void Simp_DevelopmentFrontEnd::Platform_ShutdownNetworkMode()
{
}

static int g_iNumberOfFMVFiles;
static int g_iDirectoryIndex;
static char **g_ppcFMVFilenames;

bool Simp_DevelopmentFrontEnd::Platform_NeedToBuildFMVList()
{
    return g_iNumberOfFMVFiles == 0;
}

void Simp_DevelopmentFrontEnd::Platform_RenderBuildFMVList()
{
    Asura_Render::BeginFrame();
    Asura_Render::Overlay.Colour = 0xFF000000;
    Asura_Render::Overlay.TextureIndex = -1;
    Asura_Render::Overlay.TranslucencyMode = ASURA_TRANSLUCENCY_OFF;
    Asura_Render::Overlay.SetRectXY(0.0f, 0.0f, (float)Asura_Viewport::Width, (float)Asura_Viewport::Height);
    Asura_Render::Overlay.Render(true);
    Asura_Render::Platform_FlushDisplay();
    {
        float fFontSize = 0.002f * (float)Asura_Viewport::Width;
        Asura_Bounding_Rectangle xRect;
        xRect.MinX = 0.75f;
        xRect.MinY = 0.18f;
        xRect.MaxX = 1.5f;
        xRect.MaxY = 0.0f;
        PrintInRectangle(xRect, 0xFFB0B0B0, fFontSize, 5, "BUILDING LIST OF FMVS");
    }
    Asura_Render::Platform_FlushDisplay();
    Asura_Render::EndFrame();
}

// DOES_NOTHING: FMV list building is compiled out, so the list is never built.
bool Simp_DevelopmentFrontEnd::Platform_UpdateBuildFMVList()
{
    return false;
}

void Simp_DevelopmentFrontEnd::Platform_ClearFMVList()
{
    if (g_ppcFMVFilenames) {
        for (int i = 1023; i >= 0; i--) {
            delete[] g_ppcFMVFilenames[i];
        }
        delete[] g_ppcFMVFilenames;
    }
    g_ppcFMVFilenames = 0;
    g_iNumberOfFMVFiles = 0;
    g_iDirectoryIndex = 0;
}

char *Simp_DevelopmentFrontEnd::Platform_GetShortPlatformName()
{
    return "Wii";
}

char *Simp_DevelopmentFrontEnd::Platform_GetShortBuildName()
{
    return "";
}

// Finds the files with an extension in a folder and its subfolders.
static void FindFiles(char *szPath, char *szExt, void (*pfnAddFileCallback)(Asura_String *))
{
    char szCurrentPath[256];
    bool bWhileOk = true;
    DVDDir xDirectory;

    if (!DVDOpenDir(szPath, &xDirectory))
    {
        return;
    }

    while (bWhileOk)
    {
        DVDDirEntry xDirectoryEntry;

        bWhileOk = DVDReadDir(&xDirectory, &xDirectoryEntry);
        if (bWhileOk)
        {
            Asura_PrintfToBfr(szCurrentPath, "%s\\%s", 256, true, szPath, xDirectoryEntry.name);
            if (xDirectoryEntry.isDir)
            {
                FindFiles(szCurrentPath, szExt, pfnAddFileCallback);
            }
            else if (xDirectoryEntry.name)
            {
                Asura_String *pxFile = new Asura_String(szCurrentPath);
                if (Asura_StringUtil::EndsWith(pxFile->Buffer, szExt, true))
                {
                    pfnAddFileCallback(pxFile);
                }
                else
                {
                    delete pxFile;
                }
            }
        }
    }
    DVDCloseDir(&xDirectory);
}

void Simp_DevelopmentFrontEnd::Platform_GetLevelFiles()
{
    FindFiles("Envs", ".wii", AddLevelFile);
}
