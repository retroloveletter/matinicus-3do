/**
 * The game engine loads maps seamlessly and asynchronously. This code makes use 
 * of a Portfolio thread to buffer the new maps as the player moves around. 
 * Map loading needs to be performed in phases in order to prevent lag/hiccups. 
 * See functions m_parse_p1() through m_parse_p5(). Any time you see sleep 
 * commands in this file, it is specifically to throttle the load while the main 
 * game thread runs. Map design needs to accommodate this load time, thus map 
 * connectors need to be long enough and obscure enough to complete the effect.
 * 
 * The only time a thread is not used for map loading is when the initial map loads.
 * See m_load_start() for this run-once unique case. The engine config START_MAP_NUM 
 * is what sets the starting map.
 */

#include "matinicus.h"

#include "string.h"
#include "soundfile.h"

// private ------------------------------------------------------------------------

#define MAP_THREAD_NAME "m_buffer_thread"

/**************** MUSIC BEGIN ****************/

#define FADE_STEP 0x8CA

static SoundFilePlayer* sfp;
static Item music_instrument_item;
static Item begin_music_sig;
static Item music_stopped_sig;
static int32 song_id = -1;

/**************** MUSIC END ****************/

/**************** MAPS BEGIN ****************/

static Item parent_task_item;
static int32 thread_ready_sig;
static Item level_task_item;
static int32 inactive_map_index;
static Item timeio;

// these are the map names that appear in the map overlay.
// total elements should match MAX_MAPS setting.
static char *map_names[MAX_MAPS] = {
	"MAP NAME 1",
	"MAP NAME 2"
};

// the size of map_songs should also match MAX_MAPS.
// these numbers map to song files.
static int32 map_songs[MAX_MAPS] = {0, 0};

/**************** MAPS END ****************/

static char *scratch_buffer;

typedef struct
{
	Stream *strm;
	int32 *bptr;		// points to scratch_buffer
	map_tp map;			// temp map pointer
} mbuff_t, *mbuff_tp;

/**
 * @brief Specific to things IN map files. This does not include the player.
 * The player is a global game object. This is necessary since we have seamless
 * map switching.
 * 
 * @param map 
 * @param io 
 */
static void m_place_things(map_tp map, Item io)
{
	gobj_tp thing;
	int32 i = 0;
    int32 block_index = -1;

    thing = map->gobj_head;

    // loop through all things
	while (thing)
	{       
        thing->pov.last_known_sector = find_sector(thing, map);

        if (thing->pov.last_known_sector < 0)
        {
	        printf("Error! Cannot find sector for thing %d at UDB XY %d,%d\n", thing->type, (THING_WX(thing)>>16)*16, (THING_WZ(thing)>>16)*16);
        }
        else
        {
            // place thing in blockmap        
            block_index = world_to_blockmap(THING_WX(thing), THING_WZ(thing), map); 

			if (block_index > -1)
	            link_block_thing(thing, &map->blockmap.blocks[block_index]);       
			else 
				printf("Error. NEXT_MAP_READY XZ out of blockmap bounds. %dx%d %d\n", THING_WX(thing), THING_WZ(thing), block_index);
        }        

        thing = thing->next;

        ++i;

        if (io > -1)
        {
            if (i % 5 == 0)
				SleepMSec(io, 50);
        }
	}

	map->mines_in_map = 0;
}

/**
 * @brief Parse map blockmaps
 * 
 * @param map_buffer 
 * @param io 
 */
