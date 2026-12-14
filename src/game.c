#include "matinicus.h"
#include "string.h"


// private 

static void (*do_input_ptr)(void);

static void do_input_joy_mouse(void)
{
	vec2f16 forwardv, rightv;
	vec2f16 heading;
	vec2f16 drag;
	joy_settings_tp joyset;
	int32 mdx;

	joyset = &joy_settings[0];	

	// check for game map toggle
	if ((JOY_BUTTONS & ControlX) && !(PREV_JOY_BUTTONS & ControlX))
	{
		eng_core.flags ^= ENG_SHOW_MAP;
	}

	// game save
	if ((JOY_BUTTONS & ControlStart) && !(PREV_JOY_BUTTONS & ControlStart))
	{
		// cannot save during map switch
		if (!IS_FLAG_SET(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG))
		{
			run_app_module(apm_save_start, apm_save_update, apm_save_end);
		}
		#if DEBUG_MODE
		else 
		{
			printf("Cannot save game during map switch.\n");
		}
		#endif
	}

	// 180 turn
	if (!(player.flags & FREEZE_FLAG))
	{
		frac16 accel;
		heading[X_AXIS] = 0;
		heading[Y_AXIS] = 0;			

		#if 0
		if ((MOUSE_BUTTONS & MouseMiddle) && !(PREV_MOUSE_BUTTONS & MouseMiddle))
        {
            player.flags |= (FREEZE_FLAG | QUICK_TURN_FLAG);
            player.temp_angle = ML_ANG_128_F16;
			return;
        }
		#endif

		accel = joyset->turn_accel;

		if ( (MOUSE_BUTTONS & MouseRight) && !(PREV_MOUSE_BUTTONS & MouseRight) )  // action check
		{
			ml_line_t ray_line;
			block_tpp iter;
			frac16 ray_x = PLAYER_WX;
			frac16 ray_y = PLAYER_WZ;
			cast_ray(&ray_x, &ray_y, player.thing->pov.angles[Y_AXIS], MAX_SPECIAL_BLOCK_SCAN);

			ray_line.x1 = PLAYER_WX;
			ray_line.y1 = PLAYER_WZ;
			ray_line.x2 = ray_x;
			ray_line.y2 = ray_y;

			iter = GET_BLOCKQUEUE_ITER();

			while (iter)
			{
				if ((*iter)->linedef_count > 0)
				{
					uint32 i;
					linedef_tp ldef;

					for (i = 0; i < (*iter)->linedef_count; i++)
					{
						ldef = &CURRENT_MAP->linedefs[(*iter)->linedef_links[i]];

						// check for doors
						if (ldef->front_sector_index > -1)
						{
							if (IS_SECTOR_DOOR(CURRENT_MAP->sectors[ldef->front_sector_index]))
							{
								// door linedef
								ml_line_t ldef_line;
								ldef_line.x1 = ldef->x1;
								ldef_line.y1 = ldef->y1;
								ldef_line.x2 = ldef->x2;
								ldef_line.y2 = ldef->y2;

								if (ml_line_intersect(&ray_line, &ldef_line, TRUE))
								{
									if (ML_GET_SQUARED_DIST(ml_intersect_x, ml_intersect_y, ray_line.x1, ray_line.y1) < LSPECIAL_DISTANCE_F16)
									{								
										open_door(CURRENT_MAP->sectors[ldef->front_sector_index], FALSE, player.thing);										
										break;
									}                                         
								}         
							}						
						}
				
						// check for manually triggered specials
						if (LDEF_SPECIAL(ldef))
						{
							unsigned char special = (unsigned char) LDEF_SPECIAL(ldef);							

							if (IS_LDEF_SPECIAL_VALID(special))
							{
								if (IS_LDEF_SPECIAL_MANUAL(special))
								{						
									ml_line_t ldef_line;
									ldef_line.x1 = ldef->x1;
									ldef_line.y1 = ldef->y1;
									ldef_line.x2 = ldef->x2;
									ldef_line.y2 = ldef->y2;

									if (ml_line_intersect(&ray_line, &ldef_line, TRUE))
									{
										frac16 distance = ML_GET_SQUARED_DIST(ml_intersect_x, ml_intersect_y, ray_line.x1, ray_line.y1);                    
										
										if (distance < LSPECIAL_DISTANCE_F16)
										{								
											do_manual_ldef_special(ldef);								

											// it is possible for the same linedef to get pulled from two different 
											// blocks during the ray scan. we don't want to retrigger anything.
											goto action_over;
										}                                         
									}
								}
								#if DEBUG_MODE
								else
								{
									printf("Ignore auto ldef trigger %d\n", special);
								}
								#endif
							}
							#if DEBUG_MODE
							else
							{
								printf("Invalid manual linedef trigger %d\n", special);
							}
							#endif
						}
					}
				}
				
				iter = traverse_blockqueue(iter); // next
			}	
		}
action_over:
		mdx = DELTA_MOUSE_X;

		if (mdx != 0)
    	{
			// reuse mdx to save stack space
			player.thing->pov.angles[Y_AXIS] += -MulSF16((mdx << ML_FRACBITS_16), mouse_sensitivity[eng_core.uconfig_sens_slot]);

			while(player.thing->pov.angles[Y_AXIS] < 0 || player.thing->pov.angles[Y_AXIS] >= ML_MAX_ANGLES_F16)
				ml_clamp_angle(&player.thing->pov.angles[Y_AXIS]);
		}		
					
		ml_angle_to_vector(forwardv, player.thing->pov.angles[Y_AXIS]);
		ml_angle_to_vector(rightv, player.thing->pov.angles[Y_AXIS] - ML_ANG_64_F16);
		
		// find heading vector 

		if (JOY_BUTTONS & ControlUp) // move check
		{
			heading[X_AXIS] += forwardv[X_AXIS];
			heading[Y_AXIS] += forwardv[Y_AXIS];						
		}
		else if (JOY_BUTTONS & ControlDown)
		{
			heading[X_AXIS] += -forwardv[X_AXIS];
			heading[Y_AXIS] += -forwardv[Y_AXIS];	
		}

		if (JOY_BUTTONS & ControlRight)
		{
			heading[X_AXIS] += rightv[X_AXIS];
			heading[Y_AXIS] += rightv[Y_AXIS];

			if (!IS_FLAG_SET(eng_core.flags, ENG_DISABLE_BOB))
			{
				player.thing->pov.angles[Z_AXIS] -= joyset->tilt_accel;
				if (player.thing->pov.angles[Z_AXIS] < -joyset->max_tilt)
					player.thing->pov.angles[Z_AXIS] = -joyset->max_tilt;
			}
		}
		else 
		{
			if (player.thing->pov.angles[Z_AXIS] < 0)
			{
				player.thing->pov.angles[Z_AXIS] += joyset->tilt_accel;

				if (player.thing->pov.angles[Z_AXIS] > 0)
					player.thing->pov.angles[Z_AXIS] = 0;
			}
		}
		
		if (JOY_BUTTONS & ControlLeft)
		{
			heading[X_AXIS] += -rightv[X_AXIS];
			heading[Y_AXIS] += -rightv[Y_AXIS];

			if (!IS_FLAG_SET(eng_core.flags, ENG_DISABLE_BOB))
			{
				player.thing->pov.angles[Z_AXIS] += joyset->tilt_accel;

				if (player.thing->pov.angles[Z_AXIS] > joyset->max_tilt)
					player.thing->pov.angles[Z_AXIS] = joyset->max_tilt;
			}
		}
		else 
		{
			if (player.thing->pov.angles[Z_AXIS] > 0)
			{
				player.thing->pov.angles[Z_AXIS] -= joyset->tilt_accel;

				if (player.thing->pov.angles[Z_AXIS] < 0)
					player.thing->pov.angles[Z_AXIS] = 0;
			}
		}
		
		// check if player is trying to move
		if (JOY_BUTTONS & (ControlUp|ControlDown|ControlLeft|ControlRight))
		{
			// accelerate
			heading[X_AXIS] = MulSF16(heading[X_AXIS], joyset->move_accel);
			heading[Y_AXIS] = MulSF16(heading[Y_AXIS], joyset->move_accel);
			update_velocity(player.thing, heading, joyset->max_move_speed);

			add_noise(joyset->noise);			

			if (!IS_FLAG_SET(eng_core.flags, ENG_DISABLE_BOB))
			{
				player.cam_bob_angle += CAM_BOBBLE_INC_F16;
				player.gun_bob_angle += GUN_BOBBLE_INC_F16;
				player.gun_sway_angle += GUN_SWAY_INC_F16;

				ml_clamp_angle(&player.cam_bob_angle);
				ml_clamp_angle(&player.gun_bob_angle);
				ml_clamp_angle(&player.gun_sway_angle);
			}
		}

		if (player.thing->velocity[X_AXIS] != 0 || player.thing->velocity[Z_AXIS] != 0) // this is never zero?
		{
			move_thing(player.thing);			

			drag[X_AXIS] = MulSF16(joyset->move_drag, player.thing->velocity[X_AXIS]);
			drag[Y_AXIS] = MulSF16(joyset->move_drag, player.thing->velocity[Z_AXIS]);

			update_velocity(player.thing, drag, joyset->max_move_speed);

			if (ML_ABS_VALUE(player.thing->velocity[X_AXIS]) <= 10) // rounding errors from drag calcs
				player.thing->velocity[X_AXIS] = 0;

			if (ML_ABS_VALUE(player.thing->velocity[Z_AXIS]) <= 10)
				player.thing->velocity[Z_AXIS] = 0;					
		}			
	}
}

