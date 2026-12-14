#include "matinicus.h"

#define SLIDER_ANCHOR_X (158 << ML_FRACBITS_16)

// all of the following assets are allocated and released in the title callbacks
// this is to avoid these actions repeating if the user goes back into nested selections
static unsigned char *main_bg;          // background in title screen
static CCB *main_bg_pal;
static CCB *cursor_cel;                 // selector icon on title screen
static CCB *main_cel_list;
static TextCel *selected_char_tcel;     // cel showing single characters at a time, as player cycles through the alphabet
static TextCel *username_tcel;          // cel showing the current selected save filename
static CCB *newgame_cel_list;
static CCB *load_game_cel_list;
static CCB *options_cel_list;
static TextCel *prev_save_tcels[MAX_SAVEFILES];
static savefile_t savefile_list[MAX_SAVEFILES];
static unsigned char cursor_index = 0;

// ================================================== UTIL ==================================================

static void refresh_savefiles(void)
{
    gd_get_savefile_meta(savefile_list);
}

static void refresh_save_list(void)
{
    unsigned char i;

    refresh_savefiles();

    for (i = 0; i < MAX_SAVEFILES; i++)
    {
        SKIP_CEL(prev_save_tcels[i]->tc_CCB);

        if (savefile_list[i].abs_path[0] != '\0')
        {        
            // valid entry
            UpdateTextInCel(prev_save_tcels[i], TRUE, savefile_list[i].display_name);
            UNSKIP_CEL(prev_save_tcels[i]->tc_CCB);
        }
    }

    cursor_index = 0;
}

// ============================================= OPTIONS SCREEN =============================================

enum 
{
    OP_MUSIC = 0,
    OP_MOUSE,
    OP_SENS,
    OP_DIFF,
    OP_BOB,
    OP_MAX
};

static frac16 options_y[OP_MAX] = {
    91 << ML_FRACBITS_16,
    105 << ML_FRACBITS_16, 
    119 << ML_FRACBITS_16,
    132 << ML_FRACBITS_16,
    147 << ML_FRACBITS_16
};

static frac16 prior_cursor_x;
static CCB *prior_cursor_neighbor;
static GrafCon gcon_enabled;

static int32 apm_options_start(void)
{
    prior_cursor_x = cursor_cel->ccb_XPos;
    prior_cursor_neighbor = cursor_cel->ccb_NextPtr;

    LINK_CEL(cursor_cel, options_cel_list);
    cursor_cel->ccb_XPos = 56 << ML_FRACBITS_16;
    cursor_index = 0;

    SetFGPen(&gcon_enabled, MakeRGB15(0,31,0));
    return(0);
}

