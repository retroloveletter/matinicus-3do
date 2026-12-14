#include "matinicus.h"
#include "map_config.h"

// private 

#define MAX_BLOOD 4
#define MAX_IMPACT 4
#define ILLUMINATE_TIME_MS 70

gobj_tp static_gobj_pool[STATIC_GOBJ_POOL_SIZE];

static gobj_tp blood[MAX_BLOOD];
static gobj_tp impact[MAX_IMPACT];

static frac16 wave_x_angle = 0;
static frac16 wave_y_angle = 0;

// public 

static int32 hazard_ticks = HAZARD_TICKS;

unsigned char tel_color_time;

static void apply_water_effect(sector_tp sector)
{
    uint32 x, y;
    quad_tp qptr = sector->quads;
    int32 w = sector->aabb.width>>18; // 16 + 2 to convert from fixed point and divide by 4
    int32 h = sector->aabb.height>>18;   
    frac16 wave_x_inc;
    frac16 wave_y_inc;

    // this only works because floor quads come first in the quad list
    wave_x_angle += 81920;
    wave_y_angle += 131072;
    ml_clamp_angle(&wave_x_angle);
    ml_clamp_angle(&wave_y_angle);
    wave_x_inc = MulSF16(ml_sin_lut[(wave_x_angle >> ML_FRACBITS_16)], 768);
    wave_y_inc = MulSF16(ml_cos_lut[(wave_y_angle >> ML_FRACBITS_16)], 256);

    for (y = 0; y < h-1; y++) // skip last row so we don't pull on the walls
    {       
        for (x = 0; x < w; x++)
        {
            if (x == w - 1) // skip last column so we don't pull on the walls
            {
                ++qptr;
                break;
            }

            sector->world_vertices[(*qptr).vertex_luts[1]][X_AXIS] += wave_x_inc;

            if (x & 1)
            {
                sector->world_vertices[(*qptr).vertex_luts[1]][Y_AXIS] += wave_y_inc;   
            }
            else 
            {
                sector->world_vertices[(*qptr).vertex_luts[1]][Y_AXIS] -= wave_y_inc;   
            }

            ++qptr;
        }
    }
}

void wait_pit(void)
{
    unsigned char j;

    while(!(eng_core.map_state.flags & NEXT_MAP_READY_FLAG))
        SleepMSec(eng_core.timeio, 10); // don't beat up the CPU

    UNSET_FLAG(eng_core.map_state.flags, CANCEL_MAP_SWITCH_FLAG); // just in case

    // position player
    THING_WX(player.thing) = tpit_spawn_px[eng_core.map_state.active_tpit_index];
    THING_WZ(player.thing) = tpit_spawn_pz[eng_core.map_state.active_tpit_index];

    player.thing->pov.angles[X_AXIS] = 0;
    player.thing->pov.angles[Y_AXIS] = tpit_spawn_pa[eng_core.map_state.active_tpit_index];
    player.thing->pov.angles[Z_AXIS] = 0;

    UNSET_FLAG(eng_core.map_state.flags, WORLD_TELEPORT_FLAG);

    // Reset CLUT, screens will still be black.
    for (j = 0; j < eng_core.sc->sc_NumScreens; j++)
    {
        SetVRAMPages(eng_core.sport, eng_core.sc->sc_Bitmaps[j]->bm_Buffer, 0, eng_core.sc->sc_NumBitmapPages, -1);
        ResetScreenColors(eng_core.sc->sc_ScreenItems[j]);
    }

    pit_frame = 10; // reset for next time
}

void endgame_hook(sector_tp sector)
{
    sector_tp sector2 = find_sector_by_tag(64);
    
    if (sector2)
    {
        if (sector2->special != STROBE_SS)
        {
            // teleport has not yet been activated in this map load instance            
            // check if boss is alive
            if (gamedb->boss_defeated)
            {
                int32 i;

                // boss is defeated
                // prep teleport
                sector2->special = STROBE_SS; // make it strobe

                // find the two-sided linedefs in this sector and enable the teleport trigger on them
                for (i = 0; i < sector2->linedef_count; i++)
                {
                    if (IS_LDEF_TWOSIDED(&CURRENT_MAP->linedefs[sector2->linedef_links[i]]))
                    {
                        SET_LDEF_SPECIAL(&CURRENT_MAP->linedefs[sector2->linedef_links[i]], LDEF_TELEPORT_SPECIAL);
                    }
                }
            }            
        }
    }
    else 
    {
        printf("Critical error: Cannot find boss exit sector.\n");
    }
}

int32 pit_frame = 10;

