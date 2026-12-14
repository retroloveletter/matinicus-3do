/**
 * @author Erick Marquez
 * @brief Matinicus: Sector-based 3D FPS engine for 3DO.
 * @date 2024-06-13
 *
 * ---------------------------------- NOTES ----------------------------------
 * 
 * Music playback rate 44,100 Hz mono
 * Sound FX playback rate 11,025 Hz mono
 * 
 * Add original DOOM.WAD as a WAD resource when opening Matinicus WAD files using UDB. 
 * I cannot distribute this wad.
 *
 * Don't add more than 5 pages to a single journal. The engine reuses a chunk of RAM
 * for all journals, and this is the max available for them.
 * 
 * Complex rooms may suffer from render sort issues. Sorting quads well is hard. 
 * If this occurs, try subdividing the area into more sectors.
 * 
 * Do not create concave sectors. Convex only.
 * 
 * Use power of 2 sized textures and sprites.
 * 
 * Engine may not work well with very high ceilings, such as greater than 128 UDB units.
 * A standard wall in this engine is 64 units high in UDB. Double walls are 128 units high.
 *
 * Use color #090909 for black instead of #0, since true black is treated as transparent.
 *
 * 3it will not create palette entries in the same order, even if two or more image files use
 * the exact same palette and indexing. 3it will produce arbitrary ordering. This means you
 * cannot skip palette generation during cel creation and point to a singluar palette in code.
 * There isn't a way for 3it to know the ordering because what if you had two images using 
 * the same palette, but maybe one of those images didn't use one color from it? You would need
 * some sort of palette map. But that is not enough because indexing in the cel will also be off.
 * 
 * Door height should be 63 UDB units when closed. (ceiling height 1 unit above floor height).
 * See sample maps for help on how doors are set up.
 * 
 * Why not use seen_sectors[] rather than sector seen flags? seen_sectors[] is compressed, 
 * and it is slower to retrieve data from it compared to checking a flag. Why is it compressed?
 * Because that is part of the game save data, and it needs to be very tight. Each bit represents 
 * a unique sector's seen status.
 * 
 * All remote mines will despawn once you leave the map. They are not added back into your
 * inventory, so use them!
 * 
 * The only "things" that need to be part of the blockmap are things that use movement physics.
 * Projectiles and particles are not stored there.
 * 
 * The engine reserves enough RAM to load up to two maps at a time. This makes the map switch
 * work. Each memory region is MAP_MEM_BYTES large.
 * 
 * Do NOT add a player type thing in UDB. Add player start information in engine config. 
 * The player's "thing" is global. This engine isn't like DOOM where each map/level is a clean 
 * slate. This engine supports moving between maps, seamlessly, thus the player exists at a higher
 * level than the map. Don't break the game universe.
 * 
 * Only use trig tables where extreme precision is not needed.
 * 
 * Troubleshooting:
 * Neighboring sectors are not rendering?
 * Ensure reject map is being generated from UDB.
 * See NodeBuilder settings below then go to Mode -> Nodes Viewer Mode and rebuild nodes.
 * UDB Settings:
 * 	- Nodebuilder -> ZenNode (Normal)
 * 
 * CCB_ALSC (must) be set on each game texture/sprite or else performance goes down. Engine 
 * should be doing this for you upon load.
 * 
 * Transpose teleport: Ensure destination floor height matches origin floor height.
 * 
 * Linear teleports only work with horizontal or vertical linedefs.
 * 
 * Large rooms with sprites will run slower due to the sorting need.
 * Large rooms with inner walls will run slower due to the sorting need.
 * 
 * FastMapCelInit() - this will alter cel ccb_Width and Height to be the log2 of value
 * e.g., 32x32=>5x5, 32x64=>5x6
 * 
 * rend_count includes backfaces but are removed by the cel engine. Cheaper this way.
 *
 * Flats come before walls in level data.
 * 
 * Z_NEAR_F16, Z_WALL_CLIP_F16, and VIEW_DIST_F16 are in near-perfect harmony. You may experience 
 * camera clipping artifacts if you change any of these values.
 * 
 * Exterior linedefs are in CW order, e.g., x1 < x2
 * Interior lineders are in CCW order, e.g., x1 > x2
 * 
 * Other general UDB notes:
 * Game configuration: Doom - Doom Format.
 * Ensure nodes are built upon saving WAD.
 * Custom textures added using Slade3.
 * Editor sector linedefs are generated in CW order and not gauranteed to be in order.
 * Floors are pre-processed into CCW order.
 * Ceilings are pre-processed into CW order.
 * Texture names must be 4 characters wide. Follow existing convention.
 */

