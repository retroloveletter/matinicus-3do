#include "matinicus.h"

// 3DO dependencies
#include "celutils.h"

#define MAX_BLOOD_SPLATTER 6
#define BLOOD_SPLATTER_PATH "Assets/HUD/Splatter.cel"
#define TRANS_TABLE_SIZE 5
#define TRANS_TICK_DELAY 12

static uint32 trans_table[TRANS_TABLE_SIZE] = 
{
    0x15801580, // 3 (darkest)
    0x1f801f80, // 2 
    0xE800E80,  // 1 
    0x1800180,  // 1/2
    0x2800280   // 1/4 (lightest)
};

typedef struct 
{
    CCB *cel;
    int32 tick;
    uint32 trans_index;
} bsplatter_t, *bsplatter_tp;

static bsplatter_t bsplatter[MAX_BLOOD_SPLATTER] = {0};

static uint32 splat_count = 0;

// public 

CCB *splatter_head = NULL;
CCB *splatter_tail = NULL;
CCB *save_hud;
TextCel *map_name_tcel = NULL;
load_icon_t load_icon;
CCB *clear_cel_list;
CCB *clear_cel_list_end;
CCB *pal_border;

void splat(void)
{
    // find free slot
    int32 i;

    i = MAX_BLOOD_SPLATTER;

    while (--i > -1)
    {
        if (bsplatter[i].cel->ccb_Flags & CCB_SKIP)
        {
            // found free slot
            bsplatter_tp bsptr = &bsplatter[i];
            CCB *cel = bsptr->cel; // avoid pointer chaining
            unsigned char rand_val;

            // get random placement
            rand_val = GET_RAND_NUM(&rand_index);
            cel->ccb_XPos = (rand_val % (SCREEN_WIDTH - cel->ccb_Width)) << 16;
            rand_val = GET_RAND_NUM(&rand_index);
            cel->ccb_YPos = (rand_val % (SCREEN_HEIGHT - cel->ccb_Height)) << 16;
            UNSKIP_CEL(cel);

            bsplatter[i].trans_index = 0; // darkest
            cel->ccb_PIXC = trans_table[bsplatter[i].trans_index]; 

            bsplatter[i].tick = TRANS_TICK_DELAY;
            ++splat_count;
            break;
        }
    }
}

void update_hud_effects(void)
{
    if (splat_count > 0)
    {
        int32 i, j;

        for (i = MAX_BLOOD_SPLATTER-1, j = splat_count; i > -1 && j > 0; i--)
        {
            if (!(bsplatter[i].cel->ccb_Flags & CCB_SKIP))
            {
                --bsplatter[i].tick;
                
                if (bsplatter[i].tick <= 0)
                {
                    if (bsplatter[i].trans_index + 1 >= TRANS_TABLE_SIZE)
                    {
                        // we are done..
                        SKIP_CEL(bsplatter[i].cel);
                        --splat_count;
                    }
                    else 
                    {
                        // shade down and reset tick
                        bsplatter[i].tick = TRANS_TICK_DELAY;
                        ++bsplatter[i].trans_index;
                        bsplatter[i].cel->ccb_PIXC = trans_table[bsplatter[i].trans_index]; 
                    }
                }

                --j;
            }
        }     
    }
}

void init_hud_item(hud_item_tp item, void(*callable)(void))
{
    item->list_size = 0;
    item->head_cel = NULL;
    item->tail_cel = NULL;
    item->controller = callable;
    item->redraw = TRUE;
}

// ensure this is ONLY called after semaphore locks optical disk drive
void add_hud_view(hud_item_tp item, char *path, int32 x, int32 y)
{
    CCB *ccb = (CCB*) LoadCel(path, MEMTYPE_CEL);
    ccb->ccb_XPos = x << 16;
    ccb->ccb_YPos = y << 16;
    UNLAST_CEL(ccb);
    UNSKIP_CEL(ccb);
    ccb->ccb_NextPtr = NULL;

    if (!item->head_cel)
    {
        item->head_cel = ccb;
        item->tail_cel = ccb;
    }
    else 
    {
        item->tail_cel->ccb_NextPtr = ccb;
        item->tail_cel = ccb;
    }

    ++item->list_size;
}

