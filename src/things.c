#include "matinicus.h"
#include "maths.h"

gobj_tp killshot_thing = NULL;

static void closest_point_on_seg(vec2f16 P, linedef_tp seg, vec2f16 result)
{
	vec3f16 ab;
	vec3f16 ap;
	frac16 proj;
	frac16 ab_len_sq;
	frac16 d;

	ab[X_AXIS] = seg->x2 - seg->x1;
	ab[Y_AXIS] = seg->y2 - seg->y1;
	ab[Z_AXIS] = 0; // not used

	ap[X_AXIS] = P[X_AXIS] - seg->x1;
	ap[Y_AXIS] = P[Y_AXIS] - seg->y1;
	ap[Z_AXIS] = 0; // not used

	proj = Dot3_F16(ap, ab);
	ab_len_sq = SquareSF16(ab[X_AXIS]) + SquareSF16(ab[Y_AXIS]);

	#if DEBUG_MODE
		if (ab_len_sq == 0) 
			printf("closest_point_on_seg() DIV BY ZERO!\n");
	#endif 

	if (ab_len_sq == 0)
        ab_len_sq = 655; // very small number

	d = DivSF16(proj, ab_len_sq);

	if (d <= 0)
	{
		// point a
		result[X_AXIS] = seg->x1;
		result[Y_AXIS] = seg->y1;
	}
	else if (d >= ML_ONE_F16)
	{
		// point b
		result[X_AXIS] = seg->x2;
		result[Y_AXIS] = seg->y2;
	}
	else 
	{
		// somewhere between points A and B
		result[X_AXIS] = seg->x1 + MulSF16(ab[X_AXIS], d);
		result[Y_AXIS] = seg->y1 + MulSF16(ab[Y_AXIS], d);
	}	
}

// return false to skip this check
// return true to further test it
static bool seg_bb(linedef_tp test_seg, vec2f16 pos, frac16 r)
{
    linedef_t bb_segs[4];

    // upper seg
    bb_segs[0].x1 = pos[X_AXIS] - r; 
    bb_segs[0].y1 = pos[Y_AXIS] + r;
    bb_segs[0].x2 = pos[X_AXIS] + r;
    bb_segs[0].y2 = bb_segs[0].y1;    

    // lower seg
    bb_segs[1].x1 = bb_segs[0].x1;
    bb_segs[1].y1 = pos[Y_AXIS] - r;
    bb_segs[1].x2 = bb_segs[0].x2;
    bb_segs[1].y2 = bb_segs[1].y1;

    // left seg
    bb_segs[2].x1 = bb_segs[0].x1;
    bb_segs[2].y1 = bb_segs[0].y1;
    bb_segs[2].x2 = bb_segs[0].x1;
    bb_segs[2].y2 = bb_segs[1].y1;

    // right seg
    bb_segs[3].x1 = bb_segs[0].x2;
    bb_segs[3].y1 = bb_segs[0].y1;
    bb_segs[3].x2 = bb_segs[0].x2;
    bb_segs[3].y2 = bb_segs[1].y1;

    if (test_seg->y1 == test_seg->y2)
    {
        // horizontal test segment
        // if upper and lower box segments are above or below test segment, can't collide
        if ( (bb_segs[0].y1 < test_seg->y1 && bb_segs[1].y1 < test_seg->y1) ||
             (bb_segs[0].y1 > test_seg->y1 && bb_segs[1].y1 > test_seg->y1) )
        {
            return(FALSE);
        }
    }
    else if (test_seg->x1 == test_seg->x2)
    {
        // vertical segment
        // check left and right segments
        if ( (bb_segs[2].x1 < test_seg->x1 && bb_segs[3].x1 < test_seg->x1) ||
             (bb_segs[2].x1 > test_seg->x1 && bb_segs[3].x1 > test_seg->x1) )
        {
            return(FALSE);
        }
    }
    else 
    {
        // diagonal segment
        return(TRUE); // must test this case
    }   

    return(TRUE);
}

/**
 * @brief Open unlocked doors around thing. This should only be used while things are active.
 * 
 * @param thing 
 */
static void open_nearby_doors(gobj_tp thing)
{
    uint32 i;
    sector_tp thing_sector;
    sector_tp door_sector;
    linedef_tp ldef;

    // dead things don't open doors
    if (!IS_THING_ALIVE(thing))
        return;

    // things caught within an alternate dimension cannot open other-worldly doors
    if (thing->pov.last_known_sector < 0)
        return;

    // analyze sector linedefs
    
    thing_sector = CURRENT_MAP->sectors[thing->pov.last_known_sector];
    
    for (i = 0; i < thing_sector->linedef_count; i++)
    {
        ldef = &CURRENT_MAP->linedefs[thing_sector->linedef_links[i]];

        // must be two-sided
        if (IS_FLAG_SET(ldef->flags, LDEF_DOOR_MASK))
        {
            if (ldef->front_sector_index > -1) // just in case
            {
                door_sector = CURRENT_MAP->sectors[ldef->front_sector_index];

                if (!IS_FLAG_SET(door_sector->flags, (SEC_FLAG_DR_CLOSING|SEC_FLAG_DR_OPENING|SEC_FLAG_DR_OPEN)))
                {
                    open_door(door_sector, FALSE, thing);
                    break;
                }
            }          
        }
    }
}

void push_thing(gobj_tp thing, frac16 angle, frac16 force, frac16 max_vel)
{
    vec2f16 thrust;

    if (thing->type == GO_QUEEN)
        return;

    ml_angle_to_vector(thrust, angle); // this is a unit vector
    thrust[X_AXIS] = MulSF16(thrust[X_AXIS], force);
    thrust[Y_AXIS] = MulSF16(thrust[Y_AXIS], force);
    update_velocity(thing, thrust, max_vel);
}

void stop_thing(gobj_tp thing)
{
	thing->turn_velocity = 0;
	thing->velocity[X_AXIS] = 0;
	thing->velocity[Y_AXIS] = 0;
	thing->velocity[Z_AXIS] = 0;
    thing->flags &= ~GO_HEADING_SET_FLAG;
}

void update_velocity(gobj_tp thing, vec2f16 thrust, frac16 max_speed)
{
	thing->velocity[X_AXIS] += thrust[X_AXIS];
	thing->velocity[Z_AXIS] += thrust[Y_AXIS];

	if (thing->velocity[X_AXIS] > max_speed)
		thing->velocity[X_AXIS] = max_speed;    

	if (thing->velocity[Z_AXIS] > max_speed)
		thing->velocity[Z_AXIS] = max_speed;

	if (thing->velocity[X_AXIS] < -max_speed)
		thing->velocity[X_AXIS] = -max_speed;

	if (thing->velocity[Z_AXIS] < -max_speed)
		thing->velocity[Z_AXIS] = -max_speed;
}

