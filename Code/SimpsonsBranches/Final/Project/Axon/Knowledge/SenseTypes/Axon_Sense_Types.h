#ifndef AXON_SENSE_TYPES_H
#define AXON_SENSE_TYPES_H

// AI sense types. Each sense stamps its type into the knowledge it creates (Axon_Knowledge::m_iSenseID); a reset
// knowledge entry holds AXON_SENSE_TYPE_INVALID.

enum Axon_Sense_Type {
    AXON_SENSE_TYPE_INVALID = -1,
    AXON_SENSE_TYPE_VISION = 0,
    AXON_SENSE_TYPE_HEARING = 1,
    AXON_SENSE_TYPE_TOUCH = 2,
    AXON_SENSE_TYPE_FIRST_PROJECT_SPECIFIC = 1000
};

#endif
