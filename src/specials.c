#include "matinicus.h"
#include "maths.h"
#include "types.h"

// private --------------------------------------------------------------------------------------

#define ACTIVE_MASK 0x1
#define DROP_MASK 0x2
#define ELEVATOR_MOVE_DOWN 0
#define ELEVATOR_MOVE_UP 1
#define ELEVATOR_UP 2
#define ELEVATOR_DOWN 3

typedef struct 
{
	char direction;
	int32 max_height_f16;
	int32 min_height_f16;
	sector_tp sector;
	int32 tick;
} elevator_t;

static elevator_t elevator; // only 1 allowed per map

typedef struct 
{
	linedef_t special_seg;
	uint32 flags;
} fov_teleport_t;

static fov_teleport_t fov_teleport = {0};

typedef struct 
{
	uint32 tag;
	uint32 flags;
    int32 drop_height;
} sec_group_t, *sec_group_tp;

static sec_group_t sec_group = {0};

static void do_elevator(void *dptr)
{    
    #if 0
    uint32 i;
    linedef_tp ldef = (linedef_tp)dptr;

    if (CURRENT_MAP->active_elevator_ldef)
    {
        printf("ignore elevator request, one is active.\n");
        return;
    }

    CURRENT_MAP->active_elevator_ldef = ldef;
    elevator.direction = ELEVATOR_MOVE_DOWN;
    elevator.max_height_f16 = 258048;   // needs to be dynamic
    elevator.min_height_f16 = 32768;    // needs to be dynamic
    elevator.sector = NULL;

    for(i = 0; i < CURRENT_MAP->sector_count; i++)
    {
        if (CURRENT_MAP->sectors[i]->tag == LDEF_TAG(CURRENT_MAP->active_elevator_ldef))
        {
            elevator.sector = CURRENT_MAP->sectors[i];
            play_sfx_from_source(SFX_ELEVATOR, elevator.sector->world_center[0], elevator.sector->world_center[1], THING_WX(player.thing), THING_WZ(player.thing));
            break;
        }
    }
    #endif
}

static void activate_lift(linedef_tp ldef)
{
    if (CURRENT_MAP->active_lift_ldef) // currently have one active?
        return;

    CURRENT_MAP->active_lift_ldef = ldef; // set it

    play_sfx_from_source(SFX_POWER, (ldef->x1+ldef->x2)>>1, (ldef->y1+ldef->y2)>>1, THING_WX(player.thing), THING_WZ(player.thing));
}

static void do_journal(void *dptr)
{
    linedef_tp ldef = (linedef_tp)dptr;
    show_journal(LDEF_TAG(ldef));
}

static void do_raise_sectors(void *dptr)
{
    linedef_tp ldef = (linedef_tp)dptr;
    inc_texture(ldef);
    UNSET_FLAG(ldef->flags, LDEF_SPECIAL_MASK); // burn it by clearing bits 0 - 3 (special)
    activate_lift(ldef);
}

static void do_drop_sectors(void *dptr)
{
    linedef_tp ldef = (linedef_tp)dptr;

    if (!(sec_group.flags & ACTIVE_MASK))
    {
        sec_group.flags = (ACTIVE_MASK|DROP_MASK);
        sec_group.tag = LDEF_TAG(ldef);
        sec_group.drop_height = CURRENT_MAP->sectors[PLAYER_SECTOR_INDEX]->floor_height;        
        play_sfx_from_source(SFX_LIFT, (ldef->x1+ldef->x2)>>1, (ldef->y1+ldef->y2)>>1, THING_WX(player.thing), THING_WZ(player.thing));
        // check for other ldefs in this sector and disable those as well
        UNSET_FLAG(ldef->flags, LDEF_SPECIAL_MASK); // burn it by clearing bits 0 - 3 (special)        
    }
}

static void transpose_thing(gobj_tp thing, sector_tp source, sector_tp dest)
{
    if (thing && source && dest)
    {
        frac16 x = THING_WX(thing) - source->aabb.minx;
        frac16 y = source->aabb.maxy - THING_WZ(thing);   
        THING_WX(thing) = dest->aabb.minx + x;
        THING_WZ(thing) = dest->aabb.maxy - y;
        thing->pov.last_known_sector = dest->index;
        update_thing_block(thing);
    }
}

