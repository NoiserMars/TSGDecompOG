// Skybox chunk. Sets the sky colour. Version 1 clears the orientation and all eight textures. Later versions: read the
// orientation and the textures the version stores (third and fourth swapped before version 6), clear the rest, read
// the cloud and mirrored-texture flags (version 4: clouds only) and drop the cloud textures if clouds are off; then the
// skybox objects with a shape or skin (version 7; flags from version 9), object colour (version 8), unused name
// (version 10).
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Skybox.h"
#include "Asura_Skybox.h"
#include "Asura_FileAccess.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

bool Asura_Chunk_SkyBox::Process(int iFileHandle)
{
    Asura_Skybox::SetColours(m_fRed, m_fGreen, m_fBlue);
    if (Version == 1) {
        Asura_Skybox::SetOrientationAroundYAxis(0.0f);
        for (int i = 0; i < 8; i++)
            Asura_Skybox::SetTexture("", i);
        return true;
    }
    float fAngle;
    Asura_FileAccess::ReadData(iFileHandle, &fAngle, 4, false);
    Asura_Skybox::SetOrientationAroundYAxis(fAngle);
    int iValidValues;
    switch (Version) {
    case 2:
        iValidValues = 6;
        break;
    case 3:
    case 4:
        iValidValues = 7;
        break;
    case 5:
    case 6:
    case 7:
    case 8:
    case 9:
    case 10:
        iValidValues = 8;
        break;
    default:
        iValidValues = 0;
        break;
    }
    for (int i = 0; i < iValidValues; i++) {
        if (Version < 6 && i == 2)
            Asura_Skybox::SetTexture(Asura_FileAccess::ReadString(iFileHandle, 0, 0), 3);
        else if (Version < 6 && i == 3)
            Asura_Skybox::SetTexture(Asura_FileAccess::ReadString(iFileHandle, 0, 0), 2);
        else
            Asura_Skybox::SetTexture(Asura_FileAccess::ReadString(iFileHandle, 0, 0), i);
    }
    for (int i = iValidValues; i < 8; i++)
        Asura_Skybox::SetTexture("", i);
    if (Version >= 6) {
        unsigned int uFlags;
        Asura_FileAccess::ReadData(iFileHandle, &uFlags, 4, false);
        Asura_Skybox::s_bDrawClouds = uFlags & 1;
        Asura_Skybox::SetBackTextureIsFrontUpsideDown((uFlags >> 1) & 1);
        Asura_Skybox::SetRightTextureIsLeftUpsideDown((uFlags >> 2) & 1);
    } else if (Version >= 4) {
        int iTemp;
        Asura_FileAccess::ReadData(iFileHandle, &iTemp, 4, false);
        Asura_Skybox::s_bDrawClouds = iTemp != 0;
    }
    if (!Asura_Skybox::s_bDrawClouds) {
        Asura_Skybox::SetTexture("", 6);
        Asura_Skybox::SetTexture("", 7);
    }
    if (Version >= 7) {
        unsigned int uNumObjects = 0;
        Asura_FileAccess::ReadData(iFileHandle, &uNumObjects, 4, false);
        while (uNumObjects--) {
            Asura_Skybox::SkyboxObject *pxObject = new Asura_Skybox::SkyboxObject;
            Asura_FileAccess::ReadData(iFileHandle, &pxObject->m_xPosition, 12, false);
            Asura_FileAccess::ReadData(iFileHandle, &pxObject->m_xOrientation, 36, false);
            Asura_FileAccess::ReadData(iFileHandle, &pxObject->m_uShapeOrSkinID, 4, false);
            Asura_FileAccess::ReadData(iFileHandle, &pxObject->m_uAnimID, 4, false);
            if (pxObject->m_uAnimID)
                Asura_FileAccess::ReadData(iFileHandle, &pxObject->m_iAnimFlags, 4, false);
            if (Version >= 9)
                Asura_FileAccess::ReadData(iFileHandle, &pxObject->m_uFlags, 4, false);
            else
                pxObject->m_uFlags = 0;
            if (!pxObject->m_uShapeOrSkinID) {
                delete pxObject;
            } else {
                Asura_List_Node<Asura_Skybox::SkyboxObject> *pxNode = !Asura_Skybox::s_xSkyboxObjects.m_pMemSupplyFuncPtr ?
                    (Asura_List_Node<Asura_Skybox::SkyboxObject> *)malloc(sizeof(Asura_List_Node<Asura_Skybox::SkyboxObject>)) :
                    (Asura_List_Node<Asura_Skybox::SkyboxObject> *)Asura_Skybox::s_xSkyboxObjects.m_pMemSupplyFuncPtr();
                pxNode->m_pxObject = pxObject;
                pxNode->m_pxNext = Asura_Skybox::s_xSkyboxObjects.m_pxHead;
                pxNode->m_pxPrev = 0;
                if (pxNode->m_pxNext)
                    pxNode->m_pxNext->m_pxPrev = pxNode;
                else
                    Asura_Skybox::s_xSkyboxObjects.m_pxTail = pxNode;
                Asura_Skybox::s_xSkyboxObjects.m_pxHead = pxNode;
                Asura_Skybox::s_xSkyboxObjects.m_iNumEntries++;
            }
        }
    }
    if (Version >= 8) {
        float fObjectR, fObjectG, fObjectB;
        Asura_FileAccess::ReadData(iFileHandle, &fObjectR, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &fObjectG, 4, false);
        Asura_FileAccess::ReadData(iFileHandle, &fObjectB, 4, false);
        Asura_Skybox::SetObjectColours(fObjectR, fObjectG, fObjectB);
    } else {
        Asura_Skybox::SetObjectColours(255.0f, 255.0f, 255.0f);
    }
    if (Version >= 10)
        Asura_FileAccess::ReadString(iFileHandle, 0, 0);
    return true;
}
