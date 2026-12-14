#include "matinicus.h"
#include "event.h"
#include "timers.h"
#include "maths.h"

weapon_t next_weapon;
unsigned char ammo_table[MAX_AMMO_TYPES];

static void attack_scan(weapon_ray_tp bullet)
{
    block_tpp iter;
    bool wall_hit = FALSE;
    bool object_hit = FALSE;
    
    // iterate block queue

    // check for game objects first
    // we must iterate for objects and walls separately
    // if a wall is behind an enemy but is not part of the same blockmap, a false collision will occur
    // after scanning for walls and objects separately, we choose the closest collider

    bullet->hit_collider.hit = FALSE;
    bullet->hit_collider.distance = 2147483647; // some ridiculous distance to start

    iter = GET_BLOCKQUEUE_ITER();

    while (iter)
    {
        if ((*iter)->gobj_head)
        {
            ml_circle_t collision_circle;
            gobj_tp thing;

            thing = (*iter)->gobj_head;
            
            while (thing)
            {      
                if (thing->flags & GO_SHOOTABLE_FLAG)
                {
                    if (bullet->source != thing) // skip self harm
                    {
                        collision_circle.cx = THING_WX(thing);
                        collision_circle.cy = THING_WZ(thing);
                        collision_circle.r = thing->go_info->collision_radius;                
                        
                        // check for collision with bullet line
                        if (ml_line_circle_intersect(&bullet->vector, &collision_circle))
                        {
                            frac16 distance = ML_GET_SQUARED_DIST(collision_circle.cx, collision_circle.cy, bullet->vector.x1, bullet->vector.y1);                    

                            // printf("enemy hit at distance %d\n", distance>>16);                        

                            if (distance < bullet->hit_collider.distance)
                            {
                                // hit_collider->hit = TRUE;
                                object_hit = TRUE;
                                bullet->hit_collider.sector_index = thing->pov.last_known_sector;
                                bullet->hit_collider.collider = (void*) thing;
                                bullet->hit_collider.ct = CT_GAME_OBJECT;
                                bullet->hit_collider.distance = distance;
                                bullet->hit_collider.hit_x = collision_circle.cx;
                                bullet->hit_collider.hit_y = collision_circle.cy;
                            }                        
                        }
                    }
                }          

                thing = thing->next_neighbor;
            }
        }        

        // stop early if there has been a hit
        if (object_hit)
            break;
               
        iter = traverse_blockqueue(iter); // next
    }

    // now check walls 
    
    iter = GET_BLOCKQUEUE_ITER();

    while (iter)
    {
        if ((*iter)->linedef_count > 0)
        {
            uint32 i;
            linedef_tp ldef;
            ml_line_t ldef_line;

            for (i = 0; i < (*iter)->linedef_count; i++)
            {
                ldef = &CURRENT_MAP->linedefs[(*iter)->linedef_links[i]];

                if (!IS_LDEF_IMPASSABLE(ldef))
                    continue;     
                
                if (IS_LDEF_TWOSIDED(ldef))
                {
                    if (IS_LDEF_IMPASSABLE(ldef))
                        continue;
                }
                
                /*
                if (IS_LDEF_TWOSIDED(ldef))
                    continue;
                */

                /*
                // two sided linedefs are a special case
                // it is possible to have a two sided line that is also generally impassable
                // e.g., two neighboring sectors that are too high to climb
                // in these situations, bullets (and movement) need only be obstructed in one direction
                // that direction standard is: opposite the normal.
                if (IS_LDEF_TWOSIDED(ldef->flags))
                {
				    vec3f16 cross_result;

                    // bullets can pass one way
                    ml_calc_normal(bullet_line.x2-bullet_line.x1, bullet_line.y2-bullet_line.y1, ldef->x2-ldef->x1, ldef->y2-ldef->y1, cross_result);

                    if (cross_result[Z_AXIS] < 0)
                        continue;
                }            
                */

                ldef_line.x1 = ldef->x1;
                ldef_line.y1 = ldef->y1;
                ldef_line.x2 = ldef->x2;
                ldef_line.y2 = ldef->y2;

                if (ml_line_intersect(&bullet->vector, &ldef_line, TRUE)) // TRUE = save intersection point
                {
                    frac16 distance = ML_GET_SQUARED_DIST(ml_intersect_x, ml_intersect_y, bullet->vector.x1, bullet->vector.y1);                    
                    
                    if (distance < bullet->hit_collider.distance)
                    {
                        // hit_collider->hit = TRUE;
                        wall_hit = TRUE;
                        bullet->hit_collider.sector_index = ldef->front_sector_index;
                        bullet->hit_collider.collider = (void*) ldef;
                        bullet->hit_collider.ct = CT_WALL;
                        bullet->hit_collider.distance = distance;
                        bullet->hit_collider.hit_x = ml_intersect_x;
                        bullet->hit_collider.hit_y = ml_intersect_y;
                    }                    
                }                
            }
        }

        // stop early if there has been a hit
        if (wall_hit)
            break;
        
        iter = traverse_blockqueue(iter); // next
    }

    if (object_hit || wall_hit)
        bullet->hit_collider.hit = TRUE;
}