static int32 apm_options_update(void)
{
    Rect enabled_rect;
    CCB *slider_cel_music = options_cel_list->ccb_NextPtr;
    CCB *slider_cel_sens = options_cel_list->ccb_NextPtr->ccb_NextPtr;

    // return to main menu
    if ((JOY_BUTTONS & ControlX) && !(PREV_JOY_BUTTONS & ControlX))
        return(1);

    // browse options
    if ((JOY_BUTTONS & ControlDown) && !(PREV_JOY_BUTTONS & ControlDown))
    {
        ++cursor_index;

        if (cursor_index >= OP_MAX)
            cursor_index = 0;
    }
    else if ((JOY_BUTTONS & ControlUp) && !(PREV_JOY_BUTTONS & ControlUp))
    {
        if (cursor_index == 0)
            cursor_index = OP_MAX - 1;
        else 
            --cursor_index;
    }

    if (JOY_BUTTONS & (ControlLeft|ControlRight))
    {
        if (cursor_index == OP_MUSIC)
        {
            if ((JOY_BUTTONS & ControlLeft) && !(PREV_JOY_BUTTONS & ControlLeft))
            {
                if (eng_core.uconfig_amp_slot - 1 >= 0)
                    update_gen_amp(eng_core.uconfig_amp_slot - 1);
            }
            else if ((JOY_BUTTONS & ControlRight) && !(PREV_JOY_BUTTONS & ControlRight))
            {
                if (eng_core.uconfig_amp_slot + 1 < MAX_MUSIC_AMP_OPTIONS) 
                    update_gen_amp(eng_core.uconfig_amp_slot + 1);
            }
        }
        else if (cursor_index == OP_SENS)
        {
            if ((JOY_BUTTONS & ControlLeft) && !(PREV_JOY_BUTTONS & ControlLeft))
            {
                if (--eng_core.uconfig_sens_slot < 0)
                    eng_core.uconfig_sens_slot = 0;                
            }
            else if ((JOY_BUTTONS & ControlRight) && !(PREV_JOY_BUTTONS & ControlRight))
            {
                if (++eng_core.uconfig_sens_slot >= MAX_MOUSE_SENS_OPTIONS) 
                    eng_core.uconfig_sens_slot = MAX_MOUSE_SENS_OPTIONS - 1;                
            }           
        }
    }

    // toggle options
    if ( (JOY_BUTTONS & (ControlA|ControlB|ControlC|ControlStart)) && 
        !(PREV_JOY_BUTTONS & (ControlA|ControlB|ControlC|ControlStart)))
    {
        switch(cursor_index)
        {
            case OP_MOUSE: eng_core.uconfig_flags ^= OPT_ENABLE_MOUSE; break;
            case OP_DIFF: eng_core.uconfig_flags ^= OPT_ENABLE_EASY; break;
            case OP_BOB: eng_core.uconfig_flags ^= OPT_ENABLE_CAM_BOB; break;
            default: break; // ignore
        }          
    }
    
    cursor_cel->ccb_YPos = options_y[cursor_index];

    // update slider positions
    slider_cel_music->ccb_XPos = SLIDER_ANCHOR_X + ((eng_core.uconfig_amp_slot * 10) << ML_FRACBITS_16) - ML_ONE_F16;
    slider_cel_sens->ccb_XPos = SLIDER_ANCHOR_X + ((eng_core.uconfig_sens_slot * 10) << ML_FRACBITS_16) - ML_ONE_F16;

    // update display
    if (IS_PAL_REGION())
    {
        LINK_CEL(main_bg_pal, cursor_cel);
        DrawCels(CURR_SCREEN_BITMAP_ITEM, main_bg_pal);
        WaitVBL(eng_core.vbl, 1);
    }
    else // NTSC
    {
        CopyVRAMPages(eng_core.sport, CURR_SCREEN_BITMAP_BUFFER, main_bg, eng_core.sc->sc_NumBitmapPages, -1);
        DrawCels(CURR_SCREEN_BITMAP_ITEM, cursor_cel);
    }

    if (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_EASY))
    {        
        enabled_rect.rect_XLeft = (options_cel_list->ccb_XPos >> ML_FRACBITS_16) + 157;
        enabled_rect.rect_YTop = (options_cel_list->ccb_YPos >> ML_FRACBITS_16) + 46;
        enabled_rect.rect_XRight = enabled_rect.rect_XLeft + 4;
        enabled_rect.rect_YBottom = enabled_rect.rect_YTop + 4;
        FillRect(CURR_SCREEN_BITMAP_ITEM, &gcon_enabled, &enabled_rect);
    }

    if (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_MOUSE))
    {        
        enabled_rect.rect_XLeft = (options_cel_list->ccb_XPos >> ML_FRACBITS_16) + 157;
        enabled_rect.rect_YTop = (options_cel_list->ccb_YPos >> ML_FRACBITS_16) + 17;
        enabled_rect.rect_XRight = enabled_rect.rect_XLeft + 4;
        enabled_rect.rect_YBottom = enabled_rect.rect_YTop + 4;
        FillRect(CURR_SCREEN_BITMAP_ITEM, &gcon_enabled, &enabled_rect);
    }    

    if (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_CAM_BOB))
    {
        enabled_rect.rect_XLeft = (options_cel_list->ccb_XPos >> ML_FRACBITS_16) + 157;
        enabled_rect.rect_YTop = (options_cel_list->ccb_YPos >> ML_FRACBITS_16) + 60;
        enabled_rect.rect_XRight = enabled_rect.rect_XLeft + 4;
        enabled_rect.rect_YBottom = enabled_rect.rect_YTop + 4;
        FillRect(CURR_SCREEN_BITMAP_ITEM, &gcon_enabled, &enabled_rect);
    }

    DisplayScreen(CURR_SCREEN_ITEM, 0);
    eng_core.sc->sc_CurrentScreen = 1 - eng_core.sc->sc_CurrentScreen;

    return(0);
}