static void do_input_joy(void)
{
	vec2f16 forwardv, rightv;
	vec2f16 heading;
	vec2f16 drag;
	joy_settings_tp joyset;

	joyset = &joy_settings[0];
	
	// check for game map toggle
	if ((JOY_BUTTONS & ControlX) && !(PREV_JOY_BUTTONS & ControlX))
		eng_core.flags ^= ENG_SHOW_MAP;

	// game save
	if ((JOY_BUTTONS & ControlStart) && !(PREV_JOY_BUTTONS & ControlStart))
	{
		// cannot save during map switch
		if (!IS_FLAG_SET(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG))
		{
			run_app_module(apm_save_start, apm_save_update, apm_save_end);
		}
		#if DEBUG_MODE
		else 
		{
			printf("Cannot save game during map switch.\n");
		}
		#endif
	}

	// 180 turn
	if (!(player.flags & FREEZE_FLAG))
	{
		frac16 accel;
		heading[X_AXIS] = 0;
		heading[Y_AXIS] = 0;			

		// 180 quick-turn
		if ((JOY_BUTTONS & ControlB) && (JOY_BUTTONS & ControlDown) && 
			!(PREV_JOY_BUTTONS & ControlDown))
        {
            player.flags |= (FREEZE_FLAG | QUICK_TURN_FLAG);
            player.temp_angle = ML_ANG_128_F16;
			return;
        }
		
		accel = joyset->turn_accel;

		if ( (JOY_BUTTONS & ControlC) && !(PREV_JOY_BUTTONS & ControlC) ) // action check
		{
			ml_line_t ray_line;
			block_tpp iter;
			frac16 ray_x = PLAYER_WX;
			frac16 ray_y = PLAYER_WZ;
			cast_ray(&ray_x, &ray_y, player.thing->pov.angles[Y_AXIS], MAX_SPECIAL_BLOCK_SCAN);

			ray_line.x1 = PLAYER_WX;
			ray_line.y1 = PLAYER_WZ;
			ray_line.x2 = ray_x;
			ray_line.y2 = ray_y;

			iter = GET_BLOCKQUEUE_ITER();

			while (iter)
			{
				if ((*iter)->linedef_count > 0)
				{
					uint32 i;
					linedef_tp ldef;

					for (i = 0; i < (*iter)->linedef_count; i++)
					{
						ldef = &CURRENT_MAP->linedefs[(*iter)->linedef_links[i]];

						// check for doors
						if (ldef->front_sector_index > -1)
						{
							if (IS_SECTOR_DOOR(CURRENT_MAP->sectors[ldef->front_sector_index]))
							{
								// door linedef
								ml_line_t ldef_line;
								ldef_line.x1 = ldef->x1;
								ldef_line.y1 = ldef->y1;
								ldef_line.x2 = ldef->x2;
								ldef_line.y2 = ldef->y2;

								if (ml_line_intersect(&ray_line, &ldef_line, TRUE))
								{
									if (ML_GET_SQUARED_DIST(ml_intersect_x, ml_intersect_y, ray_line.x1, ray_line.y1) < LSPECIAL_DISTANCE_F16)
									{								
										open_door(CURRENT_MAP->sectors[ldef->front_sector_index], FALSE, player.thing);										
										break;
									}                                         
								}         
							}						
						}
				
						// check for manually triggered specials
						if (LDEF_SPECIAL(ldef))
						{
							unsigned char special = (unsigned char) LDEF_SPECIAL(ldef);							

							if (IS_LDEF_SPECIAL_VALID(special))
							{
								if (IS_LDEF_SPECIAL_MANUAL(special))
								{						
									ml_line_t ldef_line;
									ldef_line.x1 = ldef->x1;
									ldef_line.y1 = ldef->y1;
									ldef_line.x2 = ldef->x2;
									ldef_line.y2 = ldef->y2;

									if (ml_line_intersect(&ray_line, &ldef_line, TRUE))
									{
										frac16 distance = ML_GET_SQUARED_DIST(ml_intersect_x, ml_intersect_y, ray_line.x1, ray_line.y1);                    
										
										if (distance < LSPECIAL_DISTANCE_F16)
										{								
											do_manual_ldef_special(ldef);								

											// it is possible for the same linedef to get pulled from two different 
											// blocks during the ray scan. we don't want to retrigger anything.
											goto action_over;
										}                                         
									}
								}
								#if DEBUG_MODE
								else
								{
									printf("Ignore auto ldef trigger %d\n", special);
								}
								#endif
							}
							#if DEBUG_MODE
							else
							{
								printf("Invalid manual linedef trigger %d\n", special);
							}
							#endif
						}
					}
				}
				
				iter = traverse_blockqueue(iter); // next
			}	
		}
action_over:

		if (JOY_BUTTONS & ControlRight) // strafe check
		{
			if (player.thing->turn_velocity >= (joyset->turn_accel>>1))
				accel = accel << 1;
			
			player.thing->turn_velocity -= accel;
			
			if (player.thing->turn_velocity < -joyset->max_turn_speed)
				player.thing->turn_velocity = -joyset->max_turn_speed;

			player.thing->pov.angles[Y_AXIS] += player.thing->turn_velocity;
		}
		else if (JOY_BUTTONS & ControlLeft)
		{
			if (player.thing->turn_velocity <= -(joyset->turn_accel>>1))
				accel = accel << 1;

			player.thing->turn_velocity += accel;

			if (player.thing->turn_velocity > joyset->max_turn_speed)
				player.thing->turn_velocity = joyset->max_turn_speed;

			player.thing->pov.angles[Y_AXIS] += player.thing->turn_velocity;
		}
		else 
		{
			if (player.thing->turn_velocity > 0)
			{
				player.thing->turn_velocity -= joyset->turn_drag;

				if (player.thing->turn_velocity < 0)
					player.thing->turn_velocity = 0;

				player.thing->pov.angles[Y_AXIS] += player.thing->turn_velocity;
			}
			
			if (player.thing->turn_velocity < 0)
			{
				player.thing->turn_velocity += joyset->turn_drag;

				if (player.thing->turn_velocity > 0)
					player.thing->turn_velocity = 0;

				player.thing->pov.angles[Y_AXIS] += player.thing->turn_velocity;
			}
		}

		ml_clamp_angle(&player.thing->pov.angles[Y_AXIS]);		
		
		ml_angle_to_vector(forwardv, player.thing->pov.angles[Y_AXIS]);
		ml_angle_to_vector(rightv, player.thing->pov.angles[Y_AXIS] - ML_ANG_64_F16);
		
		// find heading vector 

		if (JOY_BUTTONS & ControlUp) // move check
		{
			heading[X_AXIS] += forwardv[X_AXIS];
			heading[Y_AXIS] += forwardv[Y_AXIS];						
		}
		else if (JOY_BUTTONS & ControlDown)
		{
			heading[X_AXIS] += -forwardv[X_AXIS];
			heading[Y_AXIS] += -forwardv[Y_AXIS];	
		}

		if (JOY_BUTTONS & ControlRightShift)
		{
			heading[X_AXIS] += rightv[X_AXIS];
			heading[Y_AXIS] += rightv[Y_AXIS];

			if (!IS_FLAG_SET(eng_core.flags, ENG_DISABLE_BOB))
			{
				player.thing->pov.angles[Z_AXIS] -= joyset->tilt_accel;
				if (player.thing->pov.angles[Z_AXIS] < -joyset->max_tilt)
					player.thing->pov.angles[Z_AXIS] = -joyset->max_tilt;
			}
		}
		else 
		{
			if (player.thing->pov.angles[Z_AXIS] < 0)
			{
				player.thing->pov.angles[Z_AXIS] += joyset->tilt_accel;

				if (player.thing->pov.angles[Z_AXIS] > 0)
					player.thing->pov.angles[Z_AXIS] = 0;
			}
		}
		
		if (JOY_BUTTONS & ControlLeftShift)
		{
			heading[X_AXIS] += -rightv[X_AXIS];
			heading[Y_AXIS] += -rightv[Y_AXIS];

			if (!IS_FLAG_SET(eng_core.flags, ENG_DISABLE_BOB))
			{
				player.thing->pov.angles[Z_AXIS] += joyset->tilt_accel;

				if (player.thing->pov.angles[Z_AXIS] > joyset->max_tilt)
					player.thing->pov.angles[Z_AXIS] = joyset->max_tilt;
			}
		}
		else 
		{
			if (player.thing->pov.angles[Z_AXIS] > 0)
			{
				player.thing->pov.angles[Z_AXIS] -= joyset->tilt_accel;

				if (player.thing->pov.angles[Z_AXIS] < 0)
					player.thing->pov.angles[Z_AXIS] = 0;
			}
		}
		
		// check if player is trying to move
		if (JOY_BUTTONS & (ControlUp|ControlDown|ControlLeftShift|ControlRightShift))
		{
			// accelerate
			heading[X_AXIS] = MulSF16(heading[X_AXIS], joyset->move_accel);
			heading[Y_AXIS] = MulSF16(heading[Y_AXIS], joyset->move_accel);
			update_velocity(player.thing, heading, joyset->max_move_speed);

			add_noise(joyset->noise);

			#if 0
			if (!(player.flags & SWIM_FLAG))
			{
				player.cam_bob_angle += CAM_BOBBLE_INC_F16;
				player.gun_bob_angle += GUN_BOBBLE_INC_F16;
				player.gun_sway_angle += GUN_SWAY_INC_F16;
			}
			else 
			{
				player.cam_bob_angle = 0;
				player.gun_bob_angle += (GUN_BOBBLE_INC_F16 >> 1);
				player.gun_sway_angle += (GUN_SWAY_INC_F16 >> 1);
			}
			#endif

			if (!IS_FLAG_SET(eng_core.flags, ENG_DISABLE_BOB))
			{
				player.cam_bob_angle += CAM_BOBBLE_INC_F16;
				player.gun_bob_angle += GUN_BOBBLE_INC_F16;
				player.gun_sway_angle += GUN_SWAY_INC_F16;

				ml_clamp_angle(&player.cam_bob_angle);
				ml_clamp_angle(&player.gun_bob_angle);
				ml_clamp_angle(&player.gun_sway_angle);
			}
		}

		if (player.thing->velocity[X_AXIS] != 0 || player.thing->velocity[Z_AXIS] != 0) // this is never zero?
		{
			move_thing(player.thing);			

			drag[X_AXIS] = MulSF16(joyset->move_drag, player.thing->velocity[X_AXIS]);
			drag[Y_AXIS] = MulSF16(joyset->move_drag, player.thing->velocity[Z_AXIS]);

			update_velocity(player.thing, drag, joyset->max_move_speed);

			if (ML_ABS_VALUE(player.thing->velocity[X_AXIS]) <= 10) // rounding errors from drag calcs
				player.thing->velocity[X_AXIS] = 0;

			if (ML_ABS_VALUE(player.thing->velocity[Z_AXIS]) <= 10)
				player.thing->velocity[Z_AXIS] = 0;					
		}			
	}	
}