#include "mem.h"
#include "string.h"
#include "stdio.h"
#include "audio.h" 
#include "timers.h"
#include "sfx.h"
#include "matinicus.h"
#include "fontlib.h"
#include "maths.h"
#include "matinicus_folio.h"

// public

eng_core_t eng_core;
camera_t camera;
hud_item_t hud_items[MAX_HUD_ITEMS];
CCB *sprites[MAX_SPRITES]; // not to be confused with "sprite textures"

#if SHOW_FPS
	TextCel *fps_tcel;
#endif	

unsigned char random_table[RAND_TABLE_SIZE] = 
{
	219,180,48,109,209,82,116,29,194,43,215,72,110,77,11,14,23,244,140,20,33,232,179,226,78,103,235,15,224,32,66,156,
	191,239,159,4,51,50,210,162,243,61,207,1,242,204,73,161,87,114,135,123,188,54,62,240,184,6,154,160,251,206,19,38,
	85,248,129,92,133,234,169,138,193,182,233,230,165,136,69,197,30,2,202,102,107,122,220,49,7,246,65,84,53,158,229,96,
	89,163,3,189,127,45,253,52,46,12,164,134,13,247,143,59,170,118,167,228,70,119,203,47,205,83,63,41,8,137,76,216,
	74,21,105,171,121,58,79,99,225,91,252,37,238,173,213,200,223,86,172,227,90,34,152,95,130,42,186,249,68,106,196,146,	
	157,94,199,198,40,144,22,139,132,120,211,24,175,145,60,10,67,214,112,64,178,57,166,151,149,190,221,217,245,241,80,16,
	250,36,111,181,255,31,208,55,187,101,237,44,254,0,39,150,192,88,126,5,18,97,201,100,183,195,26,71,98,56,147,75,93,
	168,35,28,142,115,81,27,104,155,141,185,17,25,231,176,212,153,148,113,236,9,177,117,128,222,124,174,108,218,131,125
};

unsigned char rand_index;

// private 

#define BG_SKYBOX_CELS 10
#define FG_SKYBOX_CELS 15
#define SKYBOX_CEL_WIDTH 8388608

static frac16 begin_frame_time = 0;
static frac16 last_frame_time = 0;

static CCB *skybox;							// cel list
static CCB skybox_array_bg[BG_SKYBOX_CELS];	// points to cels in skybox cel list

// vector pairs for all 8 sprite directions
vec2f16 spritedir_vecs_f16[SPRITEDIR_MAX] = 
{
	{0, 				-ML_ONE_F16},		// 192	(SOUTH)
	{(ML_ONE_F16>>2),	-(ML_ONE_F16>>2)},	// 224	(SOUTH EAST)
	{ML_ONE_F16, 		0},					// 0	(EAST)
	{(ML_ONE_F16>>2), 	(ML_ONE_F16>>2)}, 	// 32	(NORTH EAST)
	{0, 				ML_ONE_F16}, 		// 64	(NORTH)
	{-(ML_ONE_F16>>2), 	(ML_ONE_F16>>2)}, 	// 96	(NORTH WEST)
	{-ML_ONE_F16, 		0}, 				// 128	(WEST)
	{-(ML_ONE_F16>>2),	-(ML_ONE_F16>>2)}	// 160	(SOUTH WEST)
};