static int32 apm_options_end(void)
{
    cursor_cel->ccb_XPos = prior_cursor_x;
    LINK_CEL(cursor_cel, prior_cursor_neighbor);
    cursor_index = 0; 
    return(0);
}

// ============================================ LOAD GAME SCREEN ============================================

static int32 apm_load_start(void)
{
    CCB *temp;

    prior_cursor_x = cursor_cel->ccb_XPos;
    prior_cursor_neighbor = cursor_cel->ccb_NextPtr;
    cursor_cel->ccb_XPos = 65 << ML_FRACBITS_16;
    cursor_index = 0;
    LINK_CEL(cursor_cel, load_game_cel_list);

    temp = get_cel_at(load_game_cel_list, 2);

    SKIP_CEL(temp);
    UNLAST_CEL(temp);
    LINK_CEL(temp, prev_save_tcels[0]->tc_CCB);
    LAST_CEL(prev_save_tcels[MAX_SAVEFILES-1]->tc_CCB);

    refresh_save_list();
    return(0);
}

static int32 apm_load_update(void)
{
    // controls are different depending on if the confirm dialog is displayed or not
    CCB *confirm_cel = get_cel_at(load_game_cel_list, 2);

    if (IS_FLAG_SET(confirm_cel->ccb_Flags, CCB_SKIP))
    {
        // browse saves
        if ((JOY_BUTTONS & ControlDown) && !(PREV_JOY_BUTTONS & ControlDown))
        {
            ++cursor_index;

            if (cursor_index >= MAX_SAVEFILES)
                cursor_index = 0;
        }
        else if ((JOY_BUTTONS & ControlUp) && !(PREV_JOY_BUTTONS & ControlUp))
        {
            if (cursor_index == 0)
                cursor_index = MAX_SAVEFILES - 1;
            else 
                --cursor_index;
        }

        // launch game
        if ((JOY_BUTTONS & ControlStart) && !(PREV_JOY_BUTTONS & ControlStart))
        {
            if (savefile_list[cursor_index].abs_path[0] != '\0')
            {
                #if DEBUG_MODE 
                    printf("Load game %s\n", savefile_list[cursor_index].abs_path);
                #endif 

                strcpy(eng_core.nvram_filename, savefile_list[cursor_index].abs_path);
                eng_core.nvram_len = strlen(savefile_list[cursor_index].abs_path);
                eng_core.launch_mode = LAUNCH_PREV_GAME;
                return(1);
            }
        }

        // return to main menu
        if ((JOY_BUTTONS & ControlX) && !(PREV_JOY_BUTTONS & ControlX))
            return(1);

        // delete game
        if ((JOY_BUTTONS & ControlLeftShift) && !(PREV_JOY_BUTTONS & ControlLeftShift))
        {
            if (savefile_list[cursor_index].abs_path[0] != '\0')
                UNSKIP_CEL(confirm_cel);
        }
    }
    else 
    {   // confirmation dialog is displayed
        // return
        if ((JOY_BUTTONS & ControlX) && !(PREV_JOY_BUTTONS & ControlX))
        {
            SKIP_CEL(confirm_cel);
        }

        // delete game
        if ((JOY_BUTTONS & ControlStart) && !(PREV_JOY_BUTTONS & ControlStart))
        {
            if (savefile_list[cursor_index].abs_path[0] != '\0')
            {
                gd_delete_game(&savefile_list[cursor_index]);            
                savefile_list[cursor_index].abs_path[0] = '\0';
                UpdateTextInCel(prev_save_tcels[cursor_index], TRUE, "");
                refresh_save_list();
                SKIP_CEL(confirm_cel);
            }
        }
    }

    cursor_cel->ccb_YPos = prev_save_tcels[cursor_index]->tc_CCB->ccb_YPos + (3 << ML_FRACBITS_16);

    // update display
    load_game_cel_list->ccb_NextPtr->ccb_YPos = prev_save_tcels[cursor_index]->tc_CCB->ccb_YPos - (3 << ML_FRACBITS_16);    
    
    if (IS_PAL_REGION())
    {
        LINK_CEL(main_bg_pal, cursor_cel);
        DrawCels(CURR_SCREEN_BITMAP_ITEM, main_bg_pal);
        WaitVBL(eng_core.vbl, 1);
    }
    else // NTSC
    {
        CopyVRAMPages(eng_core.sport, CURR_SCREEN_BITMAP_BUFFER, main_bg, eng_core.sc->sc_NumBitmapPages, -1);
        DrawCels(CURR_SCREEN_BITMAP_ITEM, cursor_cel);
    }

    DisplayScreen(CURR_SCREEN_ITEM, 0);
    eng_core.sc->sc_CurrentScreen = 1 - eng_core.sc->sc_CurrentScreen;

    return(0);
}

