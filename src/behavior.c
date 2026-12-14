#include "matinicus.h"
#include "maths.h"

void sb_pl_destroy2(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    #if 0
    if (thing->current_state == &states[SN_PL_DESTROY2_1])
        set_vdl_clut_gradient(255, 1, 0, 0); // turn screen red
    #endif
}

void sb_pl_destroy(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;
    // frac16 theta = -1;

    player.gun_bob_angle = 0;

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    { 
        // drop weapon
        if (weapon_info[player.weapon_type].cel_y < SCREEN_HEIGHT_F16)
            weapon_info[player.weapon_type].cel_y += 393216;
        else
            weapon_info[player.weapon_type].cel_y = SCREEN_HEIGHT_F16;
       
        // drop player to the floor and spin
        if (player.thing->pov.height > 85196)
        {
            player.thing->pov.height -= 5120;
            thing->pov.angles[Y_AXIS] -= 131072;
        }
        else 
            player.thing->pov.height = 85196;

        // tilt camera
        if (player.thing->pov.angles[Z_AXIS] < ML_ANG_64_F16)
            player.thing->pov.angles[Z_AXIS] += 196608;
        else 
            player.thing->pov.angles[Z_AXIS] = ML_ANG_64_F16;

        #if 0
        if (killshot_thing)
        {
            // get angle to face player
            frac16 dx = ML_VECTOR_FROM( THING_WX(killshot_thing), THING_WX(thing) );
            frac16 dy = ML_VECTOR_FROM( THING_WZ(killshot_thing), THING_WZ(thing) );
            theta = Atan2F16(dx, dy);
            ml_clamp_angle(&theta);

            if (ML_ABS_VALUE(theta - thing->pov.angles[Y_AXIS]) < 262144)
            {
                thing->pov.angles[Y_AXIS] = theta;
            }
            else 
            {
                thing->pov.angles[Y_AXIS] += 4 << 16;
            }
        }
        #endif 

        // are we finished in this state?
        if (weapon_info[player.weapon_type].cel_y == SCREEN_HEIGHT_F16)
        {
            if (player.thing->pov.height == 85196)
            {
                if (player.thing->pov.angles[Z_AXIS] == ML_ANG_64_F16)
                {
                    set_state(thing, &states[SN_PL_DESTROYED], -1);
                }
            }
        }
    }
}

void sb_pl_destroyed(void *arg)
{
    if ((JOY_BUTTONS & ControlStart) && !(PREV_JOY_BUTTONS & ControlStart))
	{   
        fade_to_black(120);      
        stop_music_playback();       
        SET_FLAG(eng_core.flags, ENG_QUIT);
	}
}

void sb_simple_callback(void *arg)
{
    
}

void sb_dummy_callback(void *arg) {}

void sb_remove_static_go(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    
    SET_FLAG(thing->flags, GO_SKIP_FLAG);
    UNSET_FLAG(thing->flags, GO_GLOBAL_UP_FLAG);
    // remove from blockmap
    unlink_block_thing(thing); 
}

void sb_remove_mine(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    
    SET_FLAG(thing->flags, GO_SKIP_FLAG);
    UNSET_FLAG(thing->flags, GO_GLOBAL_UP_FLAG);
    // remove from blockmap
    // mines are global objects and are reused
    --CURRENT_MAP->mines_in_map;
    unlink_block_thing(thing);       
}

void sb_standard_remove_go(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    
    SET_FLAG(thing->flags, GO_SKIP_FLAG);
    UNSET_FLAG(thing->flags, GO_GLOBAL_UP_FLAG);
}

void sb_standard_spawn(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   

    if (PLAYER_SECTOR_INDEX < 0 || thing->pov.last_known_sector < 0)
        return;

    // is player still alive?    
    if (!IS_THING_ALIVE(player.thing))
        return;

    if (eng_core.noise_level >= thing->go_info->noise_perception)
    {
        chase_target(thing, player.thing);     
    }
    else // no, does enemy see player?
    {
        if (thing->tick + 1 >= thing->current_state->tick_delay)
        {
            if (sector_los(thing->pov.last_known_sector, PLAYER_SECTOR_INDEX))
            {
                // next check if player is within thing's fov 
                if (in_fov(thing, player.thing))
                {
                    // lastly, full line of sight
                    if (los(thing, player.thing))
                    {

                        chase_target(thing, player.thing);
                        #if 0
                        // if room is very dark then check visual perception
                        if (CURRENT_MAP->sectors[thing->pov.last_known_sector]->ambient_light == 0)
                        {
                            if (ML_GET_SQUARED_DIST(PLAYER_WX, 
                                PLAYER_WZ, 
                                THING_WX(thing), 
                                THING_WZ(thing)) <= 7602176)
                            {
                                chase_target(thing, player.thing);
                            }
                        }
                        else 
                        {
                            chase_target(thing, player.thing);
                        }
                        #endif
                    }
                }
            }
        }
    }
}

void sb_standard_revive(void *arg) 
{
}

void sb_cpr_revive(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    

    if (thing->tick + 1 >= thing->current_state->tick_delay && thing->current_state == &states[SN_CPR_REVIVE3])
    {
        UNSET_FLAG(thing->flags, GO_ITEM_SPAWN_FLAG);
    }
}

void sb_cpr_attack(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;
    unsigned char rand_val;

    if (!thing->target)
        return;

    // is target still alive?
    if (!IS_THING_ALIVE(thing->target))
    {
        // resume prior target?
        if (thing->flags & GO_RESUME_TARGET_FLAG)
        {
            thing->flags &= ~GO_RESUME_TARGET_FLAG;
            thing->target = player.thing;
        }
        else 
        {
            give_up(thing);
        }

        return;
    }

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        face_thing(thing, thing->target);
        
        if (thing->current_state == &states[SN_CPR_ATTACK_1])
        {        
            play_sfx_from_source(thing->go_info->attack_sound, THING_WX(thing), THING_WZ(thing), THING_WX(thing->target), THING_WZ(thing->target));

            // if target is in a dark room, add 50/50 chance to miss
            if (THING_IN_MAP(thing->target))
            {
                if (THING_IN_DARK_ROOM(thing->target))
                {
                    rand_val = GET_RAND_NUM(&rand_index);
                    if (rand_val & 1)
                    {
                        fire_bullet(thing->pov.angles[Y_AXIS], W_SHOTGUN, thing);
                    }
                }
                else 
                {
                    fire_bullet(thing->pov.angles[Y_AXIS], W_SHOTGUN, thing);
                }
            }

            add_noise(weapon_info[W_SHOTGUN].noise);
            do_muzzle_flash(4);
        }       
    }
}

void sb_hu_revive(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    

    if (thing->tick + 1 >= thing->current_state->tick_delay && thing->current_state == &states[SN_HU_REVIVE3])
    {
        UNSET_FLAG(thing->flags, GO_ITEM_SPAWN_FLAG);
    }
}

void sb_hu_destroy(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        if (thing->current_state == &states[SN_HU_DESTROY4])
        {
            // only spawn item once
            if (IS_FLAG_SET(thing->flags, GO_ITEM_SPAWN_FLAG))
            {
                if (thing->pov.last_known_sector > -1)
                {                			
                    gobj_tp sgun;

                    sgun = get_static_obj(GO_PUP_SHOTGUN);

                    if (sgun)
                    {        
                        int32 temp;

                        sgun->pov.last_known_sector = thing->pov.last_known_sector;
                        sgun->pov.angles[Y_AXIS] = thing->pov.angles[Y_AXIS];
                        THING_WX(sgun) = THING_WX(thing);
                        THING_WY(sgun) = THING_WY(thing);
                        THING_WZ(sgun) = THING_WZ(thing);
                        
                        temp = world_to_blockmap(THING_WX(sgun), THING_WZ(sgun), CURRENT_MAP);

                        if (temp > -1)
                        {
                            link_block_thing(sgun, &CURRENT_MAP->blockmap.blocks[temp]);
                        }
                        else 
                        {
                            printf("Error. Shotgun XZ out of blockmap bounds. %dx%d %d\n", THING_WX(sgun), THING_WZ(sgun), temp);
                        }

                        UNSET_FLAG(sgun->flags, GO_GLOBAL_UP_FLAG);
                        UNSET_FLAG(sgun->flags, GO_SKIP_FLAG);                    
                    }
                }
            }
        }
    }
}