static void init_skybox(void)
{
	uint32 i;
	CCB *ccb;
	CCB *sky1;
	CCB *sky2;
	CCB *sky3;

	skybox = load_cel("Assets/skybox.cel", MEMTYPE_DRAM);

	sky1 = get_cel_at(skybox, 0); // part 1 of 3
	sky2 = get_cel_at(skybox, 1); // part 2 of 3
	sky3 = get_cel_at(skybox, 2); // part 3 of 3

	for (i = 0; i < BG_SKYBOX_CELS; i++)
	{
		if (i == 0)
			ccb = sky2;
		else if (i == 1)	
			ccb = sky3;
		else 
			ccb = sky1;

		memcpy((void*)(&skybox_array_bg[i]), ccb, sizeof(CCB));

		skybox_array_bg[i].ccb_Flags &= ~CCB_LAST;

		skybox_array_bg[i].ccb_YPos = 0;

		// link
		if (i > 0)
			LINK_CEL(&skybox_array_bg[i-1], &skybox_array_bg[i]);
	}	
}

static void start_eng(void)
{
	uint32 i;

	// open folios
	ASSERT(OpenGraphicsFolio() > -1, "OpenGraphicsFolio()");
	ASSERT(OpenMathFolio() > -1, "OpenMathFolio()");
	ASSERT(OpenAudioFolio() > -1, "OpenAudioFolio()");
	ASSERT(OpenMatinicusFolio() > -1, "OpenMatinicusFolio()");

	// io
	eng_core.sport = GetVRAMIOReq();
	eng_core.vbl = GetVBLIOReq();
	eng_core.timeio = GetTimerIOReq();	
	
	// set up screen
	eng_core.sc = (ScreenContext*) AllocMem(sizeof(ScreenContext), MEMTYPE_ANY);
	QueryGraphics(QUERYGRAF_TAG_DEFAULTDISPLAYTYPE, &i);

	if ((i == DI_TYPE_PAL1) || (i == DI_TYPE_PAL2))
	{
		i = DI_TYPE_PAL1;
		#if DEBUG_MODE 
			printf("PAL\n");
		#endif
	}
	else
	{
		i = DI_TYPE_NTSC;
		#if DEBUG_MODE 
			printf("NTSC\n");
		#endif
	}

	eng_core.region_id = i;

	CreateBasicDisplay(eng_core.sc, i, 2);

	SetVRAMPages(eng_core.sport, eng_core.sc->sc_Bitmaps[0]->bm_Buffer, 0, eng_core.sc->sc_NumBitmapPages, -1);
	SetVRAMPages(eng_core.sport, eng_core.sc->sc_Bitmaps[1]->bm_Buffer, 0, eng_core.sc->sc_NumBitmapPages, -1);
	
	eng_core.sc->sc_CurrentScreen = 0;

	// init events
	InitEventUtility(1, 1, LC_ISFOCUSED);

	init_disc_lock();

	// init fonts
	lock_disc_drive();
	eng_core.font_desc = (FontDescriptor*) LoadFont("Assets/Fonts/NSComaro9.font", MEMTYPE_ANY);
	unlock_disc_drive();
	eng_core.launch_mode = LAUNCH_UNDEFINED;

	// init game data storage
	init_gamedata();

	// set up audio	
	lock_disc_drive();
	init_sfx(SFX_MAX);
	unlock_disc_drive();

	rand_index = 0; // seed engine randomness

	// init events
	// 1 joypad, 1 mouse
	clear_control_input();
	eng_core.mouse_sens = 8192;

	// set up timing 
	#if SHOW_FPS
		// used to update fps counter on screen
		TimerServicesStartup(0);
		eng_core.fps_sig = AllocSignal(0);
		eng_core.fps_handle = TimerSignalHeartbeat(eng_core.fps_sig, 1, 0);
	#endif // DEBUG_MODE

	// remainder gfx 
	enable_line_sclip();

	renderables = (renderable_tp) AllocMem(sizeof(renderable_s) * MAX_REND_LIST_CELS, MEMTYPE_VRAM);
	rend_list = (renderable_tpp) AllocMem(sizeof(renderable_tp) * MAX_REND_LIST_CELS, MEMTYPE_VRAM);

	for (i = 0; i < MAX_REND_LIST_CELS; i++)
	    rend_list[i] = &renderables[i];

	#if SHOW_FPS
		// fps_tcel = CreateTextCel(eng_core.font_desc, TC_FORMAT_LEFT_JUSTIFY, 86, 32);
		fps_tcel = CreateTextCel(eng_core.font_desc, TC_FORMAT_LEFT_JUSTIFY, 48, 32);
		SetTextCelColor(fps_tcel, 0, MakeRGB15(31,31,31));
		SetTextCelCoords(fps_tcel, 12 << ML_FRACBITS_16, 24 << ML_FRACBITS_16);
		LAST_CEL(fps_tcel->tc_CCB);
	#endif

	load_sprite_textures();

	load_textures();

	init_skybox();

	ml_init_maths();
	init_rend_tables();
	init_journals();

	// set up sector special handlers
	set_sector_special_cb(IGNORE_SS, NULL);
	set_sector_special_cb(DOOR_SS, NULL);
	set_sector_special_cb(STROBE_SS, update_strobe);
	set_sector_special_cb(HAZARD_SS, update_hazard);
	set_sector_special_cb(PUDDLE_SS, update_puddle);
	set_sector_special_cb(ELEVATOR_SS, NULL);
	set_sector_special_cb(TELEPORT_PIT_SS, update_pit);
	set_sector_special_cb(SLOPED_VHALL_WRISER, NULL);
	set_sector_special_cb(SLOPED_VHALL_WORISER, NULL);
	set_sector_special_cb(SLOPED_FLOORS_SS, NULL);
	set_sector_special_cb(CUSTOM_SS, endgame_hook);	

	m_create_thread();

	// set default user options
	eng_core.uconfig_flags = 0;	
	SET_FLAG(eng_core.uconfig_flags, OPT_ENABLE_CAM_BOB);

	eng_core.uconfig_amp_slot = MAX_MUSIC_AMP_OPTIONS - 1;
	eng_core.uconfig_sens_slot = 1;	
	// I cannot maintain this allocation throughout the program due to needing this
	// memory for things like title screen backgrounds.
	// It must allocate/deallocate during map loading or other needs.
	// scratch_buffer = (char*) AllocMem(SCRATCH_BUFFER_SIZE, MEMTYPE_VRAM);
}

