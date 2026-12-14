// TSG half of the server advanced (strobing / fading) light. The engine advanced light (virtual base) does the work;
// the TSG destructible light adds its own state. Chunk record: version word (0), then the engine light's record and
// the TSG destructible light's. No chunk buffer of its own. On death the entity and its clients are destroyed
// outright.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Simp_ServerEntity_AdvancedLight.h"
#include "Asura_Chunk_Stream.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Virtual bases get the Guid, bounding-box index -1 and a dynamics block (the two lights use their default ctors),
// and the TSG destructible light gets the invalid Guid (999).
Simp_ServerEntity_AdvancedLight::Simp_ServerEntity_AdvancedLight(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_DestructibleLight(999)
{
}

// Updates the engine light, then the TSG destructible light.
void Simp_ServerEntity_AdvancedLight::Update()
{
    Asura_ServerEntity_AdvancedLight::Update();
    Simp_ServerEntity_DestructibleLight::Update();
}

// Engine light handles its messages first, same as on the client.
bool Simp_ServerEntity_AdvancedLight::HandleMessage(const Asura_Message *pxMsg)
{
    return Asura_ServerEntity_AdvancedLight::HandleMessage(pxMsg) || Simp_ServerEntity_DestructibleLight::HandleMessage(pxMsg);
}

// Destroys the light and its clients outright.
void Simp_ServerEntity_AdvancedLight::MakeDead()
{
    SetThisAndClientsAsDestroyed();
}

// Saves the version word, the engine light's record, then the TSG destructible light's.
void Simp_ServerEntity_AdvancedLight::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0u;

    Asura_ServerEntity_AdvancedLight::WriteToChunkStream(xStream);
    Simp_ServerEntity_DestructibleLight::WriteToChunkStream(xStream);
}

// Skips the version word, then reads the two records.
void Simp_ServerEntity_AdvancedLight::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    pcChunkBfr += sizeof(unsigned int);

    Asura_ServerEntity_AdvancedLight::InitialiseFromChunkBuffer(pcChunkBfr);
    Simp_ServerEntity_DestructibleLight::InitialiseFromChunkBuffer(pcChunkBfr);
}

bool Simp_ServerEntity_AdvancedLight::IsFilledFromChunkBuffer() const
{
    return false;
}

void Simp_ServerEntity_AdvancedLight::FillInChunkBuffer(char *&)
{
}

int Simp_ServerEntity_AdvancedLight::GetChunkBufferSize()
{
    return 0;
}

// Sends the engine light's client update.
void Simp_ServerEntity_AdvancedLight::MakeClientUpdateMessage()
{
    Asura_ServerEntity_AdvancedLight::MakeClientUpdateMessage();
}

// Creates a light for the GUID and fills it from the level chunk.
void Simp_ServerEntity_AdvancedLight::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_AdvancedLight *pxLight = new Simp_ServerEntity_AdvancedLight(uGUID);
    if (pxLight)
    {
        pxLight->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}
