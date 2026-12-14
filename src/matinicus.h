#ifndef MATINICUS_H
#define MATINICUS_H

#include "engconfig.h"
#include "sfx.h"
#include "maths.h"
#include "regmem.h"
#include "textures.h"

#include "operamath.h"
#include "types.h"
#include "celutils.h"
#include "stdio.h"
#include "timers.h"
#include "sfx.h"
#include "textlib.h"
#include "timerutils.h"
#include "displayutils.h"
#include "event.h"
#include "fontlib.h"
#include "audio.h"

#define IS_PAL_REGION() (eng_core.region_id == DI_TYPE_PAL1)

#define OPT_ENABLE_MOUSE 0x1
#define OPT_ENABLE_EASY 0x2
#define OPT_ENABLE_CAM_BOB 0x4

#define SEC_WLD_X(sector, quad, index) (sector->world_vertices[quad->vertex_luts[index]][X_AXIS])
#define SEC_WLD_Y(sector, quad, index) (sector->world_vertices[quad->vertex_luts[index]][Y_AXIS])
#define SEC_WLD_Z(sector, quad, index) (sector->world_vertices[quad->vertex_luts[index]][Z_AXIS])

#define CURR_SCREEN_BITMAP_BUFFER eng_core.sc->sc_Bitmaps[eng_core.sc->sc_CurrentScreen]->bm_Buffer
#define CURR_SCREEN_BITMAP_ITEM eng_core.sc->sc_BitmapItems[eng_core.sc->sc_CurrentScreen]
#define CURR_SCREEN_ITEM eng_core.sc->sc_ScreenItems[eng_core.sc->sc_CurrentScreen]

// value divided by 16 and shifted to 16.16 fixed point
#define UDB_TO_3DO(p) (p << 12)

#define QUAD_VERT_COUNT 4
#define MAX_CHILD_SECTORS 12 

#define QUAD_FLAG_CULL 0x1
#define QUAD_FLAG_CLIP_BOT 0x2 // clamps texture from bottom up (pillars coming down)
#define QUAD_FLAG_ACTIVE 0x4
#define QUAD_FLAG_CLIP_TOP 0x8 // clamps texture from top to bottom (doors sliding up)

#define CULL_QUAD(q) ((q)->flags |= QUAD_FLAG_CULL)
#define INSERT_QUAD(q) ((q)->flags &= ~QUAD_FLAG_CULL)
#define IS_QUAD_CULLED(q) ((q)->flags & QUAD_FLAG_CULL)

typedef frac16 vec2f16[2];

enum 
{
	MIPMAP_1,	// 0
	MIPMAP_2,	// 1
	MIPMAP_MAX
};

// tints for weapons, environment, and game objects
// simulates colored lighting
typedef enum 
{
	TINT_R = 0,
	TINT_G,
	TINT_B,
	TINT_MAX
} tint_t;

// various linedef specials
typedef enum 
{
	LDEF_NO_SPECIAL = 0,
	LDEF_TELEPORT_SPECIAL,
	LDEF_SKYBOX_SPECIAL,
	LDEF_LINEAR_TELEPORT_SPECIAL,
	LDEF_STROBE_SPECIAL,
	LDEF_DROP_SECTORS_SPECIAL,
	LDEF_TRANS_TELEPORT_SPECIAL,
	LDEF_MAP_SWITCH_SPECIAL,
	LDEF_RAISE_SECTORS_SPECIAL,
	LDEF_REMOTE_UNLOCK_SPECIAL,
	LDEF_JOURNAL_SPECIAL,
	LDEF_REMOTE_OPEN_SPECIAL,
	LDEF_TRAP_SPECIAL,
	LDEF_CUSTOM_SPECIAL,
	LDEF_ELEVATOR_SPECIAL,
	LDEF_ENDLESS_SPECIAL, // 15
	MAX_LDEF_SPECIALS
} ldef_special_t;

typedef struct 
{
	bool shootable;		// can it be triggered by using weapons
	bool auto_trigger;	// does it require a manual action or just pass over it / bump it.
} ldef_special_info_t, *ldef_special_info_tp;

typedef enum 
{
	CT_GAME_OBJECT,
	CT_WALL
} collider_type_t;

typedef struct 
{
	CCB *cels[MIPMAP_MAX]; // mipmap slots
	uint16 plut_swaps[TINT_MAX][16]; // 4bpp = 16 colors
} texture_t, *texture_tp, **texture_tpp;

typedef struct 
{
	texture_tpp texture_map_p;	// entry into texture_map
	texture_tp og;
	uint32 frame_count;			// up to MAX_TEXTURE_ANI_FRAMES
	uint32 frame_index;
	uint32 frames[MAX_TEXTURE_ANI_FRAMES];
} texture_ani_t, *texture_ani_tp;

typedef struct 
{
	bool hit;
	void *collider;
	collider_type_t ct;
	frac16 hit_x;
	frac16 hit_y;
	frac16 distance;
	int32 sector_index;
} hit_collision_t, *hit_collision_tp;

typedef struct 
{
    frac16 x1;
    frac16 y1;
    frac16 x2;
    frac16 y2;
} line_seg_t, *line_seg_tp;

typedef struct 
{
    frac16 x;
    frac16 y;
} point2_t, *point2_tp;

// handy for indexing 3d vector arrays
enum 
{
	X_AXIS = 0,
	Y_AXIS,
	Z_AXIS,
	W_AXIS
};

// axis-aligned bounding box
typedef struct 
{
	frac16 minx;
	frac16 miny;
	frac16 maxx;
	frac16 maxy;
	frac16 width;
	frac16 height;
	frac16 area;
} aabb_t, *aabb_tp;

// all polygons are quads
typedef enum 
{
	QT_VERT = 0,	// vertical quads
	QT_FLAT			// horizontal quads
} quad_type_t;

typedef struct 
{
	uint32 vertex_luts[QUAD_VERT_COUNT];
	vec3f16 world_center;
	Point screen[QUAD_VERT_COUNT];		// 2d projection coords mapped onto cel
	uint32 flags;
	frac16 bs_radius_a;					// bounding sphere radius
	frac16 bs_radius_b;
	quad_type_t type;
	int32 frame_num;
	int32 ldef_index;					// > -1 for wall segments
	frac16 clip_left;					// clip percentage from left side, or 0
	frac16 clip_right;					// clip percentage from right side, or 0
} quad_t, *quad_tp;

typedef struct 
{
	vec3f16 pos;
	vec3f16 angles; 	// x y z
	int32 last_known_sector;
	frac16 height;		// this offsets the camera on the positive Y axis
} pov_t, *pov_tp;

// game object types
// some of these values need to correspond to what my wad converter exports for game objects
typedef enum 
{
	GO_PLAYER = 0,
	GO_PUP_MEDKIT,	
	GO_TELEPORT,
	GO_BLOOD,
	GO_IMPACT,	
	GO_SHADOW,
	GO_FORB,
	GO_CENO,
	GO_PUP_SHOTGUN,
	GO_PUP_MGUN,
	GO_PUP_PISTOL,
	GO_SPIDER,
	GO_MINE,
	GO_PUP_ARMOR,
	GO_PUP_MINE,
	GO_PUP_VIRUS_RED,
	GO_PUP_VIRUS_BLUE,
	GO_PUP_VIRUS_YELLOW,
	GO_PUP_VIRUS_PURPLE,	
	GO_PUP_SAW,
	GO_PLASMA_ORB,
	GO_PUP_PLASMA,
	GO_PUP_RAD,
	GO_CAMPER,
	GO_PUP_CHARGE,
	GO_BLOB,
	GO_HUNTER,
	GO_SIREN,
	GO_QUEEN,
	GO_EXPLOSION,
	GO_BODY_DECO,
	GO_TANK_DECO,
	MAX_GO_TYPES
} gobj_type_t;