// public 

void enable_line_sclip(void);
bool is_inside_sector(frac16 x, frac16 y, map_tp map, sector_tp sector);
void item_pickups(sector_tp sector);

int32 mouse_sensitivity[MAX_MOUSE_SENS_OPTIONS] =
{
    4096,
    7680,
    11264,
    14848,
    18432,
    22016,
    25600,
    29184,
    32768
};

int32 run_app_module(app_mod_start start, app_mod_update update, app_mod_end end)
{
	int32 ret;

	if ((ret = start()) < 0)
		return(ret);

	// prevent prior frame events from triggering as soon as we enter a new game logic module
	eng_core.prev_joypad_data.cped_ButtonBits = eng_core.joypad_data.cped_ButtonBits;
	eng_core.prev_mouse_data.med_ButtonBits = eng_core.mouse_data.med_ButtonBits;
	eng_core.prev_mouse_data.med_HorizPosition = eng_core.mouse_data.med_HorizPosition;

	do
	{		
		begin_frame_time = GetMSecTime(eng_core.timeio);

		GetMouse(1, FALSE, &eng_core.mouse_data);	
		GetControlPad(1, FALSE, &eng_core.joypad_data);

		ret = update();
		
		eng_core.prev_joypad_data.cped_ButtonBits = eng_core.joypad_data.cped_ButtonBits;
		eng_core.prev_mouse_data.med_ButtonBits = eng_core.mouse_data.med_ButtonBits;
		eng_core.prev_mouse_data.med_HorizPosition = eng_core.mouse_data.med_HorizPosition;

		last_frame_time = GetMSecTime(eng_core.timeio) - begin_frame_time;

		// framelock
	
		#if LOCK_FRAMERATE
			if (last_frame_time < TARGET_FRAME_TIME_MS)
			{
				// running too fast
				SleepMSec(eng_core.timeio, TARGET_FRAME_TIME_MS - last_frame_time);
			}
		#endif

    	eng_core.frame_counter++;
	} while(!ret);

	if ((ret = end()) < 0)
		return(ret);

	return(0);
}

