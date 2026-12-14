#ifndef ASURA_ENTITY_H
#define ASURA_ENTITY_H

// Entity base shared by server and client entities.
class Asura_Message;
//-----------------------------------------------------------------------------
// Purpose: Base of every entity: GUID, classification, flags.
//-----------------------------------------------------------------------------
// Top flag bit set = destroyed.
class Asura_Entity {
    // The entity system deletes the entities in its destroy list.
    friend class Asura_Entity_System;
public:
    Asura_Entity();
protected:
    virtual ~Asura_Entity();
public:
    virtual void SetAsDestroyed();
    virtual bool HandleMessage(const Asura_Message *pxMessage);
    virtual void Update();
    virtual bool AllowOverwriteOnLoad() const;
    bool IsDestroyed() const;
protected:
    void Send(Asura_Message *pxMessage, unsigned int uToGuid) const;
public:
    unsigned int GetGuid() const { return Guid; }
    unsigned short GetClassification() const;
    unsigned int Guid; // 0x04
    union {
        unsigned int m_uClassificationAndFlags; // 0x08 classification and flags as one word
        struct { unsigned short m_usClassification, m_usFlags; };
        unsigned short Classification; // 0x08
    };
};
typedef char AsuraEntityBaseSize[sizeof(Asura_Entity) == 12 ? 1 : -1];
inline bool Asura_Entity::IsDestroyed() const { return (m_uClassificationAndFlags >> 15) & 1; }
inline unsigned short Asura_Entity::GetClassification() const { return m_usClassification; }
#endif