static bool is_trigger_in_view(linedef_tp trigger_line, vec2f16 view_vector)
{
    vec3f16 a, b;
    frac16 dp;
    frac16 mag;

    // get special line segment's normal

    a[0] = trigger_line->x2 - trigger_line->x1;
    a[1] = trigger_line->y2 - trigger_line->y1;
    a[2] = 0;

    b[0] = a[0];
    b[1] = a[1];
    b[2] = 65536;

    ml_normalize_vector(&a[0], &a[1], &mag);

    Cross3_F16(a, a, b);

    b[0] = view_vector[0];
    b[1] = view_vector[1];
    b[2] = 0; // not used

    dp = Dot3_F16(a, b);

    if (dp < 0)
        return(FALSE);

    return(TRUE);
}

static gobj_tp find_teleporter_by_sector(int32 sector_index)
{
    gobj_tp thing = CURRENT_MAP->gobj_head;

    while (thing)
    {
        if (thing->pov.last_known_sector == sector_index)
        {
            if (thing->type == GO_TELEPORT)
            {
                // found it
                return(thing);
            }
        }

        thing = thing->next;
    }

	return(NULL);
}

static gobj_tp find_teleporter_by_tag(uint32 tag)
{
	// first find the sector that matches the tag
    // this is how DOOM editors associate special linedefs with other things
    sector_tp dest_sector = find_sector_by_tag(tag);		

    if (dest_sector) // this should never fail, but just in case..
    {
        // now find the teleporter
        gobj_tp thing = CURRENT_MAP->gobj_head;

        // sectors do not hold a list of things, so we need to search
        while (thing)
        {
            if (thing->pov.last_known_sector == dest_sector->index) // we only care about this sector
            {
                if (thing->type == GO_TELEPORT) // we only care about this type
                {
                    // found it
                    return(thing);
                }
            }

            thing = thing->next;
        }
    }

	return(NULL);
}

static void do_custom_sp(void *dptr)
{
    play_sfx(SFX_POWER, 100, 0);    
    fade_to_black(120);
    stop_music_playback();
    SET_FLAG(eng_core.flags, ENG_QUIT);
    SET_FLAG(eng_core.flags, ENG_CUSTOM_FLAG);
}

static void do_activate_trap(void *dptr)
{
    gobj_tp thing = (gobj_tp)dptr;

    if (thing->special.cross_z >= 0)
    {
        sector_tp sp = CURRENT_MAP->sectors[LDEF_TAG(thing->special.seg)];
        open_door(sp, TRUE, NULL);
    }
}

static void do_skybox(void *dptr)
{   
    gobj_tp thing = (gobj_tp)dptr;

    // only the player can trigger this
    if (thing->type != GO_PLAYER)
        return;

    if (thing->special.cross_z >= 0)
    {
        if (!IS_FLAG_SET(eng_core.flags, ENG_VIS_SKYBOX_FLAG))
        {
            SET_FLAG(eng_core.flags, ENG_VIS_SKYBOX_FLAG);
            gamedb->eng_rflags = ENG_VIS_SKYBOX_FLAG;
        }
    }
    else 
    {
        if (IS_FLAG_SET(eng_core.flags, ENG_VIS_SKYBOX_FLAG))
        {
            UNSET_FLAG(eng_core.flags, ENG_VIS_SKYBOX_FLAG);
            gamedb->eng_rflags = 0;
        }
    }
}

static void do_linear_teleport(void *dptr)
{
    gobj_tp thing = (gobj_tp)dptr;

    if (thing->special.cross_z >= 0)
    {                
        sector_tp dest = find_sector_by_tag( LDEF_TAG(thing->special.seg) );
        sector_tp source = CURRENT_MAP->sectors[thing->special.seg->back_sector_index];

        // wait for thing to finish crossing the line
        if (thing->pov.last_known_sector == source->index)
            transpose_thing(thing, source, dest);            
    }
}

static void do_endless(void *dptr)
{
    // is trigger line out of view?
    vec2f16 view_vector;
    gobj_tp thing = (gobj_tp)dptr;

    if (thing->special.cross_z >= 0)
    {
        ml_angle_to_vector(view_vector, thing->pov.angles[Y_AXIS]);

        if (!is_trigger_in_view(thing->special.seg, view_vector))
        {
            do_linear_teleport(thing);
        }
    }
}

