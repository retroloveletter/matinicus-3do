/**
 * @file objects.c
 * @brief A Game Object is any type of actor or game entity. This includes enemies, items, and even weapons.
 * The go_info structure is a little bloated due to being a jack of all trades descriptor, but this keeps things simple.
 */

#include "matinicus.h"
#include "maths.h"
#include "string.h"

texture_t sprite_textures[MAX_SPRITE_TEXTURES][SPRITEDIR_MAX];

static CCB *spriteccbs = NULL;

static void create_weapon_plut_swaps(void)
{
    uint16 *source;
    uchar i;
    uchar j;
    state_tp s;

    for (i = 0; i < W_MAX; i++)
    {
        for (j = 0; j < TINT_MAX; j++)
        {
            s = weapon_info[i].armed_state;
            source = (uint16*) sprite_textures[s->frame_num][0].cels[MIPMAP_1]->ccb_PLUTPtr;
            create_plut_swap_8bpp(source, weapon_info[i].plut_swap[j], j);
        }
    }
}

static void create_gobj_plut_swap(uchar gobj_type)
{    
    // find any frame for this game object, we just need a plut
    state_tp s = go_info[gobj_type].spawn_state;
    uint16 *source;
    uchar j;

    for (j = 0; j < TINT_MAX; j++)
    {
        source = (uint16*) sprite_textures[s->frame_num][0].cels[MIPMAP_1]->ccb_PLUTPtr;
        // source = (uint16*) sprite_textures[49][SPRITEDIR_192].cels[MIPMAP_1]->ccb_PLUTPtr;
        create_plut_swap_8bpp(source, go_info[gobj_type].plut_swap[j], j);
    }

    SET_FLAG(go_info[gobj_type].flags, GO_TINTABLE_FLAG);
}

static void create_gobj_plut_swaps(void)
{
    // create_gobj_plut_swap(GO_SHADOW); these don't look good tinted as they are 1bpp and use translucency
    create_gobj_plut_swap(GO_CENO);
    create_gobj_plut_swap(GO_SPIDER);

    create_gobj_plut_swap(GO_PUP_MEDKIT);
    create_gobj_plut_swap(GO_PUP_SHOTGUN);
    create_gobj_plut_swap(GO_PUP_MGUN);
    create_gobj_plut_swap(GO_PUP_PISTOL);
    create_gobj_plut_swap(GO_PUP_MINE);
    create_gobj_plut_swap(GO_PUP_SAW);
    create_gobj_plut_swap(GO_PUP_PLASMA);
    create_gobj_plut_swap(GO_PUP_RAD);
}

/**
 * Calling get_sprite_cel_at() for each sprite frame may be slow but
 * this only happens once during initialization. Sprite cels are to be
 * loaded once and reused throughout the game. The reason this function
 * exists rather than calling get_cel_at() directly is because many cels
 * must be initialized via FastMapCelInit(), so this function will not
 * only return the cel for initialization in this file but also prep the
 * cel for speed. Only call this once per sprite, otherwise FastMapCelInit 
 * will break the cel the second+ time this is called.
 */
static CCB* get_sprite_cel_at(uint32 index)
{
    CCB* ccb = get_cel_at(spriteccbs, index);   

    if (IS_POW2(ccb->ccb_Width) && IS_POW2(ccb->ccb_Height))
        FastMapCelInit(ccb);

    // check for ccb-alsc (line super clipping)
    // engine will be twice as slow without this
    if ( !(ccb->ccb_Flags & CCB_ALSC) )
    {
        // set it myself 
        ccb->ccb_Flags |= CCB_ALSC;

        // warn of tool not creating cels as expected
        #if DEBUG_MODE
            printf("CCB_ALSC flag missing in sprite cel %d.\n", index);
        #endif
    }    

    return(ccb);
}