void sb_cpr_destroy(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        if (thing->current_state == &states[SN_CPR_DESTROY_4])
        {
            // only spawn item once
            if (IS_FLAG_SET(thing->flags, GO_ITEM_SPAWN_FLAG))
            {
                if (thing->pov.last_known_sector > -1)
                {                			
                    gobj_tp sgun;

                    sgun = get_static_obj(GO_PUP_SHOTGUN);

                    if (sgun)
                    {        
                        int32 temp;

                        sgun->pov.last_known_sector = thing->pov.last_known_sector;
                        sgun->pov.angles[Y_AXIS] = thing->pov.angles[Y_AXIS];
                        THING_WX(sgun) = THING_WX(thing);
                        THING_WY(sgun) = THING_WY(thing);
                        THING_WZ(sgun) = THING_WZ(thing);
                        
                        temp = world_to_blockmap(THING_WX(sgun), THING_WZ(sgun), CURRENT_MAP);

                        if (temp > -1)
                        {
                            link_block_thing(sgun, &CURRENT_MAP->blockmap.blocks[temp]);
                        }
                        else 
                        {
                            printf("Error. Shotgun XZ out of blockmap bounds. %dx%d %d\n", THING_WX(sgun), THING_WZ(sgun), temp);
                        }

                        UNSET_FLAG(sgun->flags, GO_GLOBAL_UP_FLAG);
                        UNSET_FLAG(sgun->flags, GO_SKIP_FLAG);                    
                    }
                }
            }
        }
    }
}

void sb_cpr_armed(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   
    unsigned char rnd;

    face_thing(thing, thing->target);

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        // chance to attack
        rnd = GET_RAND_NUM(&rand_index);

        // go through with attack?
        if (rnd & 1)
        {            
            if (thing->target && IS_THING_ALIVE(thing->target))
            {
                if (thing->pov.last_known_sector > -1 && thing->target->pov.last_known_sector > -1)
                {
                    if (sector_los(thing->pov.last_known_sector, thing->target->pov.last_known_sector))
                    {
                        // next check if target is within thing's fov 
                        if (in_fov(thing, thing->target))
                        {
                            // lastly, full line of sight
                            if (los(thing, thing->target))
                                set_state(thing, thing->go_info->attack_state1, -1);
                        }
                    }
                }
            }
        }

        //if (thing->current_state != thing->go_info->attack_state1)
        //    set_state(thing, thing->go_info->chase_state, -1);
    }
}

void sb_cpr_chase(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        if (thing->target && IS_THING_ALIVE(thing->target))
        {
            if (thing->pov.last_known_sector > -1 && thing->target->pov.last_known_sector > -1)
            {
                face_thing(thing, thing->target);

                if (sector_los(thing->pov.last_known_sector, thing->target->pov.last_known_sector))
                {
                    // next check if target is within thing's fov 
                    if (in_fov(thing, thing->target))
                    {
                        // lastly, full line of sight
                        if (los(thing, thing->target))
                            set_state(thing, &states[SN_CPR_ARMED], -1);
                    }
                }
            }
        }   
    }
}

void sb_blob_revive(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
    }
}

void sb_blob_attack(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
    }   
}

void sb_blob_chase(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;
    frac16 dist;

    if (thing->target == NULL)
        return;

    if (thing->target->pov.last_known_sector < 0 || thing->pov.last_known_sector < 0)
        return;
    
    // is target still alive?
    if (!IS_THING_ALIVE(thing->target))
    {
        // resume prior target?
        if (thing->flags & GO_RESUME_TARGET_FLAG)
        {
            thing->flags &= ~GO_RESUME_TARGET_FLAG;
            thing->target = player.thing;
        }
        else 
        {
            give_up(thing);
        }

        return;
    }

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        // move logic interrupt
        if (!thing->step_counter)
        { // finished moving
            // are we too far away?
            dist = ML_GET_SQUARED_DIST(thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS], thing->target->pov.pos[X_AXIS], thing->target->pov.pos[Z_AXIS]);

            if (dist >= END_CHASE_DISTANCE2_F16)
            {
                give_up(thing);
                return;
            }             
            
            if (dist < 13107200) // 200 units
            {
                unsigned char rnd;

                // chance to attack
                rnd = GET_RAND_NUM(&rand_index);

                if (rnd & 1)
                {
                    if (thing->pov.last_known_sector > -1 && thing->target->pov.last_known_sector > -1)
                    {
                        if (sector_los(thing->pov.last_known_sector, thing->target->pov.last_known_sector))
                        {
                            // next check if target is within thing's fov 
                            if (in_fov(thing, thing->target))
                            {
                                // lastly, full line of sight
                                if (los(thing, thing->target))
                                {
                                    set_state(thing, thing->go_info->attack_state1, -1);

                                    damage_thing(thing->target, thing, thing->go_info->damage, FALSE, FALSE);
                                    
                                    // always force pain state if the target is still alive
                                    if (IS_THING_ALIVE(thing->target))
                                    {                                        
                                        if (thing->target->go_info->pain_state)
                                            set_state(thing->target, thing->target->go_info->pain_state, thing->target->go_info->pain_sound); 
                                    }

                                    return;
                                }
                            }
                        }
                    }                    
                }
            }

            set_thing_heading_track(thing);
        }
        else 
        { // moving            
            if (thing->flags & GO_COLLIDE_FLAG)
            {
                // get new heading away from object
                set_thing_heading(thing);
            }
            else 
            {   
                --thing->step_counter;
            }
        }
    }
}

void sb_ceno_revive(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    

    if (thing->tick + 1 >= thing->current_state->tick_delay && thing->current_state == &states[SN_CN_REVIVE3])
    {
        if (thing->pov.last_known_sector > -1)
            thing->pov.pos[Y_AXIS] = CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height + ML_ONE_F16;

        UNSET_FLAG(thing->flags, GO_ITEM_SPAWN_FLAG);
    }
}

// queen begin -----------------------------------------------------

static int32 qteleport_sectors[4] = {95,87,89,88};
static gobj_tp qexplosions[4];

static unsigned short active_qtelep_index;
static unsigned char qdestroy_count;
static unsigned char qprior_health;

static bool queen_dmg_interrupt(gobj_tp thing)
{
    if (qprior_health != thing->health)
    {
        if (thing->health == 0)
        {            
            ++qdestroy_count;

            if (qdestroy_count >= 5)
            {
                ded_ded(thing, FALSE);
                gamedb->boss_defeated = TRUE;
                return(TRUE); // is dead
            }

            thing->health = MAX_HEALTH;
        }

        qprior_health = thing->health;
        thing->tick = 0;
    }

    return(FALSE);
}

static gobj_tp find_explo_at(int32 sector_index)
{
    gobj_tp thing = CURRENT_MAP->gobj_head;

    while (thing)
    {
        if (thing->type == GO_EXPLOSION)
        {
            if (thing->pov.last_known_sector == sector_index)
            {
                // found it
                return(thing);
            }
        }

        thing = thing->next;
    }
}

void sb_queen_spawn(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   
    unsigned char temp;

    if (PLAYER_SECTOR_INDEX < 0 || thing->pov.last_known_sector < 0)
        return;

    // is player still alive?    
    if (!IS_THING_ALIVE(player.thing))
        return;

    // can't hear, only see
    // this is so that it doesn't wake up until after player teleports to it    

    if (sector_los(thing->pov.last_known_sector, PLAYER_SECTOR_INDEX))
    {
        #if DEBUG_MODE
            printf("Queen is awake.\n");
        #endif

        qdestroy_count = 0;
        qprior_health = thing->health;
        active_qtelep_index = 3; // per map placement
        
        set_state(thing, thing->go_info->attack_state1, -1);
        thing->target = player.thing;

        // save pointers to hidden explosion objects
        for (temp = 0; temp < 4; temp++)
            qexplosions[temp] = find_explo_at(qteleport_sectors[temp]);
    }
}

void sb_queen_chase(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    
    unsigned char rnd;

    if (!IS_THING_ALIVE(thing->target))
    {
        stop_thing(thing);
        return;
    }
    
    // check for damage interrupt first
    if (queen_dmg_interrupt(thing))
        return;

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        if (!thing->step_counter)
        {   // finished moving           
            // try to attack, 50% chance
            rnd = GET_RAND_NUM(&rand_index);

            if (rnd & 1)
                set_state(thing, &states[SN_QUEEN_ATK2_1], -1);
            else 
                set_thing_heading_track(thing);
        }
        else 
        { // moving   
            if (thing->flags & GO_COLLIDE_FLAG)
            {
                // get new heading away from object
                set_thing_heading(thing);
                stop_thing(thing);
            }
            else 
            {   
                --thing->step_counter;
            }
        }
    }
}

static int32 find_next_telep(void)
{
    unsigned char index = active_qtelep_index + 1;
    unsigned char temp;
    int32 ret = -1;

    for (temp = 0; temp < 4; temp++)
    {
        if (index >= 4)
            index = 0;

        if (IS_FLAG_SET(qexplosions[index]->flags, GO_SKIP_FLAG))
        {
            // found free teleport
            ret = index;
            break;
        }

        ++index; // try next
    }

    return(ret);
}

static bool teleport_queen(gobj_tp thing)
{
    int32 next_telep_index;
    sector_tp sector;

    next_telep_index = find_next_telep();

    if (next_telep_index < 0) // out of teleports
        return(FALSE);      

    if (next_telep_index >= 4)
        printf("Error: Invalid next_telep_index value %d\n", next_telep_index);

    if (next_telep_index != active_qtelep_index)
    {
        sector = CURRENT_MAP->sectors[qteleport_sectors[next_telep_index]];
        THING_WX(thing) = sector->world_center[0];
        THING_WZ(thing) = sector->world_center[1];         
        thing->pov.last_known_sector = sector->index;      
        stop_thing(thing);
        update_thing_block(thing);
        play_sfx_from_source(SFX_TELEPORT, THING_WX(thing), THING_WZ(thing), THING_WX(player.thing), THING_WZ(player.thing));
        active_qtelep_index = next_telep_index;
    }

    return(TRUE);
}

