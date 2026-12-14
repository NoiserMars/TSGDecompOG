// TSG half of the server destructible light. The engine light (a virtual base) does the work, the TSG physics object
// adds its own state, and the light never collides. Chunk record is a version word (0) ahead of the engine light's
// record. No chunk buffer of its own.
#include "Asura_MemoryManagement_System.h"
#include "Asura_Platform_MemoryManagement.h"   // the inline operator new / delete (malloc / free)
#include "Simp_ServerEntity_DestructibleLight.h"
#include "Asura_Chunk_Stream.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

// Virtual bases get the Guid, bounding-box index -1 and a dynamics block (the engine light uses its default ctor).
// The TSG physics object gets the invalid Guid (999) and a dynamics block. Then the light is made non-colliding.
Simp_ServerEntity_DestructibleLight::Simp_ServerEntity_DestructibleLight(unsigned int uGuid)
    : Asura_Entity_Server(uGuid), Asura_ServerEntity_PhysicalObject(-1), Asura_ServerEntity_PhysicsObject(true),
      Simp_ServerEntity_PhysicsObject(999, true)
{
    SetNoCollisionsFlag(true);
}

// Updates the engine light (a no-op), then the TSG physics object.
void Simp_ServerEntity_DestructibleLight::Update()
{
    Asura_ServerEntity_DestructibleLight::Update();
    Simp_ServerEntity_PhysicsObject::Update();
}

// The light handles its own messages first, same as on the client. The engine light handles none.
bool Simp_ServerEntity_DestructibleLight::HandleMessage(const Asura_Message *pxMsg)
{
    return Asura_ServerEntity_DestructibleLight::HandleMessage(pxMsg) || Simp_ServerEntity_PhysicsObject::HandleMessage(pxMsg);
}

// Saves the version word, the engine light's record, then the physics object's.
void Simp_ServerEntity_DestructibleLight::WriteToChunkStream(Asura_Chunk_Stream &xStream) const
{
    xStream << 0u;

    Asura_ServerEntity_DestructibleLight::WriteToChunkStream(xStream);
    Simp_ServerEntity_PhysicsObject::WriteToChunkStream(xStream);
}

// Skips the version word, then reads the two records.
void Simp_ServerEntity_DestructibleLight::InitialiseFromChunkBuffer(const char *&pcChunkBfr)
{
    pcChunkBfr += sizeof(unsigned int);

    Asura_ServerEntity_DestructibleLight::InitialiseFromChunkBuffer(pcChunkBfr);
    Simp_ServerEntity_PhysicsObject::InitialiseFromChunkBuffer(pcChunkBfr);
}

bool Simp_ServerEntity_DestructibleLight::IsFilledFromChunkBuffer() const
{
    return false;
}

void Simp_ServerEntity_DestructibleLight::FillInChunkBuffer(char *&)
{
}

int Simp_ServerEntity_DestructibleLight::GetChunkBufferSize()
{
    return 0;
}

// Sends the engine light's client update.
void Simp_ServerEntity_DestructibleLight::MakeClientUpdateMessage()
{
    Asura_ServerEntity_DestructibleLight::MakeClientUpdateMessage();
}

// Creates a light for the GUID and fills it from the level chunk.
void Simp_ServerEntity_DestructibleLight::CreateFromChunkBuffer(unsigned int uGUID, const char *&pcChunkBfr)
{
    Simp_ServerEntity_DestructibleLight *pxLight = new Simp_ServerEntity_DestructibleLight(uGUID);
    if (pxLight)
    {
        pxLight->InitialiseFromChunkBuffer(pcChunkBfr);
    }
}
