#ifndef ASURA_CLASSIFIED_LIST_H
#define ASURA_CLASSIFIED_LIST_H

// Classified list: objects grouped by classification, ascending; objects with no classification yet sit in a
// separate list. Nodes come from the classified-list system's pools.
class Asura_Entity_Client;

// Classified list node (one object). Deleted nodes are only marked while an iteration is in progress.
template <class T> struct Asura_Classified_Node {
    T *m_pxObject;                   // 0x00
    Asura_Classified_Node *m_pxNext; // 0x04
    bool m_bDeleted;                 // 0x08
};
// Classification group + its object list.
template <class T> struct Asura_Classification_Node {
    unsigned int m_uClassification;               // 0x00
    Asura_Classification_Node *m_pxNext;          // 0x04
    Asura_Classified_Node<T> *m_pxClassifiedList; // 0x08
};
#include "Asura_ClassifiedList_System.h"
//-----------------------------------------------------------------------------
// Purpose: Objects grouped by classification.
//-----------------------------------------------------------------------------
template <class T> class Asura_Classified_List {
public:
    Asura_Classification_Node<T> *m_pxClassificationList; // 0x00
    Asura_Classified_Node<T> *m_pxUnclassifiedList;       // 0x04
    unsigned int m_uNumIterationsInProgress;              // 0x08
    Asura_Classified_List()
    {
        m_pxUnclassifiedList = 0;
        m_pxClassificationList = 0;
        m_uNumIterationsInProgress = 0;
    }
    ~Asura_Classified_List();
    // Finds the group for a classification; inserts a new one in order if there is none.
    Asura_Classification_Node<T> *GetClassificationNode(unsigned int classification) {
        Asura_Classification_Node<T> *group = m_pxClassificationList;
        if (!group) goto prepend;
        if (group->m_uClassification > classification) {
prepend:
            group = static_cast<Asura_Classification_Node<T> *>(Asura_ClassifiedList_System::AllocateClassificationNode());
            group->m_uClassification = classification;
            group->m_pxClassifiedList = 0;
            group->m_pxNext = m_pxClassificationList;
            m_pxClassificationList = group;
        } else {
            Asura_Classification_Node<T> *prior = 0;
            while (group) {
                if (group->m_uClassification >= classification) break;
                prior = group;
                group = group->m_pxNext;
            }
            if (!group) goto insert;
            if (group->m_uClassification > classification) {
insert:
                group = static_cast<Asura_Classification_Node<T> *>(Asura_ClassifiedList_System::AllocateClassificationNode());
                group->m_pxClassifiedList = 0;
                if (prior) {
                    group->m_pxNext = prior->m_pxNext;
                    prior->m_pxNext = group;
                } else {
                    group->m_pxNext = m_pxClassificationList;
                    m_pxClassificationList = group;
                }
                group->m_uClassification = classification;
            }
        }
        return group;
    }
    // Moves every object that now has a classification from the unclassified list into its group.
    void ClassifyList() {
        Asura_Classified_Node<T> *node = m_pxUnclassifiedList;
        m_pxUnclassifiedList = 0;
        Asura_Classified_Node<T> *previous = 0;
        Asura_Classified_Node<T> *next;
        unsigned int classification;
        while (node) {
            classification = node->m_pxObject->GetClassification();
            next = node->m_pxNext;
            if (classification) {
                Asura_Classification_Node<T> *group = GetClassificationNode(classification);
                node->m_pxNext = group->m_pxClassifiedList;
                group->m_pxClassifiedList = node;
            } else {
                if (previous) previous->m_pxNext = node;
                else m_pxUnclassifiedList = node;
                previous = node;
            }
            node = next;
        }
    }
    // NOTE: the destroyed test is a separate helper so the entity's inline copies come out in the original's order.
    static bool IsLive(T *object) { return !object->IsDestroyed(); }
    // Finds a live object by GUID (999 is no entity), searching every group and then the unclassified list.
    T *FindEntity(unsigned int guid) {
        T *object;
        if (guid == 999) return 0;
        ClassifyList();
        for (Asura_Classification_Node<T> *group = m_pxClassificationList; group; group = group->m_pxNext)
            for (Asura_Classified_Node<T> *node = group->m_pxClassifiedList; node; node = node->m_pxNext)
                if (!node->m_bDeleted) {
                    object = node->m_pxObject;
                    if (guid == object->Guid)
                        if (IsLive(object)) return object;
                }
        for (Asura_Classified_Node<T> *node = m_pxUnclassifiedList; node; node = node->m_pxNext)
            if (!node->m_bDeleted) {
                object = node->m_pxObject;
                if (guid == object->Guid)
                    if (IsLive(object)) return object;
            }
        return 0;
    }
    // Adds an object to the unclassified list. During an iteration, an object still in its group (marked deleted) is
    // only unmarked.
    void AddToList(T *object)
    {
        ClassifyList();
        if (m_uNumIterationsInProgress) {
            unsigned int classification = object->GetClassification();
            Asura_Classification_Node<T> *group = m_pxClassificationList;
            while (group) {
                if (group->m_uClassification >= classification) break;
                group = group->m_pxNext;
            }
            if (group && group->m_uClassification == classification) {
                Asura_Classified_Node<T> *node = group->m_pxClassifiedList;
                while (node && node->m_pxObject != object) node = node->m_pxNext;
                if (node && !node->m_pxObject->IsDestroyed()) {
                    node->m_bDeleted = false;
                    return;
                }
            }
        }
        Asura_Classified_Node<T> *node = static_cast<Asura_Classified_Node<T> *>(Asura_ClassifiedList_System::AllocateClassifiedNode());
        node->m_pxNext = m_pxUnclassifiedList;
        node->m_pxObject = object;
        node->m_bDeleted = false;
        m_pxUnclassifiedList = node;
    }
    // Removes an object from its group (during an iteration only marked deleted; an emptied group is freed), else from
    // the unclassified list.
    void RemoveFromList(const T *object)
    {
        unsigned int classification = object->GetClassification();
        Asura_Classified_Node<T> *previous;
        Asura_Classification_Node<T> *previousGroup;
        Asura_Classification_Node<T> *group;
        previousGroup = 0;
        group = m_pxClassificationList;
        while (group) {
            if (group->m_uClassification >= classification) break;
            previousGroup = group;
            group = group->m_pxNext;
        }
        if (group) {
            previous = 0;
            Asura_Classified_Node<T> *node = group->m_pxClassifiedList;
            while (node && node->m_pxObject != object) {
                previous = node;
                node = node->m_pxNext;
            }
            if (node) {
                if (m_uNumIterationsInProgress) {
                    node->m_bDeleted = true;
                    return;
                }
                if (previous) {
                    previous->m_pxNext = node->m_pxNext;
                } else if (node->m_pxNext) {
                    group->m_pxClassifiedList = node->m_pxNext;
                } else {
                    if (previousGroup) previousGroup->m_pxNext = group->m_pxNext;
                    else m_pxClassificationList = group->m_pxNext;
                    Asura_ClassifiedList_System::FreeClassificationNode(group);
                }
                Asura_ClassifiedList_System::FreeClassifiedNode(node);
                return;
            }
        }
        Asura_Classified_Node<T> *previousUnclassified = 0;
        Asura_Classified_Node<T> *unclassified = m_pxUnclassifiedList;
        while (unclassified && unclassified->m_pxObject != object) {
            previousUnclassified = unclassified;
            unclassified = unclassified->m_pxNext;
        }
        if (unclassified) {
            if (previousUnclassified) previousUnclassified->m_pxNext = unclassified->m_pxNext;
            else m_pxUnclassifiedList = unclassified->m_pxNext;
            Asura_ClassifiedList_System::FreeClassifiedNode(unclassified);
        }
    }
};
template <class T> inline Asura_Classified_List<T>::~Asura_Classified_List()
{
}
// Iterator over every classified object of a list. Ctor counts the iteration and classifies pending objects; the
// last iteration's dtor frees the nodes and groups deleted meanwhile.
template <class T> class Asura_Classified_List_It {
public:
    explicit Asura_Classified_List_It(Asura_Classified_List<T> *list)
    {
        ++list->m_uNumIterationsInProgress;
        list->ClassifyList();
        m_pxList = list;
        m_pxCurrentClassificationNode = m_pxList->m_pxClassificationList;
        m_pxCurrentObjectNode = 0;
        Next();
    }
    ~Asura_Classified_List_It()
    {
        Asura_Classified_List<T> *list = m_pxList;
        if (!--list->m_uNumIterationsInProgress) {
            Asura_Classification_Node<T> *previousGroup;
            Asura_Classification_Node<T> *group = list->m_pxClassificationList;
            previousGroup = 0;
            while (group) {
                Asura_Classified_Node<T> *previous;
                Asura_Classified_Node<T> *node = group->m_pxClassifiedList;
                previous = 0;
                while (node) {
                    if (node->m_bDeleted) {
                        if (previous) previous->m_pxNext = node->m_pxNext;
                        else group->m_pxClassifiedList = node->m_pxNext;
                        Asura_Classified_Node<T> *removed = node;
                        node = node->m_pxNext;
                        Asura_ClassifiedList_System::FreeClassifiedNode(removed);
                    } else {
                        previous = node;
                        node = node->m_pxNext;
                    }
                }
                if (!group->m_pxClassifiedList) {
                    if (previousGroup) previousGroup->m_pxNext = group->m_pxNext;
                    else list->m_pxClassificationList = group->m_pxNext;
                    Asura_Classification_Node<T> *removed = group;
                    group = group->m_pxNext;
                    Asura_ClassifiedList_System::FreeClassificationNode(removed);
                } else {
                    previousGroup = group;
                    group = group->m_pxNext;
                }
            }
        }
    }
    bool Done() const { return m_pxCurrentObjectNode == 0; }
    T *GetCurrent() const { return m_pxCurrentObjectNode->m_pxObject; }
    void Next()
    {
        while (m_pxCurrentClassificationNode) {
            if (m_pxCurrentObjectNode) {
                m_pxCurrentObjectNode = m_pxCurrentObjectNode->m_pxNext;
                if (!m_pxCurrentObjectNode) {
                    m_pxCurrentClassificationNode = m_pxCurrentClassificationNode->m_pxNext;
                    continue;
                }
                return;
            } else {
                m_pxCurrentObjectNode = m_pxCurrentClassificationNode->m_pxClassifiedList;
                return;
            }
        }
    }
protected:
    Asura_Classified_List<T> *m_pxList;                          // 0x00
    Asura_Classification_Node<T> *m_pxCurrentClassificationNode; // 0x04
    Asura_Classified_Node<T> *m_pxCurrentObjectNode;             // 0x08
};
// Classified-list iterator; deletes each object it visits.
template <class T> class Asura_Classified_List_Deleter_It : public Asura_Classified_List_It<T> {
public:
    explicit Asura_Classified_List_Deleter_It(Asura_Classified_List<T> *pxList) : Asura_Classified_List_It<T>(pxList) {}
    // Moves on, then deletes the object it was at.
    void DeleteCurrent()
    {
        Asura_Classified_Node<T> *pxNode = this->m_pxCurrentObjectNode;
        this->Next();
        delete pxNode->m_pxObject;
    }
};
// Layout checks
typedef char CoreClassifiedListSize[sizeof(Asura_Classified_List<Asura_Entity_Client>) == 12 ? 1 : -1];
typedef char CoreClassificationNodeSize[sizeof(Asura_Classification_Node<Asura_Entity_Client>) == 12 ? 1 : -1];
typedef char CoreClassifiedNodeSize[sizeof(Asura_Classified_Node<Asura_Entity_Client>) == 12 ? 1 : -1];

#endif
