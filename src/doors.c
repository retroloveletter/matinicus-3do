#include "matinicus.h"
#include "maths.h"

#define DOOR_SPEED_F16 8192 // units of movement per tick
#define DOOR_CLOSED_GAP 4096
#define DOOR_OPEN_GAP 253952
#define DOOR_PASS_OPEN_GAP 196608

static door_gib_check(sector_tp door)
{
	int32 block_index = world_to_blockmap(door->world_center[X_AXIS], door->world_center[Y_AXIS], CURRENT_MAP);

	if (block_index > -1)
	{
		block_tp block = &CURRENT_MAP->blockmap.blocks[block_index];
		gobj_tp thing = block->gobj_head;

		while (thing)
		{               
			if (IS_FLAG_SET(thing->flags, GO_ANIMATE_FLAG) && !IS_THING_ALIVE(thing))
			{
                if (thing->pov.last_known_sector == door->index)
                {
                    if (thing->go_info->destroy_state2)
                    {
                        if (thing->type == GO_PLAYER)
                        {
                            set_state(thing, thing->go_info->destroy_state2, SFX_CRUSH);
                        }
                        else 
                        {
                            if (thing->current_state != &states[SN_GIB5])
                            {
                                // crush!
                                set_state(thing, thing->go_info->destroy_state2, SFX_CRUSH);
                            }
                        }
                    }
                }
			}

			thing = thing->next_neighbor;
		}
	}
	else 
	{
		printf("Error. door_gib_check XZ out of blockmap bounds. %dx%d %d\n", door->world_center[X_AXIS], door->world_center[Y_AXIS], block_index);
	}
}

static void slide_door_up(sector_tp door)
{
    quad_tp quad;
    unsigned char i;

    if (door->linedef_count != 4)
    {
        printf("Error! slide_door_up() door sector does not have exactly 4 linedefs. Normals are not pointing inward.\n");
        return;
    }

    if (door->quad_count != 6)
    {
        printf("Error! slide_door_up() door sector does not have exactly 6 quads. Normals are not pointing inward.\n");
        return;
    }

    // the second quad will be the door-bottom (technically, the sector's ceiling)
    // all 4 vertices are unique, move the quad and it moves everything else with it
    // micro optimization below
    // unrolled loop
    // obtaining a pointer to the quad so we don't repeat quads[n] 4 times
    // could be further optimized by getting pointers directly to world_vertices and vertex_luts
    quad = &door->quads[1];
    door->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] += DOOR_SPEED_F16;  
    door->world_vertices[ quad->vertex_luts[1] ][Y_AXIS] += DOOR_SPEED_F16;  
    door->world_vertices[ quad->vertex_luts[2] ][Y_AXIS] += DOOR_SPEED_F16;  
    door->world_vertices[ quad->vertex_luts[3] ][Y_AXIS] += DOOR_SPEED_F16;  
    door->ceiling_height = door->world_vertices[ quad->vertex_luts[0] ][Y_AXIS];

    // flag vertical quads to be clipped from the top (simulate moving upwards)
    // we know the first two quads are ceiling and floor, so we start searching + 2
    for (i = 2; i < 6; i++)
        SET_FLAG(door->quads[i].flags, QUAD_FLAG_CLIP_TOP);

    // check if door is raised enough to pass or to shoot past
    if (door->ceiling_height - door->floor_height >= DOOR_PASS_OPEN_GAP)
    {
        for (i = 0; i < 4; i++)
        {
            if (IS_FLAG_SET(CURRENT_MAP->linedefs[door->linedef_links[i]].flags, LDEF_DOOR_MASK))
            {
                UNSET_FLAG(CURRENT_MAP->linedefs[door->linedef_links[i]].flags, LDEF_IMPASSABLE_MASK);
            }
        }
    }

    if (door->ceiling_height - door->floor_height >= DOOR_OPEN_GAP)
    {
        door->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] = door->floor_height + DOOR_OPEN_GAP;
        door->world_vertices[ quad->vertex_luts[1] ][Y_AXIS] = door->floor_height + DOOR_OPEN_GAP;
        door->world_vertices[ quad->vertex_luts[2] ][Y_AXIS] = door->floor_height + DOOR_OPEN_GAP;
        door->world_vertices[ quad->vertex_luts[3] ][Y_AXIS] = door->floor_height + DOOR_OPEN_GAP;
        door->ceiling_height = door->world_vertices[ quad->vertex_luts[0] ][Y_AXIS];        

        // mark open
        UNSET_FLAG(door->flags, SEC_FLAG_DR_OPENING);
        SET_FLAG(door->flags, SEC_FLAG_DR_OPEN);
        door->tick_delay = DOOR_TICK_DELAY;
    }
}

