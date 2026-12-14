#ifndef ASURA_3RDPERSONCAMERA_H
#define ASURA_3RDPERSONCAMERA_H

// Third-person camera; only its camera modes are declared here.
// Follows a third-person entity in first-person, third-person and look-at modes.
class Asura_3rdPersonCamera {
public:
    enum CAMERA_MODE {
        CAMERA_MODE_FIRST = 0,
        CAMERA_MODE_THIRD_NORMAL = 1,
        CAMERA_MODE_THIRD_LOOK_AT_OBJECT = 2,
        CAMERA_MODE_THIRD_TO_FIRST = 3,
        CAMERA_MODE_LOOK_THROUGH_PLAYER = 4,
        CAMERA_MODE_FIRST_OVER_THE_SHOULDER = 5,
        NUMBER_OF_CAMERA_MODES = 6
    };
};

#endif