typedef enum 
{	
	SN_BLOOD1,
	SN_BLOOD2,
	SN_BLOOD3,
	SN_BLOOD4,
	SN_IMPACT1,
	SN_IMPACT2,
	SN_REMOVE_GO,	// remove any game object from the world
	SN_MEDKIT1,	
	SN_TELEP1,
	SN_TELEP2,
	SN_TELEP3,
	SN_TELEP4,		
	SN_PISTOL1,
	SN_PISTOL2,
	SN_PISTOL3,
	SN_SHOTGUN1,
	SN_SHOTGUN2,
	SN_SHOTGUN3,
	SN_SHOTGUN4,
	SN_SHOTGUN5,
	SN_SHOTGUN6,
	SN_SHOTGUN7,
	SN_MGUN1,
	SN_MGUN2,
	SN_MGUN3,
	SN_EMP1,
	SN_EMP2,
	SN_EMP3,
	SN_EMP4,
	SN_FIST1,
	SN_FIST2,
	SN_FIST3,
	SN_FIST4,
	SN_LOWER_WEAPON,
	SN_RAISE_WEAPON,	
	// shadow begin
	SN_SH_SPAWN1,
	SN_SH_CHASE1,
	SN_SH_CHASE2,
	SN_SH_CHASE3,
	SN_SH_CHASE4,
    SN_SH_RANGE_ATTACK1,
	SN_SH_RANGE_ATTACK2,
	SN_SH_RANGE_ATTACK3,
	SN_SH_RANGE_ATTACK4,
	SN_SH_MELEE_ATTACK1,
	SN_SH_MELEE_ATTACK2,
	SN_SH_MELEE_ATTACK3,
	SN_SH_MELEE_ATTACK4,
    SN_SH_PAIN1,
	SN_SH_PAIN2,
	SN_SH_PAIN3,
	SN_SH_PAIN4,
    SN_SH_DESTROY1,
	SN_SH_DESTROY2,
	SN_SH_DESTROY3,
	SN_SH_DESTROY4,
	SN_SH_DESTROYED,
	SN_SH_REVIVE_OTHERS,
	// fireball begin
	SN_FORB1,
	SN_FORB2,
	SN_FORB_DESTROY1,
	SN_FORB_DESTROY2,
	SN_FORB_DESTROY3,
	// ceno begin
	SN_CN_SPAWN1,		// idle
	SN_CN_CHASE1,
	SN_CN_ATTACK1,		// attacking
	SN_CN_ATTACK2,	
	SN_CN_PAIN1,
	SN_CN_PAIN2,
	SN_CN_PAIN3,
	SN_CN_DESTROY1,
	SN_CN_DESTROY2,
	SN_CN_DESTROY3,
	SN_CN_DESTROYED,
	SN_CN_REVIVE1,
	SN_CN_REVIVE2,
	SN_CN_REVIVE3,
	// shotgun, mgun, pistol pickup items
	SN_PUP_SHOTGUN1,
	SN_PUP_MGUN1,
	SN_PUP_PISTOL,
	// player begin
	SN_PL_DESTROY1,
	SN_PL_DESTROYED,
	// spider monster begin
	SN_SPI_SPAWN,
	SN_SPI_CHASE1,
	SN_SPI_CHASE2,
	SN_SPI_CHASE3,
	SN_SPI_CHASE4,
	SN_SPI_ATTACK1,
	SN_SPI_ATTACK2,
	SN_SPI_ATTACK3,
	SN_SPI_PAIN1,
	SN_SPI_PAIN2,
	SN_SPI_DESTROY1,
	SN_SPI_DESTROY2,
	SN_SPI_DESTROY3,
	SN_SPI_DESTROYED,
	SN_SPI_REVIVE1,
	SN_SPI_REVIVE2,
	SN_SPI_REVIVE3,
	// player pain
	SN_PL_PAIN,
	// player idle
	SN_PL_IDLE,					
	// in-game mine
	SN_THROW_MINE, 		// in air or sliding to rest
	SN_MINE_ARMED,	 	// no longer moving
	// explosion
	SN_MINE_DESTROY1,
	SN_MINE_DESTROY2,
	SN_MINE_DESTROY3,
	SN_MINE_DESTROY4,
	// mine hud weapon
	SN_MINE1,
	SN_MINE2,
	SN_MINE3,
	// gib
	SN_GIB1,
	SN_GIB2,
	SN_GIB3,
	SN_GIB4,
	SN_GIB5,
	SN_PUP_ARMOR1,
	SN_PUP_MINE1,
	SN_PUP_VIRUS_RED,
	// saw weapon 
	SN_SAW1,
	SN_SAW2,
	SN_SAW3,
	// other pickups
	SN_PUP_SAW1,
	SN_PUP_VIRUS_BLUE,
	SN_PUP_VIRUS_YELLOW,
	// plasma orb
	SN_PLASMA_ORB1,
	SN_PLASMA_DESTROY1,
	// plasma weapon
	SN_PLASMA1,
	SN_PLASMA2,
	// plasma weapon pickup
	SN_PUP_PLASMA1,
	// alternate destroy for player
	SN_PL_DESTROY2_1,
	SN_REMOVE_MINE,
	// radiation suit
	SN_PUP_RAD,				
	// camper begin
	SN_CPR_SPAWN,
	SN_CPR_CHASE,	
    SN_CPR_ARMED,
	SN_CPR_ATTACK_1,
	SN_CPR_ATTACK_2,	
	SN_CPR_ATTACK_3,
    SN_CPR_PAIN_1,
	SN_CPR_PAIN_2,	
    SN_CPR_DESTROY_1,
	SN_CPR_DESTROY_2,
	SN_CPR_DESTROY_3,
	SN_CPR_DESTROY_4,
	SN_CPR_DESTROYED,		
	// 145
	SN_REMOVE_STATIC_GO, // static game objects that were added to blockmap for update logic
	SN_PUP_CHARGE,	// drops from ceno upon death
	// blob begin
	SN_BLOB_SPAWN, 
	SN_BLOB_CHASE_1,
	SN_BLOB_CHASE_2,
	SN_BLOB_CHASE_3,
	SN_BLOB_ATTACK_1,
	SN_BLOB_ATTACK_2,	
	SN_BLOB_ATTACK_3,
    SN_BLOB_PAIN,
    SN_BLOB_DESTROY_1,
	SN_BLOB_DESTROY_2,
	SN_BLOB_DESTROY_3,
	SN_BLOB_DESTROYED,
	// hunter begin
	SN_HU_SPAWN,	
	SN_HU_CHASE1,
	SN_HU_CHASE2,
	SN_HU_CHASE3,
	SN_HU_CHASE4,
    SN_HU_ATTACK1,	
	SN_HU_ATTACK2,
	SN_HU_ATTACK3,
	SN_HU_ATTACK4,
    SN_HU_PAIN1,	
	SN_HU_PAIN2,
    SN_HU_DESTROY1, 
	SN_HU_DESTROY2,
	SN_HU_DESTROY3,
	SN_HU_DESTROY4,
	SN_HU_DESTROYED,
	// purple key
	SN_PUP_VIRUS_PURPLE,
	// siren
	SN_SIREN_1,
	SN_SIREN_2,
	SN_SIREN_3,
	SN_SIREN_4,	
	// explosion
	SN_EXPLO_1,
	SN_EXPLO_2,
	SN_EXPLO_3,
	SN_EXPLO_4,
	// queen
	SN_QUEEN_SPAWN,
	SN_QUEEN_CHASE,
	SN_QUEEN_ATK1_1,
	SN_QUEEN_ATK1_2,
	SN_QUEEN_ATK1_3,
	SN_QUEEN_ATK1_4,
	SN_QUEEN_ATK1_5,
	SN_QUEEN_DESTROY_1,
	SN_QUEEN_DESTROY_2,
	SN_QUEEN_DESTROY_3,
	SN_QUEEN_DESTROY_4,
	SN_QUEEN_DESTROYED,
	SN_QUEEN_ATK2_1,
	SN_QUEEN_ATK2_2,
	SN_QUEEN_ATK2_3,
	SN_QUEEN_ATK2_4,
	SN_BODY_DECO,
	// camper revive
	SN_CPR_REVIVE1,
	SN_CPR_REVIVE2,
	SN_CPR_REVIVE3,
	// hunter revive
	SN_HU_REVIVE1,
	SN_HU_REVIVE2,
	SN_HU_REVIVE3,
	// blob revive
	SN_BLOB_REVIVE1,
	SN_BLOB_REVIVE2,
	// tank
	SN_TANK,
	SN_MAX
} state_num_t;