CelData *og_source_ptr;
CCB *digits;
CCB tens_place;

static void init_ammo_controller(void)
{
    // set up the tens place
	// the ones place will be the head cel
	// also clamp the cels so that only a single digit can be seen at a time
	digits = hud_items[HUD_ITEM_AMMO].head_cel;     // ones place	
	digits->ccb_Flags &= ~CCB_BGND;                 // black is transparent
	og_source_ptr = digits->ccb_SourcePtr;          // back up

    digits->ccb_Width = 9;
    digits->ccb_XPos = 151 << 16;
    digits->ccb_YPos = 207 << 16;

    // copy over to tens place
    // we could load digits again, but this saves memory as we point to the same source data
    tens_place.ccb_SourcePtr = digits->ccb_SourcePtr;
    tens_place.ccb_PLUTPtr = digits->ccb_PLUTPtr;
    tens_place.ccb_PRE0 = digits->ccb_PRE0;
    tens_place.ccb_PRE1 = digits->ccb_PRE1;
    tens_place.ccb_Flags = digits->ccb_Flags;
    tens_place.ccb_Width = digits->ccb_Width;
    tens_place.ccb_Height = digits->ccb_Height;
    tens_place.ccb_PIXC = digits->ccb_PIXC;
    tens_place.ccb_VDX = digits->ccb_VDX;
    tens_place.ccb_VDY = digits->ccb_VDY;
    tens_place.ccb_HDX = digits->ccb_HDX;
    tens_place.ccb_HDY = digits->ccb_HDY;
    tens_place.ccb_HDDX = digits->ccb_HDDX;
    tens_place.ccb_HDDY = digits->ccb_HDDY;		
    tens_place.ccb_XPos = 161 << 16;
    tens_place.ccb_YPos = 207 << 16;
    tens_place.ccb_NextPtr = NULL;

    hud_items[HUD_ITEM_AMMO].head_cel->ccb_NextPtr = &tens_place;
    hud_items[HUD_ITEM_AMMO].tail_cel = &tens_place;

    SKIP_CEL(hud_items[HUD_ITEM_AMMO].head_cel);
    SKIP_CEL(hud_items[HUD_ITEM_AMMO].tail_cel);
}

void ammo_controller(void)
{
    if (hud_items[HUD_ITEM_AMMO].redraw)
    {
        CCB *head_cel = hud_items[HUD_ITEM_AMMO].head_cel; // save some typing and reduce pointer operations
        CCB *tail_cel = hud_items[HUD_ITEM_AMMO].tail_cel;

        if (!(weapon_info[player.weapon_type].flags & WI_FLAG_MELEE) && player.weapon_type != W_DETONATOR)
        {
            int32 ones, tens;
            int32 offset;
            uint32 *sptr;

            #if DEBUG_MODE 
                ASSERT(weapon_info[player.weapon_type].ammo_type_ptr != NULL, "ammo_type_ptr is NULL!");
            #endif 
            
            if (*weapon_info[player.weapon_type].ammo_type_ptr < 10)
            {
                ones = 0;
                tens = *weapon_info[player.weapon_type].ammo_type_ptr;
            }
            else 
            {
                ones = *weapon_info[player.weapon_type].ammo_type_ptr / 10;
                tens = *weapon_info[player.weapon_type].ammo_type_ptr % 10;
            }
            
            head_cel->ccb_SourcePtr = og_source_ptr; // reset 1s place
            tail_cel->ccb_SourcePtr = og_source_ptr; // reset 10s place

            if (ones > 0)
            {
                offset = ones << 3; // ones * 8 (for width)

                // adjust source pointer
                sptr = (uint32*) head_cel->ccb_SourcePtr;
                sptr += (offset >> 3); // 8 pixels per word
                head_cel->ccb_SourcePtr = (CelData*) sptr;
                // calc skip x, reuse var
                offset = offset % 8; // 8 pixels per word
                head_cel->ccb_PRE0 = (head_cel->ccb_PRE0 & 0xF0FFFFFF) | (offset << 24);
                head_cel->ccb_PRE1 = (head_cel->ccb_PRE1 & 0xFFFFF800) | (8 + offset - 1); // minus 1 per docs
            }
            else 
            {
                head_cel->ccb_PRE0 = (head_cel->ccb_PRE0 & 0xF0FFFFFF);
                head_cel->ccb_PRE1 = (head_cel->ccb_PRE1 & 0xFFFFF800) | (7 /*8 - 1*/); // 8 minus 1 per docs
            }
            
            if (tens > 0)
            {
                offset = tens << 3; // tens * 8 (for width)

                // adjust source pointer
                sptr = (uint32*) tail_cel->ccb_SourcePtr;
                sptr += (offset >> 3); // 8 pixels per word
                tail_cel->ccb_SourcePtr = (CelData*) sptr;
                 // calc skip x, reuse var
                offset = offset % 8; // 8 pixels per word
                tail_cel->ccb_PRE0 = (tail_cel->ccb_PRE0 & 0xF0FFFFFF) | (offset << 24);
                tail_cel->ccb_PRE1 = (tail_cel->ccb_PRE1 & 0xFFFFF800) | (8 + offset - 1); // minus 1 per docs		
            }
            else 
            {
                tail_cel->ccb_PRE0 = (tail_cel->ccb_PRE0 & 0xF0FFFFFF);
                tail_cel->ccb_PRE1 = (tail_cel->ccb_PRE1 & 0xFFFFF800) | (7 /*8 - 1*/); // 8 minus 1 per docs
            }

            UNSKIP_CEL(head_cel);
            UNSKIP_CEL(tail_cel);
        }
        else 
        {
            SKIP_CEL(head_cel);
            SKIP_CEL(tail_cel);
        }

        hud_items[HUD_ITEM_AMMO].redraw = FALSE;
    }
}