int main(int argc, char **argv)
{		
	start_eng();

game_title_start:	
	run_app_module(apm_title_start, apm_title_update, apm_title_end);
	
	run_app_module(apm_game_start, apm_game_update, apm_game_end);

	if (IS_FLAG_SET(eng_core.flags, ENG_CUSTOM_FLAG))
	{
		run_app_module(apm_finish_game_start, apm_finish_game_update, apm_finish_game_end);
		// we are never coming back from this!
	}

	goto game_title_start;

	return(0);
}

void update_skybox(void)
{
	uint32 i;
	uint32 index;
	CCB *cel;
	CCB *next;
	bool visible_cels = FALSE;

	// first hide all cels
	for (i = 0; i < BG_SKYBOX_CELS; i++)
		skybox_array_bg[i].ccb_Flags |= CCB_SKIP;

	// start with cel zero
	index = 0;
	cel = &skybox_array_bg[index];
	// find out where this cel is located
	cel->ccb_XPos = MulSF16(player.thing->pov.angles[Y_AXIS]+ML_ANG_192_F16, 327680);

	// build list
	while (1)
	{
		if (cel->ccb_XPos >= SCREEN_WIDTH_F16 || cel->ccb_XPos + SKYBOX_CEL_WIDTH < 0)
		{
			if (visible_cels) 
			{
				// this cel is outside viewing area
				// view populated, end now
				break;
			}
		}
		else 
		{
			// this cel is visible
			UNSKIP_CEL(cel);
			visible_cels = TRUE;
		}

		++index;

		// wrap around if needed
		if (index >= BG_SKYBOX_CELS)
			index = 0;

		next = &skybox_array_bg[index];
		next->ccb_XPos = cel->ccb_XPos + SKYBOX_CEL_WIDTH;
		cel = next;
	}	
}