typedef struct state_s
{
	int32 frame_num;
	int32 tick_delay;
	void (*action)(void *); // execute for next state
	struct state_s *next_state;
} state_t, *state_tp;

extern state_t states[SN_MAX];

typedef struct 
{
	// base attributes
	unsigned char spawn_health;
	frac16 collision_radius;
	frac16 collision_radius2; // pre-calculated squared collision radius
	frac16 defense;
	int32 damage;
	// states
	state_tp spawn_state;
	state_tp chase_state;
	state_tp attack_state1;
	state_tp attack_state2;
	state_tp pain_state;
	state_tp destroy_state1; // standard destroy
	state_tp destroy_state2; // gib
	state_tp revive_state;
	// logic state
	uint32 flags;
	// sounds
	int32 alert_sound;
	int32 attack_sound;
	int32 pain_sound;
	int32 destroy_sound;
	// graphics
	frac16 rend_scale_x;	// base scale, can be changed per game object later for visual effects
	frac16 rend_scale_y;	// base scale, can be changed per game object later for visual effects
	uint32 pixc;			// only used when objects are close to camera
	// hearing
	int32 noise_perception;
	// movement 
	frac16 accel;			// speed accumulation amount or fixed speed for projectiles
	frac16 drag;			// force resisting current velocity
	frac16 max_vel;			// velocity limit (max speed)
	// setup
	void (*start_callback) (void*);
	uint16 plut_swap[TINT_MAX][32]; // 8bpp = 32 colors
} go_info_t, *go_info_tp;

extern go_info_t go_info[MAX_GO_TYPES];

typedef enum weapon_e 
{
	W_MINE = 0,
	W_DETONATOR,
	W_FIST,
	W_SAW,
	W_PISTOL,	
	W_MGUN,	
	W_SHOTGUN,	
	W_PLASMA,
	W_MAX
} weapon_t, *weapon_tp;

// weapon info flags
#define WI_FLAG_NONE 0x0
#define WI_FLAG_SPREAD 0x1
#define WI_FLAG_MELEE 0x2

#define MAX_AMMO 99 // for all weapons
typedef enum ammo_type_e
{
	PISTOL_AMMO = 0,// used by pistol and machine gun
	SHOTGUN_AMMO,	// only used by shotgun
	PLASMA_AMMO,	// only used by plasma rifle
	MINE_AMMO,		// if you have mines, you also have a detonator
	MAX_AMMO_TYPES
} ammo_t;

extern unsigned char ammo_table[MAX_AMMO_TYPES];

typedef struct weapon_info_s 
{
	unsigned char *ammo_type_ptr;
	uint32 imask; // inventory mask
	char base_damage;
	uint32 noise;
	int32 sound;
	state_tp armed_state;
	char modifier;
	uint32 flags;
	frac16 kickback;
	frac16 shake_scale;
	unsigned char muzzle_flash;
	frac16 cel_anchor_x;
	frac16 cel_anchor_y;
	frac16 cel_x;
	frac16 cel_y;	
	uint16 plut_swap[TINT_MAX][32]; // 8bpp = 32 colors
} weapon_info_t, *weapon_info_tp;

extern weapon_info_t weapon_info[W_MAX];

typedef struct 
{
	frac16 x1;
	frac16 y1;
	frac16 x2;
	frac16 y2;
	int32 front_sector_index;
	int32 back_sector_index;
	uint32 flags;
	int32 index;
} linedef_t, *linedef_tp;

typedef struct 
{
	linedef_tp seg;		// which line segment was it
	frac16 cross_z;		// direction of vector intersect
} special_t, *special_tp;

/*

this would have been nice if we wanted to hold dynamic data in a block
but this is a bit overkill..

typedef struct block_node_s
{
	void *data_ptr;
	struct block_node_s *next;
	struct block_node_s *prev;
	uint32 block_index;
} block_node_t, *block_node_tp;
*/

extern struct block_s;

typedef struct gobj_s
{	
	unsigned char health;
	uint32 flags;
	state_tp current_state;
	pov_t pov;
	gobj_type_t type;
	quad_t quad;
	go_info_tp go_info; 			// set at spawn
	int32 tick; 					// state tick
	struct gobj_s *next; 			// link to next thing in map
	struct gobj_s *prev; 			// link to previous thing in map
	struct gobj_s *next_neighbor; 	// link to next thing in block
	struct gobj_s *prev_neighbor; 	// link to prev thing in block
    vec3f16 velocity;
	special_t special; 				// active special
	struct block_s *block;			// block pointer thing is in
	struct gobj_s *target;			// things can attack stuff besides the player
	vec3f16 forward;
	vec3f16 up;
	vec3f16 right;
	vec3f16 heading_vector;
	struct gobj_s *parent;			// used to track projectiles back to source
	frac16 turn_velocity;
	frac16 fall_velocity;
	frac16 last_floor_height;
	// pseudo-randomness
	unsigned char step_counter;		// number of ticks to walk before other checks
	unsigned char attack_counter;	// for things that continuously attack
	// game db related data
	unsigned char guid;				// a map-global unique identifier
	unsigned char armor;
	frac16 rend_scale_x;			// copied from go_info structure so they can change without impacting others
	frac16 rend_scale_y;
	struct gobj_s *collidable;
} gobj_t, *gobj_tp;

// vector representing damage in world
typedef struct
{
	weapon_t weapon_type;
	hit_collision_t hit_collider;
	ml_line_t vector;
	gobj_tp source;
} weapon_ray_t, *weapon_ray_tp;

typedef struct block_s
{
	int32 index;			// mapping back into the blockmap
	uint32 linedef_count;	// fixed size as walls are currently static
	int32 *linedef_links;
	gobj_tp gobj_head;		// thing list
	gobj_tp gobj_tail;	
	bool traced;
} block_t, *block_tp, **block_tpp;

// the joypad is always used, even with the mouse
typedef enum 
{
	JOY_CONFIG,			// joypad only
	JOY_MOUSE_CONFIG,	// with mouse (changes dpad actions)
	MAX_INPUT_CONFIGS
} input_config_t;

typedef struct 
{
	frac16 turn_sens;
} mouse_settings_t, *mouse_settings_tp;

enum 
{
	JOY_SET_WALK,
	JOY_SET_RUN, // unused
	MAX_JOY_SETS
};

// these values effect controls via the joypad
typedef struct 
{
	frac16 turn_accel;		// not used when using mouse
	frac16 turn_drag;		// not used when using mouse
	frac16 max_turn_speed;	// not used when using mouse
	frac16 move_accel;
	frac16 move_drag;
	frac16 max_move_speed;
	frac16 tilt_accel;
	frac16 max_tilt;
	int32 noise;
} joy_settings_t, *joy_settings_tp;

typedef struct 
{
	input_config_t input_config;
	uint32 input_setting;
} user_t, *user_tp;

typedef struct 
{
    gobj_tp thing;
	state_tp weapon_state;
	weapon_t weapon_type;
	uint32 flags;		
	frac16 cam_bob_angle;
	frac16 gun_bob_angle;
	frac16 gun_sway_angle;
	frac16 temp_angle;
	uint32 inventory_items; // items are stored as bits
	int32 weapon_tick;
	int32 rad_tick;
} player_t, *player_tp;