void keys_controller(void)
{
	// key masks are in powers of 2 and stored in player's inventory uint32 var
	// red (1), blue (2), yellow (4), purple (8)
	if (hud_items[HUD_ITEM_KEYS].redraw)
	{
		uint32 j = 1;
		CCB *cel = hud_items[HUD_ITEM_KEYS].head_cel->ccb_NextPtr; // first cel is the background

		do
		{
			if (player.inventory_items & j)
			{
				// on
				UNSKIP_CEL(cel);
			}
			else 
			{
				// off
				SKIP_CEL(cel);
			}
			
			cel = cel->ccb_NextPtr;
			j <<= 1;
		} while(j <= PL_ITEM_PURPLE_KEY_MASK);		

        hud_items[HUD_ITEM_KEYS].redraw = FALSE;
	}
}

void health_controller(void)
{
	if (hud_items[HUD_ITEM_HEALTH].redraw)
	{
		frac16 scale;
        CCB *head_cel = hud_items[HUD_ITEM_HEALTH].head_cel;
        CCB *tail_cel = hud_items[HUD_ITEM_HEALTH].tail_cel;

		// the math below requires some explanation..
		// we are stretching a 1 pixel wide 1bpp bitmap across the health bar
		// a standard way to do this would be health / 100 * bar width
		// however I'm multiplying by the inverse of 1/100 to avoid a divide
		// the 655 magic number is as close as you can get to 1/100 in fixed point 16:16 format
		scale = 655 * (frac16)player.thing->health; // fixed point X standard value = scaled fixed point value
		// scale is currently a value between 0 and 1
		// now we multiply by 48, the magic number representing the max health bar width
		// the result is still 16:16 fixed point, but we need to shift 4 more times to get to 12:20 format
		// HDX requires 12:20, not 16:16
		scale = (scale * 48) << 4;

		head_cel->ccb_VDY = 262144; // 4 << 16 (4 pixels tall)
		head_cel->ccb_HDX = 50331648; // background
		head_cel->ccb_HDY = -12582912;

		if (scale <= 0)
		{
			SET_FLAG(tail_cel->ccb_Flags, CCB_SKIP);
		}
		else 
		{
			tail_cel->ccb_HDX = scale; // foreground
			tail_cel->ccb_HDY = -(scale >> 2); // or divided by 4
			UNSET_FLAG(tail_cel->ccb_Flags, CCB_SKIP);
		}

        hud_items[HUD_ITEM_HEALTH].redraw = FALSE;
	}
}