void give_up(gobj_tp thing)
{
    #if DEBUG_MODE 
        printf("Thing %d giving up chase\n", thing->type);
    #endif 

    clear_target(thing);
    thing->flags &= ~GO_GLOBAL_UP_FLAG;
    thing->flags &= ~GO_HEADING_SET_FLAG;
    stop_thing(thing);
    set_state(thing, thing->go_info->spawn_state, -1);
}

void chase_target(gobj_tp thing, gobj_tp target)
{
    if (thing->current_state == thing->go_info->spawn_state)
    {    
        set_state(thing, thing->go_info->chase_state, thing->go_info->alert_sound);

        thing->flags |= GO_GLOBAL_UP_FLAG;
        thing->flags &= ~GO_HEADING_SET_FLAG;

        if (target) // some things don't need a target, e.g., an alert only type of enemy
            thing->target = target;
    }
}

void clear_target(gobj_tp thing)
{
    thing->target = NULL;
}

void add_health(gobj_tp thing, int32 health)
{
    thing->health += health;

    if (thing->health > MAX_HEALTH)
        thing->health = MAX_HEALTH;
        
    if (thing->type == GO_PLAYER)
        hud_items[HUD_ITEM_HEALTH].redraw = TRUE;
}

int32 quantize_sprite_dir(pov_tp pov)
{
    point2_t p;
    frac16 angle;

    p.x = PLAYER_WX;
    p.y = PLAYER_WZ;

    angle = point_pov_angle(&p, pov);

    angle += 16 << ML_FRACBITS_16; // have -16 and +16 per quantized chunk
    ml_clamp_angle(&angle);

    // angle >>= 5; // divide by 32, the size of each quantized chunk
    angle >>= 21; // I need to shift from fixed anyway, just add the shifts together

    if (angle < 0) angle = 0;
    else if (angle > 7) angle = 7;

    return((int32)angle);
}

gobj_tp spawn_thing(frac16 x, frac16 z, int32 type, frac16 angle, uint32 map_index, unsigned char guid)
{
    gobj_tp thing = (gobj_tp) grab_mem(eng_core.map_state.mem_regions[map_index], sizeof(gobj_t));

    THING_WX(thing) = x;
	// Y is set after spawn as it relies on sector data
	THING_WZ(thing) = z;
	thing->type = (gobj_type_t) type;
	thing->pov.angles[Y_AXIS] = angle;
	thing->pov.last_known_sector = -1;
	thing->quad.type = QT_VERT;    
    thing->quad.frame_num = 0;
    thing->quad.bs_radius_a = ML_ONE_F16;
    thing->quad.bs_radius_b = ML_ONE_F16;
    thing->go_info = &go_info[type];
    thing->flags = thing->go_info->flags;
    thing->health = thing->go_info->spawn_health;
    thing->current_state = thing->go_info->spawn_state;
    thing->tick = 0;
    thing->next = NULL;
    thing->prev = NULL;
    thing->special.seg = NULL;    
    thing->target = NULL;
    thing->next_neighbor = NULL;
    thing->prev_neighbor = NULL;
    thing->parent = NULL;
    thing->step_counter = 0;
    thing->attack_counter = 0;
	thing->fall_velocity = 0;
	thing->last_floor_height = 0;
    thing->guid = guid;
    thing->armor = 0;
    thing->block = NULL;
    thing->rend_scale_x = thing->go_info->rend_scale_x;
    thing->rend_scale_y = thing->go_info->rend_scale_y;
    thing->collidable = NULL;

    if (IS_FLAG_SET(thing->go_info->flags, GO_ANIMATE_FLAG) && 
        IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_EASY))
    {
        thing->health >>= 1;
    }

    return(thing);
}

void despawn_global_thing(gobj_tp thing)
{
    FreeMem(thing, sizeof(gobj_t));
}

gobj_tp spawn_global_thing(frac16 x, frac16 z, int32 type, frac16 angle)
{
    gobj_tp thing = (gobj_tp) AllocMem(sizeof(gobj_t), MEMTYPE_ANY);

    THING_WX(thing) = x;
	// Y is set after spawn as it relies on sector data
	THING_WZ(thing) = z;
	thing->type = (gobj_type_t) type;
	thing->pov.angles[Y_AXIS] = angle;
	thing->pov.last_known_sector = -1;
	thing->quad.type = QT_VERT;    
    thing->quad.frame_num = 0;
    thing->quad.bs_radius_a = ML_ONE_F16;
    thing->quad.bs_radius_b = ML_ONE_F16;
    thing->go_info = &go_info[type];
    thing->flags = (thing->go_info->flags | GO_IS_STATIC_FLAG);
    thing->health = thing->go_info->spawn_health;
    thing->current_state = thing->go_info->spawn_state;
    thing->tick = 0;
    thing->next = NULL;
    thing->prev = NULL;
    thing->special.seg = NULL;    
    thing->target = NULL;
    thing->next_neighbor = NULL;
    thing->prev_neighbor = NULL;
    thing->parent = NULL;
    thing->step_counter = 0;
    thing->attack_counter = 0;
	thing->fall_velocity = 0;
	thing->last_floor_height = 0;
    thing->guid = GAMEDB_MAP_DATA_SIZE - 1; // reserved and not used
    thing->armor = 0;
    thing->block = NULL;
    thing->rend_scale_x = thing->go_info->rend_scale_x;
    thing->rend_scale_y = thing->go_info->rend_scale_y;
    thing->collidable = NULL;
    return(thing);
}

// stops when first of thing type is found
// do I need this? Am I only using it to find the player?
// should it be find_player()?
gobj_tp find_a_thing(map_tp map, gobj_type_t type)
{
    gobj_tp thing = map->gobj_head;

    while (thing)
	{        
        if (thing->type == type)
        {
            return(thing);
        }

        thing = thing->next;
	}

	return(NULL);
}