void sb_queen_attack2(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    
    unsigned char rnd;

    if (!thing->target)
        return;

    if (!IS_THING_ALIVE(thing->target))
    {
        stop_thing(thing);
        return;
    }

    // check for damage interrupt first
    if (queen_dmg_interrupt(thing))
        return;

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        play_sfx_from_source(SFX_PISTOL, THING_WX(thing), THING_WZ(thing), THING_WX(player.thing), THING_WZ(player.thing));
        do_muzzle_flash(4);
        
        // chance to miss
        rnd = GET_RAND_NUM(&rand_index);
        if (rnd & 1) // 50% chance to hit
        {
            shake_cam_x(ML_ONE_F16);
            shake_cam_z(ML_ONE_F16);
            damage_thing(thing->target, thing, thing->go_info->damage, FALSE, FALSE);
        }

        if (thing->current_state == &states[SN_QUEEN_ATK2_4])
            set_thing_heading_track(thing);
    }
}

void sb_queen_attack1(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    
    // unsigned char temp;

    if (!thing->target)
        return;

    if (!IS_THING_ALIVE(thing->target))
        return;

    // check for damage interrupt first
    if (qprior_health != thing->health)
    {
        qprior_health = thing->health;
        
        if (thing->health == MIN_HEALTH)
        {
            ++qdestroy_count;

            if (qdestroy_count >= 2)
            {
                qdestroy_count = 0;

                // burn this teleport pad
            
                if (active_qtelep_index >= 4)
                    printf("Error: Invalid active_qtelep_index value %d\n", active_qtelep_index);

                UNSET_FLAG(qexplosions[active_qtelep_index]->flags, GO_SKIP_FLAG);       
                play_sfx(SFX_BLAST1, 100, 0);
                splat();
                splat();
                splat();
                splat();
                shake_cam_x(ML_ONE_F16);
                shake_cam_z(ML_ONE_F16);
            }

            thing->health = MAX_HEALTH; // reborn

            if (!teleport_queen(thing))
            {
                set_state(thing, &states[SN_QUEEN_CHASE], 0);       
                thing->step_counter = 0;
                qdestroy_count = 0;
                qprior_health = thing->health;
                thing->flags |= GO_GLOBAL_UP_FLAG;
                thing->flags &= ~GO_HEADING_SET_FLAG;
            }

            thing->tick = 0;
            return;
        }        
    }

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        // is this a teleport state?
        if (thing->current_state == &states[SN_QUEEN_ATK1_5])
        {
            teleport_queen(thing);            
        }
        else if (thing->current_state != &states[SN_QUEEN_ATK1_1])
        {
            // is this an attack state?
            // temp = GET_RAND_NUM(&rand_index);

            // if (temp & 1)
                play_sfx_from_source(SFX_PISTOL, THING_WX(thing), THING_WZ(thing), THING_WX(player.thing), THING_WZ(player.thing));
            do_muzzle_flash(4);
            shake_cam_x(ML_ONE_F16);
            shake_cam_z(ML_ONE_F16);
            damage_thing(thing->target, thing, thing->go_info->damage, FALSE, FALSE);
        }
    }
}

void sb_queen_destroy(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   
    
    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
    }
}

void sb_queen_destroyed(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   
    
    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
    }
}

// queen end -----------------------------------

void sb_standard_destroy(void *arg) 
{    
}

void sb_standard_chase(void *arg)
{ 
}

void sb_standard_destroyed(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    

    if (thing)
    {
        thing->flags &= ~GO_GLOBAL_UP_FLAG;
        thing->flags &= ~GO_BLOCKABLE_FLAG; // no longer blocks, if it did before 
    }
}

void sb_standard_pain(void *arg) {}

void sb_ta_teleport(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    #if 0
    if (thing->tick + 1 >= thing->current_state->tick_delay && thing->current_state == &states[SN_TELEP1])
    {
        // pl_freeze();
        printf("S1 ");
    }
    else if (thing->tick + 1 >= thing->current_state->tick_delay && thing->current_state == &states[SN_TELEP2])
    {
        printf("S2 ");
    }
    else if (thing->tick + 1 >= thing->current_state->tick_delay && thing->current_state == &states[SN_TELEP3])
    {
        //pl_unfreeze();
        printf("S3 ");
    }
    #endif 

    if (thing->tick + 1 >= thing->current_state->tick_delay && thing->current_state == &states[SN_TELEP4])
    {
        // printf("S4\n");
        SET_FLAG(thing->flags, GO_SKIP_FLAG);
    }
}

void sb_ta_item(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {                
        if (gobj_collision(thing, player.thing))
        {
            switch(thing->type)
            {
                case GO_PUP_MEDKIT:
                {
                    if (player.thing->health < MAX_HEALTH)
                    {
                        add_health(player.thing, 25);
                        set_state(thing, &states[SN_REMOVE_GO], 0);
                        GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                    }
                    break;
                }
                case GO_PUP_SHOTGUN:
                {
                    if (ammo_table[SHOTGUN_AMMO] < MAX_AMMO)
                    {
                        // check if this shotgun was static
                        // camper can drop temporary ones
                        if (IS_FLAG_SET(thing->flags, GO_IS_STATIC_FLAG))
                        {
                            set_state(thing, &states[SN_REMOVE_STATIC_GO], 0);
                        }
                        else
                        {  
                            // local shotgun
                            GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                            set_state(thing, &states[SN_REMOVE_GO], 0);                  
                        }
                        
                        add_ammo(8, SHOTGUN_AMMO);

                        SET_FLAG(player.inventory_items, PL_ITEM_SHOTGUN_MASK);

                        if (player.weapon_type != W_SHOTGUN)
                            switch_weapon(W_SHOTGUN);
                    }
                    break;
                }
                case GO_PUP_MGUN:
                {
                    // we need to treat this pickup differently because the player could have
                    // picked up mgun ammo from a ceno monster before they tried picking up
                    // the actual mgun. 
                    bool pickup_mgun = FALSE;

                    if (PLAYER_HAS_ITEM(weapon_info[W_MGUN].imask))
                    {
                        // already has mgun, check ammo
                        if (ammo_table[PISTOL_AMMO] < MAX_AMMO)
                        {
                            pickup_mgun = TRUE;
                        }
                    }
                    else 
                    {
                        // always pick up because the player may have ammo but no mgun   
                        pickup_mgun = TRUE;                    
                    }

                    if (pickup_mgun)
                    {
                        set_state(thing, &states[SN_REMOVE_GO], 0);
                        GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                        add_ammo(50, PISTOL_AMMO);

                        SET_FLAG(player.inventory_items, PL_ITEM_MGUN_MASK);

                        if (player.weapon_type != W_MGUN)
                            switch_weapon(W_MGUN);
                    }
                    break;
                }
                case GO_PUP_PISTOL:
                {
                    bool pickup_pistol = FALSE;

                    if (PLAYER_HAS_ITEM(weapon_info[W_PISTOL].imask))
                    {
                        // already has pistol, check ammo
                        if (ammo_table[PISTOL_AMMO] < MAX_AMMO)
                        {
                            pickup_pistol = TRUE;
                        }
                    }
                    else 
                    {
                        // always pick up because the player may have ammo but no pistol
                        pickup_pistol = TRUE;                    
                    }

                    if (pickup_pistol)
                    {
                        set_state(thing, &states[SN_REMOVE_GO], 0);
                        GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                        add_ammo(18, PISTOL_AMMO);

                        SET_FLAG(player.inventory_items, PL_ITEM_PISTOL_MASK);
                                            
                        if (player.weapon_type == W_FIST) // only auto switch pistols from fist
                            switch_weapon(W_PISTOL);
                    }
                    break;
                }
                case GO_PUP_ARMOR:
                {
                    if (player.thing->armor < MAX_ARMOR)
                    {
                        player.thing->armor = MAX_ARMOR;
                        set_state(thing, &states[SN_REMOVE_GO], 0);
                        GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                        hud_items[HUD_ITEM_ARMOR].redraw = TRUE;
                    }
                    break;
                }
                case GO_PUP_MINE:
                {
                    if (ammo_table[MINE_AMMO] < MAX_AMMO)
                    {
                        set_state(thing, &states[SN_REMOVE_GO], 0);
                        GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                        add_ammo(1, MINE_AMMO);

                        SET_FLAG(player.inventory_items, PL_ITEM_MINE_MASK);

                        if (player.weapon_type == W_FIST) // only auto switch pistols from fist
                            switch_weapon(W_MINE);
                    }
                    break;
                }
                case GO_PUP_VIRUS_PURPLE:
                {
                    set_state(thing, &states[SN_REMOVE_GO], 0);
                    GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                    SET_FLAG(player.inventory_items, PL_ITEM_PURPLE_KEY_MASK);                    
                    hud_items[HUD_ITEM_KEYS].redraw = TRUE;
                    break;
                }
                case GO_PUP_VIRUS_RED:
                {
                    set_state(thing, &states[SN_REMOVE_GO], 0);
                    GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                    SET_FLAG(player.inventory_items, PL_ITEM_RED_KEY_MASK);
                    hud_items[HUD_ITEM_KEYS].redraw = TRUE;
                    break;
                }
                case GO_PUP_VIRUS_BLUE:
                {
                    set_state(thing, &states[SN_REMOVE_GO], 0);
                    GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                    SET_FLAG(player.inventory_items, PL_ITEM_BLUE_KEY_MASK);
                    hud_items[HUD_ITEM_KEYS].redraw = TRUE;
                    break;
                }
                case GO_PUP_VIRUS_YELLOW:
                {
                    set_state(thing, &states[SN_REMOVE_GO], 0);
                    GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                    SET_FLAG(player.inventory_items, PL_ITEM_YELLOW_KEY_MASK);
                    hud_items[HUD_ITEM_KEYS].redraw = TRUE;   
                    break;
                }
                case GO_PUP_SAW:
                {
                    set_state(thing, &states[SN_REMOVE_GO], 0);
                    GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                    SET_FLAG(player.inventory_items, PL_ITEM_SAW_MASK);
                    switch_weapon(W_SAW);
                    break;
                }
                case GO_PUP_PLASMA:
                {
                    if (ammo_table[PLASMA_AMMO] < MAX_AMMO)
                    {
                        set_state(thing, &states[SN_REMOVE_GO], 0);
                        GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                        add_ammo(20, PLASMA_AMMO);
                        SET_FLAG(player.inventory_items, PL_ITEM_PLASMA_MASK);
                        switch_weapon(W_PLASMA);
                    }
                    break;
                }
                case GO_PUP_RAD:
                {
                    // don't clear map data for this
                    // allow it to respawn later for player exploration
                    set_state(thing, &states[SN_REMOVE_GO], 0);
                    // enable radiation suit
                    pl_pickup_rad();
                    break;
                }
                case GO_PUP_CHARGE:
                {
                    if (ammo_table[PISTOL_AMMO] < MAX_AMMO)
                    {
                        // check if this item was static
                        // ceno can drop temporary ones
                        if (IS_FLAG_SET(thing->flags, GO_IS_STATIC_FLAG))
                        {
                            set_state(thing, &states[SN_REMOVE_STATIC_GO], 0);
                        }
                        else
                        {  
                            // local charge
                            GAMEDATA_DISABLE_THING(thing->guid, CURRENT_MAP->map_num);
                            set_state(thing, &states[SN_REMOVE_GO], 0);                  
                        }
                        
                        add_ammo(25, PISTOL_AMMO);
                    }
                    break;
                }
            }
        }
    }
}