// public

void reset_ammo(void)
{
    memset((void*)ammo_table, 0, sizeof(unsigned char) * MAX_AMMO_TYPES);
}

weapon_info_t weapon_info[W_MAX] = {
    // ammo_type_ptr
    // inventory mask for non-melee items or for detonator
    // char base_damage
	// uint32 noise
	// uint32 sound
	// state_tp armed_state
	// char modifier
	// uint32 flags
    // frac16 kickback
    // frac16 camera shake scale
    // uchar muzzle flash
    {&ammo_table[MINE_AMMO],        PL_ITEM_MINE_MASK,      100,   8,  -1,         &states[SN_MINE1],      0, WI_FLAG_NONE,     0,      20480,  0}, // W_MINE
    {NULL,                          0,                      0,     0,  -1,         &states[SN_EMP1],       1, WI_FLAG_NONE,     0,      0,      0}, // W_DETONATOR
    {NULL,                          0,                      15,    0,  -1,         &states[SN_FIST1],      1, WI_FLAG_MELEE,    0,      0,      0}, // W_FIST
    {NULL,                          PL_ITEM_SAW_MASK,       10,    0,  SFX_SAW,    &states[SN_SAW1],       1, WI_FLAG_MELEE,    0,      0,      0}, // W_SAW
    {&ammo_table[PISTOL_AMMO],      PL_ITEM_PISTOL_MASK,    14,    5,  SFX_PISTOL, &states[SN_PISTOL1],    1, WI_FLAG_NONE,     0,      0,      4}, // W_PISTOL
    {&ammo_table[PISTOL_AMMO],      PL_ITEM_MGUN_MASK,      15,    20, SFX_PISTOL, &states[SN_MGUN1],      1, WI_FLAG_NONE,     0,      19660,  4}, // W_MGUN
    {&ammo_table[SHOTGUN_AMMO],     PL_ITEM_SHOTGUN_MASK,   25,    15, SFX_SHOTGUN,&states[SN_SHOTGUN1],   1, WI_FLAG_SPREAD,   12000,  20480,  8}, // W_SHOTGUN
    {&ammo_table[PLASMA_AMMO],      PL_ITEM_PLASMA_MASK,    0,     15, SFX_PLASMA, &states[SN_PLASMA1],    1, WI_FLAG_NONE,     0,      0,      3}  // W_PLASMA
};