static int32 apm_load_end(void)
{
    CCB *temp;

    cursor_cel->ccb_XPos = prior_cursor_x;
    LINK_CEL(cursor_cel, prior_cursor_neighbor);
    cursor_index = 0;

    temp = get_cel_at(load_game_cel_list, 2);
    temp->ccb_NextPtr = NULL;
    LAST_CEL(temp);

    return(0);
}

// ============================================= NEW GAME SCREEN ============================================

static char selected_char; // selected character
static char username[MAX_SAVEFILE_USER_LEN+1];
static char username_len;

// create visual of current selected character
static void update_char_display(void)
{
    char temp_string[2];
    temp_string[0] = selected_char;
    temp_string[1] = '\0';
    UpdateTextInCel(selected_char_tcel, TRUE, temp_string);
}

// there must be room for a save file
// otherwise, launch nvram manager
static int32 apm_newgame_start(void)
{
    UNLAST_CEL(newgame_cel_list->ccb_NextPtr);
    SKIP_CEL(newgame_cel_list->ccb_NextPtr);
    LINK_CEL(newgame_cel_list->ccb_NextPtr, selected_char_tcel->tc_CCB);

    LINK_CEL(selected_char_tcel->tc_CCB, username_tcel->tc_CCB);
    UNLAST_CEL(selected_char_tcel->tc_CCB);
    LAST_CEL(username_tcel->tc_CCB);

    UpdateTextInCel(username_tcel, TRUE, ""); // wipe it   

    // wipe previous filename
    eng_core.nvram_filename[0] = '\0';
    eng_core.nvram_len = 0;
    username[0] = '\0';
    username_len = 0;

    // begin new filename
    selected_char = 'A';
    update_char_display();

    return(0);
}

// capture user's save name
// save file = 'terminus-<name><num>'
static int32 apm_newgame_update(void)
{
    // clear prior warnings
    if (JOY_BUTTONS && !PREV_JOY_BUTTONS)
        SKIP_CEL(newgame_cel_list->ccb_NextPtr);

    // check for letter switch
    if ((JOY_BUTTONS & ControlRight) && !(PREV_JOY_BUTTONS & ControlRight))
    {
        if (selected_char + 1 <= 'Z')
            ++selected_char;
        else 
            selected_char = 'A'; // wrap around
        
        update_char_display();
    }
    else if ((JOY_BUTTONS & ControlLeft) && !(PREV_JOY_BUTTONS & ControlLeft))
    {
        if (selected_char - 1 >= 'A')
            --selected_char;
        else 
            selected_char = 'Z'; // wrap around

        update_char_display();
    }

    // check for filename update

    if ((JOY_BUTTONS & ControlA) && !(PREV_JOY_BUTTONS & ControlA))
    {
        if (username_len + 1 < MAX_SAVEFILE_USER_LEN)
        {
            username[username_len++] = selected_char;
            username[username_len] = '\0';

            UpdateTextInCel(username_tcel, TRUE, username);           
        }
    }

    // check for edits
    if ((JOY_BUTTONS & ControlC) && !(PREV_JOY_BUTTONS & ControlC))
    {
        if (username_len > 0)
        {
            username[username_len-1] = '\0';
            UpdateTextInCel(username_tcel, TRUE, username);
            --username_len;
        }        
    }

    // check if user wants to go back to title screen
    if ((JOY_BUTTONS & ControlX) && !(PREV_JOY_BUTTONS & ControlX))
       return(1);

    // check if user wants to start the game
    if ((JOY_BUTTONS & ControlStart) && !(PREV_JOY_BUTTONS & ControlStart))
    {
        if (username_len > 0)
        {
            gd_gen_save_filename(eng_core.nvram_filename, username);
            eng_core.nvram_len = strlen(eng_core.nvram_filename);

            if (gd_mem_check())
            {                
                eng_core.launch_mode = LAUNCH_NEW_GAME;
                eng_core.start_map_num = START_MAP_NUM;
                return(1);
            }
            else 
            {
                // handle error, not enough memory
                #if DEBUG_MODE
                    printf("Error. Not enough memory to save new game file!\n");
                #endif 

                UNSKIP_CEL(newgame_cel_list->ccb_NextPtr);
            }            
        }        
    }

    // update display
    if (IS_PAL_REGION())
    {
        LINK_CEL(main_bg_pal, newgame_cel_list);
        DrawCels(CURR_SCREEN_BITMAP_ITEM, main_bg_pal);
        WaitVBL(eng_core.vbl, 1);
    }
    else // NTSC
    {
        CopyVRAMPages(eng_core.sport, CURR_SCREEN_BITMAP_BUFFER, main_bg, eng_core.sc->sc_NumBitmapPages, -1);
        DrawCels(CURR_SCREEN_BITMAP_ITEM, newgame_cel_list);
    }

    DisplayScreen(CURR_SCREEN_ITEM, 0);
    eng_core.sc->sc_CurrentScreen = 1 - eng_core.sc->sc_CurrentScreen;

    return(0);
}