static void m_parse_p1(mbuff_tp map_buffer, Item io)
{
	int32 i, k;
	uint32 map_index = map_buffer->map->map_index;

	// get section byte size, reuse k
	read_stream(map_buffer->strm, &k, sizeof(int32));
	
	#if DEBUG_MODE
		printf("Parse blockmap: %d bytes\n", k);
	#endif

	// get data block
	read_stream(map_buffer->strm, scratch_buffer, k);
	map_buffer->bptr = (int32*) scratch_buffer;

	// --------------------

	map_buffer->map->blockmap.queue_size = 0;
	map_buffer->map->blockmap.origin_x = *map_buffer->bptr++;
	map_buffer->map->blockmap.origin_y = *map_buffer->bptr++;
	map_buffer->map->blockmap.width = *map_buffer->bptr++;
	map_buffer->map->blockmap.height = *map_buffer->bptr++;
//printf("blockmap wh %d %d\n", map_buffer->map->blockmap.width, map_buffer->map->blockmap.height);	
	map_buffer->map->blockmap.size = map_buffer->map->blockmap.width * map_buffer->map->blockmap.height;
	map_buffer->map->blockmap.blocks = (block_tp) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(block_t) * map_buffer->map->blockmap.size);

	// there will be width * height * num links entries
	for (k = 0; k < map_buffer->map->blockmap.size; k++)
	{
		map_buffer->map->blockmap.blocks[k].index = k;
		map_buffer->map->blockmap.blocks[k].linedef_count = *map_buffer->bptr++;
		
		if (map_buffer->map->blockmap.blocks[k].linedef_count > 0)
			map_buffer->map->blockmap.blocks[k].linedef_links = (int32*) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(int32) * map_buffer->map->blockmap.blocks[k].linedef_count);
		else 
			map_buffer->map->blockmap.blocks[k].linedef_links = NULL;

		map_buffer->map->blockmap.blocks[k].traced = FALSE;
		map_buffer->map->blockmap.blocks[k].gobj_head = NULL;
		map_buffer->map->blockmap.blocks[k].gobj_tail = NULL;

		for (i = 0 ; i < map_buffer->map->blockmap.blocks[k].linedef_count; i++)
			map_buffer->map->blockmap.blocks[k].linedef_links[i] = *map_buffer->bptr++;		

		if (io > -1)
		{
			if (k % 100 == 0)
				SleepMSec(io, 25);
		}
	}
}

/**
 * @brief Parse map linedefs
 * 
 * @param map_buffer 
 * @param io 
 */
static void m_parse_p2(mbuff_tp map_buffer, Item io) 
{
	int32 k;
	uint32 map_index = map_buffer->map->map_index;
	
	// get section byte size, reuse k
	read_stream(map_buffer->strm, &k, sizeof(int32));
	
	#if DEBUG_MODE
		printf("Parse linedefs: %d bytes\n", k);
	#endif

	// get data block
	read_stream(map_buffer->strm, scratch_buffer, k);
	map_buffer->bptr = (int32*) scratch_buffer;

	// --------------------

	map_buffer->map->linedef_count = *map_buffer->bptr++;
	map_buffer->map->linedefs = (linedef_tp) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(linedef_t) * map_buffer->map->linedef_count);

	for (k = 0; k < map_buffer->map->linedef_count; k++)
	{
		map_buffer->map->linedefs[k].x1 = *map_buffer->bptr++;
		map_buffer->map->linedefs[k].y1 = *map_buffer->bptr++;
		map_buffer->map->linedefs[k].x2 = *map_buffer->bptr++;
		map_buffer->map->linedefs[k].y2 = *map_buffer->bptr++;
		map_buffer->map->linedefs[k].flags = *map_buffer->bptr++;
		map_buffer->map->linedefs[k].front_sector_index = *map_buffer->bptr++;
		map_buffer->map->linedefs[k].back_sector_index = *map_buffer->bptr++;		
		map_buffer->map->linedefs[k].index = k;
		// map_buffer->map->linedefs[k].vptr = NULL;

		if (io > -1)
		{
			if (k % 200 == 0)
				SleepMSec(io, 25);
		}
	}
}

/**
 * @brief Parse map reject table
 * 
 * @param map_buffer 
 * @param io 
 */