void fire_bullet(frac16 bullet_angle, weapon_t weapon_type, gobj_tp source)
{
    weapon_ray_t bullet;
    weapon_info_tp winfo = &weapon_info[weapon_type];
    int32 modifier = (int32)winfo->modifier;
    int32 damage;
    // uint32 num_bullets = 0;
    // int32 i;

    // prep bullet vector
    bullet.vector.x1 = THING_WX(source);
    bullet.vector.y1 = THING_WZ(source); 
    bullet.vector.x2 = bullet.vector.x1;
    bullet.vector.y2 = bullet.vector.y1;
    bullet.source = source;

    // update bullet vector and gather block items in its path
    cast_ray(&bullet.vector.x2, &bullet.vector.y2, bullet_angle, MAX_BULLET_BLOCK_SCAN);

    // 1 in 10 chance to crit if source is player
    if (source->type == GO_PLAYER)
    {
        if (eng_core.frame_counter % 10 == 0)
            ++modifier;

        damage = (int32)winfo->base_damage * modifier;
    }
    else 
    {
        // only half damage if target is player
        if (source->target && source->target->type == GO_PLAYER)
        {
            damage = (int32)winfo->base_damage >> 1; // halve it
        }
        else
        {
            damage = (int32)winfo->base_damage; // no mercy to other enemies
        }
    }
      
    attack_scan(&bullet);

    // show muzzle flash
    // UNSKIP_CEL(sprite_textures[weapon_info[W_PISTOL].muzzle_flash_sindex][SPRITEDIR_192].cels[MIPMAP_1]);

    if (bullet.hit_collider.hit)
    {
        // trace hit something           

        if (weapon_info[weapon_type].flags & WI_FLAG_MELEE)
        {
            if (bullet.hit_collider.ct == CT_WALL)
            {
                if (bullet.hit_collider.distance > 624000)
                    goto end_weapon_ray_trace;           
            }
            else
            {
                if (bullet.hit_collider.distance > 1500000)
                    goto end_weapon_ray_trace;               
            }
        }

        if (bullet.hit_collider.ct == CT_WALL) // was wall hit?
        {
            if (source->type == GO_PLAYER) // we only care about special effects if player fired the weapon
            {
                // show bullet/wall impact
                gobj_tp impact;
                uint32 special;
                                
                if (weapon_type == W_FIST)
                {
                    play_sfx(SFX_PLAYER_GRUNT, 100, 0);
                    shake_cam_x(ML_ONE_F16);
                    shake_cam_z(ML_ONE_F16);
                }

                impact = get_static_obj(GO_IMPACT);

                if (impact)
                {
                    if (PLAYER_SECTOR_INDEX > -1)
                    {
                        frac16 impact_angle;
                        unsigned char rand_val;

                        // we always want impact splashing out towards the player
                        impact_angle = player.thing->pov.angles[Y_AXIS] - ML_ANG_128_F16;
                        ml_clamp_angle(&impact_angle);

                        impact->pov.pos[X_AXIS] = bullet.hit_collider.hit_x + MulSF16(CosF16(impact_angle), 26214); // pop out a bit
                        impact->pov.pos[Y_AXIS] = THING_WY(player.thing) + player.thing->rend_scale_x;
                        impact->pov.pos[Z_AXIS] = bullet.hit_collider.hit_y + MulSF16(SinF16(impact_angle), 26214); // pop out a bit                                            

                        rand_val = GET_RAND_NUM(&rand_index);
                        if (rand_val & 1) // every even frame
                            impact->pov.pos[Y_AXIS] += 12000; // raise it a little bit
                    
                        // we could use the sector of impact, but using player sector makes Y placement simpler
                        impact->pov.last_known_sector = player.thing->pov.last_known_sector;
                        impact->current_state = impact->go_info->spawn_state;
                        SET_FLAG(impact->flags, GO_GLOBAL_UP_FLAG);
                        UNSET_FLAG(impact->flags, GO_SKIP_FLAG);
                    }
                }
                
                // check for special

                special = LDEF_SPECIAL( (linedef_tp)(bullet.hit_collider.collider) );

                if (special)
                {
                    if (IS_LDEF_SPECIAL_VALID(special))
                    {
                        if (IS_LDEF_SPECIAL_SHOOTABLE(special))
                        {
                            do_manual_ldef_special((linedef_tp)(bullet.hit_collider.collider));
                        }
                    }
                }
            }
        }
        else // enemy was hit
        {
            gobj_tp thing = (gobj_tp) bullet.hit_collider.collider;
            gobj_tp blood;

            #if DEBUG_MODE 
                if (!thing)
                    printf("Error: bullet struck game object but collider returned NULL for it\n");
            #endif

            if (thing && thing->pov.last_known_sector > -1 && (thing->flags & GO_SHOOTABLE_FLAG))
            {
                damage_thing(thing, source, damage, TRUE, FALSE);                    

                // we only care about special effects if the player fired the weapon
                if (source->type == GO_PLAYER)
                {
                    // show blood no matter what happens
                    if (bullet.hit_collider.distance < BLOOD_SPLATTER_DIST_F16)
                    {
                        if (weapon_type == W_FIST)
                        {
                            shake_cam_x(ML_ONE_F16);
                            shake_cam_z(ML_ONE_F16);
                            play_sfx(SFX_PUNCH, 100, 0);
                        }

                        splat();

                        if (weapon_type == W_SAW && !tel_color_time)
                        {
                            if (tel_color_time) tel_color_time = 14; // reset
                            else
                            {
                                if (!player.rad_tick) // only if not wearing radiation suit
                                {
                                    set_vdl_clut_gradient(255, 1, 0, 0);// turn screen red
                                    tel_color_time = 14;                // in ticks
                                }
                            }
                        }
                    }                    

                    blood = get_static_obj(GO_BLOOD);

                    if (blood)
                    {
                        if (thing->pov.last_known_sector > -1)
                        {
                            frac16 blood_angle;
                            unsigned char rand_val;

                            // we always want blood splashing out towards the player
                            blood_angle = player.thing->pov.angles[Y_AXIS] - ML_ANG_128_F16;
                            ml_clamp_angle(&blood_angle);

                            blood->pov.pos[X_AXIS] = bullet.hit_collider.hit_x + MulSF16(CosF16(blood_angle), 98304); // pop out a bit
                            blood->pov.pos[Y_AXIS] = THING_WY(thing) + thing->rend_scale_x;
                            blood->pov.pos[Z_AXIS] = bullet.hit_collider.hit_y + MulSF16(SinF16(blood_angle), 98304); // pop out a bit                              

                            // randomize x-placement some times

                            rand_val = GET_RAND_NUM(&rand_index);
                            // need right angle so blood goes left or right
                            if (rand_val & 1)
                                blood_angle = player.thing->pov.angles[Y_AXIS] - ML_ANG_64_F16;
                            else 
                                blood_angle = player.thing->pov.angles[Y_AXIS] + ML_ANG_64_F16;

                            ml_clamp_angle(&blood_angle);

                            blood->pov.pos[X_AXIS] += MulSF16(ml_cos_lut[blood_angle >> ML_FRACBITS_16], 19660); // .3 of value
                            blood->pov.pos[Z_AXIS] += MulSF16(ml_sin_lut[blood_angle >> ML_FRACBITS_16], 19660);

                            blood->pov.last_known_sector = thing->pov.last_known_sector;
                            blood->current_state = blood->go_info->spawn_state;
                            SET_FLAG(blood->flags, GO_GLOBAL_UP_FLAG);
                            UNSET_FLAG(blood->flags, GO_SKIP_FLAG);
                        }
                    }

                    // check for kickback
                    if (weapon_info[weapon_type].kickback > 0)
                    {   // push thing back
                        stop_thing(thing);

                        push_thing(thing, source->pov.angles[Y_AXIS], 
                            weapon_info[weapon_type].kickback,
                            DEFAULT_KICKBACK_MAXVEL_F16);                                                            
                    }

                    if (weapon_type == W_SAW)
                    {
                        shake_cam_x(ML_ONE_F16);
                        shake_cam_z(ML_ONE_F16);
                    }
                }                            
            }
        }
    }

end_weapon_ray_trace:
    return;
}