// player does not run through this, he is special..
void update_thing(gobj_tp thing)
{    
    if (thing->type == GO_PLAYER)    
        return;

    if (IS_FLAG_SET(thing->flags, GO_SKIP_FLAG))
        return;

    if (IS_FLAG_SET(thing->flags, GO_RIGIDBODY_FLAG))
        apply_gravity(thing);

    if (thing->current_state->frame_num > -1) // just in case
        thing->quad.frame_num = thing->current_state->frame_num;

    /*
    if ((eng_core.flags & ENG_KOS_FLAG) && (thing->flags & GO_ANIMATE_FLAG) && thing->health > 0)
        ded_ded(thing);
    */
    
    if (thing->current_state->action)
    {
        #if DUMB_ENEMIES
            if ((thing->flags & GO_ANIMATE_FLAG) && (thing->current_state == go_info[thing->type].spawn_state))
            {
                goto skip_dummy;
            }
        #endif 

        thing->current_state->action(thing);
    }

#if DUMB_ENEMIES
skip_dummy:
#endif

    ++thing->tick;
    
    if (thing->tick >= thing->current_state->tick_delay)
    {
        // switch state
        if (thing->current_state->next_state)
            thing->current_state = thing->current_state->next_state;

        // reset tick
        thing->tick = 0;          
    }

    // =====================================
    // animate object logic below this point
    // particles and projectiles are skipped
    // ===================================== 

    if (IS_FLAG_SET(thing->flags, GO_ANIMATE_FLAG))
    {
        if (IS_FLAG_SET(thing->flags, GO_HEADING_SET_FLAG))
        {
            vec2f16 thrust;

            // apply locomotion if enemy is alive
            if (IS_THING_ALIVE(thing))
            {
                thrust[X_AXIS] = MulSF16(thing->heading_vector[X_AXIS], thing->go_info->accel);
                thrust[Y_AXIS] = MulSF16(thing->heading_vector[Z_AXIS], thing->go_info->accel);

                update_velocity(thing, thrust, thing->go_info->max_vel);
                
                open_nearby_doors(thing);
                
                // check for specials triggered
                if (thing->special.seg)
                    do_auto_ldef_special(thing);
            }
        }

        thing->flags &= ~GO_COLLIDE_FLAG;
        thing->collidable = NULL;

        // we apply relative motion as long as we have velocity
        // projectiles don't have velocity like animate objects do, they have static speed
        if (ML_ABS_VALUE(thing->velocity[X_AXIS]) + ML_ABS_VALUE(thing->velocity[Z_AXIS]) > 185) // ignore tiny movements
        {            
            vec2f16 drag;
  
            // move thing
            move_thing(thing);
            update_thing_sector(thing); // did thing cross sectors?
            
            // avoiding 64-bit math for this calc, don't need the extra cycles
            #if 0
                drag[X_AXIS] = MulSF16(-1638, thing->velocity[X_AXIS]);
                drag[Y_AXIS] = MulSF16(-1638, thing->velocity[Z_AXIS]);
            #else 
                drag[X_AXIS] = (-thing->go_info->drag * thing->velocity[X_AXIS]) >> ML_FRACBITS_16;
                drag[Y_AXIS] = (-thing->go_info->drag * thing->velocity[Z_AXIS]) >> ML_FRACBITS_16;
            #endif            
            
            update_velocity(thing, drag, 4200);
        }    
    }
}

bool move_mine(gobj_tp thing)
{	
    block_tpp iter;
    linedef_tp ldef;
    vec2f16 next_step;  // only update xz, y is updated via gravity checks
    vec2f16 prev_step;
    bool ret = FALSE;   // false = mine is still traveling
    int32 i;

    if (thing->pov.last_known_sector > -1) // important since we rely on sector data
    {
        prev_step[X_AXIS] = THING_WX(thing);
        prev_step[Y_AXIS] = THING_WZ(thing);

        next_step[X_AXIS] = prev_step[X_AXIS] + thing->velocity[X_AXIS];
        next_step[Y_AXIS] = prev_step[Y_AXIS] + thing->velocity[Z_AXIS];

        // gather blocks to scan
        scan_blockm(THING_WX(thing), THING_WZ(thing), thing->go_info->collision_radius);	

        iter = GET_BLOCKQUEUE_ITER();

        while (iter)
        {
            // check collisions with game objects first

            gobj_tp other_thing = (*iter)->gobj_head;

            while (other_thing)
            {
                if (other_thing != thing) // ignore itself
                {
                    if (other_thing->flags & GO_ANIMATE_FLAG) // animate objects only
                    {
                        if (IS_THING_ALIVE(other_thing)) // living objects only
                        {
                            // check radius
                            ml_circle_t circle_1;
                            ml_circle_t circle_2;

                            circle_1.cx = THING_WX(thing);
                            circle_1.cy = THING_WZ(thing);
                            circle_1.r = thing->go_info->collision_radius;

                            circle_2.cx = THING_WX(other_thing);
                            circle_2.cy = THING_WZ(other_thing);
                            circle_2.r = other_thing->go_info->collision_radius;
                            
                            if (ml_circle_intersect(&circle_1, &circle_2))
                                goto stop_mine;
                        }
                    }
                }

                other_thing = other_thing->next_neighbor;
            }

            // check collisions with linedefs
            if ((*iter)->linedef_count > 0)
            {
                vec2f16 end;
                vec2f16 delta;

                for (i = 0; i < (int32)((*iter)->linedef_count); i++)
                {		
                    ldef = &CURRENT_MAP->linedefs[(*iter)->linedef_links[i]];

                    end[X_AXIS] = next_step[X_AXIS];
                    end[Y_AXIS] = next_step[Y_AXIS];

                    // this cuts out 95% of checks needed below
                    // it places an aabb around the end point using the radius for size
                    // if this aabb does not touch a segment, the circle definitely won't
                    if (!seg_bb(ldef, end, thing->go_info->collision_radius))
                        continue;

                    // this ldef needs additional checks

                    closest_point_on_seg(end, ldef, delta);

                    delta[X_AXIS] = end[X_AXIS] - delta[X_AXIS];
                    delta[Y_AXIS] = end[Y_AXIS] - delta[Y_AXIS];

                    // reuse end[] as distance to save on local variables
                    end[X_AXIS] = SquareSF16(delta[X_AXIS]) + SquareSF16(delta[Y_AXIS]);

                    if (end[X_AXIS] < thing->go_info->collision_radius2)
                    {
                        // collision
                        if (IS_LDEF_IMPASSABLE(ldef))
                            goto stop_mine;
                         
                        if (IS_LDEF_TWOSIDED(ldef))
                        {
                            // check for trigger
                            if (LDEF_SPECIAL(ldef))
                            {
                                if (LDEF_SPECIAL(ldef) == LDEF_TELEPORT_SPECIAL)
                                {
                                    vec3f16 cross_result;										                           
                                    ml_calc_normal(end[X_AXIS]-THING_WX(thing), end[Y_AXIS]-THING_WZ(thing), ldef->x2-ldef->x1, ldef->y2-ldef->y1, cross_result);
                                    thing->special.seg = ldef;
                                    thing->special.cross_z = cross_result[Z_AXIS];
                                }
                            }

                            // micro-optimization check before dealing with cross products
                            if (CURRENT_MAP->sectors[ldef->back_sector_index]->floor_height != 
                                CURRENT_MAP->sectors[ldef->front_sector_index]->floor_height)
                            {
                                vec3f16 cross_result;										
                                ml_calc_normal(ldef->x2 - ldef->x1, ldef->y2 - ldef->y1, thing->heading_vector[X_AXIS], thing->heading_vector[Z_AXIS], cross_result);
                                
                                if (cross_result[Z_AXIS] <= 0)
                                {
                                    // mine is sliding up
                                    if (CURRENT_MAP->sectors[ldef->back_sector_index]->floor_height > thing->pov.pos[Y_AXIS])
                                        goto stop_mine;  
                                }
                            }                                             
                        }
                    }
                }
            }
            
            iter = traverse_blockqueue(iter); // next
        }

        // apply drag
        thing->velocity[X_AXIS] += (-thing->go_info->drag * thing->velocity[X_AXIS]) >> ML_FRACBITS_16;
        thing->velocity[Z_AXIS] += (-thing->go_info->drag * thing->velocity[Z_AXIS]) >> ML_FRACBITS_16;  
        // stop moving once velocity drops too low
        if (ML_ABS_VALUE(thing->velocity[X_AXIS]) + ML_ABS_VALUE(thing->velocity[Z_AXIS]) < 400)
            goto stop_mine;
    }

    // move was allowed
    THING_WX(thing) = next_step[X_AXIS];
    THING_WZ(thing) = next_step[Y_AXIS];

    i = find_sector(thing, CURRENT_MAP);

    if (i > -1)
    {
        update_thing_block(thing);  // did thing cross blocks?
        thing->pov.last_known_sector = i;
        goto end_move_mine;
    }
    else 
    {
        printf("Error! Mine not found in any sector %d %d\n", THING_WX(thing), THING_WZ(thing));
    }

stop_mine:
    // wipe velocity and don't update position
    thing->velocity[X_AXIS] = 0;
    thing->velocity[Z_AXIS] = 0;
    THING_WX(thing) = prev_step[X_AXIS];
    THING_WZ(thing) = prev_step[Y_AXIS];
    ret = TRUE;

end_move_mine:
    return(ret);
}