static void m_parse_p3(mbuff_tp map_buffer, Item io) 
{
	int32 i, k;
	uint32 map_index = map_buffer->map->map_index;

	// get section byte size, reuse k
	read_stream(map_buffer->strm, &k, sizeof(int32));
	
	#if DEBUG_MODE
		printf("Parse reject table: %d bytes\n", k);
	#endif

	// get data block
	read_stream(map_buffer->strm, scratch_buffer, k);
	map_buffer->bptr = (int32*) scratch_buffer;

	// --------------------

	k = *map_buffer->bptr++;
		
	map_buffer->map->reject_table = (char*) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(char) * k);

	for (i = 0; i < k; i++)
	{
		map_buffer->map->reject_table[i] = (char)*map_buffer->bptr++;

		if (io > -1)
		{
			if (i % 200 == 0)
				SleepMSec(io, 25);
		}
	}
}

/**
 * @brief Parse map things
 * 
 * @param map_buffer 
 * @param io 
 */
static void m_parse_p4(mbuff_tp map_buffer, Item io)
{
	int32 i, k;
	frac16 world_x, world_z;
	frac16 thing_angle;
	int32 gobj_type;	
	gobj_tp thing;
	uint32 map_index = map_buffer->map->map_index;
	
	// get section byte size, reuse k
	read_stream(map_buffer->strm, &k, sizeof(int32));
	
	#if DEBUG_MODE
		printf("Parse things: %d bytes\n", k);
	#endif

	// get data block
	read_stream(map_buffer->strm, scratch_buffer, k);
	map_buffer->bptr = (int32*) scratch_buffer;

	// --------------------

	map_buffer->map->gobj_head = NULL;
	map_buffer->map->gobj_tail = NULL;
	i = *map_buffer->bptr++;

	for (k = 0; k < i; k++)
	{
		#if DEBUG_MODE 
			if (k > (GAMEDB_MAP_DATA_SIZE - 2))
				printf("Fatal error! m_parse_p4(). Map has too many things.\n");

			if (map_buffer->map->map_num >= MAX_MAPS)
				printf("Fatal error! m_parse_p4(). map_buffer->map->map_num is >= MAX_MAPS.\n");
		#endif 

		world_x = *map_buffer->bptr++;
		world_z = *map_buffer->bptr++;
		gobj_type = *map_buffer->bptr++;
		thing_angle = *map_buffer->bptr++;

		// check if we should restore this "thing"
		// we still had to parse it to advance the pointer
		// we don't restore thing if it is destroyed or if it was an item that was picked up
		// printf("guid %d val %d map %d\n", k, GAMEDATA_IS_THING_DISABLED(k, map_buffer->map->map_num), map_buffer->map->map_num);		
		if (!GAMEDATA_IS_THING_DISABLED(k, map_buffer->map->map_num))
		{
			thing = spawn_thing(world_x, world_z, gobj_type, thing_angle, map_index, (unsigned char)k);		
			m_add_gobj(thing, map_buffer->map);
		}

		if (io > -1)
		{
			if (k % 10 == 0)
				SleepMSec(io, 20);
		}
	}
}

/**
 * @brief Parse map sectors
 * 
 * @param map_buffer 
 * @param io 
 */