void sb_mine_armed(void *arg)
{
    // you can no longer walk into mines    
}

void sb_ta_impact(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    if (thing->tick + 1 >= thing->current_state->tick_delay)
        thing->pov.pos[Y_AXIS] += 8192;
}

void sb_ta_blood(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    if (thing->tick + 1 >= thing->current_state->tick_delay)
        thing->pov.pos[Y_AXIS] -= 16384;
}

// shadow creature begin

void sb_shadow_revive_others(void *arg)
{
}

static bool shadow_attack(gobj_tp thing)
{
    unsigned char rnd;
    block_tpp iter;
    bool ret = FALSE;

    if (!thing->target)
        return(ret); 

    stop_thing(thing); // make sure we clear this so that update_thing() does not move it
    face_thing(thing, thing->target);
    
    rnd = GET_RAND_NUM(&rand_index);
    
    if (rnd & 1) // 50% chance to revive nearby dead things (1 at a time)
    {
        gobj_tp other_thing;

        // search for dead things
        scan_blockm(THING_WX(thing), THING_WZ(thing), thing->go_info->collision_radius);

        iter = GET_BLOCKQUEUE_ITER();
        
        while (iter)
        {
            other_thing = (*iter)->gobj_head;

            while (other_thing)
            {                
                if (other_thing != thing) // skip self
                {             
                    if (other_thing->flags & GO_REVIVABLE_FLAG)
                    {               
                        if (!IS_THING_ALIVE(other_thing))
                        {            
                            if (!IS_FLAG_SET(other_thing->flags, GO_BLOCKABLE_FLAG)) // only revive if last frame was reached
                            {                                      
                                // only revive if other_thing is not colliding
                                // this avoids things getting stuck into each other
                                if (!gobj_collision(thing, other_thing))
                                {      
                                    // revive     
                                    if (!IS_FLAG_SET(other_thing->flags, GO_GIBBED_FLAG))
                                    {              
                                        revive_thing(other_thing);
                                        set_state(thing, &states[SN_SH_REVIVE_OTHERS], -1);
                                        other_thing->target = player.thing; // force it
                                        return(TRUE);
                                    }
                                }
                            }
                        }
                    }
                }
                
                other_thing = other_thing->next_neighbor;
            }

            iter = traverse_blockqueue(iter);
        }
    }  
revive_check_done:

    // check for attack

    // does thing sector have target sector line of sight?
    if (sector_los(thing->pov.last_known_sector, thing->target->pov.last_known_sector))
    {
        // next check if target is within thing's fov 
        if (in_fov(thing, thing->target))
        {
            // lastly, full line of sight
            if (los(thing, thing->target))
            {
                // random chance to growl during attack
                rnd = GET_RAND_NUM(&rand_index);
                if (rnd & 1) set_state(thing, thing->go_info->attack_state1, SFX_MONSTER_GROWL1);
                else set_state(thing, thing->go_info->attack_state1, -1);
                ret = TRUE;
            }
        }
    }

    return(ret);
}

void sb_hu_chase(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    if (thing->target == NULL)
        return;

    if (thing->target->pov.last_known_sector < 0 || thing->pov.last_known_sector < 0)
        return;
    
    // is target still alive?
    if (!IS_THING_ALIVE(thing->target))
    {
        // resume prior target?
        if (thing->flags & GO_RESUME_TARGET_FLAG)
        {
            thing->flags &= ~GO_RESUME_TARGET_FLAG;
            thing->target = player.thing;
        }
        else 
        {
            give_up(thing);            
        }

        return;
    }

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {        
        // try attacking whenever step counter is zero
        if (!thing->step_counter)
        {
            // are we too far away?
            if (ML_GET_SQUARED_DIST(thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS], 
                thing->target->pov.pos[X_AXIS], thing->target->pov.pos[Z_AXIS]) >= END_CHASE_DISTANCE2_F16)
            {
                give_up(thing);
                return;
            }
           
            face_thing(thing, thing->target);
            
            // does thing sector have target sector line of sight?
            if (sector_los(thing->pov.last_known_sector, thing->target->pov.last_known_sector))
            {
                // next check if target is within thing's fov 
                if (in_fov(thing, thing->target))
                {
                    // lastly, full line of sight
                    if (los(thing, thing->target))
                    {
                        stop_thing(thing);
                        set_state(thing, thing->go_info->attack_state1, SFX_MONSTER_GROWL1);
                        return;
                    }
                }
            }

            set_thing_heading(thing);
        }
        else 
        {
            // thing is moving          
            --thing->step_counter;
        }
    }
}

void sb_shadow_chase(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    if (thing->target == NULL)
        return;

    if (thing->target->pov.last_known_sector < 0 || thing->pov.last_known_sector < 0)
        return;
    
    // is target still alive?
    if (!IS_THING_ALIVE(thing->target))
    {
        // resume prior target?
        if (thing->flags & GO_RESUME_TARGET_FLAG)
        {
            thing->flags &= ~GO_RESUME_TARGET_FLAG;
            thing->target = player.thing;
        }
        else 
        {
            give_up(thing);            
        }

        return;
    }

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        // check for melee attack
        if (thing->flags & GO_COLLIDE_FLAG)
        {
            // colliding with target?
            if (thing->collidable && (thing->collidable == thing->target))
            {            
                stop_thing(thing);
                set_state(thing, thing->go_info->attack_state2, -1);
                return;
            }
        }

        // try range attacking whenever step counter is zero
        if (!thing->step_counter)
        {
            // are we too far away?
            if (ML_GET_SQUARED_DIST(thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS], 
                thing->target->pov.pos[X_AXIS], thing->target->pov.pos[Z_AXIS]) >= END_CHASE_DISTANCE2_F16)
            {
                give_up(thing);
                return;
            }

            // get new heading but try attacking first
            // the if condition stops the thing from moving while attacking
            if (!shadow_attack(thing))
                set_thing_heading(thing);
        }
        else 
        {
            // thing is moving
            // is thing stuck?
            if (thing->flags & GO_COLLIDE_FLAG)
            {                  
                // get new heading but try attacking first
                // the if condition stops the thing from moving while attacking
                if (!shadow_attack(thing))
                    set_thing_heading(thing);
            }
            else 
            { // keep moving
                --thing->step_counter;
            }
        }
    }
}