gobj_tp test_bullet(frac16 bullet_angle, gobj_tp source)
{
    weapon_ray_t bullet;

    bullet.vector.x1 = THING_WX(source);
    bullet.vector.y1 = THING_WZ(source); 
    bullet.vector.x2 = bullet.vector.x1;
    bullet.vector.y2 = bullet.vector.y1;
    bullet.source = source;

    cast_ray(&bullet.vector.x2, &bullet.vector.y2, bullet_angle, MAX_BULLET_BLOCK_SCAN);   
  
    attack_scan(&bullet);

    if (bullet.hit_collider.hit && bullet.hit_collider.ct == CT_GAME_OBJECT)
        return((gobj_tp)bullet.hit_collider.collider);

    return(NULL);    
}

void init_weapons(void)
{    
    weapon_info[W_PISTOL].cel_anchor_x = 198 << 16;
    weapon_info[W_PISTOL].cel_anchor_y = 142 << 16;
    weapon_info[W_PISTOL].cel_x = weapon_info[W_PISTOL].cel_anchor_x;
    weapon_info[W_PISTOL].cel_y = weapon_info[W_PISTOL].cel_anchor_y;

    weapon_info[W_SHOTGUN].cel_anchor_x = 190 << 16;
    weapon_info[W_SHOTGUN].cel_anchor_y = 147 << 16;
    weapon_info[W_SHOTGUN].cel_x = weapon_info[W_SHOTGUN].cel_anchor_x;
    weapon_info[W_SHOTGUN].cel_y = weapon_info[W_SHOTGUN].cel_anchor_y;

    weapon_info[W_MGUN].cel_anchor_x = 190 << 16;
    weapon_info[W_MGUN].cel_anchor_y = 154 << 16;
    weapon_info[W_MGUN].cel_x = weapon_info[W_MGUN].cel_anchor_x;
    weapon_info[W_MGUN].cel_y = weapon_info[W_MGUN].cel_anchor_y;

    weapon_info[W_DETONATOR].cel_anchor_x = 210 << 16;
    weapon_info[W_DETONATOR].cel_anchor_y = 153 << 16;
    weapon_info[W_DETONATOR].cel_x = weapon_info[W_DETONATOR].cel_anchor_x;
    weapon_info[W_DETONATOR].cel_y = weapon_info[W_DETONATOR].cel_anchor_y;

    weapon_info[W_FIST].cel_anchor_x = 80 << 16;
    weapon_info[W_FIST].cel_anchor_y = 146 << 16;
    weapon_info[W_FIST].cel_x = weapon_info[W_FIST].cel_anchor_x;
    weapon_info[W_FIST].cel_y = weapon_info[W_FIST].cel_anchor_y;

    weapon_info[W_MINE].cel_anchor_x = 170 << 16;
    weapon_info[W_MINE].cel_anchor_y = 160 << 16;
    weapon_info[W_MINE].cel_x = weapon_info[W_MINE].cel_anchor_x;
    weapon_info[W_MINE].cel_y = weapon_info[W_MINE].cel_anchor_y;
    
    weapon_info[W_SAW].cel_anchor_x = 170 << 16;
    weapon_info[W_SAW].cel_anchor_y = 174 << 16;
    weapon_info[W_SAW].cel_x = weapon_info[W_SAW].cel_anchor_x;
    weapon_info[W_SAW].cel_y = weapon_info[W_SAW].cel_anchor_y;

    weapon_info[W_PLASMA].cel_anchor_x = 164 << 16;
    weapon_info[W_PLASMA].cel_anchor_y = 150 << 16;
    weapon_info[W_PLASMA].cel_x = weapon_info[W_PLASMA].cel_anchor_x;
    weapon_info[W_PLASMA].cel_y = weapon_info[W_PLASMA].cel_anchor_y;
}