static void do_strobe(void *dptr)
{
    gobj_tp thing = (gobj_tp)dptr;
    sector_tp sector = find_sector_by_tag( LDEF_TAG(thing->special.seg) );

    if (sector)
    {
        if (thing->special.cross_z >= 0)
        {
            if (!(sector->flags & SEC_FLAG_STROBE))
                sector->flags |= SEC_FLAG_STROBE;
        }
        else 
        {
            if (sector->flags & SEC_FLAG_STROBE)
                sector->flags &= ~SEC_FLAG_STROBE;
        }
    }
}

static void do_trans_teleport(void *dptr)
{
    gobj_tp thing = (gobj_tp)dptr;

    if (thing->special.cross_z >= 0)
    {
        if (!(fov_teleport.flags & ACTIVE_MASK))
        {
            // save for later
            fov_teleport.flags |= ACTIVE_MASK;
            memcpy((void*)&fov_teleport.special_seg, (void*)thing->special.seg, sizeof(linedef_t));
        }       
    }
    else 
    {
        // clear
        if (fov_teleport.flags & ACTIVE_MASK)
            fov_teleport.flags &= ~ACTIVE_MASK;
    }
}

static void do_map_switch(void *dptr)
{
    gobj_tp thing = (gobj_tp)dptr;

    if (thing->special.cross_z >= 0) // triggering direction
    {
        // remove potentially set skip flag 
        UNSET_FLAG(eng_core.map_state.flags, CANCEL_MAP_SWITCH_FLAG);

        if (IS_FLAG_SET(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG))
        {          
            return; // already buffering next map
        }

        SET_FLAG(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG); // lock this down

        m_buffer((unsigned char)LDEF_TAG(thing->special.seg)); // begin buffering next map
    }
    else 
    {     
        // crossed the other way, set skip flag 
        // if (IS_FLAG_SET(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG))
        SET_FLAG(eng_core.map_state.flags, CANCEL_MAP_SWITCH_FLAG);
    }
}

static void do_teleport(void *dptr)
{
    gobj_tp dest_teleporter;
    gobj_tp source_teleporter;
    gobj_tp thing = (gobj_tp)dptr;
    frac16 previous_x;
    frac16 previous_z;

    if (thing->special.cross_z >= 0)
    {
        // check for special teleports that only players can cross
        // this is currently only used for maze-like rooms
        // you don't want an infinite loop of plasma rounds!
        if (thing->type != GO_PLAYER)
        {
            if (LDEF_TAG(thing->special.seg) == PLAYER_ONLY_TELEPORT_TAG)
                return;
        }

        #if DEBUG_MODE
            printf("do_teleport() thing %d\n", thing->type);
        #endif

        previous_x = THING_WX(thing);
        previous_z = THING_WZ(thing);

        dest_teleporter = find_teleporter_by_tag( LDEF_TAG(thing->special.seg) );        

        if (dest_teleporter)
        {  
            frac16 angle = dest_teleporter->pov.angles[Y_AXIS] - ML_ANG_128_F16;

            ml_clamp_angle(&angle);

            // want to see a magic trick?
            THING_WX(thing) = dest_teleporter->pov.pos[X_AXIS];// + MulSF16(CosF16(angle), 75366); // push back a bit to see special effects
            THING_WZ(thing) = dest_teleporter->pov.pos[Z_AXIS];// + MulSF16(SinF16(angle), 75366);            
            thing->pov.angles[Y_AXIS] = dest_teleporter->pov.angles[Y_AXIS];
            thing->pov.last_known_sector = dest_teleporter->pov.last_known_sector;            
            thing->last_floor_height = CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height;
			THING_WY(thing) = thing->last_floor_height;
            
            if (thing->type == GO_PLAYER)
            {
                stop_thing(thing);                  // stop player from any possible movement
                // set_vdl_clut_gradient(255, 0, 1, 0);// turn screen red
                // tel_color_time = 12;                // in ticks
            }

            update_thing_block(thing);

            #if 0
            player.flags &= ~SWIM_FLAG; // if player was swimming before, now he isn't (don't teleport into water..)
            
            if (IS_FLAG_SET(eng_core.flags, ENG_CUSTOM_CLUT_FLAG))
            {
                restore_vdl_cluts();
                UNSET_FLAG(eng_core.flags, ENG_CUSTOM_CLUT_FLAG);
            }
            #endif

            // play sound at destination or at entrance depending on if the player is teleporting or other object
            if (thing->type == GO_PLAYER)      
                play_sfx(dest_teleporter->go_info->alert_sound, 100, 0);                
            else
                play_sfx_from_source(dest_teleporter->go_info->alert_sound, previous_x, previous_z, THING_WX(player.thing), THING_WZ(player.thing));

            // activate special effects
            dest_teleporter->current_state = dest_teleporter->go_info->spawn_state;
            UNSET_FLAG(dest_teleporter->flags, GO_SKIP_FLAG);
            dest_teleporter->tick = 0;

            // try to find the source teleporter
            source_teleporter = find_teleporter_by_sector(thing->special.seg->back_sector_index);
            if (source_teleporter)
            {          
                // only trigger animation if thing teleporting isn't the player
                if (thing->type != GO_PLAYER)
                {
                    source_teleporter->current_state = source_teleporter->go_info->spawn_state;
                    UNSET_FLAG(source_teleporter->flags, GO_SKIP_FLAG);
                    source_teleporter->tick = 0;
                }
                #if DEBUG_MODE
                else 
                {
                    printf("Skip source teleport animation for player.\n");
                }
                #endif
            }
            #if DEBUG_MODE
            else 
            {
                printf("Warning: Missing source teleport object.\n");
            }
            #endif
               
            // if this was a projectile, update its heading
            if (thing->type == GO_PLASMA_ORB)
            {
                thing->heading_vector[X_AXIS] = CosF16(thing->pov.angles[Y_AXIS]);
                thing->heading_vector[Y_AXIS] = 0;
                thing->heading_vector[Z_AXIS] = SinF16(thing->pov.angles[Y_AXIS]);

                thing->velocity[X_AXIS] = MulSF16(thing->heading_vector[X_AXIS], thing->go_info->accel);
                thing->velocity[Y_AXIS] = MulSF16(thing->heading_vector[Y_AXIS], thing->go_info->accel);
                thing->velocity[Z_AXIS] = MulSF16(thing->heading_vector[Z_AXIS], thing->go_info->accel);

                THING_WY(thing) = CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height + 114000;
            }
        }
        else 
        {
            printf("Error: Destination teleporter is missing.\n");
        }
    }
}