static void m_parse_p5(mbuff_tp map_buffer, Item io)
{
	// parse sectors 
	int32 i, k;
	uint32 map_index = map_buffer->map->map_index;

	// get section byte size, reuse k
	read_stream(map_buffer->strm, &k, sizeof(int32));
	
	#if DEBUG_MODE
		printf("Parse sectors: %d bytes\n", k);
	#endif

	// get data block
	read_stream(map_buffer->strm, scratch_buffer, k);
	map_buffer->bptr = (int32*) scratch_buffer;

	// --------------------

	map_buffer->map->sector_count = *map_buffer->bptr++;

	map_buffer->map->sectors = (sector_tpp) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(sector_tp) * map_buffer->map->sector_count);

	for (k = 0; k < map_buffer->map->sector_count; k++)
	{
		map_buffer->map->sectors[k] = (sector_tp) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(sector_t));
		map_buffer->map->sectors[k]->index = k;		
		map_buffer->map->sectors[k]->tint = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->light_level = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->quad_count = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->last_flat_quad_index = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->floor_height = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->ceiling_height = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->linedef_count = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->flags = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->tag = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->special = *map_buffer->bptr++;
		map_buffer->map->sectors[k]->child_count = *map_buffer->bptr++;
		
		ASSERT(map_buffer->map->sectors[k]->child_count < MAX_CHILD_SECTORS, "Child sector count exceeded.");

		map_buffer->map->sectors[k]->vptr = NULL;

		for (i = 0; i < map_buffer->map->sectors[k]->child_count; i++)
			map_buffer->map->sectors[k]->child_sectors[i] = *map_buffer->bptr++;
			
		map_buffer->map->sectors[k]->vertex_count = *map_buffer->bptr++;

		map_buffer->map->sectors[k]->world_vertices = (vec4f16*) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(vec4f16) * map_buffer->map->sectors[k]->vertex_count);
		map_buffer->map->sectors[k]->camera_vertices = (vec4f16*) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(vec4f16) * map_buffer->map->sectors[k]->vertex_count);

		for (i = 0; i < map_buffer->map->sectors[k]->vertex_count; i++)
		{
			map_buffer->map->sectors[k]->world_vertices[i][X_AXIS] = *map_buffer->bptr++;
			map_buffer->map->sectors[k]->world_vertices[i][Y_AXIS] = *map_buffer->bptr++;
			map_buffer->map->sectors[k]->world_vertices[i][Z_AXIS] = *map_buffer->bptr++;
			map_buffer->map->sectors[k]->world_vertices[i][W_AXIS] = ML_ONE_F16;
		}

		// linedef links
		map_buffer->map->sectors[k]->linedef_links = (int32*) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(int32) * map_buffer->map->sectors[k]->linedef_count);

		for (i = 0; i < map_buffer->map->sectors[k]->linedef_count; i++)
			map_buffer->map->sectors[k]->linedef_links[i] = *map_buffer->bptr++;

		if (map_buffer->map->sectors[k]->quad_count > 0)
			map_buffer->map->sectors[k]->quads = (quad_tp) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(quad_t) * map_buffer->map->sectors[k]->quad_count);
		else 
			map_buffer->map->sectors[k]->quads = NULL;

		if (map_buffer->map->sectors[k]->quads)
		{
			uint32 quad_mask;
		
			for (i = 0; i < map_buffer->map->sectors[k]->quad_count; i++)
			{
				// unpack vertex luts
				// there are two verts per word
				// two words per quad

				// verts 1 and 2
				quad_mask = *map_buffer->bptr++;
				map_buffer->map->sectors[k]->quads[i].vertex_luts[0] = quad_mask >> 16; 	// upper 16 bits
				map_buffer->map->sectors[k]->quads[i].vertex_luts[1] = quad_mask & 0xFFFF;	// lower 16 bits

				// verts 3 and 4
				quad_mask = *map_buffer->bptr++; 
				map_buffer->map->sectors[k]->quads[i].vertex_luts[2] = quad_mask >> 16; 	// upper 16 bits
				map_buffer->map->sectors[k]->quads[i].vertex_luts[3] = quad_mask & 0xFFFF;	// lower 16 bits

				/* 4 verts used to be stored per word, but vert indexes grew beyond 255
				map_buffer->map->sectors[k]->quads[i].vertex_luts[0] = (quad_mask >> 24);
				map_buffer->map->sectors[k]->quads[i].vertex_luts[1] = (quad_mask >> 16) & 0xFF;
				map_buffer->map->sectors[k]->quads[i].vertex_luts[2] = (quad_mask >> 8) & 0xFF;
				map_buffer->map->sectors[k]->quads[i].vertex_luts[3] = quad_mask & 0xFF;
				*/

				// combine frame num, ldef index, type, and quad type

				map_buffer->map->sectors[k]->quads[i].frame_num = *map_buffer->bptr++;
				map_buffer->map->sectors[k]->quads[i].ldef_index = *map_buffer->bptr++;				

				if (i > map_buffer->map->sectors[k]->last_flat_quad_index)
				{
					map_buffer->map->sectors[k]->quads[i].type = QT_VERT;
				}
				else
				{
					map_buffer->map->sectors[k]->quads[i].type = QT_FLAT;
				}
				
				map_buffer->map->sectors[k]->quads[i].flags = QUAD_FLAG_ACTIVE;							
			}
		}	
		
		if (io > -1)
		{
			if (k % 30 == 0)
				SleepMSec(io, 25);
		}
	}

	// grab bounds info
	// these are min/max bounds of the map per linedef data
	map_buffer->map->min_x = *map_buffer->bptr++; 	// left-most
	map_buffer->map->max_y = *map_buffer->bptr++; 	// top-most
	map_buffer->map->max_x = *map_buffer->bptr++; 	// right-most
	map_buffer->map->min_y = *map_buffer->bptr++;	// bottom-most
	map_buffer->map->map_center_x = (map_buffer->map->max_x + map_buffer->map->min_x) >> 1;
    map_buffer->map->map_center_y = (map_buffer->map->max_y + map_buffer->map->min_y) >> 1;

	// grab journals
	map_buffer->map->journals = NULL;
	map_buffer->map->journal_count = *map_buffer->bptr++;

	if (map_buffer->map->journal_count > 0)
	{	
		char path[28];
		char *jbuff;

		map_buffer->map->journals = (journal_tp) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(journal_t) * map_buffer->map->journal_count);
		
		for (i = 0; i < map_buffer->map->journal_count; i++)
		{
			map_buffer->map->journals[i].key = *map_buffer->bptr++;
			sprintf(path, "Assets/Maps/J%03d", map_buffer->map->journals[i].key);

			jbuff = load_file(path, &k); // reuse k

			// copy text over
			map_buffer->map->journals[i].text = (char *) grab_mem(eng_core.map_state.mem_regions[map_index], k+1); // +1 for null terminator
			strcpy(map_buffer->map->journals[i].text, jbuff);
			map_buffer->map->journals[i].text[k] = '\0';

			free_file(jbuff, k);
		}
	}
}