void sb_shadow_melee_attack(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    

    if (!thing->target)
        return;
        
    if (!IS_THING_ALIVE(thing->target))
        return;

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        face_thing(thing, thing->target);

        if (thing->current_state == &states[SN_SH_MELEE_ATTACK4])
        {
            // damage target if close enough
            if (ML_GET_SQUARED_DIST(thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS], 
                thing->target->pov.pos[X_AXIS], thing->target->pov.pos[Z_AXIS]) < 1200000)
            {
                // factor in Y axis 
                if (get_floor_delta(thing->pov.last_known_sector, thing->target->pov.last_known_sector) < (UNREACHABLE_HEIGHT_F16<<1))
                {
                    play_sfx_from_source(SFX_CRUSH, THING_WX(thing), THING_WZ(thing), THING_WX(player.thing), THING_WZ(player.thing));
                    damage_thing(thing->target, thing, thing->go_info->damage, TRUE, FALSE);
                    chase_target(thing, thing->target);

                    // push target back if ded
                    if (!IS_THING_ALIVE(thing->target))
                    {
                        // push it
                        stop_thing(thing->target);
                        push_thing(thing->target, thing->pov.angles[Y_AXIS], 
                            DEFAULT_KICKBACK_F16, DEFAULT_KICKBACK_MAXVEL_F16);  
                    }
                }
                // not close enough after all                
            }
                        
            set_thing_heading(thing);
        }    
    }   
}

#define SH_FORB_OFFSET_XZ 163840
#define SH_FORB_OFFSET_Y 98304

void sb_shadow_range_attack(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    if (!thing->target)
        return;

    if (!IS_THING_ALIVE(thing->target))
        return;
    
    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        face_thing(thing, thing->target);

        if (thing->current_state == &states[SN_SH_RANGE_ATTACK4])
        {
            // spawn damage orb!
            gobj_tp forb = get_static_obj(GO_FORB);

            if (forb)
            {
                frac16 dummy;
                frac16 forb_x = THING_WX(thing) + MulSF16(CosF16(thing->pov.angles[Y_AXIS]), SH_FORB_OFFSET_XZ);
                frac16 forb_z = THING_WZ(thing) + MulSF16(SinF16(thing->pov.angles[Y_AXIS]), SH_FORB_OFFSET_XZ);

                forb->pov.angles[Y_AXIS] = thing->pov.angles[Y_AXIS];
                forb->pov.pos[Y_AXIS] = THING_WY(thing) + SH_FORB_OFFSET_Y;
                forb->target = thing->target;

                // need to ensure this is within the map boundary               
                if ((dummy = find_sector_by_coord(forb_x, forb_z, CURRENT_MAP)) < 0)
                {
                    // place at thing's position instead
                    forb->pov.pos[X_AXIS] = THING_WX(thing);
                    forb->pov.pos[Z_AXIS] = THING_WZ(thing);
                    forb->pov.last_known_sector = thing->pov.last_known_sector;
                }
                else 
                {
                    // use the calculated coordinate
                    forb->pov.pos[X_AXIS] = forb_x;
                    forb->pov.pos[Z_AXIS] = forb_z;
                    forb->pov.last_known_sector = dummy;    
                }

                // get projectile heading
                // is target on ground level with enemy?
                // if yes, don't consider the Y axis

                if (CURRENT_MAP->sectors[forb->pov.last_known_sector]->floor_height == 
                    CURRENT_MAP->sectors[forb->target->pov.last_known_sector]->floor_height)
                {
                    // level ground, easy case
                    forb->heading_vector[X_AXIS] = ML_VECTOR_FROM(thing->target->pov.pos[X_AXIS], THING_WX(thing));
                    forb->heading_vector[Y_AXIS] = 0;
                    forb->heading_vector[Z_AXIS] = ML_VECTOR_FROM(thing->target->pov.pos[Z_AXIS], THING_WZ(thing));
                    ml_normalize_vector(&forb->heading_vector[X_AXIS], &forb->heading_vector[Z_AXIS], &dummy);
                }
                else 
                {
                    // target is above or below, include Y axis
                    forb->heading_vector[X_AXIS] = ML_VECTOR_FROM(thing->target->pov.pos[X_AXIS], THING_WX(thing));
                    forb->heading_vector[Y_AXIS] = ML_VECTOR_FROM(thing->target->pov.pos[Y_AXIS] + (thing->target->rend_scale_x>>1), THING_WY(thing));
                    forb->heading_vector[Z_AXIS] = ML_VECTOR_FROM(thing->target->pov.pos[Z_AXIS], THING_WZ(thing));
                    
                    ml_normalize_vector3(&forb->heading_vector[X_AXIS], 
                        &forb->heading_vector[Y_AXIS], 
                        &forb->heading_vector[Z_AXIS], 
                        &dummy);
                }                                        

                // set velocity, this only needs to happen once since this is a projectile
                forb->velocity[X_AXIS] = MulSF16(forb->heading_vector[X_AXIS], forb->go_info->accel);
                forb->velocity[Y_AXIS] = MulSF16(forb->heading_vector[Y_AXIS], forb->go_info->accel);
                forb->velocity[Z_AXIS] = MulSF16(forb->heading_vector[Z_AXIS], forb->go_info->accel); 

                forb->current_state = forb->go_info->chase_state;        

                forb->parent = thing;
                SET_FLAG(forb->flags, GO_GLOBAL_UP_FLAG);
                UNSET_FLAG(forb->flags, GO_SKIP_FLAG); // show it
            }
            
            // always move again after range attacks
            set_thing_heading(thing);
        }
    }
}

void sb_forb_chase(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        // move the thing
        if (move_projectile(thing))
        {
            set_state(thing, thing->go_info->destroy_state1, thing->go_info->destroy_sound);
            return;
        }

        // did thing cross sectors?
        thing->pov.last_known_sector = find_sector(thing, CURRENT_MAP);

        if (thing->pov.last_known_sector < 0)
        {                       
            #if DEBUG_MODE 
                printf("Error. Fireball moved outside of any sector XZ %d %d.\n", thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS]);
            #endif

            set_state(thing, thing->go_info->destroy_state1, thing->go_info->destroy_sound);
            return;
        }

        // check for specials triggered
        if (thing->special.seg)
            do_auto_ldef_special(thing);
    }
}

void sb_ceno_chase(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   

    // thing->pov.pos[Y_AXIS] = CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height + ML_ONE_F16;

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        if (!thing->step_counter)
        {
            frac16 dist2;

            stop_thing(thing); // make sure we clear this so that update_thing() does not move it

            // is target too far?
            dist2 = ML_GET_SQUARED_DIST(thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS], 
                thing->target->pov.pos[X_AXIS], thing->target->pov.pos[Z_AXIS]);

            if (dist2 >= END_CHASE_DISTANCE2_F16)
            {
                give_up(thing);
                return;
            }

            face_thing(thing, thing->target);

            // line of sight checks

            // does thing sector have target sector line of sight?
            if (sector_los(thing->pov.last_known_sector, thing->target->pov.last_known_sector))
            {
                // next check if target is within thing's fov 
                if (in_fov(thing, thing->target))
                {
                    // lastly, full line of sight
                    if (los(thing, thing->target))
                    {
                        // set attack length
                        thing->attack_counter = GET_RAND_NUM(&rand_index);
                        thing->attack_counter = thing->attack_counter % 6 + 3;
                        set_state(thing, thing->go_info->attack_state1, -1);
                        return;
                    }
                }
            }

            // move if thing doesn't have a shot
            set_thing_heading(thing);
        }
        else 
        {
            --thing->step_counter;
        }       
    }
}

void sb_ceno_attack(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;
   
    if (!thing->target)
        return;

    // is target still alive?
    if (!IS_THING_ALIVE(thing->target))
    {
        // resume prior target?
        if (thing->flags & GO_RESUME_TARGET_FLAG)
        {
            thing->flags &= ~GO_RESUME_TARGET_FLAG;
            thing->target = player.thing;
        }
        else 
        {
            give_up(thing);
        }

        return;
    }

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        face_thing(thing, thing->target);
        
        if (thing->current_state == &states[SN_CN_ATTACK2])
        {
            unsigned char rand_val = GET_RAND_NUM(&rand_index);
        
            play_sfx_from_source(thing->go_info->attack_sound, THING_WX(thing), THING_WZ(thing), THING_WX(thing->target), THING_WZ(thing->target));

            // reduce engine load
            if (rand_val & 1) // 50/50 chance to miss no matter what to soften cpu load
            {
                // if target is in a dark room, add another 50/50 chance to miss
                if (THING_IN_MAP(thing->target))
                {
                    if (THING_IN_DARK_ROOM(thing->target))
                    {
                        // add another 50/50 chance to miss
                        if (eng_core.frame_counter & 1)
                        {
                            fire_bullet(thing->pov.angles[Y_AXIS], W_PISTOL, thing);
                        }
                    }
                    else 
                    {
                        fire_bullet(thing->pov.angles[Y_AXIS], W_PISTOL, thing);
                    }
                }
            }

            add_noise(weapon_info[W_PISTOL].noise);
            do_muzzle_flash(4);
        }
        else 
        {
            // non-firing frame
            if (!(thing->attack_counter--))
            {
                set_thing_heading(thing);
                set_state(thing, thing->go_info->chase_state, -1);
            }
        }
    }
    // check if it is time to revert back to chase
}