static void do_remote_unlock(void *dptr)
{
    sector_tp s;
    linedef_tp ldef = (linedef_tp)dptr;

    if (!LDEF_TAG(ldef))
    {
        #if DEBUG_MODE
            printf("Door is already burned, there is nothing to do.\n");
            return;
        #endif
    }

    // check door state 
    s = find_sector_by_tag(LDEF_TAG(ldef));

    if (s)
    {
        if (IS_SECTOR_DOOR(s))
        {                
            s->tag = 0; // unlock door for good            
            UNSET_FLAG(ldef->flags, LDEF_SPECIAL_MASK); // clear special to burn this linedef from triggering again
            play_sfx_from_source(SFX_POWER, ldef->x1, ldef->y1, THING_WX(player.thing), THING_WZ(player.thing));
            inc_texture(ldef);        
        }
    }
}

static void do_remote_open(void *dptr)
{
    // check door state 
    linedef_tp ldef = (linedef_tp)dptr;
    sector_tp s = find_sector_by_tag(LDEF_TAG(ldef));

    if (s)
    {
        if (IS_SECTOR_DOOR(s))
        {
            if (IS_FLAG_SET(s->flags, (SEC_FLAG_DR_CLOSING|SEC_FLAG_DR_OPEN|SEC_FLAG_DR_OPENING)))
                return; // busy
            
            // open it
            play_sfx_from_source(SFX_POWER, ldef->x1, ldef->y1, THING_WX(player.thing), THING_WZ(player.thing));
            inc_texture(ldef);
            open_door(s, TRUE, NULL);
            s->vptr = (void*) ldef; // store pointer to triggering linedef      
        }
    }       
}

static void (*special_callbacks[MAX_LDEF_SPECIALS])(void*) = 
{
    NULL,
    do_teleport, 
    do_skybox, 
    do_linear_teleport, 
    do_strobe,
    do_drop_sectors,
    do_trans_teleport,
    do_map_switch,
    do_raise_sectors,
    do_remote_unlock,
    do_journal,
    do_remote_open,
    do_activate_trap,
    do_custom_sp,
    do_elevator,
    do_endless
};