/**
 * @brief Sector post processing after map load
 * 
 * @param map 
 * @param io 
 */
static void m_prep_sectors(map_tp map, Item io)
{
	int32 i;
	
	for (i = 0; i < map->sector_count; i++)
	{
		preprocess_sector(map->sectors[i], map);

		if (io > -1)
		{
			if (i % 10 == 0)
				SleepMSec(io, 100);
		}
	}
}

/**
 * @brief Specials post processing after map load
 * 
 * @param map 
 * @param io 
 */
static void m_prep_specials(map_tp map, Item io)
{
	int32 i;

	for (i = 0; i < map->linedef_count; i++)
	{
		if ( LDEF_SPECIAL(&map->linedefs[i]) == LDEF_RAISE_SECTORS_SPECIAL)
		{
			int32 tag = LDEF_TAG(&map->linedefs[i]);
			int32 j;
			frac16 drop_height = map->sectors[map->linedefs[i].front_sector_index]->floor_height;

			for (j = 0; j < map->linedef_count; j++)
			{
				if ( LDEF_TAG(&map->linedefs[j]) == tag 
					 && LDEF_SPECIAL(&map->linedefs[j]) == 0)
				{
					linedef_tp ldef = &map->linedefs[j];
					sector_tp back_sector = map->sectors[ldef->back_sector_index];
					sector_tp front_sector = map->sectors[ldef->front_sector_index];
					int32 k;
					quad_tp quad;			

					// drop the floor behind this linedef
					quad = &back_sector->quads[0];

					// dump_quad(back_sector, quad);		

					for (k = 0; k < QUAD_VERT_COUNT; k++)
					{				
						back_sector->world_vertices[ quad->vertex_luts[k] ][Y_AXIS] = drop_height;
					}
	
					
					// find face between floor and front sector
					for (k = 0; k < front_sector->quad_count; k++)
					{
						quad = &front_sector->quads[k];

						if (quad->type == QT_VERT)
						{
							// check wall							
							if (quad->ldef_index > -1)
							{
								if (quad->ldef_index == ldef->index)
								{
									// dump_quad(front_sector, quad);
									front_sector->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] = drop_height;
									front_sector->world_vertices[ quad->vertex_luts[1] ][Y_AXIS] = drop_height;
								}
							}
						}
					}	

					back_sector->floor_height_bak = back_sector->floor_height;
					back_sector->floor_height = drop_height;
				}
			}
		}	
		
		if (io > -1)
		{
			if (i % 10 == 0)
				SleepMSec(eng_core.timeio, 50);
		}
	}
}