void draw_cels(void)
{
	CCB *first_cel = NULL;
	CCB *last_cel = NULL;
	CCB *weapon_texture = NULL;
	CCB weapon_frame;
	int32 light_level;

	// if we have a skybox, prepend it to the first renderable quad
	if (eng_core.flags & ENG_VIS_SKYBOX_FLAG)
	{
		first_cel = &skybox_array_bg[0];
		LINK_CEL(&skybox_array_bg[BG_SKYBOX_CELS-1], &rend_list[0]->cel);
	}
	else 
	{
		first_cel = clear_cel_list;
		LINK_CEL(clear_cel_list_end, &rend_list[0]->cel);
	}

	last_cel = &rend_list[rend_count-1]->cel;

	// link fps to tail of rend list
	#if SHOW_FPS
		UNLAST_CEL(fps_tcel->tc_CCB);
		UNLAST_CEL(last_cel);
		LINK_CEL(last_cel, fps_tcel->tc_CCB);
		last_cel = fps_tcel->tc_CCB;
	#endif	

	// link weapon 
	if (player.weapon_state)
	{
		weapon_texture = sprite_textures[player.weapon_state->frame_num][SPRITEDIR_192].cels[MIPMAP_1];
		memcpy((void*)&weapon_frame, (void*)weapon_texture, sizeof(CCB));
	
		weapon_frame.ccb_XPos = weapon_info[player.weapon_type].cel_x;
		weapon_frame.ccb_YPos = weapon_info[player.weapon_type].cel_y;
		
		// bob and sway gun
		weapon_frame.ccb_XPos += MulSF16(ml_sin_lut[(player.gun_sway_angle >> ML_FRACBITS_16)], GUN_SWAY_SCALE_F16);
		weapon_frame.ccb_YPos -= MulSF16(ml_sin_lut[(player.gun_bob_angle >> ML_FRACBITS_16)], GUN_BOBBLE_SCALE_F16);		

		// check for tint
		if (PLAYER_SECTOR_INDEX > -1)
		{
			// check for tint
			// reuse light level to save stack
			if (IS_FLAG_SET(CURRENT_MAP->sectors[PLAYER_SECTOR_INDEX]->flags, SEC_FLAG_TINT))
			{
				light_level = CURRENT_MAP->sectors[PLAYER_SECTOR_INDEX]->tint;
				#if DEBUG_MODE
					ASSERT((light_level >= 0 && light_level < TINT_MAX), "Invalid sector tint option.");
				#endif

				weapon_frame.ccb_PLUTPtr = (void*)weapon_info[player.weapon_type].plut_swap[light_level];
			}			
		}

		// shade
		if (PLAYER_SECTOR_INDEX > -1)
		{
			light_level = AMBIENT_LIGHT_LEVEL + CURRENT_MAP->sectors[PLAYER_SECTOR_INDEX]->light_level + muzzle_flash;
			// optimization: use bit-level clamp to avoid branches (if else)
			FAST_CLAMP_ZERO(light_level);
			FAST_CLAMP_MAX(light_level, LIGHT_LEVEL_5);			
			weapon_frame.ccb_PIXC = light_table_pixc[light_level];		
		}

		UNLAST_CEL(last_cel);
		LINK_CEL(last_cel, &weapon_frame);
		last_cel = &weapon_frame;
		UNLAST_CEL(last_cel);		
	}

	// link hud
	LINK_CEL(last_cel, hud_items[0].head_cel);
	last_cel = hud_items[MAX_HUD_ITEMS-1].tail_cel;

	// blood splatter, if any
	UNLAST_CEL(last_cel);
	LINK_CEL(last_cel, splatter_head);
	last_cel = splatter_tail;

	// show map?
	if (IS_FLAG_SET(eng_core.flags, ENG_SHOW_MAP))
	{
		UNLAST_CEL(last_cel);
		LINK_CEL(last_cel, map_canvas);
		LINK_CEL(map_canvas, player_icon);
		LINK_CEL(player_icon, map_name_tcel->tc_CCB);
		last_cel = map_name_tcel->tc_CCB;

		// set map position		
		// upper left corner such that player marker is in the correct area
		map_canvas->ccb_XPos = CURRENT_MAP->map_center_x - THING_WX(player.thing) + (2 << ML_FRACBITS_16);
		map_canvas->ccb_YPos = -(CURRENT_MAP->map_center_y - THING_WZ(player.thing) - (2 << ML_FRACBITS_16));
		
		// now rotate by player angle
		rotate_map_canvas();		
	}

	// loading icon
	if (IS_FLAG_SET(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG))
	{
		UNLAST_CEL(last_cel);
		LINK_CEL(last_cel, load_icon.lut[load_icon.index]);
		last_cel = load_icon.lut[load_icon.index];

		load_icon.index = (load_icon.index + 1) & 3;
	}

	if (IS_PAL_REGION()) // letterbox bottom
	{
		UNLAST_CEL(last_cel);
		LINK_CEL(last_cel, pal_border);
		last_cel = pal_border;
	}

	LAST_CEL(last_cel); // done!
	
	// profile_start();
	// DrawCels(sc->sc_BitmapItems[sc->sc_CurrentScreen], first_cel);
	SWIDrawCelsLight(eng_core.sc->sc_Bitmaps[eng_core.sc->sc_CurrentScreen], first_cel);	
	// profile_end();
}

void add_noise(int32 noise)
{
	eng_core.noise_level += noise;

	if (eng_core.noise_level > MAX_NOISE_LEVEL)
		eng_core.noise_level = MAX_NOISE_LEVEL;
}

void set_cam_pos_offset(camera_tp cam, frac16 x, frac16 y, frac16 z)
{
	cam->pos_offset[X_AXIS] = x;
	cam->pos_offset[Y_AXIS] = y;
	cam->pos_offset[Z_AXIS] = z;
}

void set_cam_angle_offset(camera_tp cam, frac16 x, frac16 y, frac16 z)
{
	cam->angle_offset[X_AXIS] = x;
	cam->angle_offset[Y_AXIS] = y;
	cam->angle_offset[Z_AXIS] = z;
}