static void slide_door_down(sector_tp door)
{
    quad_tp quad;
    unsigned char i;
    
    if (door->linedef_count != 4)
    {
        printf("Error! slide_door_up() door sector does not have exactly 4 linedefs. Normals are not pointing inward.\n");
        return;
    }

    // the second quad will be the door-bottom (technically, the sector's ceiling)
    // all 4 vertices are unique, move the quad and it moves everything else with it
    // micro optimization below
    // unrolled loop
    // obtaining a pointer to the quad so we don't repeat quads[n] 4 times
    // could be further optimized by getting pointers directly to world_vertices and vertex_luts
    quad = &door->quads[1];
    door->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] -= DOOR_SPEED_F16;  
    door->world_vertices[ quad->vertex_luts[1] ][Y_AXIS] -= DOOR_SPEED_F16;  
    door->world_vertices[ quad->vertex_luts[2] ][Y_AXIS] -= DOOR_SPEED_F16;  
    door->world_vertices[ quad->vertex_luts[3] ][Y_AXIS] -= DOOR_SPEED_F16;  
    door->ceiling_height = door->world_vertices[ quad->vertex_luts[0] ][Y_AXIS]; // pick any vertex

    // check if door is low enough to restrict passing or shooting past
    if (door->ceiling_height - door->floor_height < DOOR_PASS_OPEN_GAP)
    {
        for (i = 0; i < 4; i++)
        {
            if (IS_FLAG_SET(CURRENT_MAP->linedefs[door->linedef_links[i]].flags, LDEF_DOOR_MASK))
            {
                SET_FLAG(CURRENT_MAP->linedefs[door->linedef_links[i]].flags, LDEF_IMPASSABLE_MASK);
            }
        }
    }

    if (door->ceiling_height - door->floor_height <= DOOR_CLOSED_GAP)
    {
        door->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] = door->floor_height + DOOR_CLOSED_GAP;
        door->world_vertices[ quad->vertex_luts[1] ][Y_AXIS] = door->floor_height + DOOR_CLOSED_GAP;
        door->world_vertices[ quad->vertex_luts[2] ][Y_AXIS] = door->floor_height + DOOR_CLOSED_GAP;
        door->world_vertices[ quad->vertex_luts[3] ][Y_AXIS] = door->floor_height + DOOR_CLOSED_GAP;
        door->ceiling_height = door->world_vertices[ quad->vertex_luts[0] ][Y_AXIS];
        
        // mark closed
        UNSET_FLAG(door->flags, SEC_FLAG_DR_CLOSING);

        // remove clip flag
        for (i = 2; i < 6; i++)
            UNSET_FLAG(door->quads[i].flags, QUAD_FLAG_CLIP_TOP);

        // check for gib
        door_gib_check(door);

        // ---------------------------------- clean up linked list ----------------------------------
                
        if (CURRENT_MAP->doors_head == door) // head case
        { 
            CURRENT_MAP->doors_head = CURRENT_MAP->doors_head->next_door; // may be NULL or valid

            if (CURRENT_MAP->doors_head)
                CURRENT_MAP->doors_head->prev_door = NULL;
            else 
                CURRENT_MAP->doors_tail = NULL; // now empty list
        }
        else if (CURRENT_MAP->doors_tail == door) // tail case
        { 
            CURRENT_MAP->doors_tail = CURRENT_MAP->doors_tail->prev_door;

            // should never be null because head case would have been caught
            // but just in case..
            if (CURRENT_MAP->doors_tail)
                CURRENT_MAP->doors_tail->next_door = NULL;
            else
                CURRENT_MAP->doors_head = NULL;
        }
        else // middle
        { 
            door->prev_door->next_door = door->next_door;
            door->next_door->prev_door = door->prev_door;
        }        

        door->next_door = NULL;
        door->prev_door = NULL;

        // was this door triggered via a special switch?
        if (door->tag >= 80)
        {
            linedef_tp ldef = (linedef_tp) door->vptr;

            #if DEBUG_MODE 
                if (!ldef)
                    printf("Error! slide_door_down() Invalid vptr pointer.\n");
            #endif

            if (ldef)
                dec_texture(ldef);            
        }
    }
}