extern user_t user;
extern joy_settings_t joy_settings[MAX_JOY_SETS];
extern mouse_settings_t mouse_settings;

typedef struct sector_s
{
	int32 index;
	int32 tag;
	signed char light_level;
	uint32 quad_count;
	quad_tp quads;
	int32 *linedef_links;
	uint32 linedef_count;
	int32 floor_height;
	int32 floor_height_bak;
	int32 ceiling_height;
	vec4f16 *world_vertices;
	vec4f16 *camera_vertices;
	uint32 vertex_count;
	uint32 flags;
	vec2f16 world_center; 			// flat representation
	frac16 priority;
	uint32 child_count;
	uint32 child_sectors[MAX_CHILD_SECTORS];
	aabb_t aabb;
	unsigned char special;
	struct sector_s *next_door;
	struct sector_s *prev_door;
	int32 tick_delay; 				// used for doors, or for anything else that needs sector timing logic
	void *vptr;						// store whatever this sector needs
	uint32 last_flat_quad_index; 	// index into quad set of where flats end and walls begin
	int32 rend_qtverts_begin_index; // cache during rendering, don't touch this
	tint_t tint;
} sector_t, *sector_tp, **sector_tpp;

typedef struct 
{
	frac16 shake_scale;
	bool shake_axis[3]; // x y z
} cam_props_t;

typedef struct 
{
	pov_tp pov;				// source to build view from
	vec3f16 pos_offset;		// optional position adjustment
	vec3f16 angle_offset;	// optional angle adjustment
	vec3f16 view_angles;	// temp work area to save stack space
	aabb_t aabb;			// an axis-aligned bounding box placed over the frustum
	cam_props_t props;
} camera_t, *camera_tp;

extern camera_t camera;

typedef struct 
{	
	frac16 origin_x;
	frac16 origin_y;
	uint32 width;
	uint32 height;
	uint32 size; 						// width * height
	block_tp blocks;
	uint32 queue_size;
	block_tp queue[BLOCKMAP_QUEUE_MAX]; // blocks are stored near to far
} blockmap_t, *blockmap_tp;

typedef struct 
{
	char *text;
	uint32 key;
} journal_t, *journal_tp;

typedef struct 
{
	uint32 map_index; // will be either 0 or 1
	unsigned char map_num;
	uint32 sector_count;
	sector_tpp sectors;
	gobj_tp gobj_head; // linked list
	gobj_tp gobj_tail;
	uint32 linedef_count;
	linedef_tp linedefs;
	blockmap_t blockmap;
	uint32 flags;
	char *reject_table;
	sector_tp doors_head;
	sector_tp doors_tail;
	unsigned char mines_in_map;
	frac16 min_x; // left most
	frac16 max_y; // top most
	frac16 max_x; // right most
	frac16 min_y; // bottom most
	frac16 map_center_x;
	frac16 map_center_y;
	uint32 journal_count;
	journal_tp journals;
	linedef_tp active_lift_ldef;
	linedef_tp active_elevator_ldef;
	char *map_name;
} map_t, *map_tp;

enum
{
	SPRITEDIR_192,	// 0
	SPRITEDIR_224,	// 1
	SPRITEDIR_0,	// 2
	SPRITEDIR_32,	// 3
	SPRITEDIR_64,	// 4
	SPRITEDIR_96,	// 5
	SPRITEDIR_128,	// 6
	SPRITEDIR_160,	// 7
	SPRITEDIR_MAX
};

extern vec2f16 spritedir_vecs_f16[SPRITEDIR_MAX];

typedef struct 
{
	unsigned char list_size; // can't rely on CEL next pointer as terminator, it links to others at runtime
	CCB *head_cel;
	CCB *tail_cel;
	void(*controller)(void);
	bool redraw;
} hud_item_t, *hud_item_tp;

typedef struct gamedb_s 
{
	unsigned char boss_defeated;
	unsigned char start_map_num;
	unsigned char player_health;
	unsigned char player_armor;
	unsigned char active_weapon;
	uint32 inventory_items; // 8 bytes
	uint32 bullets_fired;	// 8 bytes
	uint32 monsters_killed; // 8 bytes
	// thing_guids[] is a database table
	// there is a table per map
	// there are GAMEDB_MAP_DATA_SIZE elements per table
	// each element index references a thing's guid in the map
	// element GAMEDB_MAP_DATA_SIZE - 1 is reserved for permanents and not used
	// this means a map must not have more than GAMEDB_MAP_DATA_SIZE - 1 things, or index beyond GAMEDB_MAP_DATA_SIZE - 2
	// a value of zero/false (default) means to retain those things in the map
	// a value of one/true means to not restore those things, they were picked up or killed (items or enemies)
	bool thing_guids[MAX_MAPS][GAMEDB_MAP_DATA_SIZE];
	vec3f16 player_pos;
	vec3f16 player_angles;
	// need weapon ammo restoration data
	// map restoration data
	uint32 seen_sectors[MAX_MAPS][8]; // up to 256 sectors, 1 bit per sector, 8 words per set
	unsigned char ammo_counts[MAX_AMMO_TYPES];
	uint32 eng_rflags; // for now this only retains if the skybox was set
} gamedb_t, *gamedb_tp;

#define GAMEDATA_CLEAR()(memset((void*)gamedb, 0, sizeof(gamedb_t)))
#define GAMEDATA_IS_THING_DISABLED(guid, map_num) (gamedb->thing_guids[map_num][guid])
#define GAMEDATA_DISABLE_THING(guid, map_num) (gamedb->thing_guids[map_num][guid] = 1)

extern player_t player;
extern texture_t sprite_textures[MAX_SPRITE_TEXTURES][SPRITEDIR_MAX];

/* gamedata.c --------------------------------------------------------------------- */

#define GD_MARK_SEEN(sector_i) (*(((unsigned char*)gamedb->seen_sectors[CURRENT_MAP->map_num]) + (sector_i >> 3)) |= 1 << (7 - (sector_i & (8-1))));
#define GD_CLEAR_ALL() (memset((void*)(gamedb), 0, sizeof(gamedb_t)));

typedef struct 
{
	char abs_path[ABS_MAX_SAVEFILE_LEN];		// full path to drive /nvram/xxx
	char filename[MAX_SAVEFILE_LEN];
	char display_name[MAX_SAVEFILE_USER_LEN];
} savefile_t, *savefile_tp;

extern gamedb_tp gamedb;

void init_gamedata(void);
void gd_save_game(void);
void gd_load_game(void);
void gd_gen_save_filename(char *dest, char *user);
bool gd_mem_check(void);
void gd_get_savefile_meta(savefile_t list[MAX_SAVEFILES]);
void gd_check_cheats(void);
void gd_delete_game(savefile_tp save_file);

/* hud.c -------------------------------------------------------------------------- */

enum 
{
	HUD_ITEM_HEALTH = 0,
	HUD_ITEM_ARMOR,
	HUD_ITEM_KEYS,
	HUD_ITEM_AMMO,
	MAX_HUD_ITEMS
};

typedef struct 
{
	CCB *cel_list;
	CCB *lut[4];
	unsigned char index;
} load_icon_t;

extern hud_item_t hud_items[MAX_HUD_ITEMS];
extern CCB *splatter_head;
extern CCB *splatter_tail;
extern CCB *save_hud;
extern TextCel *map_name_tcel;
extern load_icon_t load_icon;
extern CCB *clear_cel_list;
extern CCB *clear_cel_list_end;
extern CCB *pal_border;

void init_hud(void);
void init_hud_item(hud_item_tp item, void(*callable)(void));
void add_hud_view(hud_item_tp item, char *path, int32 x, int32 y);
void add_hud_view_cel(hud_item_tp item, CCB *cel, int32 x, int32 y);
void splat(void);
void update_hud_effects(void);
void armor_controller(void);
void keys_controller(void);
void health_controller(void);
void ammo_controller(void);
void term_hud(void);