void apply_gravity(gobj_tp thing)
{
	sector_tp sector;

	if (thing->pov.last_known_sector < 0)
		return; // just in case

	sector = CURRENT_MAP->sectors[thing->pov.last_known_sector];

	// does this sector have a sloped floor?
	if (sector->special == SLOPED_FLOORS_SS)
	{
		// yes, gravity works a bit different in this case
		// we need to find the intersection point between the player and the sloped quad
		// what simplifies this a bit is the gravity vector is going straight down (0,-1,0)
		// so we calculate the quad/sector's surface normal, parameterize our line, and find t
		// once we have t, we snap to the hit point

		quad_tp quad = &sector->quads[0];	// floor will always be the first quad
		vec3f16 v1, v2, plane_n;

		/*
			floor quad points and winding order

			p3 ----------- p2
			|				|
			|				|
			|				|
			|				|
			p0 ----------- p1
		*/

		// edge 1 = p1 - p0
		v1[X_AXIS] = SEC_WLD_X(sector, quad, 1) - SEC_WLD_X(sector, quad, 0);
		v1[Y_AXIS] = SEC_WLD_Y(sector, quad, 1) - SEC_WLD_Y(sector, quad, 0);
		v1[Z_AXIS] = SEC_WLD_Z(sector, quad, 1) - SEC_WLD_Z(sector, quad, 0);

		// edge 2 = p2 - p1
		v2[X_AXIS] = SEC_WLD_X(sector, quad, 2) - SEC_WLD_X(sector, quad, 1);
		v2[Y_AXIS] = SEC_WLD_Y(sector, quad, 2) - SEC_WLD_Y(sector, quad, 1);
		v2[Z_AXIS] = SEC_WLD_Z(sector, quad, 2) - SEC_WLD_Z(sector, quad, 1);

		Cross3_F16(plane_n, v2, v1);

		// v1 and v2 are free for reuse
		
		// the direction vector is going straight down and represents the thing being pulled by gravity
		// v1 is a vector from the thing's point to the plane
		// v1 = A - p0, where A is a point on the plane and p0 is the thing's position
		v1[X_AXIS] = SEC_WLD_X(sector, quad, 0) - THING_WX(thing);
		v1[Y_AXIS] = SEC_WLD_Y(sector, quad, 0) - THING_WY(thing);
		v1[Z_AXIS] = SEC_WLD_Z(sector, quad, 0) - THING_WZ(thing);
		
		if (plane_n[Y_AXIS] != 0) // this should never be false because the floor is sloped
		{
			// solve intersection using Y only (since our gravity vector is always 0,-1,0)
			frac16 t = DivSF16( Dot3_F16(plane_n, v1), plane_n[Y_AXIS] );			
			frac16 next_y = THING_WY(thing);
			
			thing->fall_velocity += GRAVITY_F16; // apply gravity then check intersection point

			// terminal velocity
			if (thing->fall_velocity > MAX_FALL_VELOCITY)
				thing->fall_velocity = MAX_FALL_VELOCITY;

			next_y += thing->fall_velocity;

			// no need to multiply t with distance, since d = 1
			if (next_y < THING_WY(thing) + t) // if < intersection
			{
				// hit ground
				THING_WY(thing) = THING_WY(thing) + t; // snap to floor
				thing->fall_velocity = 0;
				thing->last_floor_height = THING_WY(thing);
			}
			else 
			{
				// keep falling
				THING_WY(thing) = next_y;
			}
		}
	}
	else 
	{
		// normal floor
		if (sector->floor_height > THING_WY(thing))
		{
			// climb
			thing->last_floor_height = sector->floor_height;
			THING_WY(thing) = sector->floor_height;
		}
		else if(sector->floor_height < THING_WY(thing))
		{			
			// increase fall speed
			thing->fall_velocity += GRAVITY_F16;

			// terminal velocity
			if (thing->fall_velocity > MAX_FALL_VELOCITY)
				thing->fall_velocity = MAX_FALL_VELOCITY;

			THING_WY(thing) += thing->fall_velocity;

			// did we hit the ground?
			if (THING_WY(thing) <= sector->floor_height)
			{
				// only the player can be damaged by falling
				if (thing->type == GO_PLAYER)
				{
					frac16 drop_height = thing->last_floor_height - sector->floor_height;

					// play sound if the floor height difference was great 
					if (drop_height >= FALL_GRUNT_HEIGHT_F16)
					{
						// don't play sfx if in water
						// if (sector->special != POOL_SS)
							play_sfx(SFX_PLAYER_GRUNT, DEFAULT_VOLUME, 0);
					}					
				}

				thing->last_floor_height = sector->floor_height;
				THING_WY(thing) = thing->last_floor_height;
				thing->fall_velocity = 0;			
			}
		}
	}
}