// game objects within the scene only, HUD items including HUD weapons don't go here
go_info_t go_info[MAX_GO_TYPES] = 
{
    { // player
        100,                        // spawn health
        114688, //98304,            // collision radius 16.16
        200704, //147456,           // collision radius squared
        0,                          // defense
        0,                          // damage (not used from here)
        &states[SN_PL_IDLE],        // spawn state
        NULL,                       // chase state      (not used for player)
        NULL,                       // attack state 1   (not used for player)
        NULL,                       // attack state 2   (not used for player)
        &states[SN_PL_PAIN],        // pain state
        &states[SN_PL_DESTROY1],    // destroy state 1
        &states[SN_PL_DESTROY2_1],  // destroy state 2  (player uses this to get crushed after death)
        NULL,                       // revive state     (not used for player)
        (GO_SKIP_FLAG|GO_SHOOTABLE_FLAG|GO_BLOCKABLE_FLAG|GO_RIGIDBODY_FLAG|GO_ANIMATE_FLAG), // flags
        -1,                         // alert sound
        -1,                         // attack sound
        SFX_PLAYER_PAIN,           // pain sound
        SFX_PLAYER_DEATH,           // destroy sound
        98304,                      // world scale
        98304,
        0,                          // pixc
        0,                          // noise perception
        0,                          // accel
        0,                          // drag
        0,                          // max vel
        default_rigidbody_start     // start callback
    },
    { // medkit
        0,
        65536,
        65536,
        0,
        0,
        &states[SN_MEDKIT1],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        32768,
        32768,    
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },    
    { // point A to B teleporter
        0,
        0,
        0,
        0,
        0,
        &states[SN_TELEP1],             // spawn state
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        (GO_SKIP_FLAG|GO_RIGIDBODY_FLAG),
        SFX_TELEPORT,
        -1,
        -1,
        -1,
        131072,
        131072,
        0/*0x1f801f80*/,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // blood
        0,
        0,
        0,
        0,
        0,
        &states[SN_BLOOD1],             // spawn state
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_SKIP_FLAG|GO_SKIP_SHADING_FLAG,
        -1,
        -1,
        -1,
        -1,
        16384,
        16384,
        0,
        0,
        0,
        0,
        0,
        NULL                    // start callback
    },
    { // impact
        0,
        0,
        0,
        0,
        0,
        &states[SN_IMPACT1],            // spawn state
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_SKIP_FLAG|GO_SKIP_SHADING_FLAG,
        -1,
        -1,
        -1,
        -1,
        16384,
        16384,
        0,
        0,
        0,
        0,
        0,
        NULL                    // start callback
    },
    { // shadow
        100,
        81920,
        102400,
        0,
        14,                             // damage (melee)
        &states[SN_SH_SPAWN1],          // spawn state
        &states[SN_SH_CHASE1],
        &states[SN_SH_RANGE_ATTACK1],
        &states[SN_SH_MELEE_ATTACK1],
        &states[SN_SH_PAIN1],
        &states[SN_SH_DESTROY1],
        &states[SN_GIB1],
        NULL,                           // shadows will not revive
        (GO_SHOOTABLE_FLAG|GO_RIGIDBODY_FLAG|GO_ANIMATE_FLAG|GO_INFIGHT_FLAG|GO_BLOCKABLE_FLAG|GO_SKIP_SHADING_FLAG),
        SFX_MONSTER_GROWL1,             // alert sound
        -1,
        SFX_MONSTER_GRUNT1,             // pain sound
        SFX_MONSTER_SCREAM1,            // destroy sound
        114688,                         // scale
        114688,
        0x8B008B00,                     // pixc
        5,
        625,                            // accel
        1638,                           // drag
        2200,                           // max vel
        default_rigidbody_start         // start callback
    },
    { // forb
        0,
        32768,                          // collision radius
        16384,
        0,
        18,                             // damage                  
        NULL,                           // spawn state
        &states[SN_FORB1],              // chase state
        NULL,
        NULL,
        NULL,
        &states[SN_FORB_DESTROY1],
        NULL,
        NULL,
        GO_NO_BLOCKMAP_FLAG|GO_SKIP_SHADING_FLAG,
        -1,
        -1,
        -1,
        SFX_BLAST1,
        32768,                          // scale
        32768,
        0x1f801f80,
        0,
        39321,                          // accel (used as fixed speed for this object)
        0,
        0,
        NULL                            // start callback
    },
    { // ceno
        100,
        81920,
        102400,
        0,
        0,                              // damage is referenced by its weapon
        &states[SN_CN_SPAWN1],          // spawn state
        &states[SN_CN_CHASE1],
        &states[SN_CN_ATTACK1],
        NULL,
        &states[SN_CN_PAIN1],
        &states[SN_CN_DESTROY1],
        &states[SN_GIB1],
        &states[SN_CN_REVIVE1],
        (GO_SHOOTABLE_FLAG|GO_ANIMATE_FLAG|GO_INFIGHT_FLAG|GO_BLOCKABLE_FLAG|GO_REVIVABLE_FLAG|GO_ITEM_SPAWN_FLAG),
        SFX_MONSTER_GROWL2,             // alert sound
        SFX_PISTOL,                     // attack sound
        SFX_MONSTER_GRUNT1,             // pain sound
        SFX_MONSTER_SCREAM3,            // destroy sound
        65536,                          // half scale x
        65536,                          // half scale y
        0,                              // pixc
        5,
        625,                            // accel
        1638,                           // drag
        2200,                           // max vel
        ceno_start                      // start callback
    }, 
    { // shotgun pickup
        0,
        65536,
        65536,
        0,
        0,
        &states[SN_PUP_SHOTGUN1],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        65536,
        65536,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    }, 
    { // mgun
        0,
        65536,
        65536,
        0,
        0,
        &states[SN_PUP_MGUN1],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        65536,
        65536,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // pistol
        0,
        65536,
        65536,
        0,
        0,
        &states[SN_PUP_PISTOL],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        32768,
        32768,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    {   // spider monster
        100,
        131072,                         // collision radius
        262144,                         // collision radius squared
        0,
        13,                             // damage is referenced by its weapon
        &states[SN_SPI_SPAWN],          // spawn state
        &states[SN_SPI_CHASE1],
        &states[SN_SPI_ATTACK1],
        NULL,
        &states[SN_SPI_PAIN1],
        &states[SN_SPI_DESTROY1],
        &states[SN_GIB1],
        &states[SN_SPI_REVIVE1],
        (GO_SHOOTABLE_FLAG|GO_ANIMATE_FLAG|GO_BLOCKABLE_FLAG|GO_REVIVABLE_FLAG|GO_RIGIDBODY_FLAG),
        SFX_MONSTER_GRUNT1,             // alert sound
        SFX_MONSTER_GRUNT1,             // attack sound
        SFX_MONSTER_GRUNT1,             // pain sound
        SFX_MONSTER_SCREAM2,            // destroy sound
        131072,                         // half scale x
        65536,                          // half scale y
        0,                              // pixc
        5,
        1250,                           // accel
        1638,                           // drag
        4400,                           // max vel
        default_rigidbody_start         // start callback
    },
    {   // mine
        0,                          // spawn health             (not used for mines)
        32768,                      // collision radius
        16384,                      // collision radius squared
        0,                          // defense
        0,                          // damage                   (not used for mine items, damage is tied to mine "weapon")
        &states[SN_THROW_MINE],     // spawn state
        NULL,                       // chase state              (not used for mines)
        NULL,                       // attack state 1
        NULL,                       // attack state 2           (not used for mines)
        NULL,                       // pain state               (not used for mines)
        &states[SN_MINE_DESTROY1],  // destroy state 1
        NULL,                       // destroy state 2          (not used for mines)
        NULL,                       // revive state             (not used for mines)
        (GO_SKIP_FLAG|GO_RIGIDBODY_FLAG|GO_SKIP_SHADING_FLAG), // flags
        -1,                         // alert sound
        -1,                         // attack sound
        -1,                         // pain sound
        SFX_BOOM,                   // destroy sound
        16384,                      // world scale
        16384,
        0,                          // pixc
        0,                          // noise perception         (not used for mines)
        49152,                      // accel
        5376,                       // drag
        0,                          // max vel
        NULL                        // start callback
    },
    { // armor
        0,
        65536,
        65536,
        0,
        0,
        &states[SN_PUP_ARMOR1],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        32768,
        32768,  
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // mine pickup
        0,
        65536,
        65536,
        0,
        0,
        &states[SN_PUP_MINE1],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        32768,
        32768,  
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // red virus key
        0,
        32768,
        32768,
        0,
        0,
        &states[SN_PUP_VIRUS_RED],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        32768,
        32768,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // blue virus key
        0,
        32768,
        32768,
        0,
        0,
        &states[SN_PUP_VIRUS_BLUE],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        32768,
        32768,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // yellow virus key
        0,
        32768,
        32768,
        0,
        0,
        &states[SN_PUP_VIRUS_YELLOW],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        32768,
        32768,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // purple virus key
        0,
        32768,
        32768,
        0,
        0,
        &states[SN_PUP_VIRUS_PURPLE],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        32768,
        32768,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // saw pickup
        0,
        65536,
        65536,
        0,
        0,
        &states[SN_PUP_SAW1],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        65536,
        65536,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // plasma
        0,
        32768,                          // collision radius
        16384,
        0,
        25,                             // damage                  
        NULL,                           // spawn state
        &states[SN_PLASMA_ORB1],        // chase state
        NULL,
        NULL,
        NULL,
        &states[SN_PLASMA_DESTROY1],
        NULL,
        NULL,
        GO_NO_BLOCKMAP_FLAG|GO_SKIP_SHADING_FLAG,
        -1,
        -1,
        -1,
        SFX_BLAST1,
        32768,                          // scale
        32768,
        0,
        0,
        42000,                          // accel (used as fixed speed for this object)
        0,
        0,
        NULL                            // start callback
    },
    { // plasma weapon pickup
        0,
        65536,
        65536,
        0,
        0,
        &states[SN_PUP_PLASMA1],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        65536,
        65536,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // radiation suit
        0,
        32768,
        32768,
        0,
        0,
        &states[SN_PUP_RAD],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        32768,
        32768,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // camper
        100,
        81920,
        102400,
        0,
        10,                             // damage
        &states[SN_CPR_SPAWN],          // spawn state
        &states[SN_CPR_CHASE],
        &states[SN_CPR_ATTACK_1],
        NULL,
        &states[SN_CPR_PAIN_1],
        &states[SN_CPR_DESTROY_1],
        &states[SN_GIB1],
        &states[SN_CPR_REVIVE1],
        (GO_SHOOTABLE_FLAG|GO_RIGIDBODY_FLAG|GO_ANIMATE_FLAG|GO_INFIGHT_FLAG|GO_BLOCKABLE_FLAG|GO_ITEM_SPAWN_FLAG|GO_REVIVABLE_FLAG),
        SFX_MONSTER_GROWL2,             // alert sound
        SFX_SHOTGUN,                    // attack sound
        SFX_MONSTER_GRUNT1,             // pain sound
        SFX_CHOKE,                      // destroy sound
        114688,                         // scale
        114688,
        0,                              // pixc
        5,
        0,                              // accel
        1638,                              // drag
        2200,                              // max vel
        default_rigidbody_start         // start callback
    },
    { // pickup charge
        0,
        65536,
        65536,
        0,
        0,
        &states[SN_PUP_CHARGE],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        SFX_HEALTH,
        -1,
        -1,
        -1,
        16384,
        16384,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start         // start callback
    },
    { // blob
        100,
        81920,
        102400,
        0,
        10,                             // damage
        &states[SN_BLOB_SPAWN],          // spawn state
        &states[SN_BLOB_CHASE_1],
        &states[SN_BLOB_ATTACK_1],
        NULL,
        &states[SN_BLOB_PAIN],
        &states[SN_BLOB_DESTROY_1],
        &states[SN_GIB1],
        &states[SN_BLOB_REVIVE1],
        (GO_SHOOTABLE_FLAG|GO_RIGIDBODY_FLAG|GO_ANIMATE_FLAG|GO_BLOCKABLE_FLAG|GO_REVIVABLE_FLAG),
        SFX_MONSTER_GROWL2,             // alert sound
        SFX_CRUSH,                      // attack sound
        SFX_CHOKE,                      // pain sound
        SFX_MONSTER_SCREAM3,            // destroy sound
        65536,                         // scale
        65536,
        0,                              // pixc
        5,
        312,                            // accel
        1638,                           // drag
        2200,                           // max vel
        default_rigidbody_start         // start callback
    },
    { // hunter
        100,
        81920,
        102400,
        0,
        24,                             // damage (melee)
        &states[SN_HU_SPAWN],           // spawn state
        &states[SN_HU_CHASE1],
        &states[SN_HU_ATTACK1],
        NULL,                           // no second attack
        &states[SN_HU_PAIN1],
        &states[SN_HU_DESTROY1],
        &states[SN_GIB1],
        &states[SN_HU_REVIVE1],         // hunters will not revive
        (GO_SHOOTABLE_FLAG|GO_RIGIDBODY_FLAG|GO_ANIMATE_FLAG|GO_INFIGHT_FLAG|GO_BLOCKABLE_FLAG|GO_ITEM_SPAWN_FLAG|GO_REVIVABLE_FLAG),
        SFX_MONSTER_GROWL1,             // alert sound
        SFX_SHOTGUN,                    // attack sound
        SFX_MONSTER_GRUNT1,             // pain sound
        SFX_CHOKE,                      // destroy sound
        114688,                         // scale
        114688,
        0,                              // pixc
        5,
        625,                            // accel
        1638,                           // drag
        2200,                           // max vel
        default_rigidbody_start         // start callback
    },
    { // siren decoration
        0,
        0,
        0,
        0,
        0,
        &states[SN_SIREN_1],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        0,
        -1,
        -1,
        -1,
        -1,
        16384,
        16384,     
        0,
        0,
        0,
        0,
        0,
        float_start         // start callback
    },
    { // queen
        100,
        163840,
        409600,
        0,
        5,                              // damage is referenced by its weapon
        &states[SN_QUEEN_SPAWN],        // spawn state
        &states[SN_QUEEN_CHASE],
        &states[SN_QUEEN_ATK1_1],
        NULL,                           // attack 2
        NULL,                           // pain
        &states[SN_QUEEN_DESTROY_1],
        NULL,
        NULL,                           // revive
        (GO_SHOOTABLE_FLAG|GO_ANIMATE_FLAG),
        SFX_MONSTER_GROWL2,             // alert sound
        SFX_PISTOL,                     // attack sound
        SFX_MONSTER_GRUNT1,             // pain sound
        SFX_MONSTER_SCREAM3,            // destroy sound
        131072,                         // half scale x
        131072,                         // half scale y
        0,                              // pixc
        0,
        2000,                           // accel
        1092,                           // drag
        8000,                          // max vel
        float_start                     // start callback
    },
    { // explosion
        0,
        0,
        0,
        0,
        0,                              // damage is referenced by its weapon
        &states[SN_EXPLO_1],            // spawn state
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG|GO_SKIP_FLAG,
        -1,                             // alert sound
        -1,                             // attack sound
        -1,                             // pain sound
        -1,                             // destroy sound
        131072,                         // half scale x
        131072,                         // half scale y
        0,                              // pixc
        0,
        0,                              // accel
        0,                              // drag
        0,                              // max vel
        default_rigidbody_start         // start callback
    },
    { // body decoration
        0,
        81920,
        102400,
        0,
        0,
        &states[SN_BODY_DECO],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG,
        -1,
        -1,
        -1,
        -1,
        114688,
        114688,     
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start
    },
    { // tank
        0,
        163840,
        409600,
        0,
        0,
        &states[SN_TANK],
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        GO_RIGIDBODY_FLAG|GO_BLOCKABLE_FLAG,
        -1,
        -1,
        -1,
        -1,
        65536,
        131072,
        0,
        0,
        0,
        0,
        0,
        default_rigidbody_start
    }
};

/**
 * @brief load_sprite_textures
 * get_sprite_cel_at(), which uses get_cel_at(), internally, will only work during the first time
 * this function runs, which is at engine startup. The game alters next pointers while scenes are 
 * built, thus breaking the original chain as it comes in during the master load of linked cels.
 */
void load_sprite_textures(void)
{
    // it is important for all cel pointers to be null
    // if a mipmapped value is left empty, a higher one will be grabbed
    memset(sprite_textures, 0, sizeof(texture_t) * MAX_SPRITE_TEXTURES * SPRITEDIR_MAX);

    spriteccbs = load_cel("Assets/spriteccbs.cel", MEMTYPE_VRAM);

    if (!spriteccbs)
    {
        printf("Error: spriteccbs.cel not found\n");
        return;
    }

    // pistol ------------------------------------------------------------------------------------------

    sprite_textures[0][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(0); // pistol_1.bmp.cel
    sprite_textures[1][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(1); // pistol_2.bmp.cel
    sprite_textures[2][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(2); // pistol_3.bmp.cel
    
    // shotgun -----------------------------------------------------------------------------------------

    sprite_textures[3][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(3); // shotgun_1.bmp.cel
    sprite_textures[4][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(4); // shotgun_2.bmp.cel
    sprite_textures[5][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(5); // shotgun_3.bmp.cel
    sprite_textures[6][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(6); // shotgun_4.bmp.cel
    sprite_textures[7][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(7); // shotgun_5.bmp.cel
    sprite_textures[8][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(8); // shotgun_6.bmp.cel
    sprite_textures[9][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(9); // shotgun_7.bmp.cel

    // machine gun -------------------------------------------------------------------------------------

    sprite_textures[10][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(10); // mgun_1.bmp.cel
    sprite_textures[11][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(11); // mgun_2.bmp.cel
    sprite_textures[12][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(12); // mgun_3.bmp.cel

    // detonator ---------------------------------------------------------------------------------------

    sprite_textures[13][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(13); // detonator_1.bmp.cel
    sprite_textures[14][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(14); // detonator_2.bmp.cel
    sprite_textures[15][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(15); // detonator_3.bmp.cel

    // fist --------------------------------------------------------------------------------------------

    sprite_textures[16][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(16); // fist_1.bmp.cel
    sprite_textures[17][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(17); // fist_2.bmp.cel
    sprite_textures[18][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(18); // fist_3.bmp.cel

    // forb --------------------------------------------------------------------------------------------

    // active
    sprite_textures[19][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(19); // forb_1.bmp.cel
    sprite_textures[20][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(20); // forb_2.bmp.cel
    // exploding
    sprite_textures[21][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(21); // forb_3.bmp.cel
    sprite_textures[22][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(22); // forb_4.bmp.cel
    sprite_textures[23][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(23); // forb_5.bmp.cel

    // blood -------------------------------------------------------------------------------------------

    sprite_textures[24][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(24);

    // impact ------------------------------------------------------------------------------------------

    sprite_textures[25][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(25);
    sprite_textures[26][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(26);

    /* this was replaced by destroy 2 artwork
    // goop --------------------------------------------------------------------------------------------

    sprite_textures[27][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(27); // goop_192_64.bmp.cel
    sprite_textures[27][SPRITEDIR_192].cels[MIPMAP_2] = get_sprite_cel_at(28); // goop_192_32.bmp.cel
    sprite_textures[27][SPRITEDIR_192].cels[MIPMAP_3] = get_sprite_cel_at(29); // goop_192_16.bmp.cel
    */

    // teleport ----------------------------------------------------------------------------------------

    sprite_textures[27][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(27); // telep_1.bmp.cel
    sprite_textures[28][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(28); // telep_2.bmp.cel
    sprite_textures[29][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(29); // telep_3.bmp.cel
    sprite_textures[30][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(30); // telep_4.bmp.cel

    // shadow ------------------------------------------------------------------------------------------

    // walk
    sprite_textures[31][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(56); // shadow_192_64_walk_1.bmp.cel
    sprite_textures[32][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(57); // shadow_192_64_walk_2.bmp.cel
    sprite_textures[33][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(58); // shadow_192_64_walk_3.bmp.cel
    sprite_textures[34][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(59); // shadow_192_64_walk_4.bmp.cel

    sprite_textures[31][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(72); // shadow_96_64_walk_1.bmp.cel
    sprite_textures[32][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(73); // shadow_96_64_walk_2.bmp.cel
    sprite_textures[33][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(74); // shadow_96_64_walk_3.bmp.cel
    sprite_textures[34][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(75); // shadow_96_64_walk_4.bmp.cel

    sprite_textures[31][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(64); // shadow_64_64_walk_1.bmp.cel
    sprite_textures[32][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(65); // shadow_64_64_walk_2.bmp.cel
    sprite_textures[33][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(66); // shadow_64_64_walk_3.bmp.cel
    sprite_textures[34][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(67); // shadow_64_64_walk_4.bmp.cel

    sprite_textures[31][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(43); // shadow_160_64_walk_1.bmp.cel
    sprite_textures[32][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(44); // shadow_160_64_walk_2.bmp.cel
    sprite_textures[33][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(45); // shadow_160_64_walk_3.bmp.cel
    sprite_textures[34][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(46); // shadow_160_64_walk_4.bmp.cel

    sprite_textures[31][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(35); // shadow_128_64_walk_1.bmp.cel
    sprite_textures[32][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(36); // shadow_128_64_walk_2.bmp.cel
    sprite_textures[33][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(37); // shadow_128_64_walk_3.bmp.cel
    sprite_textures[34][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(38); // shadow_128_64_walk_4.bmp.cel

    // attack
    sprite_textures[35][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(47); // shadow_192_64_attack_1.bmp.cel    
    sprite_textures[36][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(48); // shadow_192_64_attack_2.bmp.cel    
    sprite_textures[37][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(49); // shadow_192_64_attack_3.bmp.cel    
    sprite_textures[38][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(50); // shadow_192_64_attack_4.bmp.cel

    sprite_textures[35][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(68); // shadow_96_64_attack_1.bmp.cel    
    sprite_textures[36][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(69); // shadow_96_64_attack_2.bmp.cel    
    sprite_textures[37][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(70); // shadow_96_64_attack_3.bmp.cel    
    sprite_textures[38][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(71); // shadow_96_64_attack_4.bmp.cel

    sprite_textures[35][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(60); // shadow_64_64_attack_1.bmp.cel    
    sprite_textures[36][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(61); // shadow_64_64_attack_2.bmp.cel    
    sprite_textures[37][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(62); // shadow_64_64_attack_3.bmp.cel    
    sprite_textures[38][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(63); // shadow_64_64_attack_4.bmp.cel

    sprite_textures[35][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(39); // shadow_160_64_attack_1.bmp.cel    
    sprite_textures[36][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(40); // shadow_160_64_attack_2.bmp.cel    
    sprite_textures[37][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(41); // shadow_160_64_attack_3.bmp.cel    
    sprite_textures[38][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(42); // shadow_160_64_attack_4.bmp.cel

    sprite_textures[35][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(31); // shadow_128_64_attack_1.bmp.cel    
    sprite_textures[36][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(32); // shadow_128_64_attack_2.bmp.cel    
    sprite_textures[37][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(33); // shadow_128_64_attack_3.bmp.cel    
    sprite_textures[38][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(34); // shadow_128_64_attack_4.bmp.cel

    // destroy
    sprite_textures[39][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(51); // shadow_192_64_destroy_1.bmp.cel
    sprite_textures[40][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(52); // shadow_192_64_destroy_2.bmp.cel
    sprite_textures[41][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(53); // shadow_192_64_destroy_3.bmp.cel
    sprite_textures[42][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(54); // shadow_192_64_destroy_4.bmp.cel

    // revive others
    sprite_textures[43][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(55); // shadow_192_64_revive.bmp.cel

    // ceno --------------------------------------------------------------------------------------------

    // move
    sprite_textures[44][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(76);  // ceno_128_32_1.bmp.cel
    sprite_textures[44][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(79);  // ceno_160_32_1.bmp.cel
    sprite_textures[44][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(82);  // ceno_192_32_1.bmp.cel
    sprite_textures[44][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(88);   // ceno_64_32_1.bmp.cel
    sprite_textures[44][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(91);   // ceno_96_32_1.bmp.cel

    // attack
    sprite_textures[45][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(77);  // ceno_128_32_attack_1.bmp.cel
    sprite_textures[46][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(78);  // ceno_128_32_attack_2.bmp.cel

    sprite_textures[45][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(80);  // ceno_160_32_attack_1.bmp.cel
    sprite_textures[46][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(81);  // ceno_160_32_attack_2.bmp.cel

    sprite_textures[45][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(83);  // ceno_192_32_attack_1.bmp.cel
    sprite_textures[46][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(84);  // ceno_192_32_attack_2.bmp.cel

    sprite_textures[45][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(89);   // ceno_64_32_attack_1.bmp.cel
    sprite_textures[46][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(90);   // ceno_64_32_attack_2.bmp.cel

    sprite_textures[45][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(92);   // ceno_96_32_attack_1.bmp.cel
    sprite_textures[46][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(93);   // ceno_96_32_attack_2.bmp.cel

    // destroy
    sprite_textures[47][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(85);  // ceno_192_32_destroy_1.bmp.cel
    sprite_textures[48][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(86);  // ceno_192_32_destroy_2.bmp.cel
    sprite_textures[49][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(87);  // ceno_192_32_destroy_3.bmp.cel

    // pickups -----------------------------------------------------------------------------------------

    sprite_textures[50][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(94);  // pupshotgun_1.bmp.cel
    sprite_textures[51][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(95);  // pupmgun_1.bmp.cel
    sprite_textures[52][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(96);  // puppistol_1.bmp.cel
    sprite_textures[53][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(97);  // medkit_1.bmp.cel

    // spider monster ----------------------------------------------------------------------------------

    // walk
    sprite_textures[54][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(106); // spider_192_64_1.bmp.cel
    sprite_textures[55][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(107); // spider_192_64_2.bmp.cel
    sprite_textures[56][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(108); // spider_192_64_3.bmp.cel
    sprite_textures[57][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(109); // spider_192_64_4.bmp.cel

    sprite_textures[54][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(120); // spider_96_64_1.bmp.cel
    sprite_textures[55][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(121); // spider_96_64_2.bmp.cel
    sprite_textures[56][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(122); // spider_96_64_3.bmp.cel
    sprite_textures[57][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(123); // spider_96_64_4.bmp.cel

    sprite_textures[54][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(116); // spider_64_64_1.bmp.cel
    sprite_textures[55][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(117); // spider_64_64_2.bmp.cel
    sprite_textures[56][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(118); // spider_64_64_3.bmp.cel
    sprite_textures[57][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(119); // spider_64_64_4.bmp.cel

    sprite_textures[54][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(102); // spider_160_64_1.bmp.cel
    sprite_textures[55][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(103); // spider_160_64_2.bmp.cel
    sprite_textures[56][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(104); // spider_160_64_3.bmp.cel
    sprite_textures[57][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(105); // spider_160_64_4.bmp.cel

    sprite_textures[54][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(98); // spider_128_64_1.bmp.cel
    sprite_textures[55][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(99); // spider_128_64_2.bmp.cel
    sprite_textures[56][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(100); // spider_128_64_3.bmp.cel
    sprite_textures[57][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(101); // spider_128_64_4.bmp.cel

    // attack
    sprite_textures[58][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(110); // spider_192_64_attack_1.bmp.cel
    sprite_textures[59][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(111); // spider_192_64_attack_2.bmp.cel    
    sprite_textures[60][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(112); // spider_192_64_attack_3.bmp.cel

    // destroy
    sprite_textures[61][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(113);  // spider_192_64_destroy_1.bmp.cel
    sprite_textures[62][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(114);  // spider_192_64_destroy_2.bmp.cel
    sprite_textures[63][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(115);  // spider_192_64_destroy_3.bmp.cel

    // in-game mine ------------------------------------------------------------------------------------

    sprite_textures[64][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(124);  // mine.bmp.cel

    // mine weapon -------------------------------------------------------------------------------------

    sprite_textures[65][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(125);  // mine_1.bmp.cel
    sprite_textures[66][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(126);  // mine_2.bmp.cel
    sprite_textures[67][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(127);  // mine_3.bmp.cel

    // explosion ---------------------------------------------------------------------------------------

    sprite_textures[68][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(128);  // boom_1.bmp.cel
    sprite_textures[69][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(129);  // boom_2.bmp.cel
    sprite_textures[70][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(130);  // boom_3.bmp.cel
    sprite_textures[71][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(131);  // boom_4.bmp.cel

    // gib ---------------------------------------------------------------------------------------------

    sprite_textures[72][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(132);  // gib_1.bmp.cel
    sprite_textures[73][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(133);  // gib_2.bmp.cel
    sprite_textures[74][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(134);  // gib_3.bmp.cel
    sprite_textures[75][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(135);  // gib_4.bmp.cel

    // armor pickup ------------------------------------------------------------------------------------

    sprite_textures[76][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(136);  // armor_1.bmp.cel

    // mine pickup -------------------------------------------------------------------------------------

    sprite_textures[77][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(137);  // pupmine_1.bmp.cel

    // red virus card pickup ----------------------------------------------------------------------------

    sprite_textures[78][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(138);  // virus_a.bmp.cel

    // saw weapon --------------------------------------------------------------------------------------

    sprite_textures[79][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(142);  // saw_1.bmp.cel
    sprite_textures[80][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(143);  // saw_2.bmp.cel
    sprite_textures[81][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(144);  // saw_3.bmp.cel

    // saw pup -----------------------------------------------------------------------------------------

    sprite_textures[82][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(145);  // pupsaw_1.bmp.cel

    // blue virus card pickup --------------------------------------------------------------------------

    sprite_textures[83][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(139);  // virus_b.bmp.cel

    // yellow virus card pickup -------------------------------------------------------------------------

    sprite_textures[84][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(140);  // virus_c.bmp.cel

    // plasma orb --------------------------------------------------------------------------------------

    sprite_textures[85][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(146); // forb2_1.bmp.cel
    sprite_textures[86][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(147); // forb2_2.bmp.cel

    // plasma weapon -----------------------------------------------------------------------------------

    sprite_textures[87][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(148);  // plasma_1.bmp.cel
    sprite_textures[88][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(149);  // plasma_2.bmp.cel

    // plasma weapon pickup ----------------------------------------------------------------------------

    sprite_textures[89][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(150);  // pupplasma_1.bmp.cel

    // radiation suit pickup ---------------------------------------------------------------------------

    sprite_textures[90][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(153);  // puprad_1.bmp.cel

    // camper ------------------------------------------------------------------------------------------

    // idle
    sprite_textures[91][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(154);  // camper_128.bmp.cel
    sprite_textures[91][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(158);  // camper_160.bmp.cel
    sprite_textures[91][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(162);  // camper_192.bmp.cel
    sprite_textures[91][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(170);   // camper_64.bmp.cel
    sprite_textures[91][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(174);   // camper_96.bmp.cel

    // attack
    sprite_textures[92][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(156);  // camper_128_attack_1.bmp.cel
    sprite_textures[93][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(157);  // camper_128_attack_2.bmp.cel

    sprite_textures[92][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(160);  // camper_160_attack_1.bmp.cel
    sprite_textures[93][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(161);  // camper_160_attack_2.bmp.cel

    sprite_textures[92][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(164);  // camper_192_attack_1.bmp.cel
    sprite_textures[93][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(165);  // camper_192_attack_2.bmp.cel

    sprite_textures[92][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(172);   // camper_64_attack_1.bmp.cel
    sprite_textures[93][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(173);   // camper_64_attack_2.bmp.cel

    sprite_textures[92][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(176);   // camper_96_attack_1.bmp.cel
    sprite_textures[93][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(177);   // camper_96_attack_2.bmp.cel

    // destroy
    sprite_textures[94][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(166);  // camper_192_destroy_1.bmp.cel
    sprite_textures[95][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(167);  // camper_192_destroy_2.bmp.cel
    sprite_textures[96][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(168);  // camper_192_destroy_3.bmp.cel
    sprite_textures[97][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(169);  // camper_192_destroy_4.bmp.cel

    // pain
    sprite_textures[98][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(178);  // camper_pain_1.bmp.cel
    sprite_textures[99][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(179);  // camper_pain_2.bmp.cel

    // armed
    sprite_textures[100][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(155);  // camper_128_armed.bmp.cel
    sprite_textures[100][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(159);  // camper_160_armed.bmp.cel
    sprite_textures[100][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(163);  // camper_192_armed.bmp.cel
    sprite_textures[100][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(171);   // camper_64_armed.bmp.cel
    sprite_textures[100][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(175);   // camper_96_armed.bmp.cel

    // charge pickup -----------------------------------------------------------------------------------

    sprite_textures[101][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(180);  // pupcharge.bmp.cel

    // blop --------------------------------------------------------------------------------------------

    // walk
    sprite_textures[102][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(187); // blob_192_1.bmp.cel
    sprite_textures[103][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(188); // blob_192_2.bmp.cel
    sprite_textures[104][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(189); // blob_192_3.bmp.cel

    sprite_textures[102][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(193); // blob_96_1.bmp.cel
    sprite_textures[103][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(194); // blob_96_2.bmp.cel
    sprite_textures[104][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(195); // blob_96_3.bmp.cel

    sprite_textures[102][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(190); // blob_64_1.bmp.cel
    sprite_textures[103][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(191); // blob_64_2.bmp.cel
    sprite_textures[104][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(192); // blob_64_3.bmp.cel

    sprite_textures[102][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(184); // blob_160_1.bmp.cel
    sprite_textures[103][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(185); // blob_160_2.bmp.cel
    sprite_textures[104][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(186); // blob_160_3.bmp.cel

    sprite_textures[102][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(181); // blob_128_1.bmp.cel
    sprite_textures[103][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(182); // blob_128_2.bmp.cel
    sprite_textures[104][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(183); // blob_128_3.bmp.cel

    // attack
    sprite_textures[105][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(196);  // blob_atk_1.bmp.cel
    sprite_textures[106][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(197);  // blob_atk_2.bmp.cel
    sprite_textures[107][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(198);  // blob_atk_3.bmp.cel

    // destroy
    sprite_textures[108][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(199);  // blob_destroy_1.bmp.cel
    sprite_textures[109][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(200);  // blob_destroy_2.bmp.cel
    sprite_textures[110][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(201);  // blob_destroy_3.bmp.cel

    // hunter ------------------------------------------------------------------------------------------

    // walk

    sprite_textures[111][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(216); // hunter_192_1.bmp.cel
    sprite_textures[112][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(217); // hunter_192_2.bmp.cel
    sprite_textures[113][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(218); // hunter_192_3.bmp.cel
    sprite_textures[114][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(219); // hunter_192_4.bmp.cel

    sprite_textures[111][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(234); // hunter_96_1.bmp.cel
    sprite_textures[112][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(235); // hunter_96_2.bmp.cel
    sprite_textures[113][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(236); // hunter_96_3.bmp.cel
    sprite_textures[114][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(237); // hunter_96_4.bmp.cel

    sprite_textures[111][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(227); // hunter_64_1.bmp.cel
    sprite_textures[112][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(228); // hunter_64_2.bmp.cel
    sprite_textures[113][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(229); // hunter_64_3.bmp.cel
    sprite_textures[114][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(230); // hunter_64_4.bmp.cel

    sprite_textures[111][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(209); // hunter_160_1.bmp.cel
    sprite_textures[112][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(210); // hunter_160_2.bmp.cel
    sprite_textures[113][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(211); // hunter_160_3.bmp.cel
    sprite_textures[114][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(212); // hunter_160_4.bmp.cel

    sprite_textures[111][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(202); // hunter_128_1.bmp.cel
    sprite_textures[112][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(203); // hunter_128_2.bmp.cel
    sprite_textures[113][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(204); // hunter_128_3.bmp.cel
    sprite_textures[114][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(205); // hunter_128_4.bmp.cel

    // attack
    sprite_textures[115][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(206);  // hunter_128_armed.bmp.cel
    sprite_textures[116][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(207);  // hunter_128_attack_1.bmp.cel
    sprite_textures[117][SPRITEDIR_128].cels[MIPMAP_1] = get_sprite_cel_at(208);  // hunter_128_attack_2.bmp.cel

    sprite_textures[115][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(213);  // hunter_160_armed.bmp.cel
    sprite_textures[116][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(214);  // hunter_160_attack_1.bmp.cel
    sprite_textures[117][SPRITEDIR_160].cels[MIPMAP_1] = get_sprite_cel_at(215);  // hunter_160_attack_2.bmp.cel

    sprite_textures[115][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(220);  // hunter_192_armed.bmp.cel
    sprite_textures[116][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(221);  // hunter_192_attack_1.bmp.cel
    sprite_textures[117][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(222);  // hunter_192_attack_2.bmp.cel

    sprite_textures[115][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(231);   // hunter_64_armed.bmp.cel
    sprite_textures[116][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(232);   // hunter_64_attack_1.bmp.cel
    sprite_textures[117][SPRITEDIR_64].cels[MIPMAP_1] = get_sprite_cel_at(233);   // hunter_64_attack_2.bmp.cel

    sprite_textures[115][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(238);   // hunter_96_armed.bmp.cel
    sprite_textures[116][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(239);   // hunter_96_attack_1.bmp.cel
    sprite_textures[117][SPRITEDIR_96].cels[MIPMAP_1] = get_sprite_cel_at(240);   // hunter_96_attack_2.bmp.cel

    // destroy
    sprite_textures[118][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(223);  // hunter_192_destroy_1.bmp.cel
    sprite_textures[119][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(224);  // hunter_192_destroy_2.bmp.cel
    sprite_textures[120][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(225);  // hunter_192_destroy_3.bmp.cel
    sprite_textures[121][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(226);  // hunter_192_destroy_4.bmp.cel

    // pain
    sprite_textures[122][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(241);  // hunter_pain_1.bmp.cel
    sprite_textures[123][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(242);  // hunter_pain_2.bmp.cel

    // purple virus card pickup ----------------------------------------------------------------------------

    sprite_textures[124][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(141);  // virus_d.bmp.cel

    // siren -----------------------------------------------------------------------------------------------

    sprite_textures[125][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(243);  // siren_1.bmp.cel
    sprite_textures[126][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(244);  // siren_2.bmp.cel
    sprite_textures[127][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(245);  // siren_3.bmp.cel
    sprite_textures[128][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(246);  // siren_4.bmp.cel
   
    // explosion -------------------------------------------------------------------------------------------

    sprite_textures[129][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(247);  // explo_1.bmp.cel
    sprite_textures[130][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(248);  // explo_2.bmp.cel
    sprite_textures[131][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(249);  // explo_3.bmp.cel
    sprite_textures[132][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(250);  // explo_4.bmp.cel

    // tank ------------------------------------------------------------------------------------------------

    sprite_textures[133][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(251);  // Tank.bmp.cel

    // queen -----------------------------------------------------------------------------------------------

    sprite_textures[134][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(252);  // queen_192_1.bmp.cel
    sprite_textures[135][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(253);  // queen_192_atk_1.bmp.cel
    sprite_textures[136][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(254);  // queen_192_destroy_1.bmp.cel
    sprite_textures[137][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(255);  // queen_192_destroy_2.bmp.cel
    sprite_textures[138][SPRITEDIR_192].cels[MIPMAP_1] = get_sprite_cel_at(256);  // queen_192_destroy_3.bmp.cel

    /* 
        Now grab just sprites. These are typically GUI elements and not part of the 3D "world". 
        Why is it not held in sprite_textures? Because these sprites do not need mipmapping.
    */

    sprites[0] = get_sprite_cel_at(151); // aleft.bmp.cel
    sprites[1] = get_sprite_cel_at(152); // aright.bmp.cel

    create_gobj_plut_swaps();
    create_weapon_plut_swaps();
}
