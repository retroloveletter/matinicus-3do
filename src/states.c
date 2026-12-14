#include "matinicus.h"

// frame number, tick between state change, action, next state
// frame number must match index into spriteccbs.cel file
// callback is not made until tick reaches delay count
// the callback will only run once, regardless of how long the tick count is.
// a frame number of -1 means no artwork is associated with that state
state_t states[SN_MAX] = {
    // blood impact ---------------------------------------------------------------

    {24,2, sb_ta_blood, &states[SN_BLOOD2]},                        // SN_BLOOD1 0
    {24,2, sb_ta_blood, &states[SN_BLOOD3]},                        // SN_BLOOD2 1
    {24,2, sb_ta_blood, &states[SN_BLOOD4]},                        // SN_BLOOD3 2
    {24,2, sb_ta_blood, &states[SN_REMOVE_GO]},                     // SN_BLOOD4 3
    
    // wall impact ----------------------------------------------------------------

    {25,4, sb_ta_impact, &states[SN_IMPACT2]},                      // SN_IMPACT1 4
    {26,4, sb_ta_impact, &states[SN_REMOVE_GO]},                    // SN_IMPACT2 5
    
    // game object removal --------------------------------------------------------

    {-1,0, sb_standard_remove_go, NULL},                            // SN_REMOVE_GO 6
    
    // health pickup item ---------------------------------------------------------

    {53,10, sb_ta_item, &states[SN_MEDKIT1]},                       // SN_MEDKIT1 7
    
    // teleport effect ------------------------------------------------------------

    {27,3, sb_ta_teleport, &states[SN_TELEP2]},                     // SN_TELEP1 8
    {28,3, sb_ta_teleport, &states[SN_TELEP3]},                     // SN_TELEP2 9
    {29,3, sb_ta_teleport, &states[SN_TELEP4]},                     // SN_TELEP3 10
    {30,3, sb_ta_teleport, &states[SN_TELEP1]},                     // SN_TELEP4 11

    // pistol ---------------------------------------------------------------------

    {0, 0, sb_pl_attack_check, &states[SN_PISTOL2]},                // SN_PISTOL1 12
    {1, 4, sb_pl_use_pistol, &states[SN_PISTOL3]},                  // SN_PISTOL2 13
    {2, 6, sb_pl_use_pistol, &states[SN_PISTOL1]},                  // SN_PISTOL3 14

    // shotgun --------------------------------------------------------------------
    
    {3, 3, sb_pl_attack_check, &states[SN_SHOTGUN2]},               // SN_SHOTGUN1 15
    {4, 4, sb_pl_use_shotgun, &states[SN_SHOTGUN3]},                // SN_SHOTGUN2 16
    {5, 5, sb_pl_use_shotgun, &states[SN_SHOTGUN4]},                // SN_SHOTGUN3 17
    {6, 5, sb_pl_use_shotgun, &states[SN_SHOTGUN5]},                // SN_SHOTGUN4 18
    {7, 5, sb_pl_use_shotgun, &states[SN_SHOTGUN6]},                // SN_SHOTGUN5 19
    {8, 7, sb_pl_use_shotgun, &states[SN_SHOTGUN7]},                // SN_SHOTGUN6 20
    {9, 7, sb_pl_use_shotgun, &states[SN_SHOTGUN1]},                // SN_SHOTGUN7 21
    
    // machine gun ----------------------------------------------------------------
    
    {10, 0, sb_pl_attack_check, &states[SN_MGUN2]},                 // SN_MGUN1 22
    {11, 2, sb_pl_use_mgun, &states[SN_MGUN3]},                     // SN_MGUN2 23
    {12, 1, sb_pl_use_mgun, &states[SN_MGUN1]},                     // SN_MGUN3 24
    
    // detonator ------------------------------------------------------------------
    
    {14, 5, sb_pl_attack_check, &states[SN_EMP2]},                  // SN_EMP1 25
    {15, 3, sb_pl_use_detonator, &states[SN_EMP3]},                 // SN_EMP2 26
    {14, 14, sb_pl_use_detonator, &states[SN_EMP1]},                // SN_EMP3 27
    {14, 14, sb_pl_use_detonator, &states[SN_EMP1]},                // SN_EMP4 28 (not used)

    // fist -----------------------------------------------------------------------

    {16, 4, sb_pl_attack_check, &states[SN_FIST2]},                 // SN_FIST1 29
    {17, 2, sb_pl_use_fist, &states[SN_FIST3]},                     // SN_FIST2 30
    {18, 6, sb_pl_use_fist, &states[SN_FIST4]},                     // SN_FIST3 31
    {17, 4, sb_pl_use_fist, &states[SN_FIST1]},                     // SN_FIST4 32

    // lower current weapon -------------------------------------------------------
    
    {-1, 0, sb_pl_lower_weapon, &states[SN_LOWER_WEAPON]},          // SN_LOWER_WEAPON 33

    // raise current weapon -------------------------------------------------------
    
    {-1, 0, sb_pl_raise_weapon, &states[SN_RAISE_WEAPON]},          // SN_RAISE_WEAPON 34

    // shadow creature ------------------------------------------------------------
    
    // idle
    {31,8, sb_standard_spawn, &states[SN_SH_SPAWN1]},               // SN_SH_SPAWN1 35

    // chase
    {32,8, sb_shadow_chase, &states[SN_SH_CHASE2]},                 // SN_SH_CHASE1 36
    {33,8, sb_shadow_chase, &states[SN_SH_CHASE3]},                 // SN_SH_CHASE2 37
    {34,8, sb_shadow_chase, &states[SN_SH_CHASE4]},                 // SN_SH_CHASE3 38
    {31,8, sb_shadow_chase, &states[SN_SH_CHASE1]},                 // SN_SH_CHASE4 39

    // range attack
    {35,6, sb_shadow_range_attack, &states[SN_SH_RANGE_ATTACK2]},   // SN_SH_RANGE_ATTACK1 40
    {36,6, sb_shadow_range_attack, &states[SN_SH_RANGE_ATTACK3]},   // SN_SH_RANGE_ATTACK2 41
    {37,6, sb_shadow_range_attack, &states[SN_SH_RANGE_ATTACK4]},   // SN_SH_RANGE_ATTACK3 42
    {38,6, sb_shadow_range_attack, &states[SN_SH_CHASE1]},          // SN_SH_RANGE_ATTACK4 43

    // melee attack
    {35,6, sb_shadow_melee_attack, &states[SN_SH_MELEE_ATTACK2]},   // SN_SH_MELEE_ATTACK1 44
    {36,6, sb_shadow_melee_attack, &states[SN_SH_MELEE_ATTACK3]},   // SN_SH_MELEE_ATTACK2 45
    {37,6, sb_shadow_melee_attack, &states[SN_SH_MELEE_ATTACK4]},   // SN_SH_MELEE_ATTACK3 46
    {38,6, sb_shadow_melee_attack, &states[SN_SH_CHASE1]},          // SN_SH_MELEE_ATTACK4 47

    // pain
    {39,4, sb_standard_pain, &states[SN_SH_PAIN2]},                 // SN_SH_PAIN1 48
    {40,4, sb_standard_pain, &states[SN_SH_PAIN3]},                 // SN_SH_PAIN2 49
    {39,4, sb_standard_pain, &states[SN_SH_PAIN4]},                 // SN_SH_PAIN3 50
    {31,18, sb_standard_pain, &states[SN_SH_CHASE1]},               // SN_SH_PAIN4 51

    // destroy
    {39,5, sb_standard_destroy, &states[SN_SH_DESTROY2]},           // SN_SH_DESTROY1 52
    {40,5, sb_standard_destroy, &states[SN_SH_DESTROY3]},           // SN_SH_DESTROY2 53
    {41,5, sb_standard_destroy, &states[SN_SH_DESTROY4]},           // SN_SH_DESTROY3 54
    {42,5, sb_standard_destroy, &states[SN_SH_DESTROYED]},          // SN_SH_DESTROY4 55

    // destroyed
    {42, 28, sb_standard_destroyed, &states[SN_SH_DESTROYED]},       // SN_SH_DESTROYED 56

    // revive others
    {43, 20, sb_shadow_revive_others, &states[SN_SH_CHASE1]},       // SN_SH_REVIVE_OTHERS 57

        
    // fireball -------------------------------------------------------------------

    // active
    {19,1, sb_forb_chase, &states[SN_FORB2]},                       // SN_FORB1 58
    {20,1, sb_forb_chase, &states[SN_FORB1]},                       // SN_FORB2 59

    // explode
    {21,3, sb_standard_destroy, &states[SN_FORB_DESTROY2]},         // SN_FORB_DESTROY1 60
    {22,3, sb_standard_destroy, &states[SN_FORB_DESTROY3]},         // SN_FORB_DESTROY2 61
    {23,3, sb_standard_destroy, &states[SN_REMOVE_GO]},             // SN_FORB_DESTROY3 62

    // ceno creature --------------------------------------------------------------

    // idle
    {44, 5, sb_standard_spawn, &states[SN_CN_SPAWN1]},              // SN_CN_SPAWN1 63

    // chase
    {44, 5, sb_ceno_chase, &states[SN_CN_CHASE1]},                  // SN_CN_CHASE1 64   

    // attack 
    {45, 3, sb_ceno_attack, &states[SN_CN_ATTACK2]},                // SN_CN_ATTACK1 65
    {46, 3, sb_ceno_attack, &states[SN_CN_ATTACK1]},                // SN_CN_ATTACK2 66

    // pain
    {45, 5, sb_standard_pain, &states[SN_CN_PAIN2]},                // SN_CN_PAIN1 67
    {45, 5, sb_standard_pain, &states[SN_CN_PAIN3]},                // SN_CN_PAIN2 68
    {44, 18, sb_standard_pain, &states[SN_CN_CHASE1]},              // SN_CN_PAIN3 69

    // destroy 
    {47, 5, sb_ceno_destroy, &states[SN_CN_DESTROY2]},              // SN_CN_DESTROY1 70
    {48, 5, sb_ceno_destroy, &states[SN_CN_DESTROY3]},              // SN_CN_DESTROY2 71
    {49, 5, sb_ceno_destroy, &states[SN_CN_DESTROYED]},             // SN_CN_DESTROY3 72

    // destroyed
    {49, 28, sb_standard_destroyed, &states[SN_CN_DESTROYED]},       // SN_CN_DESTROYED 73

    // revive
    {49,5, sb_ceno_revive, &states[SN_CN_REVIVE2]},                 // SN_CN_REVIVE1 74
    {48,5, sb_ceno_revive, &states[SN_CN_REVIVE3]},                 // SN_CN_REVIVE2 75
    {47,5, sb_ceno_revive, &states[SN_CN_CHASE1]},                  // SN_CN_REVIVE3 76

    // weapon item pickups --------------------------------------------------------

    {50,5, sb_ta_item, &states[SN_PUP_SHOTGUN1]},                   // SN_PUP_SHOTGUN1 77
    {51,5, sb_ta_item, &states[SN_PUP_MGUN1]},                      // SN_PUP_MGUN1 78
    {52,5, sb_ta_item, &states[SN_PUP_PISTOL]},                     // SN_PUP_PISTOL 79

    // player destroy -------------------------------------------------------------

    {-1, 0, sb_pl_destroy, &states[SN_PL_DESTROY1]},                // SN_PL_DESTROY1 80
    {-1, 0, sb_pl_destroyed, &states[SN_PL_DESTROYED]},             // SN_PL_DESTROYED 81

    // spider creature ------------------------------------------------------------
    
    // idle
    {55,8, sb_standard_spawn, &states[SN_SPI_SPAWN]},               // SN_SPI_SPAWN 82

    // chase
    {56,5, sb_spi_chase, &states[SN_SPI_CHASE2]},                   // SN_SPI_CHASE1 83
    {57,5, sb_spi_chase, &states[SN_SPI_CHASE3]},                   // SN_SPI_CHASE2 84
    {54,5, sb_spi_chase, &states[SN_SPI_CHASE4]},                   // SN_SPI_CHASE3 85
    {55,5, sb_spi_chase, &states[SN_SPI_CHASE1]},                   // SN_SPI_CHASE4 86

    // attack
    {58,6, sb_spi_attack, &states[SN_SPI_ATTACK2]},                 // SN_SPI_ATTACK1 87
    {59,6, sb_spi_attack, &states[SN_SPI_ATTACK3]},                 // SN_SPI_ATTACK2 88
    {60,6, sb_spi_attack, &states[SN_SPI_CHASE1]},                  // SN_SPI_ATTACK3 89

    // pain
    {58,4, sb_standard_pain, &states[SN_SPI_PAIN2]},                // SN_SPI_PAIN1 90
    {60,18, sb_standard_pain, &states[SN_SPI_CHASE1]},              // SN_SPI_PAIN2 91

    // destroy
    {61,5, sb_standard_destroy, &states[SN_SPI_DESTROY2]},          // SN_SPI_DESTROY1 92
    {62,5, sb_standard_destroy, &states[SN_SPI_DESTROY3]},          // SN_SPI_DESTROY2 93
    {63,5, sb_standard_destroy, &states[SN_SPI_DESTROYED]},         // SN_SPI_DESTROY3 94

    // destroyed
    {63, 28, sb_standard_destroyed, &states[SN_SPI_DESTROYED]},      // SN_SPI_DESTROYED 95

    // revive
    {63,5, sb_standard_revive, &states[SN_SPI_REVIVE2]},            // SN_SPI_REVIVE1 96
    {62,5, sb_standard_revive, &states[SN_SPI_REVIVE3]},            // SN_SPI_REVIVE2 97
    {61,5, sb_standard_revive, &states[SN_SPI_CHASE1]},             // SN_SPI_REVIVE3 98

    // player pain
    {-1,0, sb_standard_pain, &states[SN_PL_IDLE]},                  // SN_PL_PAIN 99

    // player idle
    {-1,30, sb_dummy_callback, &states[SN_PL_IDLE]},                // SN_PL_IDLE 100

    // mine after it has been thrown
    {64,1, sb_throw_mine, &states[SN_THROW_MINE]},                  // SN_THROW_MINE 101 (in air or moving)

    // mine no longer moving
    {64,5, sb_mine_armed, &states[SN_MINE_ARMED]},                   // SN_MINE_ARMED 102 (on ground)

    // exploding mine
    {68,4, sb_mine_destroy, &states[SN_MINE_DESTROY2]},             // SN_MINE_DESTROY_1 103
    {69,4, sb_mine_destroy, &states[SN_MINE_DESTROY3]},             // SN_MINE_DESTROY_2 104
    {70,4, sb_mine_destroy, &states[SN_MINE_DESTROY4]},             // SN_MINE_DESTROY_3 105
    {71,4, sb_mine_destroy, &states[SN_REMOVE_MINE]},               // SN_MINE_DESTROY_4 106

    // mine weapon ----------------------------------------------------------------
    
    {65, 4, sb_pl_attack_check, &states[SN_MINE2]},                 // SN_MINE1 107
    {66, 5, sb_pl_use_mine, &states[SN_MINE3]},                     // SN_MINE2 108
    {67, 6, sb_pl_use_mine, &states[SN_MINE1]},                     // SN_MINE3 109

    // gib ------------------------------------------------------------------------
    
    {72, 4, sb_dummy_callback, &states[SN_GIB2]},                   // SN_GIB1 110
    {73, 4, sb_dummy_callback, &states[SN_GIB3]},                   // SN_GIB2 111
    {74, 4, sb_dummy_callback, &states[SN_GIB4]},                   // SN_GIB3 112
    {75, 4, sb_dummy_callback, &states[SN_GIB5]},                   // SN_GIB4 113

    // gib finished ---------------------------------------------------------------

    {75, 28, sb_standard_destroyed, &states[SN_GIB5]},               // SN_GIB5 114

    // armor pickup ---------------------------------------------------------------

    {76, 5, sb_ta_item, &states[SN_PUP_ARMOR1]},                    // SN_PUP_ARMOR1 115

    // armor pickup ---------------------------------------------------------------

    {77, 5, sb_ta_item, &states[SN_PUP_MINE1]},                     // SN_PUP_MINE1 116

    // red virus pickup -----------------------------------------------------------

    {78, 5, sb_ta_item, &states[SN_PUP_VIRUS_RED]},                 // SN_PUP_VIRUS_RED 117

    // saw weapon -----------------------------------------------------------------

    {79, 0, sb_pl_attack_check, &states[SN_SAW2]},                  // SN_SAW1 118
    {80, 0, sb_pl_use_saw, &states[SN_SAW3]},                       // SN_SAW2 119
    {81, 0, sb_pl_use_saw, &states[SN_SAW1]},                       // SN_SAW3 120

    // saw weapon pickup ----------------------------------------------------------

    {82,5, sb_ta_item, &states[SN_PUP_SAW1]},                       // SN_PUP_SAW1 121

    // blue virus pickup -----------------------------------------------------------

    {83, 5, sb_ta_item, &states[SN_PUP_VIRUS_BLUE]},                // SN_PUP_VIRUS_BLUE 122

    // green virus pickup ----------------------------------------------------------

    {84, 5, sb_ta_item, &states[SN_PUP_VIRUS_YELLOW]},               // SN_PUP_VIRUS_YELLOW 123

    // plasma orb ------------------------------------------------------------------
    
    // active
    {85,1, sb_forb_chase, &states[SN_PLASMA_ORB1]},                 // SN_PLASMA_ORB1 124

    // destroy
    {86,4, sb_standard_destroy, &states[SN_REMOVE_GO]},             // SN_PLASMA_DESTROY1 125

    // plasma weapon ---------------------------------------------------------------

    {87, 3, sb_pl_attack_check, &states[SN_PLASMA2]},               // SN_PLASMA1 126
    {88, 3, sb_pl_use_plasma, &states[SN_PLASMA1]},                 // SN_PLASMA2 127

    // plasma weapon pickup --------------------------------------------------------

    {89, 5, sb_ta_item, &states[SN_PUP_PLASMA1]},                   // SN_PUP_PLASMA1 128

    // alternate player death  -----------------------------------------------------

    {-1, 0, sb_pl_destroy2, &states[SN_PL_DESTROYED]},              // SN_PL_DESTROY2_1 129

    // removing used mines  --------------------------------------------------------

    {-1, 0, sb_remove_mine, NULL},                                  // SN_REMOVE_MINE 130

    // radiation suit pickup -------------------------------------------------------

    {90, 5, sb_ta_item, &states[SN_PUP_RAD]},                       // SN_PUP_RAD 131

    // camper creature -------------------------------------------------------------

    // idle
    {91,8, sb_standard_spawn, &states[SN_CPR_SPAWN]},               // SN_CPR_SPAWN 132

    // alert
    {91,24, sb_cpr_chase, &states[SN_CPR_CHASE]},                    // SN_CPR_CHASE 133

    // armed
    {100,4, sb_cpr_armed, &states[SN_CPR_ARMED]},                  // SN_CPR_ARMED 134

    // attack
    {92,6, sb_cpr_attack, &states[SN_CPR_ATTACK_2]},                 // SN_CPR_ATTACK_1 135
    {93,6, sb_cpr_attack, &states[SN_CPR_ATTACK_3]},                 // SN_CPR_ATTACK_2 136
    {100,34, sb_cpr_attack, &states[SN_CPR_CHASE]},                  // SN_CPR_ATTACK_3 137

    // pain
    {98,4, sb_standard_pain, &states[SN_CPR_PAIN_2]},               // SN_CPR_PAIN_1 138
    {99,18, sb_standard_pain, &states[SN_CPR_CHASE]},               // SN_CPR_PAIN_2 139

    // destroy
    {94,5, sb_cpr_destroy, &states[SN_CPR_DESTROY_2]},              // SN_CPR_DESTROY_1 140
    {95,5, sb_cpr_destroy, &states[SN_CPR_DESTROY_3]},              // SN_CPR_DESTROY_2 141
    {96,5, sb_cpr_destroy, &states[SN_CPR_DESTROY_4]},              // SN_CPR_DESTROY_3 142
    {97,5, sb_cpr_destroy, &states[SN_CPR_DESTROYED]},              // SN_CPR_DESTROY_4 143

    // destroyed
    {97,28, sb_standard_destroyed, &states[SN_CPR_DESTROYED]},      // SN_CPR_DESTROYED 144   

    // static block level object cleanup -------------------------------------------

    // use this for static objects that are also in blockmap, such as dynamic pickups
    {-1,0, sb_remove_static_go, NULL},                              // SN_REMOVE_STATIC_GO 145

    // charge cel pickup -----------------------------------------------------------

    {101, 5, sb_ta_item, &states[SN_PUP_CHARGE]},                    // SN_PUP_CHARGE 131

    // blob creature --------------------------------------------------------------

    // idle
    {102, 5, sb_standard_spawn, &states[SN_BLOB_SPAWN]},              // SN_BLOB_SPAWN 147

    // chase
    {103,6, sb_blob_chase, &states[SN_BLOB_CHASE_2]},                   // SN_BLOB_CHASE_1 148
    {104,6, sb_blob_chase, &states[SN_BLOB_CHASE_3]},                   // SN_BLOB_CHASE_2 149
    {102,6, sb_blob_chase, &states[SN_BLOB_CHASE_1]},                   // SN_BLOB_CHASE_3 150

    // attack
    {105,6, sb_blob_attack, &states[SN_BLOB_ATTACK_2]},                 // SN_BLOB_ATTACK_1 151
    {106,6, sb_blob_attack, &states[SN_BLOB_ATTACK_3]},                 // SN_BLOB_ATTACK_2 152
    {107,6, sb_blob_attack, &states[SN_BLOB_CHASE_1]},                  // SN_BLOB_ATTACK_3 153

    // pain
    {102,4, sb_standard_pain, &states[SN_BLOB_CHASE_1]},                // SN_BLOB_PAIN 154

    // destroy
    {108,5, sb_standard_destroy, &states[SN_BLOB_DESTROY_2]},           // SN_BLOB_DESTROY_1 155
    {109,5, sb_standard_destroy, &states[SN_BLOB_DESTROY_3]},           // SN_BLOB_DESTROY_2 156
    {110,5, sb_standard_destroy, &states[SN_BLOB_DESTROYED]},           // SN_BLOB_DESTROY_3 157

    // destroyed
    {110,28, sb_standard_destroyed, &states[SN_BLOB_DESTROYED]},        // SN_BLOB_DESTROYED 158   

    // hunter creature ------------------------------------------------------------
    
    // idle
    {111, 5, sb_standard_spawn, &states[SN_HU_SPAWN]},                  // SN_HU_SPAWN 159

    // chase
    {111,6, sb_hu_chase, &states[SN_HU_CHASE2]},                        // SN_HU_CHASE1 160
    {112,6, sb_hu_chase, &states[SN_HU_CHASE3]},                        // SN_HU_CHASE2 161
    {113,6, sb_hu_chase, &states[SN_HU_CHASE4]},                        // SN_HU_CHASE3 162
    {114,6, sb_hu_chase, &states[SN_HU_CHASE1]},                        // SN_HU_CHASE4 163

    // attack
    {115,6, sb_hu_attack, &states[SN_HU_ATTACK2]},                      // SN_HU_ATTACK1 164
    {116,6, sb_hu_attack, &states[SN_HU_ATTACK3]},                      // SN_HU_ATTACK2 165
    {117,6, sb_hu_attack, &states[SN_HU_ATTACK4]},                      // SN_HU_ATTACK3 166
    {115,6, sb_hu_attack, &states[SN_HU_CHASE1]},                       // SN_HU_ATTACK4 167

    // pain
    {122,4, sb_standard_pain, &states[SN_HU_PAIN2]},                    // SN_HU_PAIN1 168
    {123,4, sb_standard_pain, &states[SN_HU_CHASE1]},                   // SN_HU_PAIN2 169

    // destroy
    {118,5, sb_hu_destroy, &states[SN_HU_DESTROY2]},                    // SN_HU_DESTROY1 170
    {119,5, sb_hu_destroy, &states[SN_HU_DESTROY3]},                    // SN_HU_DESTROY2 171
    {120,5, sb_hu_destroy, &states[SN_HU_DESTROY4]},                    // SN_HU_DESTROY3 172
    {121,5, sb_hu_destroy, &states[SN_HU_DESTROYED]},                   // SN_HU_DESTROY4 173

    // destroyed
    {121,28, sb_standard_destroyed, &states[SN_HU_DESTROYED]},          // SN_HU_DESTROYED 174   

    // purple virus pickup ----------------------------------------------------------

    {124, 5, sb_ta_item, &states[SN_PUP_VIRUS_PURPLE]},                 // SN_PUP_VIRUS_PURPLE 175

    // siren ------------------------------------------------------------------------

    {125, 3, sb_dummy_callback, &states[SN_SIREN_2]},                   // SN_SIREN_1 176
    {126, 3, sb_dummy_callback, &states[SN_SIREN_3]},                   // SN_SIREN_2 177
    {127, 3, sb_dummy_callback, &states[SN_SIREN_4]},                   // SN_SIREN_3 178
    {128, 3, sb_dummy_callback, &states[SN_SIREN_1]},                   // SN_SIREN_4 179  

    // explosion --------------------------------------------------------------------

    {129, 3, sb_dummy_callback, &states[SN_EXPLO_2]},                   // SN_EXPLO_1 180
    {130, 3, sb_dummy_callback, &states[SN_EXPLO_3]},                   // SN_EXPLO_2 181
    {131, 3, sb_dummy_callback, &states[SN_EXPLO_4]},                   // SN_EXPLO_3 182
    {132, 3, sb_dummy_callback, &states[SN_EXPLO_1]},                   // SN_EXPLO_4 183

    // queen ------------------------------------------------------------------------

    {134, 0, sb_queen_spawn, &states[SN_QUEEN_SPAWN]},                  // SN_QUEEN_SPAWN 184

    {134, 2, sb_queen_chase, &states[SN_QUEEN_CHASE]},                  // SN_QUEEN_CHASE 185

    // attacks and teleports
    {134, 50, sb_queen_attack1, &states[SN_QUEEN_ATK1_2]},              // SN_QUEEN_ATK1_1 186
    {135, 5, sb_queen_attack1, &states[SN_QUEEN_ATK1_3]},               // SN_QUEEN_ATK1_2 187
    {134, 5, sb_queen_attack1, &states[SN_QUEEN_ATK1_4]},               // SN_QUEEN_ATK1_3 188
    {135, 5, sb_queen_attack1, &states[SN_QUEEN_ATK1_5]},               // SN_QUEEN_ATK1_4 189
    {134, 5, sb_queen_attack1, &states[SN_QUEEN_ATK1_1]},               // SN_QUEEN_ATK1_5 190

    {136, 8, sb_queen_destroy, &states[SN_QUEEN_DESTROY_2]},            // SN_QUEEN_DESTROY_1 191
    {137, 8, sb_queen_destroy, &states[SN_QUEEN_DESTROY_3]},            // SN_QUEEN_DESTROY_2 192
    {138, 8, sb_queen_destroy, &states[SN_QUEEN_DESTROYED]},            // SN_QUEEN_DESTROY_3 193
    {138, 8, sb_queen_destroy, &states[SN_QUEEN_DESTROYED]},            // SN_QUEEN_DESTROY_4 194 (NOT USED)

    {138, 1, sb_standard_destroyed, &states[SN_QUEEN_DESTROYED]},       // SN_QUEEN_DESTROYED 195

    {134, 5, sb_queen_attack2, &states[SN_QUEEN_ATK2_2]},               // SN_QUEEN_ATK2_1 196
    {135, 5, sb_queen_attack2, &states[SN_QUEEN_ATK2_3]},               // SN_QUEEN_ATK2_2 197
    {134, 5, sb_queen_attack2, &states[SN_QUEEN_ATK2_4]},               // SN_QUEEN_ATK2_3 198
    {135, 5, sb_queen_attack2, &states[SN_QUEEN_CHASE]},                // SN_QUEEN_ATK2_4 199

    // body decoration
    {97, 60, sb_dummy_callback, &states[SN_BODY_DECO]},                 // SN_BODY_DECO 200

    // camper revive
    {96, 5, sb_cpr_revive, &states[SN_CPR_REVIVE2]},                    // SN_CPR_REVIVE1 201
    {95, 5, sb_cpr_revive, &states[SN_CPR_REVIVE3]},                    // SN_CPR_REVIVE2 202
    {94, 5, sb_cpr_revive, &states[SN_CPR_CHASE]},                      // SN_CPR_REVIVE3 203

    // hunter revive
    {120, 5, sb_hu_revive, &states[SN_HU_REVIVE2]},                     // SN_HU_REVIVE1 204
    {119, 5, sb_hu_revive, &states[SN_HU_REVIVE3]},                     // SN_HU_REVIVE2 205
    {118, 5, sb_hu_revive, &states[SN_HU_CHASE1]},                      // SN_HU_REVIVE3 206

    // bob revive
    {109, 5, sb_blob_revive, &states[SN_BLOB_REVIVE2]},                 // SN_BLOB_REVIVE1 207
    {108, 5, sb_blob_revive, &states[SN_BLOB_CHASE_1]},                 // SN_BLOB_REVIVE2 208

    // tank
    {133, 60, sb_dummy_callback, &states[SN_TANK]}                      // SN_TANK 209
};

void set_state(gobj_tp thing, state_tp state, int32 sound)
{
    // play optional sound effect 
    if (sound > -1)
        play_sfx_from_source(sound, THING_WX(thing), THING_WZ(thing), THING_WX(player.thing), THING_WZ(player.thing));    

    #if DEBUG_MODE
        ASSERT(state, "Invalid state in set_state");
    #endif 

    thing->current_state = state;
    thing->tick = 0;
}