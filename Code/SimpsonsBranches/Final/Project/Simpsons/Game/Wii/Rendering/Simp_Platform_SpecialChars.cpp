// Wii special character tables. Controller button glyphs (private-use chars 0xE801..0xE80F, each drawn from a
// tile), gesture icons 1..5 (0xE810..0xE814), and the virtual chars 0xE9xx that text uses, each drawn as one of the
// special characters.
#include "Asura_MemoryManagement_System.h"
#include "Simp_SpecialChars.h"

// Every engine file holds one of these; constructing it makes sure the memory manager is set up first.
static Asura_MemoryManagement_System Asura_MMS_InitialiserObject;

Simp_SpecialChar Simp_SpecialCharSystem::s_axSpecialChars[] = {
    Simp_SpecialChar(0xe801, "wii_button_a.tga", 0),
    Simp_SpecialChar(0xe802, "wii_button_b.tga", 0),
    Simp_SpecialChar(0xe803, "wii_button_c.tga", 0),
    Simp_SpecialChar(0xe804, "wii_button_z.tga", 0),
    Simp_SpecialChar(0xe805, "wii_con_dpad_up.tga", 0),
    Simp_SpecialChar(0xe807, "wii_con_dpad_down.tga", 0),
    Simp_SpecialChar(0xe808, "wii_con_dpad_left.tga", 0),
    Simp_SpecialChar(0xe806, "wii_con_dpad_right.tga", 0),
    Simp_SpecialChar(0xe809, "wii_button_plus.tga", 0),
    Simp_SpecialChar(0xe80a, "wii_button_minus.tga", 0),
    Simp_SpecialChar(0xe80b, "wii_button_1.tga", 0),
    Simp_SpecialChar(0xe80c, "wii_button_2.tga", 0),
    Simp_SpecialChar(0xe80d, "wii_con_nunchuck_axis.tga", 0),
    Simp_SpecialChar(0xe80e, "wii_con_nunchuck_axis.tga", 0),
    Simp_SpecialChar(0xe80f, "wii_con_dpad.tga", 0),
    Simp_SpecialChar(0xe810, 0, 1),
    Simp_SpecialChar(0xe811, 0, 2),
    Simp_SpecialChar(0xe812, 0, 3),
    Simp_SpecialChar(0xe813, 0, 4),
    Simp_SpecialChar(0xe814, 0, 5),
};
const unsigned int Simp_SpecialCharSystem::s_uNumSpecialChars = sizeof(s_axSpecialChars) / sizeof(s_axSpecialChars[0]);

Simp_VirtualChar Simp_SpecialCharSystem::s_axVirtualChars[] = {
    Simp_VirtualChar(0xe900, 0xe80e),
    Simp_VirtualChar(0xe901, 0xe80e),
    Simp_VirtualChar(0xe902, 0xe80e),
    Simp_VirtualChar(0xe903, 0xe80e),
    Simp_VirtualChar(0xe904, 0xe80e),
    Simp_VirtualChar(0xe905, 0xe80f),
    Simp_VirtualChar(0xe906, 0xe80f),
    Simp_VirtualChar(0xe907, 0xe804),
    Simp_VirtualChar(0xe908, 0xe80f),
    Simp_VirtualChar(0xe909, 0xe804),
    Simp_VirtualChar(0xe90a, 0xe801),
    Simp_VirtualChar(0xe90b, 0xe802),
    Simp_VirtualChar(0xe90c, 0xe801),
    Simp_VirtualChar(0xe90d, 0xe802),
    Simp_VirtualChar(0xe90e, 0xe802),
    Simp_VirtualChar(0xe90f, 0xe813),
    Simp_VirtualChar(0xe910, 0xe814),
    Simp_VirtualChar(0xe911, 0xe803),
    Simp_VirtualChar(0xe912, 0xe80c),
    Simp_VirtualChar(0xe913, 0xe80b),
    Simp_VirtualChar(0xe914, 0xe805),
    Simp_VirtualChar(0xe915, 0xe807),
    Simp_VirtualChar(0xe916, 0xe802),
    Simp_VirtualChar(0xe917, 0xe801),
    Simp_VirtualChar(0xe918, 0xe801),
    Simp_VirtualChar(0xe91a, 0xe811),
    Simp_VirtualChar(0xe91b, 0xe80a),
    Simp_VirtualChar(0xe91c, 0xe810),
    Simp_VirtualChar(0xe91d, 0xe809),
    Simp_VirtualChar(0xe91e, 0xe801),
    Simp_VirtualChar(0xe91f, 0xe809),
    Simp_VirtualChar(0xe920, 0xe802),
    Simp_VirtualChar(0xe921, 0xe811),
    Simp_VirtualChar(0xe922, 0xe801),
    Simp_VirtualChar(0xe924, 0xe80e),
    Simp_VirtualChar(0xe925, 0xe80e),
    Simp_VirtualChar(0xe926, 0xe80f),
    Simp_VirtualChar(0xe927, 0xe802),
    Simp_VirtualChar(0xe928, 0xe802),
    Simp_VirtualChar(0xe92a, 0xe810),
    Simp_VirtualChar(0xe92b, 0xe810),
    Simp_VirtualChar(0xe92c, 0xe811),
    Simp_VirtualChar(0xe92d, 0xe811),
    Simp_VirtualChar(0xe92e, 0xe811),
    Simp_VirtualChar(0xe92f, 0xe801),
    Simp_VirtualChar(0xe953, 0xe802),
    Simp_VirtualChar(0xe955, 0xe80b),
};
const unsigned int Simp_SpecialCharSystem::s_uNumVirtualChars = sizeof(s_axVirtualChars) / sizeof(s_axVirtualChars[0]);