void armor_controller(void)
{
	if (hud_items[HUD_ITEM_ARMOR].redraw)
	{
		frac16 scale;
        CCB *head_cel = hud_items[HUD_ITEM_ARMOR].head_cel;
        CCB *tail_cel = hud_items[HUD_ITEM_ARMOR].tail_cel;

        scale = 655 * (frac16)player.thing->armor;
		scale = (scale * 48) << 4;
		
		head_cel->ccb_VDY = 262144; // 4 << 16 (4 pixels tall)
		head_cel->ccb_HDX = 50331648;
		head_cel->ccb_HDY = -12582912;

		if (scale <= 0)
		{
			SET_FLAG(tail_cel->ccb_Flags, CCB_SKIP);
		}
		else
		{
			tail_cel->ccb_HDX = scale;
			tail_cel->ccb_HDY = -(scale >> 2);
			UNSET_FLAG(tail_cel->ccb_Flags, CCB_SKIP);
		}

        hud_items[HUD_ITEM_ARMOR].redraw = FALSE;
	}
}

void term_hud(void)
{
    unsigned char i, j;
    CCB *current = NULL;
    CCB *temp = NULL;

    // can't rely on CEL next pointer as terminator, it links to others at runtime

    for (i = 0; i < MAX_HUD_ITEMS; i++)
    {
        current = hud_items[i].head_cel;

        for (j = 0; j < hud_items[i].list_size; j++)
        {
            if (current)
            {
                temp = current;
                current = current->ccb_NextPtr;
                UnloadCel(temp);
                temp = NULL;
            }
            else 
            {
                printf("Error: term_hud() - hud item list size does not match cel data length\n");
            }
        }

        hud_items[i].list_size = 0;
        hud_items[i].head_cel = NULL;
        hud_items[i].tail_cel = NULL;
    }

    UnloadCel(map_canvas);

    UnloadCel(player_icon);

    UnloadCel(clear_cel_list);

    UnloadCel(save_hud);

    UnloadCel(pal_border);

    UnloadCel(load_icon.cel_list);

    // now free blood splatter cels
    ASSERT(splatter_head, "splatter_head undefined");
    splatter_tail->ccb_NextPtr = NULL;
    UnloadCel(splatter_head);
    splatter_head = splatter_tail = NULL;

    DeleteTextCel(map_name_tcel);
    map_name_tcel = NULL;
}

static void init_load_frame(CCB *frame, unsigned char index)
{
    load_icon.lut[index] = frame;
    load_icon.lut[index]->ccb_XPos = 281 << ML_FRACBITS_16;
    load_icon.lut[index]->ccb_YPos = 20 << ML_FRACBITS_16;
    LAST_CEL(load_icon.lut[index]);
}

