#include "matinicus.h"
#include "event.h"

player_t player;
user_t user;

mouse_settings_t mouse_settings = {0};

joy_settings_t joy_settings[MAX_JOY_SETS] =
{
	{	// walk
		12000,	// turn accel
		11000, 	// turn drag
		168000,	// max turn speed
		2500,	// move accel
		-6553, 	// move drag
		25000, 	// max move speed
		16384, 	// tilt accel
		98304, 	// max tilt
		0		// noise level
	},	
	{	// run
		24000,	// turn accel
		24000, 	// turn drag
		252000,	// max turn speed
		5000,	// move accel
		-10000, // move drag
		50000, 	// max move speed
		32768, 	// tilt accel
		196608,	// max tilt
		1		// noise level
	}
};

void term_player(void)
{
	if (player.thing)
	{
		despawn_global_thing(player.thing);
		player.thing = NULL;
	}
	#if DEBUG_MODE 
	else 
	{
		printf("Warning: term_player() called prior to player initialization.\n");
	}
	#endif 
}

void init_player(void)
{
	int32 block_index;
	unsigned char i;

	if (eng_core.launch_mode == LAUNCH_NEW_GAME)
	{
		player.thing = spawn_global_thing(START_WX_F16, START_WZ_F16, GO_PLAYER, START_WA_F16);
		player.thing->pov.angles[X_AXIS] = 0;
		player.thing->pov.angles[Z_AXIS] = 0;
		player.inventory_items = 0;
		player.thing->armor = 0;
		reset_ammo();
		set_weapon(W_FIST);		
	}
	else
	{		
		player.thing = spawn_global_thing(gamedb->player_pos[X_AXIS], gamedb->player_pos[Z_AXIS], GO_PLAYER, START_WA_F16);
		THING_WY(player.thing) = gamedb->player_pos[Y_AXIS];
		player.thing->health = gamedb->player_health;
		player.thing->pov.angles[X_AXIS] = gamedb->player_angles[X_AXIS];
        player.thing->pov.angles[Y_AXIS] = gamedb->player_angles[Y_AXIS];
        player.thing->pov.angles[Z_AXIS] = gamedb->player_angles[Z_AXIS];

		#if DEBUG_MODE
			printf("Load player at xyz %d %d %d\n", 
				(THING_WX(player.thing)>>16)*16, (THING_WY(player.thing)>>16)*16, (THING_WZ(player.thing)>>16)*16);
		#endif 

		player.inventory_items = gamedb->inventory_items;
		player.thing->armor = gamedb->player_armor;
		set_weapon((weapon_t)gamedb->active_weapon);

		for (i = 0; i < MAX_AMMO_TYPES; i++)
        	ammo_table[i] = gamedb->ammo_counts[i];
	}

	player.flags = 0;
	player.cam_bob_angle = 0;
	player.gun_bob_angle = 0;
	player.gun_sway_angle = 0;
	user.input_setting = 0;
	player.weapon_tick = 0;
	player.rad_tick = 0;

	PLAYER_SECTOR_INDEX = -1; // force a rescan by default to find player
	PLAYER_SECTOR_INDEX = find_sector(player.thing, CURRENT_MAP);
	player.thing->pov.height = PLAYER_HEIGHT;	
	stop_thing(player.thing);	

	m_add_gobj(player.thing, CURRENT_MAP);
	
	block_index = world_to_blockmap(THING_WX(player.thing), THING_WZ(player.thing), CURRENT_MAP); 

	if (block_index > -1)
	    link_block_thing(player.thing, &CURRENT_MAP->blockmap.blocks[block_index]);
	else
		printf("Error. init_player() XZ out of blockmap bounds. %dx%d %d\n", THING_WX(player.thing), THING_WZ(player.thing), block_index);	

	#if GIVE_ME_ALL_WEAPONS
		printf("GIVE_ME_ALL_WEAPONS\n");
		
		for (i = 0; i < MAX_AMMO_TYPES; i++)
			ammo_table[i] = MAX_AMMO >> 1; // leave room for pickups to work

		player.inventory_items |= PL_ALL_WEAPON_ITEMS;
	#endif

	#if GIVE_ME_ALL_KEYS
		printf("GIVE_ME_ALL_KEYS\n");
		player.inventory_items |= PL_ALL_KEY_ITEMS;
	#endif	
}

void pl_freeze(void)
{
	player.flags |= FREEZE_FLAG;
	stop_thing(player.thing);
}

void pl_unfreeze(void)
{
	player.flags &= ~FREEZE_FLAG;
	stop_thing(player.thing);
}

void pl_quick_turn(void)
{
	if (player.flags & QUICK_TURN_FLAG)
	{
		player.thing->pov.angles[Y_AXIS] += 8 << 16;
		player.temp_angle -= 8 << 16;
		
		if (player.temp_angle <= 0)
		{
			player.flags &= ~QUICK_TURN_FLAG;
			player.flags &= ~FREEZE_FLAG;
		}
	}
}

void pl_attack(void)
{
    if (player.weapon_state)
    {
		// ammo check
        if	(weapon_info[player.weapon_type].ammo_type_ptr == NULL || // ammo-less weapon?
			(weapon_info[player.weapon_type].ammo_type_ptr != NULL && (*weapon_info[player.weapon_type].ammo_type_ptr) > 0))
        {	
            // any sound index less than zero is ignored
            if (weapon_info[player.weapon_type].sound > -1)
                play_sfx(weapon_info[player.weapon_type].sound, DEFAULT_VOLUME, 0);  
            
			if (weapon_info[player.weapon_type].noise > 0)
            	add_noise(weapon_info[player.weapon_type].noise);
            
            if (weapon_info[player.weapon_type].muzzle_flash)
                do_muzzle_flash(weapon_info[player.weapon_type].muzzle_flash);

			// shake camera?
			if (weapon_info[player.weapon_type].shake_scale)
            	shake_cam_x(weapon_info[player.weapon_type].shake_scale);

			player.weapon_state = player.weapon_state->next_state; // begin state cycle
            player.weapon_tick = 0;

			// check for weapon kickback
			if (weapon_info[player.weapon_type].kickback > 0)
			{
				frac16 push_angle = player.thing->pov.angles[Y_AXIS] + ML_ANG_128_F16;

				push_thing(player.thing, push_angle, 
					weapon_info[player.weapon_type].kickback, 
					joy_settings[JOY_SET_WALK].max_move_speed);        
			}
        }
    }
}

void update_player(void)
{
	if (player.thing->current_state)
	{
		if (player.thing->current_state->action)
        	player.thing->current_state->action(player.thing);

		++player.thing->tick;

		if (player.thing->tick >= player.thing->current_state->tick_delay)
		{
			// switch state
			if (player.thing->current_state->next_state)
				player.thing->current_state = player.thing->current_state->next_state;

			// reset tick
			player.thing->tick = 0;
		}
	}

	UNSET_FLAG(player.thing->flags, GO_COLLIDE_FLAG);
    player.thing->collidable = NULL;
}

void pl_pickup_rad(void)
{
	SET_FLAG(player.inventory_items, PL_ITEM_RAD_MASK);
	player.rad_tick = RAD_ACTIVE_TICKS;
}