void update_pit(sector_tp sector)
{    
    if (PLAYER_SECTOR_INDEX == sector->index)
    {        
        // turn screen black
        if (pit_frame) // until we hit zero
            fade_to_black2(pit_frame--);

        if (THING_WY(player.thing) == sector->floor_height)
        {
            if (!(IS_FLAG_SET(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG)))
            {                
                stop_thing(player.thing);
                
                eng_core.map_state.active_tpit_index = sector->tag;
         
                SET_FLAG(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG);
                m_buffer((unsigned char)tpit_map_nums[eng_core.map_state.active_tpit_index]); // begin buffering next map
                SET_FLAG(eng_core.map_state.flags, WORLD_TELEPORT_FLAG);
                
                // the main thread will suspend at the end of this game loop
                // once the new map is ready, the same code that handles 
                // map switches will run
            }
            #if DEBUG_MODE
            else 
            {
                // this should never happen
                printf("Error: Waiting in pit for prior map load to complete.\n");
            }
            #endif // DEBUG_MODE
        }
    }
}

void update_puddle(sector_tp sector)
{
    // apply_water_effect(sector);
}

void update_strobe(sector_tp sector)
{
    if (eng_core.frame_counter & 1)
    {
        if (sector->light_level == -3)
            sector->light_level = 1;
        else
            sector->light_level = -3;
    }
}

void update_hazard(sector_tp sector)
{
    // apply_water_effect(sector);
    
    if (!PLAYER_HAS_ITEM(PL_ITEM_RAD_MASK))
    {
        if (PLAYER_SECTOR_INDEX == sector->index)
        {
            if (IS_THING_ALIVE(player.thing))
            {        
                if (--hazard_ticks <= 0)
                {
                    // apply damage
                    hazard_ticks = HAZARD_TICKS;
                    play_sfx(SFX_PLAYER_PAIN, DEFAULT_VOLUME, 0);                    
                    damage_thing(player.thing, NULL, HAZARD_DAMAGE, FALSE, FALSE);
                }
            }
        }
    }
}

/*
void update_pool(sector_tp sector)
{
    int32 x, y;
    quad_tp qptr;
    int32 w = sector->aabb.width>>18;
    int32 h = sector->aabb.height>>18;   
    frac16 wave_x_inc;
    frac16 wave_y_inc;

    // we need to find the first "skim" quad 
    for (x = sector->quad_count - 1; x > -1; x--)
    {
        // is this a vertical quad?
        if (sector->quads[x].type == QT_VERT)
        {
            // found last wall
            ++x; // plus 1 to get first skin flat
            break;
        }
    }

    qptr = &sector->quads[x];
    
    wave_x_angle += 81920;
    wave_y_angle += 131072;
    ml_clamp_angle(&wave_x_angle);
    ml_clamp_angle(&wave_y_angle);
    wave_x_inc = MulSF16(ml_sin_lut[(wave_x_angle >> ML_FRACBITS_16)], 768);
    wave_y_inc = MulSF16(ml_cos_lut[(wave_y_angle >> ML_FRACBITS_16)], 256);

    for (y = 0; y < h-1; y++) // skip last row (h-1)
    {       
        for (x = 0; x < w; x++)
        {
            if (x == w - 1) // skip last column
            {
                ++qptr;
                break;
            }

            sector->world_vertices[(*qptr).vertex_luts[2]][X_AXIS] += wave_x_inc;

            if (x & 1)
            {
                sector->world_vertices[(*qptr).vertex_luts[2]][Y_AXIS] += wave_y_inc;   
            }
            else 
            {
                sector->world_vertices[(*qptr).vertex_luts[2]][Y_AXIS] -= wave_y_inc;   
            }

            ++qptr;
        }
    }

    // now distort under the POOL_SS
    #if 0
    if (player.flags & SWIM_FLAG)
    {
        qptr = &sector->quads[0];

        for (y = 0; y < h; y++)
        {       
            for (x = 0; x < w; x++)
            {
                sector->world_vertices[(*qptr).vertex_luts[1]][X_AXIS] += wave_x_inc;

                if (x & 1)
                {
                    sector->world_vertices[(*qptr).vertex_luts[1]][Z_AXIS] += wave_y_inc;   
                }
                else 
                {
                    sector->world_vertices[(*qptr).vertex_luts[1]][Z_AXIS] -= wave_y_inc;   
                }

                ++qptr;
            }
        }
    }  
    #endif  
}
*/

// creates but does not add objects to map
void init_static_gobj_pool(void)
{
    unsigned char i = 0;

    while (i < STATIC_GOBJ_POOL_SIZE)
    {
        // start type doesn't matter, we will be changing them as needed
        static_gobj_pool[i] = spawn_global_thing(0, 0, GO_BLOOD, 0); 
        ++i;
    }
}

void term_static_gobj_pool(void)
{
    unsigned char i = 0;

    while (i < STATIC_GOBJ_POOL_SIZE)
    {
        if (static_gobj_pool[i])
        {
            FreeMem(static_gobj_pool[i], sizeof(gobj_t));
            static_gobj_pool[i] = NULL;
        }
        #if DEBUG_MODE 
        else 
        {
            printf("Warning: term_static_gobj_pool() called without a pool initialized.\n");
        }
        #endif

        ++i;
    }
}

// adds objects to map, does not create them
void add_static_gobjs(map_tp map)
{
    uint32 i = 0;

    while (i < STATIC_GOBJ_POOL_SIZE)
    {
        m_add_gobj(static_gobj_pool[i], map);   
        ++i;
    }
}