static int32 apm_newgame_end(void) 
{ 
    newgame_cel_list->ccb_NextPtr->ccb_NextPtr = NULL;
    selected_char_tcel->tc_CCB->ccb_NextPtr = NULL;
    username_tcel->tc_CCB->ccb_NextPtr = NULL;
    LAST_CEL(newgame_cel_list->ccb_NextPtr);
    LAST_CEL(selected_char_tcel->tc_CCB);
    LAST_CEL(username_tcel->tc_CCB);

    return(0); 
}

// ========================================= MAIN GAME TITLE SCREEN =========================================

typedef struct 
{
    frac16 screen_y;
    app_mod_start start_cb;
    app_mod_update update_cb;
    app_mod_end end_cb;
} selection_t;

enum 
{
    TITLE_NEW_GAME = 0,
    TITLE_LOAD_GAME,
    TITLE_OPTIONS,
    TITLE_MAX_SELECTIONS
};

static selection_t title_selections[TITLE_MAX_SELECTIONS] = 
{
    {111 << ML_FRACBITS_16, apm_newgame_start, apm_newgame_update, apm_newgame_end},
    {132 << ML_FRACBITS_16, apm_load_start, apm_load_update, apm_load_end},
    {151 << ML_FRACBITS_16, apm_options_start, apm_options_update, apm_options_end}
};