void sb_hu_attack(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;
    unsigned char rand_val;

    if (!thing->target)
        return;

    // is target still alive?
    if (!IS_THING_ALIVE(thing->target))
    {
        // resume prior target?
        if (thing->flags & GO_RESUME_TARGET_FLAG)
        {
            thing->flags &= ~GO_RESUME_TARGET_FLAG;
            thing->target = player.thing;
        }
        else 
        {
            give_up(thing);
        }

        return;
    }    

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        face_thing(thing, thing->target);
        
        if (thing->current_state == &states[SN_HU_ATTACK2])
        {                    
            play_sfx_from_source(thing->go_info->attack_sound, THING_WX(thing), THING_WZ(thing), THING_WX(thing->target), THING_WZ(thing->target));

            // if target is in a dark room, add 50/50 chance to miss
            if (THING_IN_MAP(thing->target))
            {
                if (THING_IN_DARK_ROOM(thing->target))
                {
                    rand_val = GET_RAND_NUM(&rand_index);
                    
                    if (rand_val & 1)
                    {
                        fire_bullet(thing->pov.angles[Y_AXIS], W_SHOTGUN, thing);
                    }
                }
                else 
                {
                    fire_bullet(thing->pov.angles[Y_AXIS], W_SHOTGUN, thing);
                }
            }

            add_noise(weapon_info[W_SHOTGUN].noise);
            do_muzzle_flash(4);
        }       

        if (thing->current_state == &states[SN_HU_ATTACK4])
        {
            set_thing_heading(thing);
        }
    }
}

void sb_ceno_destroy(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;   

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        if (thing->current_state == &states[SN_CN_DESTROY3])
        {
            // only spawn item once
            if (IS_FLAG_SET(thing->flags, GO_ITEM_SPAWN_FLAG))
            {
                if (thing->pov.last_known_sector > -1)
                {                			
                    gobj_tp mcharge = get_static_obj(GO_PUP_CHARGE);

                    if (mcharge)
                    {        
                        int32 temp;

                        mcharge->pov.last_known_sector = thing->pov.last_known_sector;
                        mcharge->pov.angles[Y_AXIS] = thing->pov.angles[Y_AXIS];
                        THING_WX(mcharge) = THING_WX(thing);
                        THING_WY(mcharge) = THING_WY(thing);
                        THING_WZ(mcharge) = THING_WZ(thing);
                        
                        temp = world_to_blockmap(THING_WX(mcharge), THING_WZ(mcharge), CURRENT_MAP);

                        if (temp > -1)
                        {
                            link_block_thing(mcharge, &CURRENT_MAP->blockmap.blocks[temp]);
                        }
                        else 
                        {
                            printf("Error. Mgun XZ out of blockmap bounds. %dx%d %d\n", THING_WX(mcharge), THING_WZ(mcharge), temp);
                        }

                        UNSET_FLAG(mcharge->flags, GO_GLOBAL_UP_FLAG);
                        UNSET_FLAG(mcharge->flags, GO_SKIP_FLAG);                    
                    }
                }
            }
        }
    }
}

void sb_spi_attack(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;    

    if (!thing->target)
        return;

    if (!IS_THING_ALIVE(thing->target))
    {
        give_up(thing);
        return;
    }

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        face_thing(thing, thing->target);

        if (thing->current_state == &states[SN_SPI_ATTACK3])
        {
            // damage target if close enough
            if (ML_GET_SQUARED_DIST(thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS], 
                thing->target->pov.pos[X_AXIS], thing->target->pov.pos[Z_AXIS]) < 1400000)
            {
                // factor in Y axis 
                if (get_floor_delta(thing->pov.last_known_sector, thing->target->pov.last_known_sector) < (UNREACHABLE_HEIGHT_F16<<1))
                {
                    play_sfx_from_source(SFX_CRUSH, THING_WX(thing), THING_WZ(thing), THING_WX(player.thing), THING_WZ(player.thing));
                    damage_thing(thing->target, thing, thing->go_info->damage, TRUE, FALSE);
                    chase_target(thing, thing->target);

                    // push target back if ded
                    if (!IS_THING_ALIVE(thing->target))
                    {
                        // push it
                        stop_thing(thing->target);
                        push_thing(thing->target, thing->pov.angles[Y_AXIS], 
                            DEFAULT_KICKBACK_F16, DEFAULT_KICKBACK_MAXVEL_F16);  
                    }
                }
                // not close enough after all                
            }           
                        
            set_thing_heading(thing);
        }         
    }   
}

void sb_spi_chase(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    if (thing->target == NULL)
        return;

    if (thing->target->pov.last_known_sector < 0 || thing->pov.last_known_sector < 0)
        return;
    
    // is target still alive?
    if (!IS_THING_ALIVE(thing->target))
    {
        give_up(thing);            
        return;
    }

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        // move logic interrupt
        if (thing->flags & GO_COLLIDE_FLAG)
        {
            // colliding with target?
            if (thing->collidable && (thing->collidable == thing->target))
            {
                stop_thing(thing);
                set_state(thing, thing->go_info->attack_state1, SFX_MONSTER_GROWL1);
                return;
            }
        }

        if (!thing->step_counter)
        { // finished moving
            // are we too far away?
            if (ML_GET_SQUARED_DIST(thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS], 
                thing->target->pov.pos[X_AXIS], thing->target->pov.pos[Z_AXIS]) >= END_CHASE_DISTANCE2_F16)
            {
                give_up(thing);
                return;
            }                  

            set_thing_heading_track(thing);
        }
        else 
        { // moving            
            if (thing->flags & GO_COLLIDE_FLAG)
            {
                // get new heading away from object
                set_thing_heading(thing);
            }
            else 
            {   
                --thing->step_counter;
            }
        }
    }
}

void sb_pl_lower_weapon(void *arg)
{    
    weapon_info[player.weapon_type].cel_y += 6 << 16;

    if (weapon_info[player.weapon_type].cel_y > SCREEN_HEIGHT_F16)
    {
        set_weapon(next_weapon);
        weapon_info[player.weapon_type].cel_y = weapon_info[player.weapon_type].cel_anchor_y; // reset    
        weapon_info[player.weapon_type].cel_y = SCREEN_HEIGHT_F16; // drop new weapon out of sight
        states[SN_RAISE_WEAPON].frame_num = weapon_info[player.weapon_type].armed_state->frame_num; // store last frame here
        player.weapon_state = &states[SN_RAISE_WEAPON]; // change state
    }
}

void sb_pl_raise_weapon(void *arg)
{
    weapon_info[player.weapon_type].cel_y -= 6 << 16;

    if (weapon_info[player.weapon_type].cel_y <= weapon_info[player.weapon_type].cel_anchor_y)
    {
        weapon_info[player.weapon_type].cel_y = weapon_info[player.weapon_type].cel_anchor_y;
        player.weapon_state = weapon_info[player.weapon_type].armed_state;
    }
}

void sb_pl_attack_check(void *arg)
{
    weapon_t wt;

    if (player.flags & FREEZE_FLAG)
        return; 

    if (!IS_THING_ALIVE(player.thing))
        return;

    // see if the player is holding the detonator without any armed mines
    // this can happen under 3 scenarios. 1, the player just detonated all
    // armed mines. 2, something stepped on the last mine and the player is 
    // still holding the detonator. 3, the player has left the map and all
    // previously armed mines have been wiped. switch out the detonator as
    // it's pointless to be holding it without armed mines.
    if (player.weapon_type == W_DETONATOR)
    {
        // do we have mines armed in the map?
        if (!CURRENT_MAP->mines_in_map)
        {
            weapon_t switch_to = get_next_weapon();
            switch_weapon(switch_to);
        }
    }

    if (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_MOUSE))
    {
        // attack using mouse        
        if (MOUSE_BUTTONS & MouseLeft)
        {
            pl_attack();
        }
        else if ((MOUSE_BUTTONS & MouseMiddle) && !(PREV_MOUSE_BUTTONS & MouseMiddle))
        {
            wt = get_next_weapon();
            if (wt != player.weapon_type) switch_weapon(wt);
        }
        else if ((JOY_BUTTONS & ControlLeftShift) && !(PREV_JOY_BUTTONS & ControlLeftShift))
        {         
            wt = get_prev_weapon();
            if (wt != player.weapon_type) switch_weapon(wt);
        }        
    }
    else 
    {
        // joypad only settings
        if ((JOY_BUTTONS & ControlB) && (JOY_BUTTONS & ControlC) && !(PREV_JOY_BUTTONS & ControlC)) // weapon switch 
        {
            wt = get_next_weapon();
            if (wt != player.weapon_type) switch_weapon(wt);
        }
        else if ((JOY_BUTTONS & ControlB) && (JOY_BUTTONS & ControlA) && !(PREV_JOY_BUTTONS & ControlA)) // weapon switch 
        {
            wt = get_prev_weapon();
            if (wt != player.weapon_type) switch_weapon(wt);
        }
        else if (JOY_BUTTONS & ControlA) // attack check
        {
            pl_attack();
        }
    }
}