// this moves objects in xyz space, unlike move_thing()
bool move_projectile(gobj_tp thing)
{
	uint32 i;
    vec2f16 delta;
    block_tpp iter;
    linedef_tp ldef;
	vec3f16 vec3;

    if (thing->pov.last_known_sector > -1) // important since we rely on sector data
    {
        vec3[X_AXIS] = THING_WX(thing); // old position
        vec3[Y_AXIS] = THING_WY(thing);
        vec3[Z_AXIS] = THING_WZ(thing);
        THING_WX(thing) += thing->velocity[X_AXIS]; // update position
        THING_WY(thing) += thing->velocity[Y_AXIS];
        THING_WZ(thing) += thing->velocity[Z_AXIS]; 

        // check if floor was struck
        // y axis is equal to the bottom of the sprite
        // need to get to center then check radii
        if (THING_WY(thing) + thing->rend_scale_x - thing->go_info->collision_radius
            <= CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height)
        {
            // hit!
            goto projectile_hit;
        }

        // check if ceiling was struck
        if (THING_WY(thing) + thing->rend_scale_x + thing->go_info->collision_radius 
            >= CURRENT_MAP->sectors[thing->pov.last_known_sector]->ceiling_height)
        {
            // hit!      
            goto projectile_hit;
        }

        // gather blocks to scan
        scan_blockm(THING_WX(thing), THING_WZ(thing), thing->go_info->collision_radius);	

        iter = GET_BLOCKQUEUE_ITER();

        while (iter)
        {
            // check collisions with game objects first

            gobj_tp other_thing = (*iter)->gobj_head;

            while (other_thing)
            {
                if ((other_thing != thing) && (other_thing != thing->parent)) // ignore itself and whom fired it
                {
                    if (other_thing->flags & GO_ANIMATE_FLAG) // animate objects only
                    {
                        if (other_thing->health > 0) // living objects only
                        {
                            // check radius
                            ml_circle_t circle_1;
                            ml_circle_t circle_2;

                            circle_1.cx = THING_WX(thing);
                            circle_1.cy = THING_WZ(thing);
                            circle_1.r = thing->go_info->collision_radius;

                            circle_2.cx = THING_WX(other_thing);
                            circle_2.cy = THING_WZ(other_thing);
                            circle_2.r = other_thing->go_info->collision_radius;
                            
                            if (ml_circle_intersect(&circle_1, &circle_2))
                            {
                                #if DEBUG_MODE 
                                    if (thing->parent == NULL)
                                        printf("Error: Projectile missing parent thing pointer.\n");
                                #endif 

                                if (IS_THING_ALIVE(other_thing))
                                {
                                    damage_thing(other_thing, thing->parent, thing->go_info->damage, TRUE, (thing->type == GO_PLASMA_ORB));

                                    // is thing still alive?
                                    if (!IS_THING_ALIVE(other_thing))
                                    {
                                        // push it
                                        stop_thing(other_thing);

                                        push_thing(other_thing, thing->pov.angles[Y_AXIS], 
                                            DEFAULT_KICKBACK_F16, DEFAULT_KICKBACK_MAXVEL_F16);  
                                    }
                                }

                                goto projectile_hit;
                            }
                        }
                    }
                }

                other_thing = other_thing->next_neighbor;
            }

            // check collisions with linedefs
            if ((*iter)->linedef_count > 0)
            {
                vec2f16 end;

                for (i = 0; i < (*iter)->linedef_count; i++)
                {	
                    ldef = &CURRENT_MAP->linedefs[(*iter)->linedef_links[i]];

                    // remove easy checks first
                    if (!IS_LDEF_IMPASSABLE(ldef))
                    {
                        if (IS_LDEF_TWOSIDED(ldef))
                        {
                            if (!LDEF_SPECIAL(ldef))                           
                                continue; // skip
                        }
                    }

                    end[X_AXIS] = THING_WX(thing);
                    end[Y_AXIS] = THING_WZ(thing);

                    // this cuts out 95% of checks needed below
                    // it places an aabb around the end point using the radius for size
                    // if this aabb does not touch a segment, the circle definitely won't
                    if (!seg_bb(ldef, end, thing->go_info->collision_radius))
                        continue;

                    // this ldef needs additional checks

                    closest_point_on_seg(end, ldef, delta);

                    delta[X_AXIS] = end[X_AXIS] - delta[X_AXIS];
                    delta[Y_AXIS] = end[Y_AXIS] - delta[Y_AXIS];

                    // reuse end[] as distance to save on local variables
                    end[X_AXIS] = SquareSF16(delta[X_AXIS]) + SquareSF16(delta[Y_AXIS]);

                    if (end[X_AXIS] < thing->go_info->collision_radius2)
                    {             
                        // collision
                        if (IS_LDEF_IMPASSABLE(ldef))
                        {
                            // check for weapon triggered specials
                            if (LDEF_SPECIAL(ldef))
                            {
                                if (IS_LDEF_SPECIAL_VALID(LDEF_SPECIAL(ldef)))
                                {
                                    if (IS_LDEF_SPECIAL_SHOOTABLE(LDEF_SPECIAL(ldef)))
                                        do_manual_ldef_special(ldef);
                                }
                            }

                            goto projectile_hit;
                        }
                            
                        // check for two-sided ldef specials
                        if (LDEF_SPECIAL(ldef) == LDEF_TELEPORT_SPECIAL)
                        {
                            vec3f16 cross_result;
                            ml_calc_normal(THING_WX(thing)-vec3[X_AXIS], THING_WZ(thing)-vec3[Z_AXIS], ldef->x2-ldef->x1, ldef->y2-ldef->y1, cross_result);
                            thing->special.seg = ldef;
                            thing->special.cross_z = cross_result[Z_AXIS];
                        }
                    }
                }
            }
            
            iter = traverse_blockqueue(iter); // next
        }
    }
    #if DEBUG_MODE 
    else 
    {
        printf("Fireball left the map!\n");
    }
    #endif 
    return(FALSE);

projectile_hit:
    return(TRUE);
}

