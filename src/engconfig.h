// various engine-level compilation settings here.

#ifndef ENG_CONFIG_H
#define ENG_CONFIG_H

// debug related
#define DEBUG_MODE 1                        // enables debug mode and allow for various console outputs
#define GIVE_ME_ALL_KEYS 0                  // start with all keys
#define GIVE_ME_ALL_WEAPONS 0               // start with all weapons
#define SHOW_FPS 1                          // display fps counter
#define GOD_MODE 1                          // player can't be hurt
#define DUMB_ENEMIES 0                      // enemies do not react
#define LOCK_FRAMERATE 1                    // 1 for steady framerate, disable to test performance
#define ENEMY_NOISE 1                       // 0 to disable enemies from alerting other enemies

// new game starting map, player position, and facing angle.
// override this to spawn anywhere when starting a new game.
#define START_MAP_NUM 0                     // first map to load
#define START_WX_F16 UDB_TO_3DO(0)          // enter UDB units, this converts it to 1/16th scale for you (engine scale)
#define START_WZ_F16 UDB_TO_3DO(0)          // enter UDB units, this converts it to 1/16th scale for you (engine scale)
#define START_WA_F16 ML_ANG_64_F16          // ensure this is 0-255 rather than 0-359
#define MAX_MAPS 2                          // how many maps in game? set up in maps.c

// game
#define TARGET_FRAME_TIME_MS 33             // target frame = 1/30 x 1000(ms)
#define MAX_HEALTH 100
#define MAX_ARMOR MAX_HEALTH
#define MAX_HEALTH_F16 6553600
#define MAX_ARMOR_F16 MAX_HEALTH_F16
#define MIN_HEALTH 0
#define DEFAULT_KICKBACK_F16 12000          // used when pushing things around
#define DEFAULT_KICKBACK_MAXVEL_F16 2200    // used when pushing things around

// map related
#define MAP_MEM_BYTES 278000                // max memory for a single map. engine maintains 2 blocks of this size at a time.
#define SCRATCH_BUFFER_SIZE 65536
#define BLOCKMAP_QUEUE_MAX 9                // max queue size for blockmap scans/processing

// map overlay
#define CANVAS_W (320)
#define CANVAS_H (240)
#define CANVAS_W_M1 (CANVAS_W - 1)
#define CANVAS_H_M1 (CANVAS_H - 1)
#define CANVAS_CX (CANVAS_W >> 1)
#define CANVAS_CY (CANVAS_H >> 1)
#define CANVAS_CX_M1 (CANVAS_CX - 1)
#define CANVAS_CY_M1 (CANVAS_CY - 1)
#define CANVAS_BYTES (CANVAS_W * CANVAS_H >> 3) // 9600 = 320 x 240 divided by 8 for 1 bpp

// audio
#define DEFAULT_VOLUME 88                   // between 1 and 100, inclusive
#define MAX_MUSIC_AMP_OPTIONS 9             // music amplitude setting
#define NUMBUFFS 4
#define NUMBLOCKS 6
#define BLOCKSIZE 2048
#define BUFSIZE (NUMBLOCKS*BLOCKSIZE)

// graphics related
#define MAX_SPRITE_TEXTURES 140
#define MAX_REND_LIST_CELS 164
#define Z_NEAR_F16 135004
#define Z_FAR_F16 1572864
#define Z_FAR2_F16 1736704
#define Z_FAR_SQUARED_F16 37748736
#define FOV_F16 2981888                     // 45.5* in 3DO units
#define MIPMAP 1
#define MIPMAP_NEAR_F16 1310720             // highest res less than this distance
#define LIGHT_SHADE_DIST_1 0                // normal
#define LIGHT_SHADE_DIST_2 655360
#define LIGHT_SHADE_DIST_3 983040
#define LIGHT_SHADE_DIST_4 1310720          // darkest
#define Z_WALL_CLIP_F16 72089
#define Z_LUT_SIZE 512
#define Z_LUT_SHIFT 9
#define SCREEN_WIDTH 320 
#define SCREEN_HEIGHT 240
#define SCREEN_WIDTH_F16 20971520
#define SCREEN_HEIGHT_F16 15728640
#define HALF_SCREEN_WIDTH_F16 10485760
#define HALF_SCREEN_HEIGHT_F16 7864320
#define VIEW_DIST_F16 16777216
#define INVERSE_VIEW_DIST_F16 256
#define VIEW_DIST_SHIFT 8
#define CAM_BOBBLE_INC_F16 1048576          // camera bobbing step size
#define CAM_BOBBLE_SCALE_F16 10923          // camera bobbing step scale
#define PLAYER_HEIGHT 163840                // Y offset for camera POV
#define GUN_BOBBLE_INC_F16 524288           // gun bobbing step size
#define GUN_BOBBLE_SCALE_F16 262144         // gun bobbing step scale
#define GUN_SWAY_INC_F16 262144             // gun sway step size
#define GUN_SWAY_SCALE_F16 393216           // gun sway step scale
#define HALF_FOV_F16 1490944     
#define STATIC_GOBJ_POOL_SIZE 38
#define MAX_SEC_BATCH_SIZE 52
#define UNREACHABLE_HEIGHT_F16 65536        // impassable height between two sectors or x2 for max drop height for enemies
#define MAX_SPRITES_PER_SEC 24
#define SEC_SPRITE_BUFFER_SIZE 96           // 4 * MAX_SPRITES_PER_SEC

// various controls
#define RAD_ACTIVE_TICKS 540                // how long does chem suit last
#define DOOR_TICK_DELAY 250                 // how long doors stay open
#define MAX_BULLET_BLOCK_SCAN 10            // how far do bullets travel
#define MAX_SPECIAL_BLOCK_SCAN 2            // how far to check specials
#define MAX_NOISE_LEVEL 20                  // how much noise can exist per frame
#define BLOOD_SPLATTER_DIST_F16 2097152     // damaging enemies closer than this will splatter blood on the screen
#define GRAVITY_F16 -8192                   // how much vertical force pulls on game objects
#define MAX_FALL_VELOCITY 163840            // game object terminal velocity
#define FALL_GRUNT_HEIGHT_F16 262144        // player grunts after falling this much
#define SECTOR_RAISE_VEL_F16 2500           // how much sectors raise/drop per frame
#define SECTOR_RAISE_SPEED_F16 2500
#define HAZARD_DAMAGE 5                     // hp to remove when inside chem area
#define HAZARD_TICKS 40                     // time between chem damage
#define END_CHASE_DISTANCE2_F16 131072000   // squared distance enemies stop tracking target
#define LSPECIAL_DISTANCE_F16 262144
#define MAX_JOURNAL_PAGES 5

// game saves
#define GAMEDB_MAP_DATA_SIZE 64
#define MAX_SAVEFILE_LEN 18
#define MAX_SAVEFILES 4
#define ABS_MAX_SAVEFILE_LEN 25
#define MAX_SAVEFILE_USER_LEN 7
#define GAMESAVE_PREFIX "MATI."              // use 4 uppercase letters and a period (font only supports uppercase)

// input
#define MAX_MOUSE_SENS_OPTIONS 9

#endif // ENG_CONFIG_H