// --------------------------------- WEAPON BEHAVIORS BEGIN ---------------------------------

void sb_mine_destroy(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    thing->rend_scale_x = 117965;
    thing->rend_scale_y = 117965;

    shake_cam_x(ML_ONE_F16);
    shake_cam_z(ML_ONE_F16);

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        do_muzzle_flash(6);

        if (thing->current_state == &states[SN_MINE_DESTROY3])
        {
            int32 alpha;
        	block_tp block;
            gobj_tp other_thing;
            frac16 map_x = thing->pov.pos[X_AXIS];
            frac16 map_y = thing->pov.pos[Z_AXIS];
            int32 rows, cols;

            world_to_blockmap_xy(&map_x, &map_y, CURRENT_MAP);

            --map_x;
            --map_y;

            for (rows = 0; rows < 3; rows++)
            {
                for (cols = 0; cols < 3; cols++)
                {
                    alpha = world_map_to_blockmap(map_x, map_y, CURRENT_MAP);

                    if (alpha > -1)
                    {
                        block = &CURRENT_MAP->blockmap.blocks[alpha];

                        other_thing = block->gobj_head;

                        while (other_thing)
                        {
                            // check for living things to hurt
                            if ( (other_thing->flags & GO_ANIMATE_FLAG) && (other_thing->health > MIN_HEALTH) )
                            {
                                // check distance from explosion
                                alpha = ML_GET_SQUARED_DIST(thing->pov.pos[X_AXIS], thing->pov.pos[Z_AXIS], other_thing->pov.pos[X_AXIS], other_thing->pov.pos[Z_AXIS]);

                                if (alpha <= 8807948)
                                {
                                    damage_thing(other_thing, player.thing, weapon_info[W_MINE].base_damage, TRUE, (other_thing->type != GO_PLAYER));
                                }
                            }

                            // no need to check this since detonator would have taken care of it
                            #if 0
                            else 
                            {
                                // check for other mines to trigger
                                if (other_thing->type == GO_MINE && (!IS_FLAG_SET(other_thing->flags, GO_SKIP_FLAG)))
                                {
                                    if (other_thing->current_state == &states[SN_MINE_ARMED])
                                    {
                                        set_state(other_thing, thing->go_info->destroy_state1, thing->go_info->destroy_sound);
// other_thing->rend_scale_x = 117965;
// other_thing->rend_scale_y = 117965;
                                    }
                                }
                            }
                            #endif 

                            other_thing = other_thing->next_neighbor;
                        }
                    }

                    ++map_x;
                }

                ++map_y;
                map_x -= 3;
            }                   
        }        
    }
}

void sb_throw_mine(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    if (thing->tick + 1 >= thing->current_state->tick_delay)
    {
        // move the thing
        if (move_mine(thing))
        {
            // stopped moving, arm it!
            set_state(thing, &states[SN_MINE_ARMED], -1);
        }

        // check for specials triggered
        if (thing->special.seg)
            do_auto_ldef_special(thing);
    }
}

void sb_pl_use_plasma(void *arg)
{
    if (player.thing->pov.last_known_sector < 0)
        return;

    if (++player.weapon_tick >= player.weapon_state->tick_delay)
    {
        // fire it
        if (player.weapon_state == &states[SN_PLASMA2])
        {
            // spawn damage orb!
            gobj_tp forb = get_static_obj(GO_PLASMA_ORB);            
            gobj_tp ghost;

            ++gamedb->bullets_fired;

            if (forb)
            {
                forb->pov.angles[Y_AXIS] = player.thing->pov.angles[Y_AXIS];
                forb->pov.pos[X_AXIS] = THING_WX(player.thing);
                forb->pov.pos[Y_AXIS] = THING_WY(player.thing) + 114000;
                forb->pov.pos[Z_AXIS] = THING_WZ(player.thing);
                forb->pov.last_known_sector = player.thing->pov.last_known_sector;    

                // figure out if we need to adjust the XY angle (up/down) based on what is in front of player
                // this is an auto-aim on the vertical axis
                ghost = test_bullet(forb->pov.angles[Y_AXIS], player.thing);

                if (ghost && THING_WY(ghost) != THING_WY(player.thing))
                {
                    // angle orb
                    frac16 len;

                    forb->heading_vector[X_AXIS] = (THING_WX(ghost) - THING_WX(player.thing)) >> ML_FRACBITS_16;
                    forb->heading_vector[Y_AXIS] = (THING_WY(ghost) - THING_WY(player.thing)) >> ML_FRACBITS_16;
                    forb->heading_vector[Z_AXIS] = (THING_WZ(ghost) - THING_WZ(player.thing)) >> ML_FRACBITS_16;

                    len = SqrtF16((
                        forb->heading_vector[X_AXIS] * forb->heading_vector[X_AXIS] +
                        forb->heading_vector[Y_AXIS] * forb->heading_vector[Y_AXIS] +
                        forb->heading_vector[Z_AXIS] * forb->heading_vector[Z_AXIS]) << ML_FRACBITS_16);

                    if (len)
                    {
                        len = DivSF16(ML_ONE_F16, len);

                        forb->heading_vector[X_AXIS] = forb->heading_vector[X_AXIS] * len;
                        forb->heading_vector[Y_AXIS] = forb->heading_vector[Y_AXIS] * len;
                        forb->heading_vector[Z_AXIS] = forb->heading_vector[Z_AXIS] * len;
                    }                   
                    else 
                    {
                        #if DEBUG_MODE
                            printf("Error: plasma angle length is zero.\n");
                        #endif

                        // no angle
                        forb->heading_vector[X_AXIS] = CosF16(player.thing->pov.angles[Y_AXIS]);
                        forb->heading_vector[Y_AXIS] = 0;
                        forb->heading_vector[Z_AXIS] = SinF16(player.thing->pov.angles[Y_AXIS]);     
                    }
                }
                else 
                {
                    // no angle
                    forb->heading_vector[X_AXIS] = CosF16(player.thing->pov.angles[Y_AXIS]);
                    forb->heading_vector[Y_AXIS] = 0;
                    forb->heading_vector[Z_AXIS] = SinF16(player.thing->pov.angles[Y_AXIS]);                    
                }                

                // set velocity, this only needs to happen once since this is a projectile
                forb->velocity[X_AXIS] = MulSF16(forb->heading_vector[X_AXIS], forb->go_info->accel);
                forb->velocity[Y_AXIS] = MulSF16(forb->heading_vector[Y_AXIS], forb->go_info->accel);
                forb->velocity[Z_AXIS] = MulSF16(forb->heading_vector[Z_AXIS], forb->go_info->accel); 

                forb->current_state = forb->go_info->chase_state;        

                forb->parent = player.thing;
                SET_FLAG(forb->flags, GO_GLOBAL_UP_FLAG);
                UNSET_FLAG(forb->flags, GO_SKIP_FLAG); // show it

                add_ammo(-1, PLASMA_AMMO);
            }            
        }
        
        player.weapon_tick = 0;
        player.weapon_state = player.weapon_state->next_state;

        // is this the last frame?
        if (player.weapon_state->action == sb_pl_attack_check)
        {
            // check if we still have ammo
            #if DEBUG_MODE 
                ASSERT(weapon_info[player.weapon_type].ammo_type_ptr != NULL, "ammo_type_ptr is NULL!");
            #endif 

            if (*weapon_info[player.weapon_type].ammo_type_ptr <= 0)
            {
                // no, switch weapons
                switch_weapon(get_prev_weapon());
            }
        }
    }
}