// public ---------------------------------------------------------------------------------------
	
ldef_special_info_t ldef_special_info[MAX_LDEF_SPECIALS] = 
{
    // shootable flag
    // auto trigger flag

    {FALSE, FALSE}, // LDEF_NO_SPECIAL
    {FALSE, TRUE},  // LDEF_TELEPORT_SPECIAL        (doom-like teleport)
    {FALSE, TRUE},  // LDEF_SKYBOX_SPECIAL          (enable / disable skybox)
    {FALSE, TRUE},  // LDEF_LINEAR_TELEPORT_SPECIAL (seamless transpose for room over room and other effects)
    {FALSE, TRUE},  // LDEF_STROBE_SPECIAL          (currently unused)
    {FALSE, FALSE}, // LDEF_DROP_SECTORS_SPECIAL    (drop sectors down)
    {FALSE, TRUE},  // LDEF_TRANS_TELEPORT_SPECIAL  (transpose player as they turn around)
    {FALSE, TRUE},  // LDEF_MAP_SWITCH_SPECIAL      (load next map)
    {TRUE, FALSE},  // LDEF_RAISE_SECTORS_SPECIAL   (raise sectors up)
    {TRUE, FALSE},  // LDEF_REMOTE_UNLOCK_SPECIAL   (unlocks keyless remote door, does not open it)
    {FALSE, FALSE}, // LDEF_JOURNAL_SPECIAL         (read journal)
    {TRUE, FALSE},  // LDEF_REMOTE_OPEN_SPECIAL     (opens locked keyless door for a short time)
    {FALSE, TRUE},  // LDEF_TRAP_SPECIAL            (hidden trap doors open up)
    {FALSE, FALSE}, // CUSTOM LDEF_CUSTOM_SPECIAL   (end-game trigger)
    {TRUE, FALSE},  // LDEF_ELEVATOR_SPECIAL        (doom-like elevators)
    {FALSE, TRUE}   // LDEF_ENDLESS_SPECIAL         (infinite hallway effect)
};

