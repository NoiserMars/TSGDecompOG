// Client advanced light. Destructible light that strobes on / off and fades between two colours and two radii on
// random timings. Can follow a master physical object: its marker, or its position + an offset (optionally rotated by
// the master's orientation). From Asura_ServerEntity_AdvancedLight: 91 = client update (range, colour, active flag),
// 109 = create message with the whole state.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ClientEntity_AdvancedLight.h"
#include "Asura_ServerEntity_AdvancedLight.h"
#include "Asura_Message.h"
#include "Asura_Photon.h"
#include "Asura_Corona_System.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Timers.h"
#include "Asura_Random.h"
#include "Asura_Matrix_3x3.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ClientEntity_AdvancedLight>::Asura_Hashed_List(const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ClientEntity_AdvancedLight> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ClientEntity_AdvancedLight>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

// The advanced-light list has 32 buckets.
Asura_Hashed_List<Asura_ClientEntity_AdvancedLight> Asura_ClientEntity_AdvancedLight::s_xList(5);

// Photon + corona on / off. Inlined into ClientSideActivate and Update's strobe.
inline void Asura_ClientEntity_AdvancedLight::SetPhotonAndCoronaActive(bool bActive)
{
    if (m_pxPhoton) {
        m_pxPhoton->SetAsActive(bActive);
    }
    if (HasCorona()) {
        Asura_Corona_System::s_xHandler.SetFlag_Hidden(m_iCoronaHandle, !bActive);
    }
}

Asura_ClientEntity_AdvancedLight::Asura_ClientEntity_AdvancedLight()
{
    Classification = AsuraEntityClass_AdvancedLight;
    m_uCutsceneControlled = false;

    m_fStrobeTimer = 0.0f;
    m_fCurrentStrobeDuration = m_fMaxTimeOn = 0.0f;

    m_fFadeTimer = 0.0f;
    m_fCurrentFadeDuration = m_fMaxStartColourTime = 0.0f;
    m_eColourFadePhase = FADE_PHASE_ATSTART;

    m_fRadiusTimer = 0.0f;
    m_fCurrentRadiusDuration = m_fMaxStartRadiusTime = 0.0f;
    m_eRadiusPhase = FADE_PHASE_ATSTART;

    s_xList.AddToList(this);
}

Asura_ClientEntity_AdvancedLight::~Asura_ClientEntity_AdvancedLight()
{
    s_xList.RemoveFromList(this);
}

