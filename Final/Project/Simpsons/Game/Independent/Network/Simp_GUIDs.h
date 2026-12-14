#ifndef SIMP_GUIDS_H
#define SIMP_GUIDS_H

// Project meta GUIDs: message/lookup addresses for a character, every buddy or the mob rather than one entity.
// Resolved by Simp_Entity_System.
const unsigned int SIMP_GUID_HOMER = 2010;              // Homer: his player, else his buddy
const unsigned int SIMP_GUID_BART = 2011;               // Bart: his player, else his buddy
const unsigned int SIMP_GUID_LISA = 2012;               // Lisa: her player, else her buddy
const unsigned int SIMP_GUID_MARGE = 2013;              // Marge: her player, else her buddy
const unsigned int SIMP_GUID_HOMER_PLAYER = 2020;       // Homer's player only
const unsigned int SIMP_GUID_BART_PLAYER = 2021;        // Bart's player only
const unsigned int SIMP_GUID_LISA_PLAYER = 2022;        // Lisa's player only
const unsigned int SIMP_GUID_MARGE_PLAYER = 2023;       // Marge's player only
const unsigned int SIMP_GUID_ALL_BUDDIES = 2030;        // every buddy
const unsigned int SIMP_GUID_MOB = 2040;                // every member of Marge's mob

#endif