int32 apm_game_start(void)
{	
	map_thread_flags = 0;
	amp_value = music_amplitudes[eng_core.uconfig_amp_slot];

	GAMEDATA_CLEAR();	

	CLEAR_FLAGS(eng_core.flags);

	eng_core.noise_level = 0;
	eng_core.frame_counter = 0;
	eng_core.map_state.flags = 0;
	
	#if GOD_MODE
		SET_FLAG(eng_core.flags, ENG_GOD_MODE_FLAG);
	#endif	

	if (!IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_CAM_BOB))
		SET_FLAG(eng_core.flags, ENG_DISABLE_BOB);

	if (eng_core.launch_mode == LAUNCH_PREV_GAME)
	{
		#if DEBUG_MODE
			printf("Loading prior game from NVRAM\n");
		#endif

		gd_load_game();

		// check for eng flag restoration
		if (gamedb->eng_rflags)
		{
			#if DEBUG_MODE
				printf("Restore eng flags %d\n", gamedb->eng_rflags);
			#endif

			// for now we only support one flag to restore (skybox)
			if (gamedb->eng_rflags & ENG_VIS_SKYBOX_FLAG)
			{
				#if DEBUG_MODE
					printf("Restore skybox\n");
				#endif

				SET_FLAG(eng_core.flags, ENG_VIS_SKYBOX_FLAG);					
			}
			else 
			{
				gamedb->eng_rflags = 0; // wipe
			}				
		}
	}

	UNSET_FLAG(eng_core.flags, ENG_QUIT);
	UNSET_FLAG(eng_core.flags, ENG_CUSTOM_FLAG);
	UNSET_FLAG(eng_core.flags, ENG_SHOW_MAP);

	init_static_gobj_pool();

	m_load_start();

	init_game_rend();

	init_player();

	load_game_sounds();

	init_hud(); // what costs 32KB of RAM here IF I'm loading a game?

	// camera 

	RESET_CAM(&camera);
	SET_CAM_POV(&camera, &player.thing->pov);

	init_weapons();

	// you can override sector special handlers
	// set_sector_special_cb(POOL_SS, dummy);	
	
	thing_startup(CURRENT_MAP);

	// start music
    // play_new_song("Assets/Maps/Song01", 1);

	init_map_canvas();

	// write initial save file to nvram
	if (eng_core.launch_mode == LAUNCH_NEW_GAME)
	{
		#if DEBUG_MODE
			printf("First write of new game to NVRAM.\n");
		#endif
		gd_check_cheats();
		gd_save_game();
	}
	
	start_music_playback(CURRENT_MAP->map_num); // maps will not load without music playback, logic is intermixed
	
	muzzle_flash = 0;
	muzzle_flash_ticks = 0;

	// set input handler
	if (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_MOUSE))
		do_input_ptr = do_input_joy_mouse;
	else 
		do_input_ptr = do_input_joy;

	#if DEBUG_MODE
 		dump_settings();
		dump_mem();
	#endif 

    return(0);
}