/* objects.c ---------------------------------------------------------------------- */

void load_sprite_textures(void);

/* gen_music.c -------------------------------------------------------------------- */

void play_gen_music(char *filepath, bool run_once);
void stop_gen_music(void);
void update_gen_amp(signed char amp_slot);
bool is_gen_music_busy(void);

/* things.c ----------------------------------------------------------------------- */

// game object flags
#define GO_SHOOTABLE_FLAG 0x1		// Able to attack this thing.
#define GO_SKIP_FLAG 0x2			// ENGINE USE ONLY; thing will not render nor update.
#define GO_REVIVABLE_FLAG 0x4		// Can thing be revived?
#define GO_BLOCKABLE_FLAG 0x8		// Solid and impacts physics collision.
#define GO_INFIGHT_FLAG 0x10		// Will attack anything that deals damage to it.
#define GO_GLOBAL_UP_FLAG 0x20		// ENGINE USE ONLY; game object updates even while outside of the standard update range.
#define GO_HEADING_SET_FLAG 0x40	// ENGINE USE ONLY; does object have a heading?
#define GO_RIGIDBODY_FLAG 0x80		// Does gravity apply? Leave out for floating/flying animate objects.
#define GO_ANIMATE_FLAG 0x100		// Is object a "living" thing?
#define GO_RESUME_TARGET_FLAG 0x200	// ENGINE USE ONLY; target was hit by other enemy while chasing player.
#define GO_COLLIDE_FLAG 0x400		// ENGINE USE ONLY; set if thing collided with wall or other thing last frame.
#define GO_NO_BLOCKMAP_FLAG 0x800	// ENGINE USE ONLY; if set, game object does not exist in blockmap. Engine use only.
#define GO_GIBBED_FLAG 0x1000		// ENGINE USE ONLY; did this thing turn into dog food?
#define GO_TINTABLE_FLAG 0x2000		// Is this object influenced by sector tinting?
#define GO_SKIP_SHADING_FLAG 0x4000	// Is this object influenced by scene shading?
#define GO_IS_STATIC_FLAG 0x8000	// these are things that are not part of the map proper
#define GO_ITEM_SPAWN_FLAG 0x10000	// does this thing drop an item upon being destroyed?

#define THING_IN_MAP(thing) (thing->pov.last_known_sector > -1)
#define THING_IN_DARK_ROOM(thing) (CURRENT_MAP->sectors[thing->pov.last_known_sector]->light_level <= -2)
#define THING_WX(thing)(thing->pov.pos[X_AXIS])
#define THING_WY(thing)(thing->pov.pos[Y_AXIS])
#define THING_WZ(thing)(thing->pov.pos[Z_AXIS])

#define IS_THING_ALIVE(thing) (thing->health > MIN_HEALTH)
#define SNAP_THING_TO_FLOOR(thing) (THING_WY(thing) = CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height)

gobj_tp find_a_thing(map_tp map, gobj_type_t type);
gobj_tp spawn_thing(frac16 x, frac16 z, int32 type, frac16 angle, uint32 map_index, unsigned char guid); // stays in map memory banks
gobj_tp spawn_global_thing(frac16 x, frac16 z, int32 type, frac16 angle); // crosses between maps
void despawn_global_thing(gobj_tp thing);
void update_thing(gobj_tp thing);
int32 quantize_sprite_dir(pov_tp pov);
void give_up(gobj_tp thing);
void chase_target(gobj_tp thing, gobj_tp target);
void clear_target(gobj_tp thing);
bool move_projectile(gobj_tp thing);
void move_thing(gobj_tp thing);
bool move_mine(gobj_tp thing);
void add_health(gobj_tp thing, int32 health);
bool gobj_collision(gobj_tp thing1, gobj_tp thing2);
void ded_ded(gobj_tp thing, bool gib);
void damage_thing(gobj_tp thing, gobj_tp source, frac16 damage, bool pain_interrupt, bool gib);
void clear_static_things(void);
void update_thing_block(gobj_tp thing);
bool is_thing_in_fov(gobj_tp source_thing, gobj_tp target_thing);
void stop_thing(gobj_tp thing);
void push_thing(gobj_tp thing, frac16 angle, frac16 force, frac16 max_vel);
void update_velocity(gobj_tp thing, vec2f16 thrust, frac16 max_speed);
void thing_startup(map_tp map);
void revive_thing(gobj_tp thing);
void set_thing_heading(gobj_tp thing);
void set_thing_heading_track(gobj_tp thing);
void update_thing_sector(gobj_tp thing);

extern gobj_tp killshot_thing; // the thing that killed the player

/**
 * @brief Adjust POV angle such that thing 1 faces thing 2.
 * 
 * @param thing1 Update POV angle
 * @param thing2 
 */
void face_thing(gobj_tp thing1, gobj_tp thing2);

/* blockmap.c --------------------------------------------------------------------- */

#define GET_BLOCKQUEUE_ITER() ((CURRENT_MAP->blockmap.queue_size == 0) ? NULL : (&CURRENT_MAP->blockmap.queue[0]))

/**
 * @brief Scan blockmap and queue up intersecting blocks.
 * 
 * @param ray_x 
 * @param ray_y 
 * @param ray_angle 
 * @param max_blocks 
 */
void cast_ray(frac16 *ray_x, frac16 *ray_y, frac16 ray_angle, int32 max_blocks);

void link_block_thing(gobj_tp thing, block_tp block);
void unlink_block_thing(gobj_tp thing);
int32 world_to_blockmap(frac16 world_x, frac16 world_y, map_tp map);
int32 world_map_to_blockmap(frac16 map_x, frac16 map_y, map_tp map);
void scan_blockm(frac16 cx, frac16 cy, frac16 radius);
void world_to_blockmap_xy(frac16 *world_x, frac16 *world_y, map_tp map);
block_tpp traverse_blockqueue(block_tpp iter);
void update_block_things(frac16 x, frac16 z);
void closest_point_on_line(vec2f16 P, line_seg_tp line, vec2f16 result);

/* specials.c --------------------------------------------------------------------- */

#define PLAYER_ONLY_TELEPORT_TAG 256

// helps engine know the result of do_manual_ldef_special
// add others as needed
#define ACTION_RES_NONE 0x0
#define ACTION_RES_DOOR_OPEN 0x1

extern ldef_special_info_t ldef_special_info[MAX_LDEF_SPECIALS];

void do_manual_ldef_special(linedef_tp ldef);
void do_auto_ldef_special(gobj_tp thing);
void update_specials(void);
void update_post_specials(void);
void update_lifts(void);

/* map.c -------------------------------------------------------------------------- */

// thread flags
#define STOP_MUSIC 0x1
#define NEXT_MAP 0x2

#define CURRENT_MAP eng_core.map_state.current_map

void m_create_thread(void);
void m_buffer_thread(void); // separate thread
void m_buffer(unsigned char map_num);
void m_load_start(void);
void m_add_gobj(gobj_tp thing, map_tp source);
// music begin
extern uint32 map_thread_flags;
extern int32 amp_value;
void start_music_playback(int32 map_index);
void stop_music_playback(void);
// music end

/* player.c ----------------------------------------------------------------------- */