int32 apm_title_start(void)
{
    unsigned char i;

    lock_disc_drive();

    if (IS_PAL_REGION())
    {
        main_bg_pal = (CCB*) LoadCel("Assets/Title/MainBGPAL.cel", MEMTYPE_CEL);  
        main_bg_pal->ccb_HDX = 2 << 20;
        main_bg_pal->ccb_VDY = 2 << 16;
        UNLAST_CEL(main_bg_pal);

        #if DEBUG_MODE
            printf("Loading PAL background\n");
        #endif
    }
    else 
    {
        main_bg = (unsigned char*) LoadImage("Assets/Title/MainBG.imag", NULL, NULL, eng_core.sc);

        #if DEBUG_MODE
            printf("Loading NTSC background\n");
        #endif
    }
    
    main_cel_list = LoadCel("Assets/Title/MainCelList.cel", MEMTYPE_CEL);
    main_cel_list->ccb_XPos = 112 << ML_FRACBITS_16;
    main_cel_list->ccb_YPos = 108 << ML_FRACBITS_16;
    main_cel_list->ccb_NextPtr->ccb_XPos = 115 << ML_FRACBITS_16;
    main_cel_list->ccb_NextPtr->ccb_YPos = 59 << ML_FRACBITS_16;
    SKIP_CEL(main_cel_list->ccb_NextPtr); // warning dialog

    cursor_cel = LoadCel("Assets/Title/Cursor.cel", MEMTYPE_CEL);    
    LINK_CEL(cursor_cel, main_cel_list);
    UNLAST_CEL(cursor_cel);
    
    // new game screen ------------------------------------------------------------

    // 2x cels
    newgame_cel_list = LoadCel("Assets/Title/NewGameCelList.cel", MEMTYPE_CEL);
    newgame_cel_list->ccb_XPos = 89 << ML_FRACBITS_16;
    newgame_cel_list->ccb_YPos = 105 << ML_FRACBITS_16;
    newgame_cel_list->ccb_NextPtr->ccb_XPos = 115 << ML_FRACBITS_16;
    newgame_cel_list->ccb_NextPtr->ccb_YPos = 52 << ML_FRACBITS_16;
    LAST_CEL(newgame_cel_list->ccb_NextPtr);

    selected_char_tcel = CreateTextCel(eng_core.font_desc, TC_FORMAT_LEFT_JUSTIFY, 0, 0);
    selected_char_tcel->tc_CCB->ccb_HDX = 2359296;
    selected_char_tcel->tc_CCB->ccb_VDY = 147456;
    selected_char_tcel->tc_CCB->ccb_XPos = 148 << ML_FRACBITS_16;
    selected_char_tcel->tc_CCB->ccb_YPos = 102 << ML_FRACBITS_16;
    SetTextCelColor(selected_char_tcel, 0, MakeRGB15Pair(31,11,6));

    username_tcel = CreateTextCel(eng_core.font_desc, TC_FORMAT_LEFT_JUSTIFY, 0, 0);
    username_tcel->tc_CCB->ccb_HDX = 1310720;
    username_tcel->tc_CCB->ccb_VDY = 81920;
    username_tcel->tc_CCB->ccb_XPos = 99 << ML_FRACBITS_16;
    username_tcel->tc_CCB->ccb_YPos = 160 << ML_FRACBITS_16;
    SetTextCelColor(username_tcel, 0, MakeRGB15Pair(31,11,6));    
    
    // load game screen -----------------------------------------------------------

    // 3x cels
    load_game_cel_list = LoadCel("Assets/Title/LoadCelList.cel", MEMTYPE_CEL);
    load_game_cel_list->ccb_XPos = 89 << ML_FRACBITS_16;
    load_game_cel_list->ccb_YPos = 94 << ML_FRACBITS_16;
    load_game_cel_list->ccb_NextPtr->ccb_XPos = 89 << ML_FRACBITS_16;
    load_game_cel_list->ccb_NextPtr->ccb_NextPtr->ccb_XPos = 115 << ML_FRACBITS_16;
    load_game_cel_list->ccb_NextPtr->ccb_NextPtr->ccb_YPos = 48 << ML_FRACBITS_16;

    for (i = 0; i < MAX_SAVEFILES; i++)
    {
        prev_save_tcels[i] = CreateTextCel(eng_core.font_desc, TC_FORMAT_LEFT_JUSTIFY, 0, 0);
        prev_save_tcels[i]->tc_CCB->ccb_XPos = 94 << ML_FRACBITS_16;
        prev_save_tcels[i]->tc_CCB->ccb_YPos = (97 + ((int32)i) * 23) << ML_FRACBITS_16;
        prev_save_tcels[i]->tc_CCB->ccb_HDX = 1310720;
        prev_save_tcels[i]->tc_CCB->ccb_VDY = 81920;
        SetTextCelColor(prev_save_tcels[i], 0, MakeRGB15Pair(31,11,6));

        SKIP_CEL(prev_save_tcels[i]->tc_CCB);
        UNLAST_CEL(prev_save_tcels[i]->tc_CCB);

        if (i > 0)
            LINK_CEL(prev_save_tcels[i-1]->tc_CCB, prev_save_tcels[i]->tc_CCB);
    }

    // options screen -------------------------------------------------------------

    // 3x cels, background, music slider, and mouse sens slider
    options_cel_list = LoadCel("Assets/Title/OptionsCelList.cel", MEMTYPE_CEL);
    options_cel_list->ccb_XPos = 78 << ML_FRACBITS_16;
    options_cel_list->ccb_YPos = 90 << ML_FRACBITS_16;   
    options_cel_list->ccb_NextPtr->ccb_XPos = SLIDER_ANCHOR_X;
    options_cel_list->ccb_NextPtr->ccb_YPos = 91 << ML_FRACBITS_16;
    options_cel_list->ccb_NextPtr->ccb_NextPtr->ccb_XPos = SLIDER_ANCHOR_X;
    options_cel_list->ccb_NextPtr->ccb_NextPtr->ccb_YPos = 120 << ML_FRACBITS_16;
    LAST_CEL(options_cel_list->ccb_NextPtr->ccb_NextPtr);    

    unlock_disc_drive();

    cursor_index = 0;

    eng_core.launch_mode = LAUNCH_UNDEFINED;

    // start title music
    play_gen_music("Assets/Maps/Song00", FALSE); // run until we abort

    #if DEBUG_MODE
        dump_mem();
    #endif

    return(0);
}