void add_ammo(signed char amount, ammo_t ammo_type)
{
    if (ammo_table[ammo_type] + amount < 0)
        ammo_table[ammo_type] = 0;
    else if (ammo_table[ammo_type] + amount > MAX_AMMO)
        ammo_table[ammo_type] = MAX_AMMO;
    else
        ammo_table[ammo_type] += amount;    

    hud_items[HUD_ITEM_AMMO].redraw = TRUE;
}

void set_weapon(weapon_t weapon_type)
{
    player.weapon_type = weapon_type;
    player.weapon_state = weapon_info[weapon_type].armed_state; // default state
    hud_items[HUD_ITEM_AMMO].redraw = TRUE;
}

weapon_t get_next_weapon(void)
{    
    weapon_t weapon_type = player.weapon_type;

    // just in case
    if (weapon_type < 0 || weapon_type >= W_MAX)
        weapon_type = 0;

    while (1)
    {
        ++weapon_type;

        if (weapon_type >= W_MAX)
            weapon_type = 0; // start over
        
        // special case for mine detonator
        // we need armed mines to see detonator device
        if (weapon_type == W_DETONATOR)
        {
            if (CURRENT_MAP->mines_in_map == 0) continue;
            break;
        }
        
        // stop if melee and player has it
        if (IS_FLAG_SET(weapon_info[weapon_type].flags, WI_FLAG_MELEE))
        {
            if (weapon_type == W_FIST || PLAYER_HAS_ITEM(weapon_info[weapon_type].imask))
                break;
        }
        
        // ensure player HAS this weapon in their inventory
        // ammo and actual weapon management are separate, because the player can pick up ammo independently
        if (!PLAYER_HAS_ITEM(weapon_info[weapon_type].imask))
            continue;

        // else, check ammo count
        #if DEBUG_MODE
            ASSERT(weapon_info[weapon_type].ammo_type_ptr != NULL, "ammo_type_ptr is NULL!");
        #endif

        if (*weapon_info[weapon_type].ammo_type_ptr > 0)
        {
            break;
        }
        else 
        {       
            // the player still has the weapon without the ammo?
            if (weapon_type != W_PISTOL && weapon_type != W_MGUN) // these share ammo
            {      
                UNSET_FLAG(player.inventory_items, weapon_info[weapon_type].imask);
            }

            continue;
        }
    }    

    return(weapon_type);
}