void init_hud(void)
{
	int32 i;

    lock_disc_drive();

    // background clear cels --------------------------------------------
    clear_cel_list = (CCB*) load_cel("Assets/HUD/Clearcels.cel", MEMTYPE_VRAM);
    
    clear_cel_list_end = clear_cel_list;

    for (i = 0; i < 5; i++)
    {
        clear_cel_list_end->ccb_XPos = (i * 64) << ML_FRACBITS_16;
        clear_cel_list_end->ccb_YPos = 56 << ML_FRACBITS_16;

        if (i + 1 < 5) clear_cel_list_end = clear_cel_list_end->ccb_NextPtr;
    }

    UNLAST_CEL(clear_cel_list_end);

    // screen blood splatter --------------------------------------------
    splatter_head = (CCB*) load_cel(BLOOD_SPLATTER_PATH, MEMTYPE_VRAM);

    i = MAX_BLOOD_SPLATTER;
    
    while (--i > -1)
    {
        bsplatter[i].cel = get_cel_at(splatter_head, i);

        #if DEBUG_MODE 
            if (!bsplatter[i].cel)
                printf("Error: Could not locate cel at %d\n", i);
        #endif
        
        SKIP_CEL(bsplatter[i].cel);
    }
    
    splatter_tail = get_cel_at(splatter_head, MAX_BLOOD_SPLATTER-1);

    LAST_CEL(splatter_tail);

    splat_count = 0;

    // on-screen hud items ----------------------------------------------

	// armor display
	init_hud_item(&hud_items[HUD_ITEM_ARMOR], armor_controller);
	add_hud_view(&hud_items[HUD_ITEM_ARMOR], "Assets/Hud/ArmorBG.cel", 24, 209);
	add_hud_view(&hud_items[HUD_ITEM_ARMOR], "Assets/Hud/ArmorFG.cel", 24, 209);

	// health display
	init_hud_item(&hud_items[HUD_ITEM_HEALTH], health_controller);
	add_hud_view(&hud_items[HUD_ITEM_HEALTH], "Assets/Hud/HealthBG.cel", 24, 216);
	add_hud_view(&hud_items[HUD_ITEM_HEALTH], "Assets/Hud/HealthFG.cel", 24, 216);

	// keys display
	init_hud_item(&hud_items[HUD_ITEM_KEYS], keys_controller);
	add_hud_view(&hud_items[HUD_ITEM_KEYS], "Assets/Hud/KeysBG.cel", 74, 204);
	add_hud_view(&hud_items[HUD_ITEM_KEYS], "Assets/Hud/RedKey.cel", 75, 205);
	add_hud_view(&hud_items[HUD_ITEM_KEYS], "Assets/Hud/BlueKey.cel", 81, 205);
	add_hud_view(&hud_items[HUD_ITEM_KEYS], "Assets/Hud/YellowKey.cel", 87, 205);
	add_hud_view(&hud_items[HUD_ITEM_KEYS], "Assets/Hud/PurpleKey.cel", 93, 205);	

    // ammo display
	init_hud_item(&hud_items[HUD_ITEM_AMMO], ammo_controller);
	add_hud_view(&hud_items[HUD_ITEM_AMMO], "Assets/Hud/Digits.cel", 0, 0);
    init_ammo_controller();
	ammo_controller(); // set up now

    // loading icon
    load_icon.cel_list = (CCB*) LoadCel("Assets/Hud/Load.cel", MEMTYPE_VRAM);
    init_load_frame(load_icon.cel_list, 0);
    init_load_frame(load_icon.cel_list->ccb_NextPtr, 1);
    init_load_frame(load_icon.cel_list->ccb_NextPtr->ccb_NextPtr, 2);
    init_load_frame(load_icon.cel_list->ccb_NextPtr->ccb_NextPtr->ccb_NextPtr, 3);    
    load_icon.index = 0;    

    // final hud prep ---------------------------------------------------

    // link all hud elements together
    for (i = 0; i < MAX_HUD_ITEMS; i++)
    {
        if (i + 1 < MAX_HUD_ITEMS)
            LINK_CEL(hud_items[i].tail_cel, hud_items[i+1].head_cel);
    }

    map_canvas = (CCB*) LoadCel("Assets/Hud/MapCanvas.cel", MEMTYPE_VRAM);
    map_canvas->ccb_Flags &= ~CCB_BGND; // skip black pixels
    map_canvas->ccb_XPos = 0;
    map_canvas->ccb_YPos = 0;
    UNLAST_CEL(map_canvas);

    player_icon = (CCB*) LoadCel("Assets/Hud/PlayerIcon.cel", MEMTYPE_VRAM);
    player_icon->ccb_Flags &= ~CCB_BGND; // skip black pixels
    player_icon->ccb_XPos = (CANVAS_CX - 3) << ML_FRACBITS_16; // slight offset (-3) to center icon
    player_icon->ccb_YPos = (CANVAS_CY - 3) << ML_FRACBITS_16;
    UNLAST_CEL(player_icon);
    
    map_name_tcel = CreateTextCel(eng_core.font_desc, TC_FORMAT_LEFT_JUSTIFY, 102, 18);
    SetTextCelColor(map_name_tcel, 0, MakeRGB15(0,31,0));
    SetTextCelCoords(map_name_tcel, 24 << ML_FRACBITS_16, 18 << ML_FRACBITS_16);
    UNLAST_CEL(map_name_tcel->tc_CCB);

    save_hud = (CCB*) LoadCel("Assets/Hud/Save.cel", MEMTYPE_VRAM);
    LAST_CEL(save_hud);

    pal_border = (CCB*) LoadCel("Assets/Hud/Pal.cel", MEMTYPE_VRAM);
    pal_border->ccb_XPos = 0;
    pal_border->ccb_YPos = 240 << 16;
    pal_border->ccb_HDX = 320 << 20;

    unlock_disc_drive();
}