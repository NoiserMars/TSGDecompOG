#ifndef ASURA_CALLBACK_H
#define ASURA_CALLBACK_H

// Callbacks: small objects that call back into game code. Clone copies them on registration (e.g. with the
// scheduler).
#include "MSL_new.h"

//-----------------------------------------------------------------------------
// Purpose: Callback interface. Clone (heap or given memory); Execute with no argument, a float or an int.
//-----------------------------------------------------------------------------
class Asura_Callback_Base {
public:
    virtual ~Asura_Callback_Base() {}
    virtual Asura_Callback_Base *Clone() const = 0;
    virtual Asura_Callback_Base *Clone(void *pvMemory) const = 0;
    virtual void Execute() const = 0;
    virtual void Execute(const float fFloat) const = 0;
    virtual void Execute(const int iInt) const = 0;
};
typedef char AsuraCallbackBaseSize[sizeof(Asura_Callback_Base) == 4 ? 1 : -1];

// Calls a float-taking member function on an object; the other Execute forms do nothing.
template <class T> class Asura_Callback_Float : public Asura_Callback_Base {
public:
    typedef void (T::*CallbackFnPtr)(const float);

    Asura_Callback_Float(T *pxObject, CallbackFnPtr pCallbackFnPtr)
        : m_pxObject(pxObject), m_pCallbackFnPtr(pCallbackFnPtr) {}
    virtual Asura_Callback_Base *Clone() const { return new Asura_Callback_Float<T>(m_pxObject, m_pCallbackFnPtr); }
    virtual Asura_Callback_Base *Clone(void *pvMemory) const
    {
        return new (pvMemory) Asura_Callback_Float<T>(m_pxObject, m_pCallbackFnPtr);
    }
    virtual void Execute() const {}
    virtual void Execute(const float fFloat) const { (m_pxObject->*m_pCallbackFnPtr)(fFloat); }
    virtual void Execute(const int) const {}

    T *m_pxObject;                  // 0x04
    CallbackFnPtr m_pCallbackFnPtr; // 0x08
};

#endif