void do_muzzle_flash(unsigned char t)
{
    // don't override
    // it gives a better light flash effect this way
    if (!muzzle_flash_ticks)
    {
        muzzle_flash = 1;
        muzzle_flash_ticks = t;
    }
}

void update_effects(void)
{
    // muzzle flash
    if (muzzle_flash_ticks > 0)
    {
        --muzzle_flash_ticks;

        if (!muzzle_flash_ticks)
            muzzle_flash = 0;
    }

    if (PLAYER_HAS_ITEM(PL_ITEM_RAD_MASK))
    {
        if (player.rad_tick <= 0)
        {
            // remove
            UNSET_FLAG(player.inventory_items, PL_ITEM_RAD_MASK);
            UNSET_FLAG(eng_core.flags, ENG_CUSTOM_CLUT_FLAG);
            player.rad_tick = 0;
            restore_vdl_cluts();
        }
        else 
        {
            if (player.rad_tick > 100 || player.rad_tick & 8)
            {
                if (!IS_FLAG_SET(eng_core.flags, ENG_CUSTOM_CLUT_FLAG))
                {
                    // turn it back on
                    SET_FLAG(eng_core.flags, ENG_CUSTOM_CLUT_FLAG);
                    set_vdl_clut_gradient(255, 0, 1, 0);
                }
            }
            else 
            {
                if (IS_FLAG_SET(eng_core.flags, ENG_CUSTOM_CLUT_FLAG))
                {
                    // turn it off
                    UNSET_FLAG(eng_core.flags, ENG_CUSTOM_CLUT_FLAG);
                    restore_vdl_cluts();    
                }
            }           

            --player.rad_tick;
        }
    }

    // vdl clut effects
    if (tel_color_time)
	{
        if (!(--tel_color_time))
            restore_vdl_cluts(); // done
	}

    // camera shake effects camera roll only
    // we don't want to compete with camera bobble while moving
    if (IS_FLAG_SET(eng_core.flags, ENG_CAM_SHAKE_FLAG))
    {
        unsigned char rnd = GET_RAND_NUM(&rand_index);
        
        if (camera.props.shake_axis[X_AXIS])
        {
            if (rnd & 1)
                camera.angle_offset[X_AXIS] = camera.props.shake_scale;
            else
                camera.angle_offset[X_AXIS] = -camera.props.shake_scale;               
        }

        if (camera.props.shake_axis[Z_AXIS])
        {
            if (rnd & 1)
                camera.angle_offset[Z_AXIS] = -camera.props.shake_scale;
            else
                camera.angle_offset[Z_AXIS] = camera.props.shake_scale;               
        }
        
        UNSET_FLAG(eng_core.flags, ENG_CAM_SHAKE_FLAG);
    }
    else 
    {
        camera.angle_offset[X_AXIS] = 0; // reset
        camera.angle_offset[Z_AXIS] = 0;
    }    
}

void restore_vdl_cluts(void)
{
	ResetScreenColors(eng_core.sc->sc_ScreenItems[0]);
    ResetScreenColors(eng_core.sc->sc_ScreenItems[1]);
}

void set_vdl_clut_gradient(unsigned char intensity, bool r, bool g, bool b)
{
	uint32 color_entries[32];
	int32 i;
	unsigned char red = 0, green = 0, blue = 0;

	restore_vdl_cluts();

	for (i = 0; i < 32; i++)
	{
		if (r)
			red = (unsigned char)((intensity * i) / 31);
		if (g)
			green = (unsigned char)((intensity * i) / 31);
		if (b)
			blue = (unsigned char)((intensity * i) / 31);

		color_entries[i] = MakeCLUTColorEntry(i, red, green, blue);
	}

	for (i = 0; i < eng_core.sc->sc_NumScreens; i++)
		SetScreenColors(eng_core.sc->sc_ScreenItems[i], color_entries, 32);
}

/**
 * @brief Get reusable static obj. These are not part of map data.
 * Must either set global update flag OR add object to blockmap, otherwise
 * the update routine will not run and the render frame will be undefined.
 * 
 * @param type 
 * @return gobj_tp 
 */
gobj_tp get_static_obj(gobj_type_t type)
{
    int32 i = STATIC_GOBJ_POOL_SIZE;
    gobj_tp ret = NULL;

    while (--i > -1)
    {
        if (IS_FLAG_SET(static_gobj_pool[i]->flags, GO_SKIP_FLAG))
        {
            // found one
            ret = static_gobj_pool[i];
            // set properties based on type
            ret->type = type;          
            ret->go_info = &go_info[type];
            ret->flags = (ret->go_info->flags|GO_IS_STATIC_FLAG);
            ret->current_state = ret->go_info->spawn_state;
            ret->rend_scale_x = ret->go_info->rend_scale_x;
            ret->rend_scale_y = ret->go_info->rend_scale_y;
            ret->tick = 0;
            break;
        }
    }

    #if DEBUG_MODE
        if(!ret)
            printf("Error: Could not find free static gobj slot.\n");
    #endif

    return(ret);
}