bool Asura_ClientEntity_AdvancedLight::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage) {
        return false;
    }

    switch (pxMessage->m_usMsgID) {
    case ASURA_MSG_CLIENTUPDATE: {
        const Asura_Message_AdvancedLight_ClientUpdate *pxData =
            (const Asura_Message_AdvancedLight_ClientUpdate *)pxMessage->m_pData;

        if (!pxData) {
            return true;
        }

        if (!m_uCutsceneControlled) {
            ProcessClientUpdate(pxData, pxMessage->GetSentTime(), true);
        }
        if (m_pxPhoton) {
            if (m_eRadiusPhase == FADE_PHASE_NONE) {
                m_pxPhoton->SetRange(pxData->m_fRange);
            }
            if (m_eColourFadePhase == FADE_PHASE_NONE) {
                float fScale = pxData->m_fBrightness / 255.0f / 2.0f;
                SetPhotonAndCoronaColour(pxData->m_fR * fScale, pxData->m_fG * fScale, pxData->m_fB * fScale);
            }
        }
        if (!m_uCutsceneControlled) {
            m_uActive = pxData->m_bActive;
        }
        return true;
    }
    case 109: {
        const Asura_Message_AdvancedLight_Create *pxData = (const Asura_Message_AdvancedLight_Create *)pxMessage->m_pData;

        if (!pxData) {
            return true;
        }

        ProcessClientUpdate(pxData, pxMessage->GetSentTime(), true);

        m_fMinTimeOff = pxData->m_fMinTimeOff;
        m_fMaxTimeOff = pxData->m_fMaxTimeOff;
        m_fMinTimeOn = pxData->m_fMinTimeOn;
        m_fMaxTimeOn = pxData->m_fMaxTimeOn;

        float fScale = pxData->m_fBrightness / 255.0f / 2.0f;

        m_fEndColourR = pxData->m_fEndColourR * fScale;
        m_fEndColourG = pxData->m_fEndColourG * fScale;
        m_fEndColourB = pxData->m_fEndColourB * fScale;

        m_fStartColourR = pxData->m_fStartColourR * fScale;
        m_fStartColourG = pxData->m_fStartColourG * fScale;
        m_fStartColourB = pxData->m_fStartColourB * fScale;

        m_fMaxFadeDownDuration = pxData->m_fMaxFadeDownDuration;
        m_fMinFadeDownDuration = pxData->m_fMinFadeDownDuration;
        m_fMaxFadeUpDuration = pxData->m_fMaxFadeUpDuration;
        m_fMinFadeUpDuration = pxData->m_fMinFadeUpDuration;

        m_fMinStartColourTime = pxData->m_fMinStartColourTime;
        m_fMaxStartColourTime = pxData->m_fMaxStartColourTime;
        m_fMinEndColourTime = pxData->m_fMinEndColourTime;
        m_fMaxEndColourTime = pxData->m_fMaxEndColourTime;

        m_fEndRadius = pxData->m_fEndRadius;
        m_fStartRadius = pxData->m_fStartRadius;

        m_fMaxRadiusDownDuration = pxData->m_fMaxRadiusDownDuration;
        m_fMinRadiusDownDuration = pxData->m_fMinRadiusDownDuration;
        m_fMaxRadiusUpDuration = pxData->m_fMaxRadiusUpDuration;
        m_fMinRadiusUpDuration = pxData->m_fMinRadiusUpDuration;

        m_fMinStartRadiusTime = pxData->m_fMinStartRadiusTime;
        m_fMaxStartRadiusTime = pxData->m_fMaxStartRadiusTime;
        m_fMinEndRadiusTime = pxData->m_fMinEndRadiusTime;
        m_fMaxEndRadiusTime = pxData->m_fMaxEndRadiusTime;

        m_uMasterEntity = pxData->m_uMasterEntity;
        m_xOffsetFromMaster = pxData->m_xOffsetFromMaster;
        m_uMasterMarker = pxData->m_uMasterMarker;
        m_uUseMasterOrient = pxData->m_uUseMasterOrient;

        m_uActive = pxData->m_uActive;
        m_uLoopFade = pxData->m_uLoopFade;
        m_uLoopRadius = pxData->m_uLoopRadius;

        if (!m_pxPhoton) {
            m_pxPhoton = Asura_Photon_System::CreatePhoton();
        }
        if (m_pxPhoton) {
            m_pxPhoton->SetPosition(pxData->m_xPosition);
            m_pxPhoton->SetRange(pxData->m_fRange);
            float fScale = pxData->m_fBrightness / 255.0f / 2.0f;
            m_pxPhoton->SetColours(pxData->m_fR * fScale, pxData->m_fG * fScale, pxData->m_fB * fScale);
            m_pxPhoton->SetUseBoundingBox(pxData->m_bUseBoundingBox);
            m_pxPhoton->SetBoundingBox(pxData->m_xBoundingBox);
            m_pxPhoton->SetAsActive(m_uActive);
            m_pxPhoton->SetDontLightEnv(pxData->m_bDontLightEnv);
        }

        UpdateCorona(pxData);
        return true;
    }
    }

    return false;
}