// helpers
#define PLAYER_SECTOR_INDEX player.thing->pov.last_known_sector
#define PLAYER_WX player.thing->pov.pos[X_AXIS]
#define PLAYER_WY player.thing->pov.pos[Y_AXIS]
#define PLAYER_WZ player.thing->pov.pos[Z_AXIS]
#define PLAYER_HAS_ITEM(imask) (IS_FLAG_SET(player.inventory_items, imask))
// masks
#define FREEZE_FLAG 0x1		// locks player's input
#define SWIM_FLAG 0x2		// not in use
#define QUICK_TURN_FLAG 0x4	// turns player 180* degrees
// inventory item masks
#define PL_ITEM_RED_KEY_MASK 0x1
#define PL_ITEM_BLUE_KEY_MASK 0x2
#define PL_ITEM_YELLOW_KEY_MASK 0x4
#define PL_ITEM_PURPLE_KEY_MASK 0x8
#define PL_ITEM_RAD_MASK 0x40
// non-melee weapon item masks
#define PL_ITEM_PISTOL_MASK 0x80
#define PL_ITEM_SHOTGUN_MASK 0x100
#define PL_ITEM_MGUN_MASK 0x200
#define PL_ITEM_MINE_MASK 0x400
#define PL_ITEM_PLASMA_MASK 0x800
#define PL_ITEM_SAW_MASK 0x1000
// keys group
#define PL_ALL_KEY_ITEMS (PL_ITEM_RED_KEY_MASK|PL_ITEM_BLUE_KEY_MASK|PL_ITEM_YELLOW_KEY_MASK|PL_ITEM_PURPLE_KEY_MASK)
#define PL_ALL_WEAPON_ITEMS (PL_ITEM_PISTOL_MASK|PL_ITEM_SHOTGUN_MASK|PL_ITEM_MGUN_MASK|PL_ITEM_MINE_MASK|PL_ITEM_PLASMA_MASK|PL_ITEM_SAW_MASK)

void init_player(void);
void term_player(void);
void pl_freeze(void);
void pl_unfreeze(void);
void pl_quick_turn(void);
void pl_attack(void);
void update_player(void);
void pl_pickup_rad(void);

/* behavior.c ------------------------------------------------------------------------- */

// various game object state behaviors

void sb_pl_attack_check(void *arg);
void sb_pl_lower_weapon(void *arg);
void sb_pl_raise_weapon(void *arg);
void sb_pl_use_mgun(void *arg);
void sb_pl_use_shotgun(void *arg);
void sb_pl_use_pistol(void *arg);
void sb_pl_use_fist(void *arg);
void sb_pl_use_saw(void *arg);
void sb_pl_use_plasma(void *arg);
void sb_pl_use_detonator(void *arg);
void sb_pl_use_mine(void *arg);
void sb_dummy_callback(void *arg); // does nothing
void sb_simple_callback(void *arg);
void sb_standard_revive(void *arg);
void sb_standard_spawn(void *arg);
void sb_standard_destroy(void *arg);
void sb_standard_destroyed(void *arg);
void sb_standard_chase(void *arg);
void sb_standard_pain(void *arg);
void sb_remove_mine(void *arg);
void sb_remove_static_go(void *arg);
void sb_standard_remove_go(void *arg);

void sb_blob_revive(void *arg);
void sb_blob_attack(void *arg);
void sb_blob_chase(void *arg);

void sb_ta_blood(void *arg);
void sb_ta_impact(void *arg);
void sb_ta_item(void *arg);
void sb_ta_teleport(void *arg);

void sb_shadow_chase(void *arg);
void sb_shadow_range_attack(void *arg);
void sb_shadow_melee_attack(void *arg);
void sb_shadow_revive_others(void *arg);

void sb_ceno_chase(void *arg);
void sb_ceno_attack(void *arg);
void sb_ceno_destroy(void *arg);
void sb_ceno_revive(void *arg);

void sb_spi_chase(void *arg);
void sb_spi_attack(void *arg);

void sb_forb_chase(void *arg);
void sb_forb_destroy(void *arg);

void sb_pl_destroy(void *arg);
void sb_pl_destroy2(void *arg);
void sb_pl_destroyed(void *arg);

void sb_throw_mine(void *arg);
void sb_mine_armed(void *arg);
void sb_mine_destroy(void *arg);

void float_start(void *arg);
void default_rigidbody_start(void *arg);
void ceno_start(void *arg);

void sb_cpr_attack(void *arg);
void sb_cpr_chase(void *arg);
void sb_cpr_armed(void *arg);
void sb_cpr_destroy(void *arg);
void sb_cpr_revive(void *arg);

void sb_hu_chase(void *arg);
void sb_hu_destroy(void *arg);
void sb_hu_attack(void *arg);
void sb_hu_revive(void *arg);

void sb_queen_spawn(void *arg);
void sb_queen_chase(void *arg);
void sb_queen_attack1(void *arg);
void sb_queen_attack2(void *arg);
void sb_queen_destroy(void *arg);
void sb_queen_destroyed(void *arg);

/* sight.c ------------------------------------------------------------------------ */

/**
 * @brief Return angle between pov and p.
 * 
 * @param p 
 * @param pov 
 * @return frac16 
 */
frac16 point_pov_angle(point2_tp p, pov_tp pov);

/**
 * @brief Does sector 1 have line of sight into sector 2.
 * This function uses a reject table imported from the WAD.
 * 
 * @param s1 
 * @param s2 
 * @return bool 
 */
bool sector_los(int32 s1, int32 s2);

/**
 * @brief Is thing 2 inside of thing 1 field of view. FOV range is 180 degrees.
 * 
 * @param t1 
 * @param t2 
 * @return bool 
 */
bool in_fov(gobj_tp t1, gobj_tp t2);

/**
 * @brief Is thing 2 fully within thing 1 line of sight. This function will check 
 * if any walls are covering sight from thing 1 to thing 2. It will only analyze
 * walls within thing 1 and 2 sectors. You must accommodate this limitation while
 * placing things in map. This is called after sector_los() and in_fov(), as those
 * are less expensive to call first.
 * 
 * @param t1 
 * @param t2 
 * @return bool 
 */
bool los(gobj_tp t1, gobj_tp t2);

/* states.c ----------------------------------------------------------------------- */

void set_state(gobj_tp thing, state_tp state, int32 sound);

/* resources.c -------------------------------------------------------------------- */

extern Item disc_lock_sem;

char *load_file(char *path, int32 *buffer_length);
void free_file(char *buffer, int32 buffer_length);
CCB *load_cel(char *path, uint32 mem_type_bits); // wrapper which locks disc access
void init_disc_lock(void);
void lock_disc_drive(void);
void unlock_disc_drive(void);
void load_game_sounds(void);
Stream *open_disk_stream(char *path);
void close_disk_stream(Stream *);
void read_stream(Stream *strm, void *buffer, int32 n_bytes);

/* debug.c ------------------------------------------------------------------------ */

#if DEBUG_MODE
	void dump_quad(sector_tp sector, quad_tp quad);
	void dump_linedef(linedef_tp ldef);
	void dump_sector(sector_tp sector);
	void dump_block_at(uint32 index);
	void print_aabb(aabb_tp aabb, bool udb_units);
	void dump_things(map_tp map);
	uint32 count_map_things(map_tp map, gobj_type_t type);
	void dump_cel(CCB *cel);
	void dump_mem(void);
	void dump_4bpp_plut(void *);
	void dump_weapons(void);
	void dump_settings(void);
#endif 

/* doors.c ------------------------------------------------------------------------ */

#define IS_SECTOR_DOOR(sector_ptr) (sector_ptr->special == DOOR_SS)
#define IS_DOOR_LOCKED(sector_ptr) (sector_ptr->tag)

void update_doors(void);
void open_door(sector_tp door_sector, bool bypass_lock, gobj_tp thing);
void prep_doors(map_tp map, Item io);

/* effects.c -------------------------------------------------------------------- */

extern unsigned char tel_color_time;
extern int32 pit_frame;
void init_static_gobj_pool(void);
void term_static_gobj_pool(void);
void add_static_gobjs(map_tp map);
extern gobj_tp static_gobj_pool[STATIC_GOBJ_POOL_SIZE]; // used for projectiles, bullets effects, etc
gobj_tp get_static_obj(gobj_type_t type);
void update_effects(void);
// void update_pool(sector_tp sector);
void endgame_hook(sector_tp sector);
void update_pit(sector_tp sector);
void wait_pit(void);
void update_puddle(sector_tp sector);
void update_strobe(sector_tp sector);
void update_hazard(sector_tp sector);
void restore_vdl_cluts(void);
void set_vdl_clut_gradient(unsigned char intensity, bool r, bool g, bool b);
void do_muzzle_flash(unsigned char t);