static void create_scratch_buffer(void)
{
	scratch_buffer = (char*) AllocMem(SCRATCH_BUFFER_SIZE, MEMTYPE_VRAM);
}

static void free_scratch_buffer(void)
{
	FreeMem(scratch_buffer, SCRATCH_BUFFER_SIZE);
}

static void m_get_map_buffer(unsigned char map_num, mbuff_tp map_buffer, uint32 map_index)
{
	char path[30];

	create_scratch_buffer();

	sprintf(path, "Assets/Maps/Map%d.bin", map_num);
	reset_mem_region(eng_core.map_state.mem_regions[map_index]);

	map_buffer->strm = open_disk_stream(path);	

	#if DEBUG_MODE
		if (map_buffer->strm)
			printf("Disk stream opened %s\n", path);
	#endif

	map_buffer->map = (map_tp) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(map_t));
	map_buffer->map->map_num = map_num;
	map_buffer->map->flags = 0;
	map_buffer->map->map_index = map_index;
	map_buffer->map->map_name = map_names[map_num];
}

// public -------------------------------------------------------------------------

/**************** MUSIC BEGIN ****************/

uint32 map_thread_flags;
int32 amp_value;

int32 music_amplitudes[MAX_MUSIC_AMP_OPTIONS] =
{
    0,
    2250,
    4500,
    6750,
    9000,
    11250,
    13500,
    15750,
    18000
};

void start_music_playback(int32 map_index)
{	
	#if DEBUG_MODE
		printf("Request to play song %d from map %d\n", map_songs[map_index], map_index);
	#endif 

	map_thread_flags = 0;
	song_id = map_songs[map_index];
	SendSignal(level_task_item, begin_music_sig);	
}

void stop_music_playback(void)
{
	SET_FLAG(map_thread_flags, STOP_MUSIC);

	do 
	{
		WaitSignal(music_stopped_sig);
	} while(song_id > -1); // just in case

	#if DEBUG_MODE
		printf("Game music thread stopped.\n");
	#endif 
}

/**************** MUSIC END ****************/

void m_add_gobj(gobj_tp thing, map_tp source)
{
	if (!thing)
	{
		#if DEBUG_MODE
			printf("Cannot add NULL game object to map list\n");
		#endif
	}
	else 
	{
		thing->prev = NULL;
		thing->next = NULL;

		if (source->gobj_head == NULL)
		{
			// first
			source->gobj_head = thing;
			source->gobj_tail = thing;
		}
		else 
		{
			// child
			source->gobj_tail->next = thing;
			thing->prev = source->gobj_tail;
			source->gobj_tail = thing;
		}		
	}
}

void m_buffer(unsigned char map_num)
{	
	eng_core.map_state.m_buffer_num = map_num;
	SET_FLAG(map_thread_flags, NEXT_MAP);		
}

/**
 * @brief This is the separate thread that waits for map loading signals and
 * buffers the next map to switch to.
 */