void update_lifts(void)
{    
    #if 0
    if (CURRENT_MAP->active_elevator_ldef && elevator.sector)
    {
        unsigned char j;
        quad_tp quad;

        if (elevator.direction == ELEVATOR_DOWN)
        {
            // stationary

            if (elevator.tick++ >= 86)
            {
                elevator.direction = ELEVATOR_MOVE_UP;
                play_sfx_from_source(SFX_ELEVATOR, elevator.sector->world_center[0], elevator.sector->world_center[1], THING_WX(player.thing), THING_WZ(player.thing));
            }
        }
        else
        {
            // heading up or down 

            if (elevator.direction == ELEVATOR_MOVE_DOWN)
            {
                // down
                elevator.sector->floor_height -= 5000;

                if (elevator.sector->floor_height < elevator.min_height_f16)
                    elevator.sector->floor_height = elevator.min_height_f16;
            }
            else if (elevator.direction == ELEVATOR_MOVE_UP)
            {
                // up
                elevator.sector->floor_height += 5000;

                if (elevator.sector->floor_height > elevator.max_height_f16)
                    elevator.sector->floor_height = elevator.max_height_f16;
            }

            // raise or lower floor quads
            for (j = 0; j < elevator.sector->quad_count; j++)
            {
                quad = &elevator.sector->quads[j];

                if (quad->type == QT_VERT) // first wall hit, stop
                    break;

                // check for floor 
                if (elevator.sector->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] < elevator.sector->ceiling_height)
                {            
                    // found one 
                    elevator.sector->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] = elevator.sector->floor_height;
                    elevator.sector->world_vertices[ quad->vertex_luts[1] ][Y_AXIS] = elevator.sector->floor_height;
                    elevator.sector->world_vertices[ quad->vertex_luts[2] ][Y_AXIS] = elevator.sector->floor_height;
                    elevator.sector->world_vertices[ quad->vertex_luts[3] ][Y_AXIS] = elevator.sector->floor_height;

                    // check if we reached the bottom
                    if (elevator.direction == ELEVATOR_MOVE_DOWN)
                    {
                        if (elevator.sector->floor_height <= elevator.min_height_f16)
                        {
                            elevator.tick = 0;
                            elevator.direction = ELEVATOR_DOWN;
                        }
                    }
                    else if (elevator.direction == ELEVATOR_MOVE_UP)
                    {
                        if (elevator.sector->floor_height >= elevator.max_height_f16)
                        {
                            // done                           
                            CURRENT_MAP->active_elevator_ldef = NULL;                            
                        }
                    }
                }
        
            }    
        }       
    }
    #endif 
    
    if (CURRENT_MAP->active_lift_ldef)
    {
        uint32 i, j;
        uint32 lift_count = 0;

        // shake_cam_x(ML_ONE_F16);
        // shake_cam_z(ML_ONE_F16);

        // find linedefs that share the lift tag
        for (i = 0; i < CURRENT_MAP->linedef_count; i++)
        {
            if (&CURRENT_MAP->linedefs[i] == CURRENT_MAP->active_lift_ldef) // skip itself
                continue; 

            if ( LDEF_TAG(&CURRENT_MAP->linedefs[i]) == LDEF_TAG(CURRENT_MAP->active_lift_ldef) )
            {                               
                linedef_tp ldef = &CURRENT_MAP->linedefs[i];
                sector_tp back_sector = CURRENT_MAP->sectors[ldef->back_sector_index];
                sector_tp front_sector = CURRENT_MAP->sectors[ldef->front_sector_index];
                quad_tp quad;

                quad = &back_sector->quads[0]; // floor

                if (back_sector->floor_height >= back_sector->floor_height_bak)
                {
                    back_sector->floor_height = back_sector->floor_height_bak;

                    // snap floor
                    for (j = 0; j < QUAD_VERT_COUNT; j++)
                        back_sector->world_vertices[ quad->vertex_luts[j] ][Y_AXIS] = back_sector->floor_height;

                    // snap front wall
                    for (j = 0; j < front_sector->quad_count; j++)
                    {
                        quad = &front_sector->quads[j];

                        if (quad->type == QT_VERT)
                        {
                            // check wall
                            if (quad->ldef_index > -1)
                            {
                                if (quad->ldef_index == ldef->index)
                                {
                                    front_sector->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] = back_sector->floor_height;
                                    front_sector->world_vertices[ quad->vertex_luts[1] ][Y_AXIS] = back_sector->floor_height;
                                }
                            }
                        }
                    }

                    play_sfx_from_source(SFX_LIFT, quad->world_center[X_AXIS], quad->world_center[Z_AXIS], THING_WX(player.thing), THING_WZ(player.thing));

                    // clear tag
                    SET_LDEF_TAG(ldef, 0);
                }
                else 
                {              
                    // raise floor
                    for (j = 0; j < QUAD_VERT_COUNT; j++)
                    {
                        back_sector->world_vertices[ quad->vertex_luts[j] ][Y_AXIS] += SECTOR_RAISE_SPEED_F16;
                    }

                    // raise front wall
                    for (j = 0; j < front_sector->quad_count; j++)
                    {
                        quad = &front_sector->quads[j];

                        if (quad->type == QT_VERT)
                        {
                            // check wall
                            if (quad->ldef_index > -1)
                            {
                                if (quad->ldef_index == ldef->index)
                                {
                                    front_sector->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] += SECTOR_RAISE_SPEED_F16;
                                    front_sector->world_vertices[ quad->vertex_luts[1] ][Y_AXIS] += SECTOR_RAISE_SPEED_F16;
                                }
                            }
                        }
                    }

                    back_sector->floor_height += SECTOR_RAISE_SPEED_F16;

                    ++lift_count;
                }
            }
        }   

        // we are done
        if (!lift_count)
            CURRENT_MAP->active_lift_ldef = NULL;
    }
}

void do_manual_ldef_special(linedef_tp ldef)
{
    unsigned char special = (unsigned char) LDEF_SPECIAL(ldef);

    if (!IS_LDEF_SPECIAL_VALID(special))
    {
        printf("Warning. Invalid linedef special %d. Ignoring.\n", special);
        return;
    }

    if (!IS_LDEF_SPECIAL_MANUAL(special))
    {  
        #if DEBUG_MODE
            printf("Ignore auto ldef trigger in manual check.\n");
        #endif
        return;
    }   

    if (special_callbacks[special])
        special_callbacks[special]((void*)ldef);
    else 
        printf("Error. Manual triggered linedef special missing callback. %d\n", special);
}