void Asura_ClientEntity_AdvancedLight::Update()
{
    if (IsDead() || IsDestroyed()) {
        return;
    }

    if (!m_pxPhoton) {
        return;
    }

    float fTimeSlice = Asura_Timers::GetGameTimeSlice();

    if (m_uActive) {
        // Strobe: on for a random time between the on limits, off for one between the off limits (-1: always on).
        if (!m_pxPhoton->IsActive() && m_fCurrentStrobeDuration == -1.0f) {
            SetPhotonAndCoronaActive(true);
        }

        m_fStrobeTimer += fTimeSlice;

        if (m_fStrobeTimer > m_fCurrentStrobeDuration && m_fCurrentStrobeDuration != -1.0f) {
            if (m_pxPhoton->IsActive()) {
                m_fCurrentStrobeDuration = Asura_Random::GetFloat(m_fMinTimeOff, m_fMaxTimeOff);
                SetPhotonAndCoronaActive(false);
            } else {
                m_fCurrentStrobeDuration = Asura_Random::GetFloat(m_fMinTimeOn, m_fMaxTimeOn);
                SetPhotonAndCoronaActive(true);
            }

            m_fStrobeTimer = 0.0f;
        }

        if (m_fCurrentStrobeDuration == -1.0f) {
            SetPhotonAndCoronaActive(true);
        }

        // The colour fade.
        if (m_fMinStartColourTime == -1.0f && m_fMaxStartColourTime == -1.0f && m_fMinEndColourTime == -1.0f &&
            m_fMaxEndColourTime == -1.0f) {
            m_eColourFadePhase = FADE_PHASE_NONE;
        } else {
            if (m_eColourFadePhase == FADE_PHASE_NONE) {
                m_eColourFadePhase = FADE_PHASE_ATSTART;
            }

            m_fFadeTimer += fTimeSlice;

            if (m_eColourFadePhase == FADE_PHASE_DOWN && m_fCurrentFadeDuration > 0.0f) {
                float fFadePercent = m_fFadeTimer / m_fCurrentFadeDuration;
                if (fFadePercent > 1.0f) fFadePercent = 1.0f;
                float fRed = m_fStartColourR + fFadePercent * (m_fEndColourR - m_fStartColourR);
                float fGreen = m_fStartColourG + fFadePercent * (m_fEndColourG - m_fStartColourG);
                float fBlue = m_fStartColourB + fFadePercent * (m_fEndColourB - m_fStartColourB);

                SetPhotonAndCoronaColour(fRed, fGreen, fBlue);
            } else if (m_eColourFadePhase == FADE_PHASE_UP && m_fCurrentFadeDuration > 0.0f) {
                float fFadePercent = m_fFadeTimer / m_fCurrentFadeDuration;
                if (fFadePercent > 1.0f) fFadePercent = 1.0f;
                float fRed = m_fEndColourR + fFadePercent * (m_fStartColourR - m_fEndColourR);
                float fGreen = m_fEndColourG + fFadePercent * (m_fStartColourG - m_fEndColourG);
                float fBlue = m_fEndColourB + fFadePercent * (m_fStartColourB - m_fEndColourB);

                SetPhotonAndCoronaColour(fRed, fGreen, fBlue);
            }

            if (m_fFadeTimer > m_fCurrentFadeDuration && m_fCurrentFadeDuration != -1.0f) {
                switch (m_eColourFadePhase) {
                case FADE_PHASE_UP:
                    m_eColourFadePhase = FADE_PHASE_ATSTART;
                    m_fCurrentFadeDuration = Asura_Random::GetFloat(m_fMinStartColourTime, m_fMaxStartColourTime);
                    break;
                case FADE_PHASE_DOWN:
                    m_eColourFadePhase = FADE_PHASE_ATEND;
                    m_fCurrentFadeDuration = Asura_Random::GetFloat(m_fMinEndColourTime, m_fMaxEndColourTime);
                    break;
                case FADE_PHASE_ATSTART:
                    m_eColourFadePhase = FADE_PHASE_DOWN;
                    m_fCurrentFadeDuration = Asura_Random::GetFloat(m_fMinFadeDownDuration, m_fMaxFadeDownDuration);
                    break;
                case FADE_PHASE_ATEND:
                    if (m_uLoopFade) {
                        m_eColourFadePhase = FADE_PHASE_UP;
                        m_fCurrentFadeDuration = Asura_Random::GetFloat(m_fMinFadeUpDuration, m_fMaxFadeUpDuration);
                    }
                    break;
                }

                m_fFadeTimer = 0.0f;
            }
        }

        // The radius fade.
        if (m_fMinStartRadiusTime == -1.0f && m_fMaxStartRadiusTime == -1.0f && m_fMinEndRadiusTime == -1.0f &&
            m_fMaxEndRadiusTime == -1.0f) {
            m_eRadiusPhase = FADE_PHASE_NONE;
        } else {
            if (m_eRadiusPhase == FADE_PHASE_NONE) {
                m_eRadiusPhase = FADE_PHASE_ATSTART;
            }

            m_fRadiusTimer += fTimeSlice;

            if (m_eRadiusPhase == FADE_PHASE_DOWN && m_fCurrentRadiusDuration > 0.0f) {
                float fFadePercent = m_fRadiusTimer / m_fCurrentRadiusDuration;
                if (fFadePercent > 1.0f) fFadePercent = 1.0f;
                m_pxPhoton->SetRange(m_fStartRadius + fFadePercent * (m_fEndRadius - m_fStartRadius));
            } else if (m_eRadiusPhase == FADE_PHASE_UP && m_fCurrentRadiusDuration > 0.0f) {
                float fFadePercent = m_fRadiusTimer / m_fCurrentRadiusDuration;
                if (fFadePercent > 1.0f) fFadePercent = 1.0f;
                m_pxPhoton->SetRange(m_fEndRadius + fFadePercent * (m_fStartRadius - m_fEndRadius));
            }

            if (m_fRadiusTimer > m_fCurrentRadiusDuration && m_fCurrentRadiusDuration != -1.0f) {
                switch (m_eRadiusPhase) {
                case FADE_PHASE_UP:
                    m_eRadiusPhase = FADE_PHASE_ATSTART;
                    m_fCurrentRadiusDuration = Asura_Random::GetFloat(m_fMinStartRadiusTime, m_fMaxStartRadiusTime);
                    break;
                case FADE_PHASE_DOWN:
                    m_eRadiusPhase = FADE_PHASE_ATEND;
                    m_fCurrentRadiusDuration = Asura_Random::GetFloat(m_fMinEndRadiusTime, m_fMaxEndRadiusTime);
                    break;
                case FADE_PHASE_ATSTART:
                    m_eRadiusPhase = FADE_PHASE_DOWN;
                    m_fCurrentRadiusDuration = Asura_Random::GetFloat(m_fMinRadiusDownDuration, m_fMaxRadiusDownDuration);
                    break;
                case FADE_PHASE_ATEND:
                    if (m_uLoopRadius) {
                        m_eRadiusPhase = FADE_PHASE_UP;
                        m_fCurrentRadiusDuration = Asura_Random::GetFloat(m_fMinRadiusUpDuration, m_fMaxRadiusUpDuration);
                    }
                    break;
                }

                m_fRadiusTimer = 0.0f;
            }
        }
    } else {
        SetPhotonAndCoronaActive(false);
    }

    // Following the master.
    if (m_uMasterEntity != 999) {
        Asura_ClientEntity_PhysicalObject *pxMaster = Asura_ClientEntity_PhysicalObject::FindEntity(m_uMasterEntity);
        if (pxMaster) {
            const Asura_Vector_3 &xCurrentPosition = *GetCurrentPosition();
            Asura_Vector_3 xPosition = xCurrentPosition;
            Asura_Matrix_3x3 xOrientation = *GetCurrentOrientation();

            if (m_uMasterMarker) {
                pxMaster->m_xShapeInstance.GetMarkerLocationFromHash(m_uMasterMarker, &xPosition,
                                                                     m_uUseMasterOrient ? &xOrientation : 0, true, -1);
            } else {
                xPosition = m_xOffsetFromMaster;
                if (m_uUseMasterOrient) {
                    xPosition = xPosition * *pxMaster->GetCurrentOrientation();
                    xPosition = *pxMaster->GetCurrentPosition() + xPosition;
                    xOrientation = *pxMaster->GetCurrentOrientation();
                } else {
                    xPosition = *pxMaster->GetCurrentPosition() + m_xOffsetFromMaster;
                }
            }

            TeleportTo(xPosition, xOrientation);
            m_xShapeInstance.SetNewPosAndOri(xPosition, xOrientation);

            if (HasCorona()) {
                Asura_Corona_System::s_xHandler.SetPosition(m_iCoronaHandle, xPosition);
            }
        }
    }

    m_pxPhoton->SetPosition(m_xCurrentPosition);
}

void Asura_ClientEntity_AdvancedLight::ClientSideActivate(bool bActive)
{
    m_uActive = bActive;
    SetPhotonAndCoronaActive(bActive);
}

void Asura_ClientEntity_AdvancedLight::SetPositionAndOrientation(const Asura_Vector_3 &xPos, const Asura_Matrix_3x3 &xMat)
{
    TeleportTo(xPos, xMat);
    m_xShapeInstance.SetNewPosAndOri(xPos, xMat);
    if (m_pxPhoton) {
        m_pxPhoton->SetPosition(xPos);
    }
    if (HasCorona()) {
        Asura_Corona_System::s_xHandler.SetPosition(m_iCoronaHandle, xPos);
    }
}