void sb_pl_use_mine(void *arg)
{
    if (player.thing->pov.last_known_sector < 0)
        return;

    if (++player.weapon_tick >= player.weapon_state->tick_delay)
    {
        player.weapon_tick = 0;

        // throw on third frame        
        if ((player.weapon_state == &states[SN_MINE3]) && PLAYER_SECTOR_INDEX > -1)
        {
            gobj_tp mine;
            frac16 mine_x = THING_WX(player.thing) + MulSF16(CosF16(player.thing->pov.angles[Y_AXIS]), 163840);
            frac16 mine_z = THING_WZ(player.thing) + MulSF16(SinF16(player.thing->pov.angles[Y_AXIS]), 163840);

            mine = get_static_obj(GO_MINE);

            if (mine)
            {
                vec2f16 forwardv;
                int32 temp; // reuse to save stack space

                mine->pov.angles[Y_AXIS] = player.thing->pov.angles[Y_AXIS];
                mine->current_state = mine->go_info->spawn_state;
                mine->health = mine->go_info->spawn_health;
                UNSET_FLAG(mine->flags, GO_SKIP_FLAG); // show it
                
                // need to ensure this is within the map boundary               
                if ((temp = find_sector_by_coord(mine_x, mine_z, CURRENT_MAP)) < 0)
                {
                    // drop at player's feet, boom..
                    mine->pov.pos[X_AXIS] = THING_WX(player.thing);
                    mine->pov.pos[Y_AXIS] = THING_WY(player.thing) + PLAYER_HEIGHT;
                    mine->pov.pos[Z_AXIS] = THING_WZ(player.thing);
                    mine->pov.last_known_sector = player.thing->pov.last_known_sector;
                }
                else 
                {                    
                    // use the calculated coordinate
                    mine->pov.pos[X_AXIS] = mine_x;
                    mine->pov.pos[Y_AXIS] = THING_WY(player.thing) + PLAYER_HEIGHT;
                    mine->pov.pos[Z_AXIS] = mine_z;
                    mine->pov.last_known_sector = temp;
                }

                ml_angle_to_vector(forwardv, mine->pov.angles[Y_AXIS]);
                mine->heading_vector[X_AXIS] = forwardv[X_AXIS];
                mine->heading_vector[Y_AXIS] = 0;
                mine->heading_vector[Z_AXIS] = forwardv[Y_AXIS];

                mine->velocity[X_AXIS] = MulSF16(mine->heading_vector[X_AXIS], mine->go_info->accel);
                mine->velocity[Y_AXIS] = MulSF16(mine->heading_vector[Y_AXIS], mine->go_info->accel);
                mine->velocity[Z_AXIS] = MulSF16(mine->heading_vector[Z_AXIS], mine->go_info->accel);

                mine->velocity[X_AXIS] += (player.thing->velocity[X_AXIS] << 1);
                mine->velocity[Z_AXIS] += (player.thing->velocity[Z_AXIS] << 1);

                // add mine to blockmap temporarily so that explosions cause chain reactions with other mines
                // since global objects are reused, remove from blockmap after explosion
                
                temp = world_to_blockmap(THING_WX(mine), THING_WZ(mine), CURRENT_MAP);

                if (temp > -1)
                    link_block_thing(mine, &CURRENT_MAP->blockmap.blocks[temp]);
                else 
                    printf("Error. Mine XZ out of blockmap bounds. %dx%d %d\n", THING_WX(mine), THING_WZ(mine), temp);

                add_ammo(-1, MINE_AMMO);

                ++CURRENT_MAP->mines_in_map;                    
            }

            if (ammo_table[MINE_AMMO] > 0)
            {
                player.weapon_state = &states[SN_MINE1]; // reset
            }
            else
            {
                UNSET_FLAG(player.inventory_items, PL_ITEM_MINE_MASK);
                switch_weapon(W_DETONATOR);
            }
        }
        else 
        {
            player.weapon_state = player.weapon_state->next_state;
        }        
    }
}

void sb_pl_use_detonator(void *arg)
{
    if (++player.weapon_tick >= player.weapon_state->tick_delay)
    {
        if (player.weapon_state == &states[SN_EMP3])
        {
            gobj_tp thing = CURRENT_MAP->gobj_head;

            while (thing)
		    {
                if (thing->type == GO_MINE && !(IS_FLAG_SET(thing->flags, GO_SKIP_FLAG)))
                {
                    thing->flags |= GO_GLOBAL_UP_FLAG; // run this logic globally so that you don't need to be near it
                    set_state(thing, thing->go_info->destroy_state1, thing->go_info->destroy_sound);
// thing->rend_scale_x = 117965;
// thing->rend_scale_y = 117965;
                }

                thing = thing->next;
            }
        }

        player.weapon_tick = 0;
        player.weapon_state = player.weapon_state->next_state;
    }    
}

void sb_pl_use_pistol(void *arg)
{
    /*
    if (player.flags & SWIM_FLAG)
        tick_delay <<= 1;    
    */    
    if (++player.weapon_tick >= player.weapon_state->tick_delay)
    {
        // fire bullet on second frame
        if (player.weapon_state == &states[SN_PISTOL2])
        {
            fire_bullet(player.thing->pov.angles[Y_AXIS], W_PISTOL, player.thing);
            add_ammo(-1, PISTOL_AMMO);
            ++gamedb->bullets_fired;
        }
        
        player.weapon_tick = 0;
        player.weapon_state = player.weapon_state->next_state;

        // is this the last frame?
        if (player.weapon_state->action == sb_pl_attack_check)
        {
            // check if we still have ammo
            #if DEBUG_MODE 
                ASSERT(weapon_info[player.weapon_type].ammo_type_ptr != NULL, "ammo_type_ptr is NULL!");
            #endif 
            
            if (*weapon_info[player.weapon_type].ammo_type_ptr <= 0)
            {
                // no, switch weapons
                // don't unset the pistol since it shares ammo with mgun
                // UNSET_FLAG(player.inventory_items, PL_ITEM_PISTOL_MASK);
                switch_weapon(get_prev_weapon());
            }
        }
    }
}

void sb_pl_use_shotgun(void *arg)
{
    if (++player.weapon_tick >= player.weapon_state->tick_delay)
    {
        // fire bullets on second frame
        if (player.weapon_state == &states[SN_SHOTGUN2])
        {
            frac16 angle = player.thing->pov.angles[Y_AXIS];
            fire_bullet(angle - (2<<16), W_SHOTGUN, player.thing);
            fire_bullet(angle - (1<<16), W_SHOTGUN, player.thing);
            fire_bullet(angle, W_SHOTGUN, player.thing);
            fire_bullet(angle + (1<<16), W_SHOTGUN, player.thing);
            fire_bullet(angle + (2<<16), W_SHOTGUN, player.thing);                
            add_ammo(-2, SHOTGUN_AMMO);
            gamedb->bullets_fired += 2;
        }
        
        player.weapon_tick = 0;
        player.weapon_state = player.weapon_state->next_state;

        // is this the last frame?
        if (player.weapon_state->action == sb_pl_attack_check)
        {
            // check if we still have ammo
            #if DEBUG_MODE 
                ASSERT(weapon_info[player.weapon_type].ammo_type_ptr != NULL, "ammo_type_ptr is NULL!");
            #endif 

            if (*weapon_info[player.weapon_type].ammo_type_ptr <= 0)
            {
                // no, switch weapons
                UNSET_FLAG(player.inventory_items, PL_ITEM_SHOTGUN_MASK);
                switch_weapon(get_prev_weapon());
            }
        }
    }
}

void sb_pl_use_mgun(void *arg)
{
    if (++player.weapon_tick >= player.weapon_state->tick_delay)
    {
        // fire bullet on second frame
        if (player.weapon_state == &states[SN_MGUN2])
        {
            fire_bullet(player.thing->pov.angles[Y_AXIS], W_MGUN, player.thing);
            add_ammo(-1, PISTOL_AMMO);
            ++gamedb->bullets_fired;
        }
        
        player.weapon_tick = 0;
        player.weapon_state = player.weapon_state->next_state;

        // is this the last frame?
        if (player.weapon_state->action == sb_pl_attack_check)
        {
            // check if we still have ammo
            #if DEBUG_MODE 
                ASSERT(weapon_info[player.weapon_type].ammo_type_ptr != NULL, "ammo_type_ptr is NULL!");
            #endif 
            
            if (*weapon_info[player.weapon_type].ammo_type_ptr <= 0)
            {
                // no, switch weapons
                // don't unset weapon since it shares ammo with pistol
                //UNSET_FLAG(player.inventory_items, PL_ITEM_MGUN_MASK);
                switch_weapon(get_prev_weapon());
            }
        }
    }
}

void sb_pl_use_saw(void *arg)
{
    if (++player.weapon_tick >= player.weapon_state->tick_delay)
    {
        if (player.weapon_state == &states[SN_SAW2])
        {
            fire_bullet(player.thing->pov.angles[Y_AXIS], W_SAW, player.thing);
            play_sfx(weapon_info[W_SAW].sound, 100, 0);
        }

        player.weapon_tick = 0;
        player.weapon_state = player.weapon_state->next_state;        
    }
}

void sb_pl_use_fist(void *arg)
{
    if (++player.weapon_tick >= player.weapon_state->tick_delay)
    {
        if (player.weapon_state == &states[SN_FIST3])
            fire_bullet(player.thing->pov.angles[Y_AXIS], W_FIST, player.thing);
        
        player.weapon_tick = 0;
        player.weapon_state = player.weapon_state->next_state;

        //shake_cam_x(16384);
        //shake_cam_z(16384);
    }
}

// --------------------------------- STARTUP CALLBACKS BEGIN --------------------------------

void default_rigidbody_start(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;

    if (thing->pov.last_known_sector < 0)
        return; // just in case

    if (!(thing->flags & GO_RIGIDBODY_FLAG))
        return;

    thing->last_floor_height = CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height;
	THING_WY(thing) = thing->last_floor_height;  
}

void float_start(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;
    thing->pov.pos[Y_AXIS] = CURRENT_MAP->sectors[thing->pov.last_known_sector]->ceiling_height - (thing->go_info->rend_scale_y<<1);
}

void ceno_start(void *arg)
{
    gobj_tp thing = (gobj_tp)arg;
    thing->pov.pos[Y_AXIS] = CURRENT_MAP->sectors[thing->pov.last_known_sector]->floor_height + ML_ONE_F16;
}