/* rend.c ------------------------------------------------------------------------- */

enum 
{
	LIGHT_LEVEL_1 = 0,	// darkest
	LIGHT_LEVEL_2,		// darker
	LIGHT_LEVEL_3,		// dark
	LIGHT_LEVEL_4,		// normal
	LIGHT_LEVEL_5,		// brightest
	LIGHT_LEVEL_MAX
};

#define AMBIENT_LIGHT_LEVEL LIGHT_LEVEL_4
extern signed char muzzle_flash;			// muzzle flash additive
extern unsigned char muzzle_flash_ticks;	// muzzle flash time
extern uint32 light_table_pixc[LIGHT_LEVEL_MAX];

typedef struct 
{
	quad_tp quad;
	frac16 z;
	CCB cel;
} renderable_s, *renderable_tp, **renderable_tpp;

extern renderable_tpp rend_list;
extern renderable_tp renderables;
extern int32 rend_count;

void init_game_rend(void);
void build_scene(void);
void init_rend_tables(void);

/* gfx.c -------------------------------------------------------------------------- */

#define GET_CEL_VCNT(pre0)((pre0>>6)&0x3FF) // number of rows in cel, minus 1
#define SET_CEL_VCNT(pre0, vcnt)((pre0&0xFFFF003F)|(vcnt<<6))
#define LINK_CEL(a, b) ((a)->ccb_NextPtr = (b))

CCB *get_cel_at(CCB *cel_list, int32 index);
CCB *set_quad_tex(CCB *cel, uint32 frame_num, frac16 z);
bool set_go_sprite(CCB *cel, uint32 frame_num, int32 quantized_dir);
void clip_texture_bot(renderable_tp rend_item, CCB *tex, vec4f16 *verts);
void fade_to_black(int32 n_frames);
void fade_to_black2(int32 frame);
void create_plut_swap_4bpp(void *source_plut, uint16 *dest_plut, uchar weight_index);
void create_plut_swap_8bpp(void *source_plut, uint16 *dest_plut, uchar weight_index);

/**
 * @brief This function will adjust a CEL such that a texture is clipped vertically
 * from the top at some row of pixels. It assumes the quad will have a max height of 
 * 4 engine units, or 64 UDB units. This is currently only being used for doors, which 
 * are of that height. The texture can be mipmapped, it doesn't matter (64 -> 32 -> 16).
 * This code could be extended to support a quad of any height, but that is out of scope
 * and will slow down the code a bit.
 * 
 * @param rend_item 
 * @param tex 
 * @param verts 
 */
void clip_texture_top(renderable_tp rend_item, CCB *tex, vec4f16 *verts);

void clip_texture_left(renderable_tp rend_item, CCB *tex, quad_tp quad);
void clip_texture_right(renderable_tp rend_item, CCB *tex, quad_tp quad);
void enable_line_sclip(void);

/* weapons.c ---------------------------------------------------------------------- */

extern weapon_t next_weapon;

void init_weapons(void);

void reset_ammo(void);

/**
 * @brief Sets the player's active weapon type and weapon state using the input type.
 * 
 * @param weapon_type 
 */
void set_weapon(weapon_t weapon_type);

/**
 * @brief Begins lowering active weapon. Once the active weapon is offscreen, set_weapon()
 * will be called, passing in the return value of get_next_weapon(). The new weapon will
 * then raise into view.
 */
void switch_weapon(weapon_t weapon_type);

/**
 * @brief Get the next available weapon.
 * 
 * @return weapon_t 
 */
weapon_t get_next_weapon(void);
weapon_t get_prev_weapon(void);

gobj_tp test_bullet(frac16 bullet_angle, gobj_tp source);

void fire_bullet(frac16 angle, weapon_t weapon_type, gobj_tp source);

void add_ammo(signed char amount, ammo_t ammo_type);

/* matinicus.c ------------------------------------------------------------------------- */

#define begin_code_profile() (eng_core.perf_time_ms = GetMSecTime(eng_core.timeio));
#define end_code_profile() (eng_core.perf_time_ms = (GetMSecTime(eng_core.timeio) - eng_core.perf_time_ms));
#define RAND_TABLE_SIZE 256
extern unsigned char random_table[RAND_TABLE_SIZE];
extern unsigned char rand_index; // shared index, GET_RAND_NUM auto incs this index
#define GET_RAND_NUM(index_ptr) (random_table[(*(index_ptr))++]);

#define MAX_SPRITES 10
extern CCB *sprites[MAX_SPRITES];

typedef struct 
{
	uint32 flags;
	mem_region_tp mem_regions[2];
	map_tp maps[2];			// current map and buffered map get swapped
	map_tp current_map;
	int32 active_map_index; // buffer to 1 - active_index
	unsigned char m_buffer_num;
	unsigned char active_tpit_index;
	int32 ticks;
} map_state_t;

typedef enum 
{
	LAUNCH_NEW_GAME = 0,
	LAUNCH_PREV_GAME,
	LAUNCH_UNDEFINED
} launch_mode_e;

#define ASSERT(res,str) { \
	if (!(res)) { \
		printf("ASSERT FAILED\n"); \
		printf("%s\n", str); \
		exit(-1); \
	} \
}

// various core engine flags
#define ENG_VIS_SKYBOX_FLAG 0x1		// controls skybox visibility
#define ENG_DYN_LIGHTS_FLAG 0x2		// controls shadows (unused)
#define ENG_CUSTOM_CLUT_FLAG 0x4	// signals that vdl is using custom clut
#define ENG_GOD_MODE_FLAG 0x8		// invincibility
#define ENG_MOUSE_FLAG 0x10			// not used
#define ENG_CAM_SHAKE_FLAG 0x20
#define ENG_SHOW_MAP 0x40
#define ENG_PIXI_ENABLED 0x80		// controls 3DO pixel interpolation (default is on)
#define ENG_QUIT 0x100
#define ENG_CUSTOM_FLAG 0x200		// use to end the game and trigger credits
#define ENG_DISABLE_BOB 0x400		// camera will not tilt or bob while moving

// map management flags
#define NEXT_MAP_LOADING_FLAG 0x1
#define NEXT_MAP_READY_FLAG 0x2
#define CANCEL_MAP_SWITCH_FLAG 0x4
#define WORLD_TELEPORT_FLAG 0x8

// cam related helpers
#define RESET_CAM(cam) (memset(cam, 0, sizeof(camera_t)))
#define SET_CAM_SHAKE(cam, scale) ((cam)->shake_scale = scale)
#define SET_CAM_POV(cam, new_pov) ((cam)->pov = new_pov)

#define JOY_BUTTONS (eng_core.joypad_data.cped_ButtonBits)
#define PREV_JOY_BUTTONS (eng_core.prev_joypad_data.cped_ButtonBits)

#define MOUSE_BUTTONS (eng_core.mouse_data.med_ButtonBits)
#define PREV_MOUSE_BUTTONS (eng_core.prev_mouse_data.med_ButtonBits)
#define DELTA_MOUSE_X (eng_core.mouse_data.med_HorizPosition - eng_core.prev_mouse_data.med_HorizPosition)

// flag helpers
#define SET_FLAG(data,flag) (data |= flag)
#define UNSET_FLAG(data,flag) (data &= ~flag)
#define IS_FLAG_SET(data, flag) (data & flag)
#define CLEAR_FLAGS(data) (data = 0)

