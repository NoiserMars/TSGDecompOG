// Server destructible light: static, destructible physics object (classification 9). Chunk sets colour, range,
// brightness, bounding box and corona. The client update (message 91) sends those plus the physical object's state,
// guaranteed once the light has no health.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"
#include "Asura_Chunk_Stream.h"
#include "Asura_ServerEntity_DestructibleLight.h"
#include "Asura_PhysicalObject_Message.h"
#include "Asura_Network.h"
#include "Asura_Message.h"
#include "Asura_CodeFreeStatement.h"
#include "Asura_Entity_Classification.h"
#include "Asura_Guid.h"

// One per engine file; its ctor makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

template <> inline Asura_Hashed_List<Asura_ServerEntity_DestructibleLight>::Asura_Hashed_List(
    const unsigned int uLog2HashSize)
{
    m_uHashSize = 1 << uLog2HashSize;
    m_ppxHeadOfList = new Asura_Hashed_Node<Asura_ServerEntity_DestructibleLight> *[m_uHashSize];
    for (unsigned int i = 0; i < m_uHashSize; ++i) m_ppxHeadOfList[i] = 0;
    m_uNumIterationsInProgress = 0;
}
template <> inline Asura_Hashed_List<Asura_ServerEntity_DestructibleLight>::~Asura_Hashed_List()
{
    delete[] m_ppxHeadOfList;
}

Asura_Hashed_List<Asura_ServerEntity_DestructibleLight> Asura_ServerEntity_DestructibleLight::s_xList;

Asura_ServerEntity_DestructibleLight::Asura_ServerEntity_DestructibleLight()
    : Asura_Entity_Server(999), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      m_fRange(8.0f), m_fR(128.0f), m_fG(128.0f), m_fB(128.0f), m_fBrightness(1.0f)
{
    Classification = AsuraEntityClass_DestructibleLight;
    m_bIsDestructible = true;
    m_uDestructibleLightFlags = 0;

    SetHealth(1.0f);

    m_fCoronaRadius = 0.5f;
    m_uCoronaTexture = 0;

    m_bUseBoundingBox = false;
    m_xBoundingBox.MinX = 0.0f;
    m_xBoundingBox.MaxX = 0.0f;
    m_xBoundingBox.MinY = 0.0f;
    m_xBoundingBox.MaxY = 0.0f;
    m_xBoundingBox.MinZ = 0.0f;
    m_xBoundingBox.MaxZ = 0.0f;

    s_xList.AddToList(this);

    SetupPhysicsObject(ASURA_PHYSICS_OBJECT_STATIC, true);

    if (m_pxDynamicObject) {
        m_pxDynamicObject->SetIgnore(true);
    }
}

Asura_ServerEntity_DestructibleLight::~Asura_ServerEntity_DestructibleLight()
{
    s_xList.RemoveFromList(this);
}

void Asura_ServerEntity_DestructibleLight::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    // DOES_NOTHING: statements compiled out of the release build; they keep FillInChunkBuffer calling this function.
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    ASURA_CODE_FREE_STATEMENT;
    xStream << 5;
    xStream << m_fR;
    xStream << m_fG;
    xStream << m_fB;
    xStream << m_fRange;
    xStream << m_fBrightness;
    xStream << m_xBoundingBox;
    xStream << m_fCoronaRadius;
    xStream << m_uCoronaTexture;
    xStream << m_uDestructibleLightFlags;
}

void Asura_ServerEntity_DestructibleLight::FillInChunkBuffer(char *&pcChunkBuffer)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    Asura_ServerEntity_DestructibleLight::WriteToChunkStream(xStream);
}

void Asura_ServerEntity_DestructibleLight::ReadFromChunkStream(Asura_Chunk_Stream &xStream)
{
    int iVersion;
    xStream >> iVersion;
    if (iVersion >= 4 && iVersion <= 5) {
        ChunkData xData;
        xStream >> xData.m_fR;
        xStream >> xData.m_fG;
        xStream >> xData.m_fB;
        xStream >> xData.m_fRange;
        xStream >> xData.m_fBrightness;
        xStream >> xData.m_xBoundingBox;
        xStream >> xData.m_fCoronaRadius;
        xStream >> xData.m_uCoronaTexture;
        xStream >> xData.m_uFlags;

        m_fR = xData.m_fR;
        m_fG = xData.m_fG;
        m_fB = xData.m_fB;
        m_fBrightness = xData.m_fBrightness;
        m_fRange = xData.m_fRange;
        m_xBoundingBox = xData.m_xBoundingBox;

        m_bHasCorona = xData.m_bHasCorona;
        m_bUseBoundingBox = xData.m_bUseBoundingBox;
        m_bCorona_DontFadeWithDistance = xData.m_bCorona_DontFadeWithDistance;
        if (iVersion >= 5)
            m_bDontLightEnv = xData.m_bDontLightEnv;

        m_fCoronaRadius = xData.m_fCoronaRadius;
        m_uCoronaTexture = xData.m_uCoronaTexture;
    }
    // No collisions when the light has neither a shape nor a skin.
    unsigned int uFileID = m_uSkinID == 0 ? m_uFileID : 0;
    SetNoCollisionsFlag(uFileID == 0 && m_uSkinID == 0);
}

void Asura_ServerEntity_DestructibleLight::InitialiseFromChunkBuffer(const char *&pcChunkBuffer)
{
    Asura_Chunk_ChunkBuffer_Stream xStream(pcChunkBuffer);
    Asura_ServerEntity_DestructibleLight::ReadFromChunkStream(xStream);
}

void Asura_ServerEntity_DestructibleLight::MakeClientUpdateMessage()
{
    Asura_Message *pxMessage = Asura_Network::CreateMessage(ASURA_MSG_CLIENTUPDATE, sizeof(Asura_Message_DestructibleLight_ClientUpdate),
                                                            GetClassification(), 0);
    if (pxMessage) {
        Asura_Message_DestructibleLight_ClientUpdate *pxData =
            (Asura_Message_DestructibleLight_ClientUpdate *)pxMessage->m_pData;
        pxData->FillDestructibleLight(this);
        if (pxData->m_fHealth == 0.0f) {
            pxMessage->m_bGuaranteed = true;
        }
        Send(pxMessage, ASURA_GUID_MY_CLIENT_ENTITIES);
    }
}

void Asura_Message_DestructibleLight_ClientUpdate::FillDestructibleLight(const Asura_ServerEntity_DestructibleLight *pxObject)
{
    FillPhysics(pxObject);

    m_fRange = pxObject->m_fRange;
    m_fR = pxObject->m_fR; m_fG = pxObject->m_fG; m_fB = pxObject->m_fB;
    m_bHasCorona = pxObject->m_bHasCorona;
    m_fBrightness = pxObject->m_fBrightness;
    m_xBoundingBox = pxObject->m_xBoundingBox;
    m_bUseBoundingBox = pxObject->m_bUseBoundingBox;
    m_fCoronaRadius = pxObject->m_fCoronaRadius;
    m_uCoronaTexture = pxObject->m_uCoronaTexture;
    m_bCorona_DontFadeWithDistance = pxObject->m_bCorona_DontFadeWithDistance;
    m_bDontLightEnv = pxObject->m_bDontLightEnv;
}