void do_auto_ldef_special(gobj_tp thing)
{
    if (thing->special.seg)
    {
        unsigned char special = (unsigned char) LDEF_SPECIAL(thing->special.seg);

        if (!IS_LDEF_SPECIAL_VALID(special))
        {
            printf("Warning. Invalid linedef special %d. Ignoring.\n", special);
            return;
        }

        if (IS_LDEF_SPECIAL_MANUAL(special))
        {
            #if DEBUG_MODE
                printf("Ignore manual ldef trigger in auto check.\n");
            #endif
            return;
        }

        // all things can teleport
        if (thing->type == GO_PLAYER || special == LDEF_TELEPORT_SPECIAL)
        {
            if (special_callbacks[special])
                special_callbacks[special]((void*)thing);
            else 
                printf("Error. Auto-triggered linedef special missing callback. %d\n", special);
        }
        #if DEBUG_MODE 
            else 
            {
                printf("Thing %d cannot do special %d\n", thing->type, special);            
            }
        #endif        
    }

    thing->special.seg = NULL; // disable
}

void update_post_specials(void)
{
    // check for special teleports that work based on player's location and fov
    if (fov_teleport.flags & ACTIVE_MASK)
    {
        // is player in source sector?
        if (PLAYER_SECTOR_INDEX == fov_teleport.special_seg.back_sector_index)
        {
            // is trigger line out of view?
            vec2f16 view_vector;

            ml_angle_to_vector(view_vector, player.thing->pov.angles[Y_AXIS]);

            if (!is_trigger_in_view(&fov_teleport.special_seg, view_vector))
            {
                sector_tp source = CURRENT_MAP->sectors[fov_teleport.special_seg.back_sector_index];
                sector_tp dest = find_sector_by_tag(LDEF_TAG(&fov_teleport.special_seg));   
                transpose_thing(player.thing, source, dest);
                fov_teleport.flags &= ~ACTIVE_MASK; // done
            }
        }       
    }
}

void update_specials(void)
{
    // check for sector drops
    if (sec_group.flags & ACTIVE_MASK)
    {
        if (sec_group.flags & DROP_MASK)
        {
            uint32 i;

            for (i = 0; i < CURRENT_MAP->sector_count; i++)
            {
                if (CURRENT_MAP->sectors[i]->tag == sec_group.tag)
                {
                    uint32 j;
                    uint32 n = 0;
                    quad_tp quad;

                    // by moving this top, we move the walls, because they share the vertices.
                    quad = &CURRENT_MAP->sectors[i]->quads[0]; // top                  

                    // drop floor
                    for (j = 0; j < 4; j++)
                    {
                        CURRENT_MAP->sectors[i]->world_vertices[ quad->vertex_luts[j] ][Y_AXIS] -= SECTOR_RAISE_VEL_F16;

                        if (CURRENT_MAP->sectors[i]->world_vertices[ quad->vertex_luts[j] ][Y_AXIS] <= sec_group.drop_height)
                        {
                            ++n;
                            CURRENT_MAP->sectors[i]->world_vertices[ quad->vertex_luts[j] ][Y_AXIS] = sec_group.drop_height;    
                            CURRENT_MAP->sectors[i]->floor_height = sec_group.drop_height;                       
                        }
                    }

                    // update sector floor height
                    CURRENT_MAP->sectors[i]->floor_height -= SECTOR_RAISE_VEL_F16;

                    // set clamp flags
                    // j is set to 1 to skip ceiling
                    for (j = 1; j < CURRENT_MAP->sectors[i]->quad_count; j++)
                    {
                        quad = &CURRENT_MAP->sectors[i]->quads[j];

                        if (!(quad->flags & QUAD_FLAG_CLIP_BOT))
                            quad->flags |= QUAD_FLAG_CLIP_BOT;

                        if (n == 4)
                            quad->flags &= ~QUAD_FLAG_ACTIVE;
                    }

                    if (n == 4)
                    {
                        play_sfx_from_source(SFX_LIFT, quad->world_center[X_AXIS], quad->world_center[Z_AXIS], THING_WX(player.thing), THING_WZ(player.thing));
                        sec_group.flags &= ~ACTIVE_MASK;
                    }
                }
            }
        }
    }
}