void m_buffer_thread(void)
{
	mbuff_t map_buffer;
	int32 sig_in;
	int32 sigs_needed;
	int32 service_result;
	Item amplitude_knob;
	char path[30];

	lock_disc_drive();

	OpenAudioFolio();

	timeio = GetTimerIOReq();
	ASSERT(timeio > -1, "GetTimerIOReq() check.\n");

	// setup music
	// run-once code
	sfp = CreateSoundFilePlayer(NUMBUFFS, BUFSIZE, NULL);
	sfp->sfp_Flags |= (SFP_NO_SAMPLER);	
			
	sfp->sfp_SamplerIns = LoadInstrument("system/audio/dsp/fixedmonosample.dsp", 0, 100);
	
	unlock_disc_drive();

	music_instrument_item = sfp->sfp_SamplerIns;
	amplitude_knob = GrabKnob(sfp->sfp_SamplerIns, "Amplitude");		

	// let client know we are ready
	song_id = -1;
    SendSignal(parent_task_item, thread_ready_sig);

	// wait until client is ready to begin music playback
hold_state:	
	do
	{
		WaitSignal(begin_music_sig);
	} while (song_id < 0);

	sprintf(path, "Assets/Maps/Song%02d", song_id);

	ASSERT(disc_lock_sem > -1, "Initialized disc semaphore.\n");
	
	#if DEBUG_MODE
		printf("Loading song %s.\n", path);
	#endif

	lock_disc_drive();	
	LoadSoundFile(sfp, path);					
	unlock_disc_drive();

repeat:
	#if DEBUG_MODE
		printf("Starting song %d.\n", song_id);
	#endif	

	StartSoundFile(sfp, amp_value);

	sig_in = 0;
	sigs_needed = 0;

	// spool music
	do
	{
		// sig_in is the mask that tells ServiceSoundFile() which buffers the spooler should write to. A starting
		// value of 0 means don't spool to any buffers, yet. It will still update sigs_needed for the wait signal.

		// sigs_needed is used by ServiceSoundFile() to receive the signals the task should wait for.

		// service_result is unused
		LockSemaphore(disc_lock_sem, SEM_WAIT);
		service_result = ServiceSoundFile(sfp, sig_in, &sigs_needed);
		UnlockSemaphore(disc_lock_sem);		

		if (sigs_needed) // for music spooling
			sig_in = WaitSignal(sigs_needed);

		if (map_thread_flags & (NEXT_MAP|STOP_MUSIC)) 
		{
			if (amp_value > 0)
			{	
				amp_value -= FADE_STEP;
				
				if (amp_value < 0)
					amp_value = 0;

				TweakKnob(amplitude_knob, amp_value);
			}
			else
			{
				// break and handle interrupt flags
				break;
			}
		}		
	} while(sigs_needed);

	// music is no longer playing, due to one of the following:
	// case 1) it ended and needs to be restarted
	// case 2) the game intends to load a new map
	// case 3) the game stopped music playback

	// make sure nothing is left in the queue
	sig_in = GetCurrentSignals() & sigs_needed;
	
	if (sig_in)	
		WaitSignal(sig_in);

	StopSoundFile(sfp); // no matter what, call this

	// case 1
	if (!map_thread_flags) // any interrupts?
	{
		// no, song ended normally. restart it
		#if DEBUG_MODE 
			printf("Restarting song.\n");
		#endif

		RewindSoundFile(sfp);
		goto repeat;
	}

	// case 2
	if (map_thread_flags & NEXT_MAP)
	{		
		#if DEBUG_MODE 
			printf("Load next map.\n");
		#endif

		inactive_map_index = 1 - eng_core.map_state.active_map_index;			
		eng_core.map_state.ticks = 0;

		m_get_map_buffer(eng_core.map_state.m_buffer_num, &map_buffer, inactive_map_index);
			
		// steps are broken up and timed to prevent game lag

		SleepMSec(timeio, 20); m_parse_p1(&map_buffer, timeio); // blockmaps
		SleepMSec(timeio, 20); m_parse_p2(&map_buffer, timeio); // linedefs
		SleepMSec(timeio, 20); m_parse_p3(&map_buffer, timeio); // reject table
		SleepMSec(timeio, 20); m_parse_p4(&map_buffer, timeio); // things
		SleepMSec(timeio, 20); m_parse_p5(&map_buffer, timeio); // sectors + journals

		SleepMSec(timeio, 20); m_prep_sectors(map_buffer.map, timeio);
		SleepMSec(timeio, 20); m_place_things(map_buffer.map, timeio);
		SleepMSec(timeio, 20); prep_doors(map_buffer.map, timeio);
		SleepMSec(timeio, 20); m_prep_specials(map_buffer.map, timeio);				
		SleepMSec(timeio, 20); add_static_gobjs(map_buffer.map);				

		map_buffer.map->active_lift_ldef = NULL;
		map_buffer.map->active_elevator_ldef = NULL;

		eng_core.map_state.maps[inactive_map_index] = map_buffer.map;
		// free_file(map_buffer.file_buffer, map_buffer.file_size);
		close_disk_stream(map_buffer.strm);
		free_scratch_buffer();

		UnloadSoundFile(sfp);

		song_id = -1;

		ScavengeMem();

		#if DEBUG_MODE 
			printf("Map uses %d bytes.\n", eng_core.map_state.mem_regions[inactive_map_index]->bytes_used);
		#endif
	
		eng_core.map_state.flags |= NEXT_MAP_READY_FLAG; // signal back to game task

		goto hold_state;
	}

	if (map_thread_flags & STOP_MUSIC) // case 3
	{
		#if DEBUG_MODE
			printf("Unloading song.\n");
		#endif 

		ASSERT(song_id > -1, "Valid song file check.\n");

		UnloadSoundFile(sfp);
		song_id = -1;
		ScavengeMem();

		SendSignal(parent_task_item, music_stopped_sig);

		goto hold_state;		
	}	
}

