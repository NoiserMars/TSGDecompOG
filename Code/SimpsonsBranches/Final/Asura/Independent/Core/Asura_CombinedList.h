#ifndef ASURA_COMBINEDLIST_H
#define ASURA_COMBINEDLIST_H

// Hashed list + classified list over the same objects. Used for the server, client and renderable entity lists,
// with GUID lookups over them.
#include "Asura_HashedList.h"
#include "Asura_ClassifiedList.h"

// Objects kept in a hashed list (lookup by GUID) and a classified list (iteration by classification).
template <class T> class Asura_Combined_List {
public:
    Asura_Hashed_List<T> m_xHashedList;         // 0x00
    Asura_Classified_List<T> m_xClassifiedList; // 0x0C
    Asura_Combined_List(const unsigned int uLog2HashSize) : m_xHashedList(uLog2HashSize) {}
    ~Asura_Combined_List() {}
    void AddToList(T *object)
    {
        m_xHashedList.AddToList(object);
        m_xClassifiedList.AddToList(object);
    }
    void RemoveFromList(T *object)
    {
        m_xHashedList.RemoveFromList(object);
        m_xClassifiedList.RemoveFromList(object);
    }
    // Finds an object by GUID; destroyed objects only when asked.
    T *FindObject(unsigned int uGuid, bool bIncludeDestroyed) const
    {
        return m_xHashedList.FindObject(uGuid, bIncludeDestroyed);
    }
    // Classified list, for iterating over every object.
    Asura_Classified_List<T> *GetList() { return &m_xClassifiedList; }
};

// Finds a live client entity by GUID (999 is no entity).
#include "Asura_Entity_Renderable.h"
inline Asura_Entity_Client *Asura_Entity_Client::FindEntity(unsigned int guid)
{
    Asura_Entity_Client *entity;
    Asura_Hashed_Node<Asura_Entity_Client> *node;
    if (guid == 999) return 0;
    for (node = s_xList.m_xHashedList.m_ppxHeadOfList[guid & (s_xList.m_xHashedList.m_uHashSize - 1)]; node;
         node = node->m_pxNext) {
        entity = node->m_pxObject;
        if (guid == entity->GetGuid() && !entity->IsDestroyed() && !node->m_bDeleted)
            return entity;
    }
    return 0;
}

// Finds a client entity by GUID; destroyed ones only when asked.
inline Asura_Entity_Client *Asura_Entity_Client::FindObject(unsigned int uGuid, bool bIncludeDestroyed)
{
    return s_xList.FindObject(uGuid, bIncludeDestroyed);
}
// The list of every client entity.
inline Asura_Classified_List<Asura_Entity_Client> *Asura_Entity_Client::GetList()
{
    return s_xList.GetList();
}
// Deletes every client entity.
inline void Asura_Entity_Client::DestroyAllEntities()
{
    Asura_Classified_List_Deleter_It<Asura_Entity_Client> xIt(GetList());
    while (!xIt.Done()) xIt.DeleteCurrent();
}
// The list of every renderable entity.
inline Asura_Classified_List<Asura_Entity_Renderable> *Asura_Entity_Renderable::GetList()
{
    return s_xList.GetList();
}

// Finds a live renderable entity by GUID.
inline Asura_Entity_Renderable *Asura_Entity_Renderable::FindEntity(unsigned int uGuid)
{
    Asura_Entity_Renderable *entity;
    Asura_Hashed_Node<Asura_Entity_Renderable> *node;
    if (uGuid == ASURA_GUID_UNREGISTERED) return 0;
    for (node = s_xList.m_xHashedList.m_ppxHeadOfList[uGuid & (s_xList.m_xHashedList.m_uHashSize - 1)]; node;
         node = node->m_pxNext) {
        entity = node->m_pxObject;
        if (uGuid == entity->GetGuid() && !entity->IsDestroyed() && !node->m_bDeleted)
            return entity;
    }
    return 0;
}

// Finds a live server entity by GUID.
#include "Asura_Entity_Server.h"
#include "Asura_Guid.h"
inline Asura_Entity_Server *Asura_Entity_Server::FindEntity(unsigned int guid)
{
    Asura_Entity_Server *entity;
    Asura_Hashed_Node<Asura_Entity_Server> *node;
    if (guid == 999) return 0;
    for (node = s_xList.m_xHashedList.m_ppxHeadOfList[guid & (s_xList.m_xHashedList.m_uHashSize - 1)]; node;
         node = node->m_pxNext) {
        entity = node->m_pxObject;
        if (guid == entity->GetGuid() && !entity->IsDestroyed() && !node->m_bDeleted)
            return entity;
    }
    return 0;
}
// The list of every server entity.
inline Asura_Classified_List<Asura_Entity_Server> *Asura_Entity_Server::GetList()
{
    return s_xList.GetList();
}
// Deletes every server entity.
inline void Asura_Entity_Server::DestroyAllEntities()
{
    Asura_Classified_List_Deleter_It<Asura_Entity_Server> xIt(GetList());
    while (!xIt.Done()) xIt.DeleteCurrent();
}

#endif