void update_cam_aabb(camera_tp camera)
{
	frac16 fov_angle_left = camera->pov->angles[Y_AXIS] + HALF_FOV_F16;
	frac16 fov_angle_right = camera->pov->angles[Y_AXIS] - HALF_FOV_F16;
	frac16 fov_angle_mid = camera->pov->angles[Y_AXIS];
	point2_t points[4];
	int32 i;
	
	ml_clamp_angle(&fov_angle_left);
	ml_clamp_angle(&fov_angle_right);
	ml_clamp_angle(&fov_angle_mid);

	fov_angle_left >>= ML_FRACBITS_16;
	fov_angle_right >>= ML_FRACBITS_16;
	fov_angle_mid >>= ML_FRACBITS_16;

	points[0].x = camera->pov->pos[X_AXIS] + MulSF16(Z_FAR_F16, ml_cos_lut[fov_angle_left]);
	points[0].y = camera->pov->pos[Z_AXIS] + MulSF16(Z_FAR_F16, ml_sin_lut[fov_angle_left]);

	points[1].x = camera->pov->pos[X_AXIS] + MulSF16(Z_FAR_F16, ml_cos_lut[fov_angle_right]);
	points[1].y = camera->pov->pos[Z_AXIS] + MulSF16(Z_FAR_F16, ml_sin_lut[fov_angle_right]);

	points[2].x = camera->pov->pos[X_AXIS] + MulSF16(Z_FAR_F16, ml_cos_lut[fov_angle_mid]);
	points[2].y = camera->pov->pos[Z_AXIS] + MulSF16(Z_FAR_F16, ml_sin_lut[fov_angle_mid]);

	points[3].x = PLAYER_WX;
	points[3].y = PLAYER_WZ;

	// some ridiculous size to start
	camera->aabb.minx = 2147483647;
	camera->aabb.maxx = -2147483645;
	camera->aabb.miny = 2147483647;
	camera->aabb.maxy = -2147483645;

	i = 4;

	while (--i > -1)
	{
		if (points[i].x <= camera->aabb.minx)
			camera->aabb.minx = points[i].x;

		if (points[i].y <= camera->aabb.miny)
			camera->aabb.miny = points[i].y;

		if (points[i].x >= camera->aabb.maxx)
			camera->aabb.maxx = points[i].x;

		if (points[i].y >= camera->aabb.maxy)
			camera->aabb.maxy = points[i].y;
	}
	
	// don't care about width/height or area for this aabb, leave it undefined

	// print_aabb(&camera->aabb, TRUE);
}

bool aabb_intersect(aabb_tp a, aabb_tp b)
{
	if (a->maxx >= b->minx && a->minx <= b->maxx)
	{
		if (a->maxy >= b->miny && a->miny <= b->maxy)
		{
			return(TRUE);
		}
	}

	return(FALSE);
}

// used when firing heavy weapons
void shake_cam_x(frac16 scale) 
{
	camera.props.shake_scale = scale;
	camera.props.shake_axis[X_AXIS] = TRUE;
	SET_FLAG(eng_core.flags, ENG_CAM_SHAKE_FLAG); // only lasts 1 frame per call
}

// used when shaking scene
void shake_cam_z(frac16 scale) 
{
	camera.props.shake_scale = scale;
	camera.props.shake_axis[Z_AXIS] = TRUE;
	SET_FLAG(eng_core.flags, ENG_CAM_SHAKE_FLAG); // only lasts 1 frame per call
}

void clear_control_input(void)
{
	memset(&eng_core.mouse_data, 0, sizeof(MouseEventData));
	memset(&eng_core.prev_mouse_data, 0, sizeof(MouseEventData));
	memset(&eng_core.joypad_data, 0, sizeof(ControlPadEventData));
	memset(&eng_core.joypad_data, 0, sizeof(ControlPadEventData));
}