/**
 * @brief When I first wrote this code I had separated and abstracted various parts
 * of it. The problem was that this relied on too many function calls, and some having
 * more than the recommended local variables. The stack was heavily used and this was
 * causing significant slowdown on hardware. This code may not be pretty, but it is more
 * hardware friendly. You will also notice a lot of redundant and verbose code, which is 
 * also to save local variables and function calls.
 * 
 * This code will check for impassable linedefs, special triggers, traveling upward/downward, 
 * and even game object collision. This is called for all moveable things, including the 
 * player and enemies.
 * 
 * The blockmap is used to reduce checks. Only linedefs and game objects around the
 * input Thing will be analyzed. Some checks will end early, depending on what logically 
 * makes sense in the world.
 * 
 * @param thing 
 */
void move_thing(gobj_tp thing)
{
    uint32 i;
	vec2f16 end;	
    vec2f16 delta;
    block_tpp iter;    
    gobj_tp other_thing;
    frac16 dist;

	// calculate new position
	end[X_AXIS] = THING_WX(thing) + thing->velocity[X_AXIS];
	end[Y_AXIS] = THING_WZ(thing) + thing->velocity[Z_AXIS];

    // get nearby linedefs
    if (thing->pov.last_known_sector > -1) // important since we rely on sector data
    {
        scan_blockm(THING_WX(thing), THING_WZ(thing), thing->go_info->collision_radius);	
        
        iter = GET_BLOCKQUEUE_ITER();

        while (iter)
        {
            // check collisions with game objects first 
            // skip this if thing is dead
            if (thing->health > MIN_HEALTH)
            {
                other_thing = (*iter)->gobj_head;

                while (other_thing) 
                {
                    // skip self and passable things
                    if (other_thing != thing && (other_thing->flags & GO_BLOCKABLE_FLAG))
                    {
                        linedef_t bb[2];					

                        // reuse dist to temporarily hold thing radius
                        // this is faster than calling other_thing->go_info->collision_radius over again
                        // the read will not be cached on ARM
                        // this may be a micro optimization but I need all the help I can get
                        dist = other_thing->go_info->collision_radius;

                        // code is verbose to save local variables..
                        // create two lines to check against
                        

                        if (thing->pov.pos[X_AXIS] < other_thing->pov.pos[X_AXIS])
                        {
                            bb[0].x1 = other_thing->pov.pos[X_AXIS] - dist;
                            bb[0].y1 = other_thing->pov.pos[Z_AXIS] + dist;
                            bb[0].x2 = other_thing->pov.pos[X_AXIS] - dist;
                            bb[0].y2 = other_thing->pov.pos[Z_AXIS] - dist;
                        }
                        else 
                        {
                            bb[0].x1 = other_thing->pov.pos[X_AXIS] + dist;
                            bb[0].y1 = other_thing->pov.pos[Z_AXIS] + dist;
                            bb[0].x2 = other_thing->pov.pos[X_AXIS] + dist;
                            bb[0].y2 = other_thing->pov.pos[Z_AXIS] - dist;
                        }					

                        if (thing->pov.pos[Z_AXIS] < other_thing->pov.pos[Z_AXIS])
                        {
                            bb[1].x1 = other_thing->pov.pos[X_AXIS] - dist;
                            bb[1].y1 = other_thing->pov.pos[Z_AXIS] - dist;
                            bb[1].x2 = other_thing->pov.pos[X_AXIS] + dist;
                            bb[1].y2 = other_thing->pov.pos[Z_AXIS] - dist;
                        }
                        else 
                        {
                            bb[1].x1 = other_thing->pov.pos[X_AXIS] - dist;
                            bb[1].y1 = other_thing->pov.pos[Z_AXIS] + dist;
                            bb[1].x2 = other_thing->pov.pos[X_AXIS] + dist;
                            bb[1].y2 = other_thing->pov.pos[Z_AXIS] + dist;
                        }

                        for (i = 0; i < 2; i++)
                        {
                            /*
                            // why does this make player/object impact jittery?
                            if (!seg_bb(&bb[i], end, thing->go_info->collision_radius))
                            {
                                printf("m skip\n");
                                continue;
                            }
                            */

                            closest_point_on_seg(end, &bb[i], delta);

                            delta[X_AXIS] = end[X_AXIS] - delta[X_AXIS];
                            delta[Y_AXIS] = end[Y_AXIS] - delta[Y_AXIS];

                            dist = SquareSF16(delta[X_AXIS]) + SquareSF16(delta[Y_AXIS]);

                            if (dist < thing->go_info->collision_radius2)
                            {	
                                // collision	
                                // only "collide" if two objects are not tightly inside of each other,
                                // otherwise they may get stuck.
                                // this can happen if you teleport over another object, or
                                // if movement gets weird during a frame.

                                if (dist > (thing->go_info->collision_radius2>>2))
                                {
                                    thing->flags |= GO_COLLIDE_FLAG;
                                    thing->collidable = other_thing;

                                    // bi-way
                                    other_thing->flags |= GO_COLLIDE_FLAG;
                                    other_thing->collidable = thing;
                                    
                                    dist = ML_MAGNITUDE(delta[X_AXIS], delta[Y_AXIS]);
                                    end[X_AXIS] += MulSF16( MulSF16(delta[X_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );
                                    end[Y_AXIS] += MulSF16( MulSF16(delta[Y_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );                                                                

                                    // if player ran into idle animate object, wake it up
                                    if (thing == player.thing)
                                    {
                                        if (IS_FLAG_SET(other_thing->flags, GO_ANIMATE_FLAG))
                                        {
                                            if (IS_THING_ALIVE(other_thing))
                                            {
                                                if (other_thing->current_state == other_thing->go_info->spawn_state)
                                                {
                                                    #if !DUMB_ENEMIES
                                                        chase_target(other_thing, player.thing); 
                                                    #endif
                                                }
                                            }
                                        }
                                    }
                                }                                
                            }
                        }					
                    }

                    other_thing = other_thing->next_neighbor;			
                }
            }

            // now check collisions with environment

            if ((*iter)->linedef_count > 0)
            {
                linedef_tp ldef;

                for (i = 0; i < (*iter)->linedef_count; i++)
                {
                    ldef = &CURRENT_MAP->linedefs[(*iter)->linedef_links[i]];                    

                    // remove easy checks first

                    if (!IS_LDEF_IMPASSABLE(ldef))
                    {
                        // does this ldef have a special?
                        if (!LDEF_SPECIAL(ldef))
                        {
                            // we could do an explicit check here for the two-sided flag, but 
                            // we need to ensure the front and back sector index values are valid 
                            // anyway, which also ensures ldef is two-sided..                      
                            if (ldef->back_sector_index > -1 && ldef->front_sector_index > -1)
                            {                                                        
                                // two-sided ldef
                                // is floor height the same?
                                if (CURRENT_MAP->sectors[ldef->back_sector_index]->floor_height == 
                                    CURRENT_MAP->sectors[ldef->front_sector_index]->floor_height)
                                {   
                                    #if 0
                                    // restore if this is needed, the code works. also see removed code below
        
                                    // is ceiling height the same?   
                                    if (CURRENT_MAP->sectors[ldef->back_sector_index]->ceiling_height == 
                                        CURRENT_MAP->sectors[ldef->front_sector_index]->ceiling_height)
                                    {
                                        continue; // skip
                                    }
                                    #endif

                                    continue;
                                }                        
                            }
                        }                        
                    }

                    // seg_bb() removes some further checks early
                    // it places an aabb around the end point using the radius for size
                    // if this aabb does not touch a segment then the circle won't collide
                    if (!seg_bb(ldef, end, thing->go_info->collision_radius))
                        continue;

                    // this ldef needs additional checks

                    closest_point_on_seg(end, ldef, delta);

                    delta[X_AXIS] = end[X_AXIS] - delta[X_AXIS];
                    delta[Y_AXIS] = end[Y_AXIS] - delta[Y_AXIS];
                    dist = SquareSF16(delta[X_AXIS]) + SquareSF16(delta[Y_AXIS]);

                    if (dist < thing->go_info->collision_radius2)
                    {
                        // collision
                        if (IS_LDEF_IMPASSABLE(ldef))
                        {                            
                            dist = ML_MAGNITUDE(delta[X_AXIS], delta[Y_AXIS]);
                            end[X_AXIS] += MulSF16( MulSF16(delta[X_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );
                            end[Y_AXIS] += MulSF16( MulSF16(delta[Y_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );
                            thing->flags |= GO_COLLIDE_FLAG;
                            thing->collidable = NULL;
                        }
                        else 
                        {
                            // check for trigger
                            if (IS_LDEF_TWOSIDED(ldef))
                            {
                                if (LDEF_SPECIAL(ldef))
                                {           
                                    if (thing->type == GO_PLAYER || LDEF_SPECIAL(ldef) == LDEF_TELEPORT_SPECIAL)
                                    {
                                        if (!IS_LDEF_SPECIAL_MANUAL(LDEF_SPECIAL(ldef))) // want auto only triggers here
                                        {
                                            vec3f16 cross_result;										
                                            ml_calc_normal(end[X_AXIS]-THING_WX(thing), end[Y_AXIS]-THING_WZ(thing), ldef->x2-ldef->x1, ldef->y2-ldef->y1, cross_result);
                                            thing->special.seg = ldef;
                                            thing->special.cross_z = cross_result[Z_AXIS];  
                                        }
                                    }
                                }

                                // if floor and ceiling height behind and in front are the same then skip the rest of checks
                                if (ldef->back_sector_index > -1 && ldef->front_sector_index > -1)
                                {
                                    if (CURRENT_MAP->sectors[ldef->back_sector_index]->floor_height == 
                                        CURRENT_MAP->sectors[ldef->front_sector_index]->floor_height)
                                    {
                                        if (CURRENT_MAP->sectors[ldef->back_sector_index]->ceiling_height == 
                                            CURRENT_MAP->sectors[ldef->front_sector_index]->ceiling_height)
                                        {
                                            continue; // skip
                                        }
                                    }                                    

                                    // floor or ceiling heights are unequal
                                    if (thing->pov.last_known_sector > -1)
                                    {
                                        #if 0
                                        // removed.. it works, but is not currently an edge case we need to worry about

                                        // can thing fit? is the ceiling too low?
                                        if (CURRENT_MAP->sectors[ldef->front_sector_index]->ceiling_height < (THING_WY(thing) + 245760))
                                        {
                                            // too low
                                            dist = ML_MAGNITUDE(delta[X_AXIS], delta[Y_AXIS]);
                                            end[X_AXIS] += MulSF16( MulSF16(delta[X_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );
                                            end[Y_AXIS] += MulSF16( MulSF16(delta[Y_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );
                                            thing->flags |= GO_COLLIDE_FLAG;
                                            thing->collidable = NULL;
                                        }
                                        else 
                                        {
                                        #endif
                                            // are we traveling upward or downward?
                                            if (CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height >= CURRENT_MAP->sectors[ldef->front_sector_index]->floor_height && 
                                                CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height >= CURRENT_MAP->sectors[ldef->back_sector_index]->floor_height)
                                            {
                                                // heading downward
                                                // only player and dead enemies can drop from high places
                                                if (thing->type == GO_PLAYER)
                                                    continue; // OK to pass								

                                                if ((thing->flags & GO_RIGIDBODY_FLAG) && (thing->flags & GO_ANIMATE_FLAG) && thing->health > 0)
                                                {
                                                    if (ML_ABS_VALUE(CURRENT_MAP->sectors[ldef->back_sector_index]->floor_height - 
                                                        CURRENT_MAP->sectors[ldef->front_sector_index]->floor_height) > (UNREACHABLE_HEIGHT_F16 << 1))
                                                    {
                                                        // skip movement
                                                        dist = ML_MAGNITUDE(delta[X_AXIS], delta[Y_AXIS]);
                                                        end[X_AXIS] += MulSF16( MulSF16(delta[X_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );
                                                        end[Y_AXIS] += MulSF16( MulSF16(delta[Y_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );
                                                        thing->flags |= GO_COLLIDE_FLAG;
                                                        thing->collidable = NULL;
                                                    }
                                                }												
                                            }
                                            else 
                                            {
                                                // is transition upward?
                                                if (CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height <= CURRENT_MAP->sectors[ldef->front_sector_index]->floor_height && 
                                                    CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height <= CURRENT_MAP->sectors[ldef->back_sector_index]->floor_height)
                                                {
                                                    if (ML_ABS_VALUE(CURRENT_MAP->sectors[ldef->back_sector_index]->floor_height - 
                                                        CURRENT_MAP->sectors[ldef->front_sector_index]->floor_height) > UNREACHABLE_HEIGHT_F16)
                                                    {
                                                        // skip movement
                                                        dist = ML_MAGNITUDE(delta[X_AXIS], delta[Y_AXIS]);
                                                        end[X_AXIS] += MulSF16( MulSF16(delta[X_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );
                                                        end[Y_AXIS] += MulSF16( MulSF16(delta[Y_AXIS], DivSF16(ML_ONE_F16, dist)), thing->go_info->collision_radius - dist );
                                                        thing->flags |= GO_COLLIDE_FLAG;
                                                        thing->collidable = NULL;
                                                    }						
                                                }
                                            }
                                        //}
                                    }
                                }                               
                            }                            
                        }
                    }
                }
            }		

            iter = traverse_blockqueue(iter); // next
        }
        
        THING_WX(thing) = end[X_AXIS];
        THING_WZ(thing) = end[Y_AXIS];
        update_thing_block(thing);
    }    
}

bool gobj_collision(gobj_tp thing1, gobj_tp thing2)
{
    frac16 r1 = thing1->go_info->collision_radius;
    frac16 r2 = thing2->go_info->collision_radius;   

    // check x axis
    if (THING_WX(thing1) + r1 > THING_WX(thing2) - r2 && THING_WX(thing1) - r1 < THING_WX(thing2) + r2)
    {
		// x-axis is aligned, check y
        if (THING_WZ(thing1) - r1 < THING_WZ(thing2) + r2 && THING_WZ(thing1) + r1 > THING_WZ(thing2) - r2)
		{
			// y-axis is aligned, check z
			if (THING_WY(thing1) - r1 < THING_WY(thing2) + r2 && THING_WY(thing1) + r1 > THING_WY(thing2) - r2)
            {            
                // collide
                return(TRUE);
            }
		}		
    }

    return(FALSE);
}

void ded_ded(gobj_tp thing, bool gib)
{    
    thing->health = 0;
    thing->flags &= ~GO_SHOOTABLE_FLAG; // can't shoot a ded thing
    
    if (gib)
    {   
        if (thing->go_info->destroy_state2)
        {
            // gib state
            set_state(thing, thing->go_info->destroy_state2, SFX_CRUSH);
            UNSET_FLAG(thing->flags, GO_TINTABLE_FLAG);
        }
        else if (thing->go_info->destroy_state1)
            set_state(thing, thing->go_info->destroy_state1, thing->go_info->destroy_sound);
        
        SET_FLAG(thing->flags, GO_GIBBED_FLAG);
    }
    else 
    {
        if (thing->go_info->destroy_state1)
            set_state(thing, thing->go_info->destroy_state1, thing->go_info->destroy_sound);
    }

    thing->flags |= GO_RIGIDBODY_FLAG; // make them all fall (even the floaty ones)
    thing->flags &= ~GO_HEADING_SET_FLAG;

    if (thing->type != GO_PLAYER)
    {
        GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
        ++gamedb->monsters_killed;
        // printf("disable thing type %d guid %d\n", thing->type, thing->guid);        
    }
    else
    { 
        hud_items[HUD_ITEM_ARMOR].redraw = TRUE;
        hud_items[HUD_ITEM_HEALTH].redraw = TRUE;
    }
}

void damage_thing(gobj_tp thing, gobj_tp source, frac16 damage, bool pain_interrupt, bool gib)
{
    if (!IS_THING_ALIVE(thing))
        return;

    if (IS_FLAG_SET(eng_core.flags, ENG_GOD_MODE_FLAG))
    {
        if (thing->type == GO_PLAYER)
            return;
    }

    // check for defenses
    if (thing->armor > 0)
    {
        // thing is wearing armor
        if (damage >= thing->armor)
        {
            // armor is busted
            damage -= (frac16) thing->armor; // absorb
            thing->armor = 0;       // wipe
        }
        else 
        {
            thing->armor -= (unsigned char)damage;
            damage = 0; // absorbed
        }

        hud_items[HUD_ITEM_ARMOR].redraw = TRUE;
    }

    // base defense
    damage -= thing->go_info->defense;
    
    if (damage < 1)
        return; // lucky
    
    // printf("dmg %d to %d guid %d health %d\n", damage, thing->type, thing->guid, (int32)thing->health - damage);

    if ((int32)thing->health - damage <= MIN_HEALTH)
    {   
        // thing is about to die
        if (thing->type == GO_PLAYER)
        {
            if (source)
            {
                if (!source->parent)
                    killshot_thing = source;
                else 
                    killshot_thing = source->parent;
            }
        }

		thing->health = MIN_HEALTH;
   
        if (thing->type != GO_QUEEN) // queen is special
            ded_ded(thing, gib);
    }
    else // thing is still alive 
    {            
        thing->health -= damage;
 
        if (thing->type != GO_PLAYER)
        {
            if (source)
            {                
                if (source != player.thing)
                {
                    // thing was hit by something else
                    // is this thing edgy?
                    if (thing->flags & GO_INFIGHT_FLAG)
                    {                        
                        // check if source is not already the target
                        if (source != thing->target) 
                        {
                            // don't trigger if self, oops
                            if (source != thing)
                            {
                                thing->target = source;
                                thing->flags |= GO_RESUME_TARGET_FLAG;
                                play_sfx_from_source(thing->go_info->pain_sound, THING_WX(thing), THING_WZ(thing), THING_WX(player.thing), THING_WZ(player.thing));
                            }
                        }
                    }
                }
                else 
                {
                    thing->target = source; // player
                }
            }

            // if this thing is idle, wake it up!
            #if !DUMB_ENEMIES
                if (thing->current_state == thing->go_info->spawn_state && thing->target != NULL)
                    chase_target(thing, NULL);   
            #endif

            // check pain chance
            if (IS_THING_ALIVE(thing))
            {
                if (thing->current_state != thing->go_info->spawn_state)
                {
                    if (thing->go_info->pain_state)
                    {
                        unsigned char rand_val = GET_RAND_NUM(&rand_index);

                        if (rand_val % 6 == 0)
                        {
                            // interrupt, state will eventually go back to chase and target is already set
                            set_state(thing, thing->go_info->pain_state, thing->go_info->pain_sound);
                            stop_thing(thing);
                        }
                    }
                }        
            }                 
        } 
        else 
        {
            // player hurt 
            hud_items[HUD_ITEM_HEALTH].redraw = TRUE;
 
            // check if pain interrupt chance is allowed
            // effect damage doesn't need this as sounds will conflict with pain sounds
            if (IS_THING_ALIVE(thing))
            {
                if (pain_interrupt)
                {
                    if (thing->go_info->pain_state)
                    {                    
                        unsigned char rand_val = GET_RAND_NUM(&rand_index);
            
                        if (rand_val & 1)
                            set_state(thing, thing->go_info->pain_state, thing->go_info->pain_sound);           
                    }
                }
            }
        }
    }   
}

void clear_static_things(void)
{
    int32 i = STATIC_GOBJ_POOL_SIZE;
	while (--i > -1)
    {
        // removing this since the blockmap gets wiped
        #if 0
        // remove from blockmap, if in one
        // not all global objects need to be in the blockmap
        if (static_gobj_pool[i]->block) 
        {
            #if DEBUG_MODE 
                printf("clear_static_things() called. unlinking static thing %d from blockmap.\n", static_gobj_pool[i]->type);
            #endif

            unlink_block_thing(static_gobj_pool[i]);
        }
        #endif 

        static_gobj_pool[i]->next_neighbor = NULL;
	    static_gobj_pool[i]->prev_neighbor = NULL;	
	    static_gobj_pool[i]->block = NULL;
        SET_FLAG(static_gobj_pool[i]->flags, GO_SKIP_FLAG); // skip flag = free to use
    }
}

void update_thing_block(gobj_tp thing)
{
    int32 block_index;
    
    if (IS_FLAG_SET(thing->flags, GO_NO_BLOCKMAP_FLAG))
        return;

    block_index = world_to_blockmap(THING_WX(thing), THING_WZ(thing), CURRENT_MAP);

    if (!thing->block) 
    {
        printf("Error. Thing %d moved without being inside a block.\n", thing->type);
        return;
    }

    if (block_index < 0)
    {
        printf("Error. Thing %d moved and cannot be found in the blockmap. %d %d\n", thing->type, THING_WX(thing), THING_WZ(thing));
        return;
    }

    if (block_index != thing->block->index)
    {
        // moved to new block, update linked lists       
        unlink_block_thing(thing);
        link_block_thing(thing, &CURRENT_MAP->blockmap.blocks[block_index]);
    }
}

void face_thing(gobj_tp thing1, gobj_tp thing2)
{
    frac16 dx = ML_VECTOR_FROM( THING_WX(thing2), THING_WX(thing1) );
    frac16 dy = ML_VECTOR_FROM( THING_WZ(thing2), THING_WZ(thing1) );
    thing1->pov.angles[Y_AXIS] = Atan2F16(dx, dy);
    ml_clamp_angle(&thing1->pov.angles[Y_AXIS]);
}

bool is_thing_in_fov(gobj_tp source_thing, gobj_tp target_thing)
{
    vec3f16 a, b;
    frac16 dp;
    frac16 mag;
    vec2f16 look_vector;

    // vector between things
    a[0] = ML_VECTOR_FROM( THING_WX(target_thing), THING_WX(source_thing) );
    a[1] = ML_VECTOR_FROM( THING_WZ(target_thing), THING_WZ(source_thing) );
    a[2] = 0; // not used

    // look vector
    ml_angle_to_vector(look_vector, source_thing->pov.angles[Y_AXIS]);

    b[0] = look_vector[0];
    b[1] = look_vector[1];
    b[2] = 0; // not used

    dp = Dot3_F16(a, b);

    if (dp < 0)
        return(FALSE);

    return(TRUE);
}

void thing_startup(map_tp map)
{
    gobj_tp thing = map->gobj_head;

    while(thing)
    {
        if (!IS_FLAG_SET(thing->flags, GO_IS_STATIC_FLAG) || (thing->type == GO_PLAYER))
        {
            if (thing->go_info->start_callback)
                thing->go_info->start_callback((void*)thing);
        }

        thing = thing->next;
    }
}

void revive_thing(gobj_tp thing)
{
    if (!thing->go_info->revive_state)
        return; // just in case

    if (thing->health > 0)
        return; // just in case

    thing->health = thing->go_info->spawn_health;
    thing->flags = thing->go_info->flags;
    set_state(thing, thing->go_info->revive_state, thing->go_info->alert_sound);
}

void set_thing_heading_track(gobj_tp thing)
{
    frac16 dummy;
    thing->heading_vector[X_AXIS] = ML_VECTOR_FROM(thing->target->pov.pos[X_AXIS], THING_WX(thing));
    thing->heading_vector[Y_AXIS] = 0;
    thing->heading_vector[Z_AXIS] = ML_VECTOR_FROM(thing->target->pov.pos[Z_AXIS], THING_WZ(thing));
    ml_normalize_vector(&thing->heading_vector[X_AXIS], &thing->heading_vector[Z_AXIS], &dummy);   
    thing->flags |= GO_HEADING_SET_FLAG;  
    // face thing towards heading
    thing->pov.angles[Y_AXIS] = Atan2F16(thing->heading_vector[X_AXIS], thing->heading_vector[Z_AXIS]);
    ml_clamp_angle(&thing->pov.angles[Y_AXIS]); 
    thing->step_counter = GET_RAND_NUM(&rand_index);
    thing->step_counter = thing->step_counter % 10 + 1; 
}

void set_thing_heading(gobj_tp thing)
{
    // 50/50 chance to b-line to player or pick random heading
    unsigned char rand_val = GET_RAND_NUM(&rand_index);

    if (rand_val % 2)
    {
        frac16 dummy;
        thing->heading_vector[X_AXIS] = ML_VECTOR_FROM(thing->target->pov.pos[X_AXIS], THING_WX(thing));
        thing->heading_vector[Y_AXIS] = 0;
        thing->heading_vector[Z_AXIS] = ML_VECTOR_FROM(thing->target->pov.pos[Z_AXIS], THING_WZ(thing));
        ml_normalize_vector(&thing->heading_vector[X_AXIS], &thing->heading_vector[Z_AXIS], &dummy);                              
    }
    else 
    {
        uint32 heading_index = GET_RAND_NUM(&rand_index);
        heading_index = heading_index % SPRITEDIR_MAX;
        thing->heading_vector[X_AXIS] = spritedir_vecs_f16[heading_index][X_AXIS];
        thing->heading_vector[Y_AXIS] = 0;
        thing->heading_vector[Z_AXIS] = spritedir_vecs_f16[heading_index][Y_AXIS];
    }

    thing->flags |= GO_HEADING_SET_FLAG;

     // face thing towards heading
    thing->pov.angles[Y_AXIS] = Atan2F16(thing->heading_vector[X_AXIS], thing->heading_vector[Z_AXIS]);
    ml_clamp_angle(&thing->pov.angles[Y_AXIS]);
    
    thing->step_counter = GET_RAND_NUM(&rand_index);
    thing->step_counter = thing->step_counter % 10 + 1;
}

void update_thing_sector(gobj_tp thing)
{    
    thing->pov.last_known_sector = find_sector(thing, CURRENT_MAP);

    if (thing->pov.last_known_sector < 0)
    {
        #if 0
        // try one more time using a global search
        // this can happen if thing crosses sectors right at a corner
        thing->pov.last_known_sector = -1;
        thing->pov.last_known_sector = find_sector(thing, CURRENT_MAP);
        #endif 

        // rip
        #if DEBUG_MODE 
            printf("Error. Thing %d moved outside of any sector XZ %d %d.\n", thing->type, thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS]);
            give_up(thing);
        #endif
    }
}