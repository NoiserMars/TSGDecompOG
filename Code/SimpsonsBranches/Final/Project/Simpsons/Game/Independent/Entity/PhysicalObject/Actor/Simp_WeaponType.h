#ifndef SIMP_WEAPON_TYPE_H
#define SIMP_WEAPON_TYPE_H

// The weapon an NPC carries. WT_UNKNOWN is the value before it's looked up.
enum WeaponType {
    WT_CLUB = 0, WT_GUN = 1, WT_PITCHFORK = 2, WT_ROCK = 3,
    WT_HAMMER = 4, WT_SAW = 5, WT_UNKNOWN = 6
};
typedef char WeaponTypeSize[sizeof(WeaponType) == 4 ? 1 : -1];

#endif