void update_doors(void)
{
    sector_tp door = CURRENT_MAP->doors_head;

    while (door)
    {
        if (IS_FLAG_SET(door->flags, SEC_FLAG_DR_OPENING))
        {
            slide_door_up(door);
        }
        else if (IS_FLAG_SET(door->flags, SEC_FLAG_DR_OPEN))
        {            
            if (door->tick_delay-- <= 0)
            {
                // don't trigger close if there is at least 1 thing with health underneath
                if (is_sector_busy(door))
                {
                    door->tick_delay = DOOR_TICK_DELAY; // reset
                }
                else 
                {
                    // close door
                    UNSET_FLAG(door->flags, SEC_FLAG_DR_OPEN);
                    SET_FLAG(door->flags, SEC_FLAG_DR_CLOSING);
                    play_sfx_from_source(SFX_DOOR1, door->world_center[X_AXIS], door->world_center[Y_AXIS], THING_WX(player.thing), THING_WZ(player.thing));
                }
            }            
        }
        else if (IS_FLAG_SET(door->flags, SEC_FLAG_DR_CLOSING))
        {
            slide_door_down(door);
        }    

        door = door->next_door;
    }
}

void prep_doors(map_tp map, Item io)
{
    map->doors_head = NULL;
    map->doors_tail = NULL;
}

void open_door(sector_tp door_sector, bool bypass_lock, gobj_tp thing)
{
    if (!door_sector)
    {
        printf("Error. open_door(). NULL sector pointer.\n");
        return;
    }

    // check if door is locked
    if (!bypass_lock)
    {
        if (IS_DOOR_LOCKED(door_sector))
        {
            if (thing == NULL)
                return;

            if (thing->type != GO_PLAYER) // enemies don't carry keys
                return;

            // player at this point

            if (door_sector->tag >= 80) // ignore remote door
            {
                play_sfx(SFX_PLAYER_GRUNT, 100, 0);
                return;
            }
 
            // check if we have a key
            // the door tags represent keys, and coincide with inventory masks     
            if ( !(player.inventory_items & door_sector->tag) )
            {
                // locked
                play_sfx(SFX_PLAYER_GRUNT, 100, 0);
                return;
            }        
        }
    }

    // check if door is already busy    
    if (IS_FLAG_SET(door_sector->flags, (SEC_FLAG_DR_CLOSING|SEC_FLAG_DR_OPEN|SEC_FLAG_DR_OPENING)))
        return;

    SET_FLAG(door_sector->flags, SEC_FLAG_DR_OPENING);

    // add door to linked list
    if (CURRENT_MAP->doors_head == NULL)
    {
        // first
        door_sector->next_door = NULL; // should already be NULL, but just in case
        door_sector->prev_door = NULL;
        CURRENT_MAP->doors_head = door_sector;
        CURRENT_MAP->doors_tail = door_sector;
    }
    else
    {
        // append
        CURRENT_MAP->doors_tail->next_door = door_sector;
        door_sector->prev_door = CURRENT_MAP->doors_tail;
        door_sector->next_door = NULL;
        CURRENT_MAP->doors_tail = door_sector;
    }

    door_sector->tick_delay = DOOR_TICK_DELAY;

    play_sfx_from_source(SFX_DOOR1, door_sector->world_center[X_AXIS], door_sector->world_center[Y_AXIS], THING_WX(player.thing), THING_WZ(player.thing));
}