void m_create_thread(void)
{
	begin_music_sig = AllocSignal(0);
	thread_ready_sig = AllocSignal(0);
	music_stopped_sig = AllocSignal(0);
	
    parent_task_item = CURRENTTASK->t.n_Item;
	level_task_item = CreateThread(MAP_THREAD_NAME, CURRENTTASK->t.n_Priority, m_buffer_thread, 4000);
	WaitSignal(thread_ready_sig);
	
	#if DEBUG_MODE 
		printf("Maps thread ready.\n");
	#endif
}

// called only once at the start of the game
// level switches occur from a separate thread

void m_load_start(void)
{
	mbuff_t map_buffer;

	memset(&eng_core.map_state, 0, sizeof(map_state_t));
	eng_core.map_state.mem_regions[0] = alloc_mem_region(MAP_MEM_BYTES, MEMTYPE_DRAM);
	eng_core.map_state.mem_regions[1] = alloc_mem_region(MAP_MEM_BYTES, MEMTYPE_DRAM);	

	eng_core.map_state.active_map_index = 0;	
	m_get_map_buffer(eng_core.start_map_num, &map_buffer, eng_core.map_state.active_map_index);

	m_parse_p1(&map_buffer, -1); // parse blockmaps
	m_parse_p2(&map_buffer, -1); // parse linedefs
	m_parse_p3(&map_buffer, -1); // parse reject table
	m_parse_p4(&map_buffer, -1); // parse things
	m_parse_p5(&map_buffer, -1); // parse sectors
	
	eng_core.map_state.maps[eng_core.map_state.active_map_index] = map_buffer.map;
	CURRENT_MAP = eng_core.map_state.maps[eng_core.map_state.active_map_index];
	
	// free_file(map_buffer.file_buffer, map_buffer.file_size);
	close_disk_stream(map_buffer.strm);
	free_scratch_buffer();
	
	m_prep_sectors(CURRENT_MAP, -1);
	m_place_things(CURRENT_MAP, -1); // does not include player! map data only	
	prep_doors(CURRENT_MAP, -1);
	m_prep_specials(CURRENT_MAP, -1);
	add_static_gobjs(CURRENT_MAP);
	CURRENT_MAP->active_lift_ldef = NULL;
	CURRENT_MAP->active_elevator_ldef = NULL;

	#if DEBUG_MODE 
		printf("Map uses %d bytes.\n", eng_core.map_state.mem_regions[eng_core.map_state.active_map_index]->bytes_used);
	#endif
}
