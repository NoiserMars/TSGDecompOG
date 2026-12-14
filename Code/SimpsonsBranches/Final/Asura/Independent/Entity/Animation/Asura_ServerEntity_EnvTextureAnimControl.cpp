// Environment texture animation controller: server entity driving an environment texture animation. A
// texture-animation message changes its sequence and / or speed. Client update carries the animation, speed in
// hundredths and sequence. Chunk version 1 adds the server entity data before the controller's.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_ServerEntity_EnvTextureAnimControl.h"
#include "Asura_TextureAnimation.h"   // Asura_Message_TextureAnimation
#include "Asura_Message.h"
#include "Asura_Network.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Asura_ServerEntity_EnvTextureAnimControl::Asura_ServerEntity_EnvTextureAnimControl(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), m_uAnimHash(0), m_uSequence(0), m_fSpeed(1.0f)
{
    Classification = AsuraEntityClass_EnvTextureAnimControl;
    SetAlwaysUpdateClient(false);
}

void Asura_ServerEntity_EnvTextureAnimControl::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    int iVersion = *(const int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(int);
    if (iVersion >= 1)
        Asura_Entity_Server::InitialiseFromChunkBuffer(pcChunkBuffer);
    m_uAnimHash = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_uSequence = *(const unsigned int *)pcChunkBuffer;
    pcChunkBuffer += sizeof(unsigned int);
    m_fSpeed = *(const float *)pcChunkBuffer;
    pcChunkBuffer += sizeof(float);
}

void Asura_ServerEntity_EnvTextureAnimControl::FillInChunkBuffer(char *&pcChunkBuffer)
{
    *(int *)pcChunkBuffer = 1;
    pcChunkBuffer += sizeof(int);
    Asura_Entity_Server::FillInChunkBuffer(pcChunkBuffer);
    *(unsigned int *)pcChunkBuffer = m_uAnimHash;
    pcChunkBuffer += sizeof(unsigned int);
    *(unsigned int *)pcChunkBuffer = m_uSequence;
    pcChunkBuffer += sizeof(unsigned int);
    *(float *)pcChunkBuffer = m_fSpeed;
    pcChunkBuffer += sizeof(float);
}

int Asura_ServerEntity_EnvTextureAnimControl::GetChunkBufferSize()
{
    return Asura_Entity_Server::GetChunkBufferSize() + 4 * sizeof(int);
}

bool Asura_ServerEntity_EnvTextureAnimControl::HandleMessage(const Asura_Message *pxMessage)
{
    if (!pxMessage)
        return false;
    if ((int)pxMessage->m_usMsgID == ASURA_MSG_TEXTUREANIMATION) {
        const Asura_Message_TextureAnimation *pxData = (const Asura_Message_TextureAnimation *)pxMessage->m_pData;
        if (pxData->m_bChangeSequence)
            m_uSequence = pxData->m_uSequence;
        if (pxData->m_bChangeSpeed)
            m_fSpeed = pxData->m_fSpeed;
        RequestClientUpdate();
        return true;
    }
    return Asura_Entity_Server::HandleMessage(pxMessage);
}

void Asura_ServerEntity_EnvTextureAnimControl::MakeClientUpdateMessage()
{
    if (!m_uAnimHash)
        return;
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_ENVTEXTUREANIMATION, sizeof(Asura_Message_EnvironmentTextureAnimation), 0, 0);
    Asura_Message_EnvironmentTextureAnimation *pxData = (Asura_Message_EnvironmentTextureAnimation *)pxMessage->m_pData;
    pxData->m_uAnimHash = m_uAnimHash;
    float fSpeed = 100.0f * m_fSpeed;
    pxData->m_sSpeed = (int)(fSpeed > 0.0f ? 0.5f + fSpeed : fSpeed - 0.5f);
    pxData->m_ucSequence = m_uSequence;
    pxMessage->To = ASURA_GUID_ALL_CLIENTMACHINES;
    pxMessage->From = Guid;
    Asura_Network::Send(pxMessage, true, true);
}