typedef struct 
{
	uint32 flags;			// see list of ENG_*_FLAG constants
	Item timeio;
	Item sport;
	Item vbl;
	ScreenContext *sc;
	uint32 frame_counter;	// incremented by 1 each frame, use for randomness
	int32 fps_sig;			// used for framerate measurement
	TimerHandle fps_handle;	// used for framerate measurement
	uint32 fps;				// framerate 
	signed char noise_level;
	ControlPadEventData joypad_data;
	ControlPadEventData prev_joypad_data;	
	MouseEventData mouse_data;
	MouseEventData prev_mouse_data;
	frac16 mouse_sens;
	map_state_t map_state;
	FontDescriptor *font_desc;
	char nvram_filename[ABS_MAX_SAVEFILE_LEN];
	char nvram_len;
	launch_mode_e launch_mode;
	unsigned char start_map_num;
	uint32 uconfig_flags;	// user configurable flags
	int32 uconfig_sens_slot;
	int32 uconfig_amp_slot;
	frac16 perf_time_ms;	
	uint32 region_id;
} eng_core_t;

extern eng_core_t eng_core;

#if SHOW_FPS
	extern TextCel *fps_tcel;
#endif

void update_skybox(void);
void add_noise(int32 noise);
void draw_cels(void);
void set_cam_pos_offset(camera_tp cam, frac16 x, frac16 y, frac16 z);
void set_cam_angle_offset(camera_tp cam, frac16 x, frac16 y, frac16 z);
void apply_gravity(gobj_tp thing);
void update_cam_aabb(camera_tp cam);
bool aabb_intersect(aabb_tp a, aabb_tp b);
void shake_cam_x(frac16 scale); // used when firing heavy weapons
void shake_cam_z(frac16 scale); // used when shaking scene
void clear_control_input(void);
void exec_program(char *name);

typedef int32 (*app_mod_start)(void);
typedef int32 (*app_mod_update)(void);
typedef int32 (*app_mod_end)(void);

int32 run_app_module(app_mod_start start, app_mod_update update, app_mod_end end);

extern int32 mouse_sensitivity[MAX_MOUSE_SENS_OPTIONS];

/* linedefs.c --------------------------------------------------------------------- */

#define LDEF_SPECIAL_MASK 0xF			// bits 0 - 3
#define LDEF_TAG_MASK 0xFFF0			// bits 4 - 15
#define LDEF_TWOSIDED_MASK 0x10000		// bit 16
#define LDEF_IMPASSABLE_MASK 0x20000	// bit 17
#define LDEF_DOOR_MASK 0x40000			// bit 18
#define LDEF_TAG_SHIFT 4

#define LDEF_TAG(ldef)(((ldef)->flags&LDEF_TAG_MASK)>>LDEF_TAG_SHIFT)
#define SET_LDEF_TAG(ldef,tag)(ldef)->flags &= ~LDEF_TAG_MASK;(ldef)->flags|=(tag<<LDEF_TAG_SHIFT)
#define LDEF_SPECIAL(ldef)((ldef)->flags&LDEF_SPECIAL_MASK)
#define SET_LDEF_SPECIAL(ldef,sval)(ldef)->flags &= ~LDEF_SPECIAL_MASK;(ldef)->flags|=(sval)
#define IS_LDEF_TWOSIDED(ldef)((ldef)->flags&LDEF_TWOSIDED_MASK)
#define IS_LDEF_IMPASSABLE(ldef)((ldef)->flags&LDEF_IMPASSABLE_MASK)
#define IS_LDEF_SPECIAL_VALID(sp)(sp < MAX_LDEF_SPECIALS)
#define IS_LDEF_SPECIAL_MANUAL(sp)(!ldef_special_info[sp].auto_trigger)
#define IS_LDEF_SPECIAL_SHOOTABLE(sp)(ldef_special_info[sp].shootable)

void print_ldef(linedef_tp ldef);
linedef_tp get_linedef(int32 index, map_tp map);
void inc_texture(linedef_tp ldef);
void dec_texture(linedef_tp ldef);
linedef_tp find_ldef_by_tag(uint32 tag);

/* finish.c ------------------------------------------------------------------------- */

int32 apm_finish_game_start(void);
int32 apm_finish_game_update(void);
int32 apm_finish_game_end(void);

/* save.c ------------------------------------------------------------------------- */

int32 apm_save_start(void);
int32 apm_save_update(void);
int32 apm_save_end(void);

/* journal.c ---------------------------------------------------------------------- */

void init_journals(void);
int32 apm_journal_start(void);
int32 apm_journal_update(void);
int32 apm_journal_end(void);
void show_journal(uint32 journal_num);

/* game.c ------------------------------------------------------------------------- */

int32 apm_game_start(void);
int32 apm_game_update(void);
int32 apm_game_end(void);

/* sectors.c ---------------------------------------------------------------------- */

#define SEC_FLAG_MARKED 0x1
#define SEC_FLAG_PARENT 0x2
#define SEC_FLAG_REND_SORTED 0x4
#define SEC_FLAG_STROBE 0x8
#define SEC_FLAG_DR_OPENING 0x10
#define SEC_FLAG_DR_OPEN 0x20
#define SEC_FLAG_DR_CLOSING 0x40
#define SEC_FLAG_SEEN 0x80
#define SEC_FLAG_TINT 0x100

typedef enum 
{
	IGNORE_SS = 0,
	DOOR_SS,
    STROBE_SS,
	HAZARD_SS,
	PUDDLE_SS,
	ELEVATOR_SS,
	TELEPORT_PIT_SS,
	SLOPED_VHALL_WRISER,
	SLOPED_VHALL_WORISER,
	SLOPED_FLOORS_SS,
	CUSTOM_SS,
	MAX_SECTOR_SPECIALS
} sector_special_t;

void do_sector_special(sector_tp sector);
void set_sector_special_cb(sector_special_t type, void(*cb)(sector_tp));
int32 find_sector(gobj_tp thing, map_tp map);
int32 find_sector_by_coord(frac16 x, frac16 z, map_tp map);
sector_tp find_sector_by_tag(uint32 tag);
void calc_sector_aabb(sector_tp sector, map_tp map);
frac16 get_floor_delta(int32 sector_index1, int32 sector_index2);
void preprocess_sector(sector_tp sector, map_tp map);

/**
 * @brief Returns true if sector has at least one animate game object with health > 0.
 * 
 * @param sector_tp 
 * @return bool 
 */
bool is_sector_busy(sector_tp sector);

/* textures.c --------------------------------------------------------------------- */

extern texture_tpp texture_map;
extern texture_tp textures;

void update_texture_ani(void);
void load_textures(void);

/* gamemap.c -----------------------------------------------------------------------*/

extern CCB *player_icon;
extern CCB *map_canvas;
extern int32 music_amplitudes[MAX_MUSIC_AMP_OPTIONS];

void init_map_canvas(void);
void update_map_canvas(sector_tp sector);
void rotate_map_canvas(void);

/* title.c ------------------------------------------------------------------------ */

int32 apm_title_start(void);
int32 apm_title_update(void);
int32 apm_title_end(void);

/* globals ------------------------------------------------------------------------ */

enum 
{
	SFX_HEALTH = 0,
	SFX_PISTOL,
	SFX_MONSTER_GROWL1,
	SFX_TELEPORT,
	SFX_BOOM,
	SFX_KEYBOARD,
	SFX_PLAYER_DEATH,
	SFX_PLAYER_GRUNT,
	SFX_PLAYER_PAIN,
	SFX_SHOTGUN,
	SFX_LIFT,
	SFX_DOOR1,
	SFX_PLASMA,
	SFX_PUNCH,
	SFX_POWER,
	SFX_MONSTER_SCREAM2,
	SFX_BLAST1,
	SFX_CRUSH,
	SFX_MONSTER_SCREAM1,
	SFX_MONSTER_GRUNT1,
	SFX_SAW,
	SFX_MONSTER_SCREAM3,
	SFX_MONSTER_GROWL2,
	SFX_SAVE,
	SFX_CHOKE,
	SFX_MAX
};

#endif // MATINICUS_H