int32 apm_title_update(void)
{
    // clear prior warnings
    if (JOY_BUTTONS && !PREV_JOY_BUTTONS)
        SKIP_CEL(main_cel_list->ccb_NextPtr);

    // update main selection
    if ((JOY_BUTTONS & ControlDown) && !(PREV_JOY_BUTTONS & ControlDown))
    {
        ++cursor_index;

        if (cursor_index >= TITLE_MAX_SELECTIONS)
            cursor_index = 0;                  
    }
    else if ((JOY_BUTTONS & ControlUp) && !(PREV_JOY_BUTTONS & ControlUp))
    {
        if (cursor_index == 0)
            cursor_index = TITLE_MAX_SELECTIONS - 1;
        else 
            --cursor_index;
    }    

    // main item selection action
    if ( (JOY_BUTTONS & (ControlA|ControlB|ControlC|ControlStart)) && 
        !(PREV_JOY_BUTTONS & (ControlA|ControlB|ControlC|ControlStart)))
    {
        // if newgame is selected, check if we reached max save files
        if (cursor_index == TITLE_NEW_GAME)
        {
            refresh_savefiles();

            if (savefile_list[MAX_SAVEFILES-1].abs_path[0] != '\0')
            {
                UNSKIP_CEL(main_cel_list->ccb_NextPtr);
                goto end_title_action;
            }
        }

        run_app_module(title_selections[cursor_index].start_cb, title_selections[cursor_index].update_cb, title_selections[cursor_index].end_cb);

        if (eng_core.launch_mode != LAUNCH_UNDEFINED)
            return(1);

        cursor_index = TITLE_NEW_GAME;
        UNLAST_CEL(cursor_cel);        
    }
end_title_action:

    cursor_cel->ccb_XPos = 95 << 16;
    
    cursor_cel->ccb_YPos = title_selections[cursor_index].screen_y;

    // update display
    if (IS_PAL_REGION())
    {
        LINK_CEL(main_bg_pal, cursor_cel);
        DrawCels(CURR_SCREEN_BITMAP_ITEM, main_bg_pal);
        WaitVBL(eng_core.vbl, 1);
    }
    else // NTSC
    {
        CopyVRAMPages(eng_core.sport, CURR_SCREEN_BITMAP_BUFFER, main_bg, eng_core.sc->sc_NumBitmapPages, -1);
        DrawCels(CURR_SCREEN_BITMAP_ITEM, cursor_cel);
    }

    DisplayScreen(CURR_SCREEN_ITEM, 0);
    eng_core.sc->sc_CurrentScreen = 1 - eng_core.sc->sc_CurrentScreen;

    return(0);
}

int32 apm_title_end(void)
{    
    unsigned char i;

    fade_to_black(120);

    if (IS_PAL_REGION())
    {
        UnloadCel(main_bg_pal);

        #if DEBUG_MODE
            printf("Freeing PAL background\n");
        #endif
    }
    else // NTSC
    {
        UnloadImage(main_bg);    

        #if DEBUG_MODE
            printf("Freeing NTSC background\n");
        #endif
    }
        
    cursor_cel->ccb_NextPtr = NULL;
    LAST_CEL(cursor_cel);
    UnloadCel(cursor_cel);

    UnloadCel(main_cel_list);
    UnloadCel(newgame_cel_list);  
    UnloadCel(load_game_cel_list);
    UnloadCel(options_cel_list);    

    DeleteTextCel(selected_char_tcel);
    DeleteTextCel(username_tcel);

    for (i = 0; i < MAX_SAVEFILES; i++)
        DeleteTextCel(prev_save_tcels[i]);    

    stop_gen_music();

    ScavengeMem();
    
    #if DEBUG_MODE
        printf("Title cleanup finished. Starting game.\n");
    #endif

    return(0);
}