int32 apm_game_update(void)
{	
	gobj_tp thing;

	if (IS_THING_ALIVE(player.thing))
	{
		do_input_ptr();

		if (player.flags & QUICK_TURN_FLAG)
			pl_quick_turn();
	}	

	update_doors();		

	update_lifts();

    update_hud_effects();

	update_specials();
	
	// camera "bobble" when not swimming
	#if 0
	if (!(player.flags & SWIM_FLAG))
		camera.pos_offset[Y_AXIS] = (ml_sin_lut[(player.cam_bob_angle >> ML_FRACBITS_16)] * CAM_BOBBLE_SCALE_F16) >> ML_FRACBITS_16;
	#endif 

	camera.pos_offset[Y_AXIS] = (ml_sin_lut[(player.cam_bob_angle >> ML_FRACBITS_16)] * CAM_BOBBLE_SCALE_F16) >> ML_FRACBITS_16;

    // update hud
	hud_items[HUD_ITEM_ARMOR].controller();
	hud_items[HUD_ITEM_HEALTH].controller();
	hud_items[HUD_ITEM_KEYS].controller();
	hud_items[HUD_ITEM_AMMO].controller();
	
    // check for specials
	if (player.thing->special.seg)
        do_auto_ldef_special(player.thing);
	
	PLAYER_SECTOR_INDEX = find_sector(player.thing, CURRENT_MAP);
	
	#if 0
	if (PLAYER_SECTOR_INDEX < 0)
	{
		// try one more time using a global search
		// this can happen if the player crosses sectors right on the corner
		PLAYER_SECTOR_INDEX = -1;
		PLAYER_SECTOR_INDEX = find_sector(player.thing, CURRENT_MAP);
	}
	#endif 

    if (PLAYER_SECTOR_INDEX > -1)
	{
    	apply_gravity(player.thing);			
	}
	else 
	{
		printf("Error, can't find player sector x/z %d %d!\n", (PLAYER_WX*16)>>16, (PLAYER_WZ*16)>>16);	
	}

	// handle player weapon behavior
	if (IS_THING_ALIVE(player.thing))
    {
		if (player.weapon_state)
		{
			if (player.weapon_state->action)
				player.weapon_state->action(NULL);
		}
	}	

	update_player(); // handle player behavior

	if (IS_FLAG_SET(eng_core.flags, ENG_QUIT))
		goto end_game_update; // stop now

	// update things that are already awake
	thing = CURRENT_MAP->gobj_head;

	while (thing)
	{
		// if skip is unset, and global is set, update thing
		if ( IS_FLAG_SET(thing->flags, GO_GLOBAL_UP_FLAG) && !(IS_FLAG_SET(thing->flags, GO_SKIP_FLAG)) )
			update_thing(thing);
		
		thing = thing->next;
	}

    update_effects();

	update_texture_ani();

//begin_code_profile();
   	build_scene();
//end_code_profile();

    if (eng_core.noise_level > 0)
    {
        eng_core.noise_level--;

        if (eng_core.noise_level < 0)
            eng_core.noise_level = 0;
    }

    if (eng_core.flags & ENG_VIS_SKYBOX_FLAG)
    {
        if (player.thing)
            update_skybox();
    }

    update_sounds(); 

	if (rend_count) draw_cels();
	
	DisplayScreen(CURR_SCREEN_ITEM, 0);
	eng_core.sc->sc_CurrentScreen = 1 - eng_core.sc->sc_CurrentScreen;

    #if SHOW_FPS
    {
        char tstring[24];

        eng_core.fps++;

        if (GetCurrentSignals() & eng_core.fps_sig)
        {
            WaitSignal(eng_core.fps_sig);		

            sprintf(tstring, "%d", /*rend_count*/eng_core.fps);
            
            UpdateTextInCel(fps_tcel, TRUE, tstring);

            eng_core.fps = 0;
        }
    }
    #endif
    
	update_post_specials();
	
	// wait here for map sync load?
	if (IS_FLAG_SET(eng_core.map_state.flags, WORLD_TELEPORT_FLAG))
		wait_pit();

	// post frame logic
	if (IS_FLAG_SET(eng_core.map_state.flags, NEXT_MAP_READY_FLAG))
	{
		// ensure we didn't cancel out 
		if (!(IS_FLAG_SET(eng_core.map_state.flags, CANCEL_MAP_SWITCH_FLAG)))
		{
			int32 block_index;

			// is this necessary?
			unlink_block_thing(player.thing);  

			// swap map
			eng_core.map_state.active_map_index = 1 - eng_core.map_state.active_map_index;
			eng_core.map_state.current_map = eng_core.map_state.maps[eng_core.map_state.active_map_index];	

// is this necessary?
//if (!find_a_thing(CURRENT_MAP, GO_PLAYER))
//{
			m_add_gobj(player.thing, CURRENT_MAP);
//}			
			// find sector
			PLAYER_SECTOR_INDEX = -1; // force a rescan by default to find player
			PLAYER_SECTOR_INDEX = find_sector(player.thing, CURRENT_MAP);
			THING_WY(player.thing) = CURRENT_MAP->sectors[PLAYER_SECTOR_INDEX]->floor_height;

			// is this necessary?
			clear_static_things(); // clear things that are map specific like wall/bullet particles
			
			// update blockmap
			block_index = world_to_blockmap(THING_WX(player.thing), THING_WZ(player.thing), CURRENT_MAP);

			if (block_index > -1)
				link_block_thing(player.thing, &CURRENT_MAP->blockmap.blocks[block_index]);
			else
				printf("Error. NEXT_MAP_READY XZ out of blockmap bounds. %dx%d %d\n", THING_WX(player.thing), THING_WZ(player.thing), block_index);

			#if DEBUG_MODE 
				printf("Map swap occurred to %d\n", eng_core.map_state.active_map_index);
			#endif
	
			thing_startup(CURRENT_MAP);
	
			init_map_canvas();

			#if DEBUG_MODE
 				dump_mem();
			#endif 
		}
		// else, cancel out as the player moved back across the special
		// at least the map is buffered in case they cross back over
		UNSET_FLAG(eng_core.map_state.flags, CANCEL_MAP_SWITCH_FLAG);
		UNSET_FLAG(eng_core.map_state.flags, NEXT_MAP_READY_FLAG);
		UNSET_FLAG(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG);
		
		// SET_FLAG(map_thread_flags, FADE_IN);		
		amp_value = music_amplitudes[eng_core.uconfig_amp_slot];
		start_music_playback(CURRENT_MAP->map_num);
	}	

	#if DEBUG_MODE 
		if (eng_core.map_state.mem_regions[eng_core.map_state.active_map_index]->bytes_used >= MAP_MEM_BYTES)
			printf("Error: mem region bytes used > MAP_MEM_BYTES\n");
	#endif 

end_game_update: // label to bypass game logic once game is to restart
	if (IS_FLAG_SET(eng_core.flags, ENG_QUIT))
		return(1); // this will force a break in the app module loop

    return(0); // normal return, game still in progress
}

int32 apm_game_end(void) 
{
	term_static_gobj_pool();
	term_player();
	unload_sfx();
	term_hud();
	free_mem_regions();
	ScavengeMem();	
	restore_vdl_cluts();
	
	return(0); 
}