weapon_t get_prev_weapon(void)
{    
    weapon_t weapon_type = player.weapon_type;

    // just in case
    if (weapon_type < 0 || weapon_type >= W_MAX)
        weapon_type = 0;

    // try to find prev weapon with ammo
    while (1)
    {
        if (weapon_type == 0)
            weapon_type = W_MAX - 1;
        else
            --weapon_type;    

        // special case for mine detonator
        // we need armed mines to see detonator device
        if (weapon_type == W_DETONATOR)
        {
            if (CURRENT_MAP->mines_in_map == 0) continue;
            break;
        }
        
        // stop if melee and player has it
        if (IS_FLAG_SET(weapon_info[weapon_type].flags, WI_FLAG_MELEE))
        {
            if (weapon_type == W_FIST || PLAYER_HAS_ITEM(weapon_info[weapon_type].imask))
                break;
        }

        // ensure player HAS this weapon in their inventory
        // ammo and actual weapon management are separate, because the player can pick up ammo independently
        if (!PLAYER_HAS_ITEM(weapon_info[weapon_type].imask))
            continue;

        // else, check ammo count
        #if DEBUG_MODE
            ASSERT(weapon_info[weapon_type].ammo_type_ptr != NULL, "ammo_type_ptr is NULL!");
        #endif

        if (*weapon_info[weapon_type].ammo_type_ptr > 0)
        {
            break;        
        }
        else 
        {
            // the player still has the weapon without the ammo?
            if (weapon_type != W_PISTOL && weapon_type != W_MGUN) // these share ammo
            {
                UNSET_FLAG(player.inventory_items, weapon_info[weapon_type].imask);
            }

            continue;
        }
    }    

    return((weapon_t)weapon_type);
}

void switch_weapon(weapon_t weapon_type)
{
    // can't switch to itself
    if (weapon_type == player.weapon_type)
        return;

    next_weapon = weapon_type;
    states[SN_LOWER_WEAPON].frame_num = player.weapon_state->frame_num; // store last frame here
    player.weapon_state = &states[SN_LOWER_WEAPON];
}

