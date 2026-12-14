#ifndef ASURA_CLIENTENTITY_3RDPERSON_H
#define ASURA_CLIENTENTITY_3RDPERSON_H

// Third-person client entity: one the third-person camera can follow, with postures and an eye pos.
#include "Asura_ClientEntity_PhysicalObject.h"
#include "Asura_3rdPersonCamera.h"

class Asura_Vector_3;
class Asura_Matrix_3x3;

// Client entity viewed from behind by the third-person camera. Keeps its X / Y orientation and posture; answers the
// camera's queries for eye pos, camera offset and orientation.
class Asura_ClientEntity_3rdPerson : public virtual Asura_ClientEntity_PhysicalObject {
protected:
    Asura_ClientEntity_3rdPerson();
    virtual ~Asura_ClientEntity_3rdPerson() {}

public:
    virtual unsigned int GetNumPostures() const;
    float GetPostureOffsetY() const;
    virtual float GetPostureOffsetY(unsigned int uPosture) const;
    unsigned int GetPosture() const;
    void SetPosture(unsigned int uPosture);
    virtual bool CalculateEyePosition(Asura_Vector_3 *pxEyePosition) const;
    virtual bool GetCameraOffset(Asura_Vector_3 *pxOffset) const;
    virtual bool GetCameraOrientation(Asura_3rdPersonCamera::CAMERA_MODE eMode, Asura_Matrix_3x3 *pxOrientation) const;
    float GetXOrientation() const;
    float GetYOrientation() const;
    void SetXOrientation(float fOrientX);
    void SetYOrientation(float fOrientY);
    virtual void AddLeanDisplacement(Asura_Vector_3 &xDisplacement, float fLean) const;
    virtual float Get1st3rdThresholdDistance();

protected:
    float m_fOrientX;
    float m_fOrientY;
    static unsigned int s_uEyeMarkerHashID;

private:
    unsigned int m_uPosture;
};

#endif
