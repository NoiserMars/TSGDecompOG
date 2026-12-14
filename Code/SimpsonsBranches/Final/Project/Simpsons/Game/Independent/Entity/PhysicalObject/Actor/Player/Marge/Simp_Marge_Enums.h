#ifndef SIMP_MARGE_ENUMS_H
#define SIMP_MARGE_ENUMS_H

// Where Maggie is: carried by Marge, being put down, put down, or being picked up again.
enum SIMP_MARGE_MAGGIE_STATE {
    SIMP_MARGE_MAGGIE_CARRIED = 0,
    SIMP_MARGE_MAGGIE_DEPLOYING = 1,
    SIMP_MARGE_MAGGIE_DEPLOYED = 2,
    SIMP_MARGE_MAGGIE_RETRIEVING = 3,
    SIMP_NUM_MARGE_MAGGIE_STATES = 4
};

#endif
