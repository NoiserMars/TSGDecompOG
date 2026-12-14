// Client destructible light: client physics object (classification 9), updated by its server via message 91. Keeps a
// photon while alive (colour scaled by half the brightness) and a corona when the update asks for one; both are
// released when it dies.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_DestructibleLight.h"
#include "Asura_ServerEntity_DestructibleLight.h"
#include "Asura_Message.h"
#include "Asura_Photon.h"
#include "Asura_Corona_System.h"
#include "Asura_Texture_Management.h"
#include "Asura_Entity_Classification.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ClientEntity_DestructibleLight>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ClientEntity_DestructibleLight> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ClientEntity_DestructibleLight>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ClientEntity_DestructibleLight> Asura_ClientEntity_DestructibleLight::s_xDestructibleLightList;

Asura_ClientEntity_DestructibleLight::Asura_ClientEntity_DestructibleLight()
    : m_pxPhoton(0), m_iCoronaHandle(-1)
{
    Classification = AsuraEntityClass_DestructibleLight;
    s_xDestructibleLightList.AddToList(this);
    ((Asura_Entity_Client *)this)->AddToUpdateableList();
}

Asura_ClientEntity_DestructibleLight::~Asura_ClientEntity_DestructibleLight()
{
    if (m_pxPhoton) {
        Asura_Photon_System::DestroyPhoton(m_pxPhoton);
        m_pxPhoton = 0;
    }
    if (m_iCoronaHandle != -1) {
        Asura_Corona_System::s_xHandler.DestroyCorona(m_iCoronaHandle);
        m_iCoronaHandle = -1;
    }
    s_xDestructibleLightList.RemoveFromList(this);
    ((Asura_Entity_Client *)this)->RemoveFromUpdateableList(false);
}

bool Asura_ClientEntity_DestructibleLight::HandleMessage(const Asura_Message *pxMessage)
{
    if (pxMessage && pxMessage->m_usMsgID == ASURA_MSG_CLIENTUPDATE) {
        const Asura_Message_DestructibleLight_ClientUpdate *pxData =
            (const Asura_Message_DestructibleLight_ClientUpdate *)pxMessage->m_pData;
        if (pxData) {
            float fTime = pxMessage->SentTime;
            ProcessClientUpdate(pxData, fTime, true);
            if (!IsDead()) {
                if (!m_pxPhoton) {
                    m_pxPhoton = Asura_Photon_System::CreatePhoton();
                    if (m_pxPhoton) {
                        m_pxPhoton->SetPosition(pxData->m_xPosition);
                        m_pxPhoton->SetRange(pxData->m_fRange);
                        float fScale = pxData->m_fBrightness / 255.0f / 2.0f;
                        m_pxPhoton->SetColours(pxData->m_fR * fScale, pxData->m_fG * fScale, pxData->m_fB * fScale);
                        m_pxPhoton->SetUseBoundingBox(pxData->m_bUseBoundingBox);
                        m_pxPhoton->SetBoundingBox(pxData->m_xBoundingBox);
                    }
                } else {
                    m_pxPhoton->SetPosition(pxData->m_xPosition);
                    m_pxPhoton->SetRange(pxData->m_fRange);
                    float fScale = pxData->m_fBrightness / 255.0f / 2.0f;
                    m_pxPhoton->SetColours(pxData->m_fR * fScale, pxData->m_fG * fScale, pxData->m_fB * fScale);
                }
                if (m_pxPhoton) {
                    m_pxPhoton->SetDontLightEnv(pxData->m_bDontLightEnv);
                }
                UpdateCorona(pxData);
            }
        }
        return true;
    }
    return false;
}

void Asura_ClientEntity_DestructibleLight::Update()
{
    if (IsDead()) {
        if (m_pxPhoton) {
            Asura_Photon_System::DestroyPhoton(m_pxPhoton);
            m_pxPhoton = 0;
        }
        if (m_iCoronaHandle != -1) {
            Asura_Corona_System::s_xHandler.DestroyCorona(m_iCoronaHandle);
            m_iCoronaHandle = -1;
        }
    }
}

void Asura_ClientEntity_DestructibleLight::UpdateCorona(const Asura_Message_DestructibleLight_ClientUpdate *pxData)
{
    if (pxData->m_bHasCorona) {
        if (m_iCoronaHandle == -1) {
            m_iCoronaHandle = Asura_Corona_System::s_xHandler.CreateCorona();
        }
        int iTextureIndex = Asura_Texture_Management::GetIndexFromHashID(pxData->m_uCoronaTexture);
        Asura_Corona_System::s_xHandler.SetPosition(m_iCoronaHandle, pxData->m_xPosition);
        Asura_Corona_System::s_xHandler.SetRadius(m_iCoronaHandle, pxData->m_fCoronaRadius);
        Asura_Corona_System::s_xHandler.SetTextureIndex(m_iCoronaHandle, iTextureIndex);
        Asura_Corona_System::s_xHandler.SetFlag_DontFadeWithDistance(m_iCoronaHandle, pxData->m_bCorona_DontFadeWithDistance);
        float fScale = pxData->m_fBrightness / 255.0f;
        float fRed = pxData->m_fR * fScale;
        if (fRed > 1.0f) fRed = 1.0f;
        float fGreen = pxData->m_fG * fScale;
        if (fGreen > 1.0f) fGreen = 1.0f;
        float fBlue = pxData->m_fB * fScale;
        if (fBlue > 1.0f) fBlue = 1.0f;
        Asura_Corona_System::s_xHandler.SetColour(m_iCoronaHandle, fRed, fGreen, fBlue);
    } else {
        if (m_iCoronaHandle != -1) {
            Asura_Corona_System::s_xHandler.DestroyCorona(m_iCoronaHandle);
            m_iCoronaHandle = -1;
        }
    }
}

void Asura_ClientEntity_DestructibleLight::SetPhotonAndCoronaColour(float fRed, float fGreen, float fBlue)
{
    if (m_pxPhoton) {
        m_pxPhoton->SetColours(fRed, fGreen, fBlue);
    }
    if (HasCorona()) {
        float fCoronaRed = 2.0f * fRed;
        if (fCoronaRed > 1.0f) fCoronaRed = 1.0f;
        float fCoronaGreen = 2.0f * fGreen;
        if (fCoronaGreen > 1.0f) fCoronaGreen = 1.0f;
        float fCoronaBlue = 2.0f * fBlue;
        if (fCoronaBlue > 1.0f) fCoronaBlue = 1.0f;
        Asura_Corona_System::s_xHandler.SetColour(m_iCoronaHandle, fCoronaRed, fCoronaGreen, fCoronaBlue);
    }
}
