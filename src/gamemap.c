#include "matinicus.h"

/* private --------------------------------------------------------------------------- */

static unsigned char *cel_source;

// 8 pixels per byte
static unsigned char pixel_bit_masks[8] = 
{
    0x7F,   // pixel 0 - 01111111
    0xBF,   // pixel 1 - 10111111
    0xDF,   // pixel 2 - 11011111
    0xEF,   // pixel 3 - 11101111
    0xF7,   // pixel 4 - 11110111
    0xFB,   // pixel 5 - 11111011
    0xFD,   // pixel 6 - 11111101
    0xFE    // pixel 7 - 11111110
};

static void put_pixel(int32 x, int32 y)
{    
    // unsigned char *cel_source = (unsigned char*) map_canvas->ccb_SourcePtr;    
    unsigned char *work_ptr = cel_source;
    unsigned char source_bit_offset; // 8 pixels per byte
    uint32 pos;

    if ((uint32)x >= CANVAS_W || (uint32)y >= CANVAS_H)
    {
        printf("Error. put_pixel(). xy %d %d\n", x, y);
        return;
    }

    // pos = y * 320 + x;
    pos = (y << 8) + (y << 6) + x;

    work_ptr += pos >> 3; // divide it all by 8
    source_bit_offset = pos & 7; // pos % 8;

    *work_ptr &= pixel_bit_masks[source_bit_offset]; // set to zero, zero = color pixel
}

static void draw_h_line(int32 begin_x, int32 begin_y, int32 end_x)
{
    int32 step = (begin_x < end_x) ? 1 : -1;

    do 
    {
        // plot at begin_x / begin_y
        put_pixel(begin_x, begin_y);
    } while( (begin_x += step) != end_x + step );
}

static void draw_v_line(int32 begin_x, int32 begin_y, int32 end_y)
{
    int32 step = (begin_y < end_y) ? 1 : -1;

    do 
    {
        put_pixel(begin_x, begin_y);
    } while( (begin_y += step) != end_y + step );
}

static void draw_line_dda(int32 x1, int32 y1, int32 x2, int32 y2)
{
    int32 i;
    frac16 dx = (x2 - x1) << ML_FRACBITS_16;
    frac16 dy = (y2 - y1) << ML_FRACBITS_16;
    frac16 px = x1 << ML_FRACBITS_16;
    frac16 py = y1 << ML_FRACBITS_16;
    frac16 xInc;
    frac16 yInc;
    frac16 temp;
    frac16 steps;

    if (ML_ABS_VALUE(dx) > ML_ABS_VALUE(dy))
    {
        // more horizontal than vertical

        steps = dx;

        if (x1 > x2)
        {
            // swap
            temp = x1;
            x1 = x2;
            x2 = temp;
            xInc = -1 << ML_FRACBITS_16;
            yInc = DivSF16(-dy, steps);
        }
        else
        {
            xInc = 1 << ML_FRACBITS_16;
            yInc = DivSF16(dy, steps);
        }

        for (i = x1; i <= x2; i++)
        {
            put_pixel(px >> ML_FRACBITS_16, py >> ML_FRACBITS_16);

            px += xInc;
            py += yInc;
        }
    }
    else
    {
        // more vertical than horizontal

        steps = dy;

        if (y1 > y2)
        {
            // swap
            temp = y1;
            y1 = y2;
            y2 = temp;
            xInc = DivSF16(-dx, steps);
            yInc = -1 << ML_FRACBITS_16;
        }
        else
        {
            xInc = DivSF16(dx, steps);
            yInc = 1 << ML_FRACBITS_16;
        }

        for (i = y1; i <= y2; i++)
        {
            put_pixel(px >> ML_FRACBITS_16, py >> ML_FRACBITS_16);

            px += xInc;
            py += yInc;
        }
    }
}

/* public ---------------------------------------------------------------------------- */

CCB *player_icon;
CCB *map_canvas;

void update_map_canvas(sector_tp sector)
{    
    uint32 i;
    linedef_tp ldef;
    frac16 x1, y1;
    frac16 x2, y2;
    frac16 mx = CURRENT_MAP->map_center_x;
    frac16 my = CURRENT_MAP->map_center_y;
    // char map_name_buffer[32];

    // for (i = 0; i < CURRENT_MAP->linedef_count; i++)            
    for (i = 0; i < sector->linedef_count; i++)
    {
        ldef = &CURRENT_MAP->linedefs[sector->linedef_links[i]];
        // ldef = &CURRENT_MAP->linedefs[i];

        if (!IS_LDEF_TWOSIDED(ldef)/* || LDEF_SPECIAL(ldef)*/) // skip twosided lines
        {
            x1 = (ldef->x1 - mx) >> ML_FRACBITS_16;
            y1 = -(ldef->y1 - my) >> ML_FRACBITS_16;
            x2 = (ldef->x2 - mx) >> ML_FRACBITS_16;
            y2 = -(ldef->y2 - my) >> ML_FRACBITS_16;

            //x1 = x1 + 159;
            //y1 = y1 + 119;
            //x2 = x2 + 159;
            //y2 = y2 + 119;

            x1 = x1 + CANVAS_CX_M1;
            y1 = y1 + CANVAS_CY_M1;
            x2 = x2 + CANVAS_CX_M1;
            y2 = y2 + CANVAS_CY_M1;

            if (x1 == x2)
                draw_v_line(x1, y1, y2);
            else if (y1 == y2)
                draw_h_line(x1, y1, x2);
            else 
                draw_line_dda(x1, y1, x2, y2); // arbitrary lines
        }
    }

    SET_FLAG(sector->flags, SEC_FLAG_SEEN); // for renderer

    // ++CURRENT_MAP->visit_count;

    // sprintf(map_name_buffer, "%s: %d", CURRENT_MAP->map_name, CURRENT_MAP->visit_count * 100 / CURRENT_MAP->sector_count);
    // UpdateTextInCel(map_name_tcel, TRUE, map_name_buffer);
}

void init_map_canvas(void)
{
    uint32 i;
    // char map_name_buffer[24];
    // unsigned char *seen_ptr;
    // unsigned char fine_offset;
    // unsigned char mask;    

    cel_source = (unsigned char*) map_canvas->ccb_SourcePtr;   

    // clear map canvas
    // bits set to 1 are skipped during render for this cel
    memset((void*)map_canvas->ccb_SourcePtr, -1, CANVAS_BYTES);

    // restore what has been seen thus far
    for (i = 0; i < CURRENT_MAP->sector_count; i++)
    {
        // I replaced this with single statement below
        // look at commented out implementation to better understand what is happening
        #if 0
        seen_ptr = (unsigned char*) gamedb.seen_sectors[CURRENT_MAP->map_num];
        seen_ptr += i >> 3;         // divide by 8
        fine_offset = i & (8-1);    // faster way, same as n % 8

        mask = ~pixel_bit_masks[fine_offset];

        if ((*seen_ptr) & mask)
            update_map_canvas(CURRENT_MAP->sectors[i]);
        #endif   

        if ( *(((unsigned char*)gamedb->seen_sectors[CURRENT_MAP->map_num]) + (i >> 3)) & ~pixel_bit_masks[i & (8-1)] )
        {
            update_map_canvas(CURRENT_MAP->sectors[i]);
        }
    }

    //sprintf(map_name_buffer, "%s: %d", CURRENT_MAP->map_name, (CURRENT_MAP->visit_count / CURRENT_MAP->sector_count));
    UpdateTextInCel(map_name_tcel, TRUE, CURRENT_MAP->map_name);
}

// 2d rotation formula:
// rot_x = x * cos(theta) - y * sin(theta)
// rot_y = y * cos(theta) + x * sin(theta)
void rotate_map_canvas(void)
{
    // int32 i;
	frac16 new_x;
    frac16 new_y;

    // use LUT if needed
    frac16 cs = CosF16(player.thing->pov.angles[Y_AXIS] - ML_ANG_64_F16);
    frac16 sn = SinF16(player.thing->pov.angles[Y_AXIS] - ML_ANG_64_F16);
	frac16 pivot_x = CANVAS_CX;
	frac16 pivot_y = CANVAS_CY;
	Point points[4];

    // reuse to save stack usage
    new_x = map_canvas->ccb_XPos >> ML_FRACBITS_16;
    new_y = map_canvas->ccb_YPos >> ML_FRACBITS_16;

	points[0].pt_X = new_x - pivot_x;
	points[0].pt_Y = new_y - pivot_y;

	points[1].pt_X = new_x + CANVAS_W_M1 - pivot_x;
	points[1].pt_Y = new_y - pivot_y;
	
	points[2].pt_X = new_x + CANVAS_W_M1 - pivot_x;
	points[2].pt_Y = new_y + CANVAS_H_M1 - pivot_y;
	
	points[3].pt_X = new_x - pivot_x;
	points[3].pt_Y = new_y + CANVAS_H_M1 - pivot_y;
	
    /*
    for (i = 0; i < 4; ++i)
    {
        new_x = (points[i].pt_X * cs) - (points[i].pt_Y * sn);
        new_y = (points[i].pt_Y * cs) + (points[i].pt_X * sn);
		points[i].pt_X = (new_x >> ML_FRACBITS_16) + pivot_x;
		points[i].pt_Y = (new_y >> ML_FRACBITS_16) + pivot_y;
    }
    */

    // unrolling loop for micro optimization
	
    new_x = (points[0].pt_X * cs) - (points[0].pt_Y * sn);
    new_y = (points[0].pt_Y * cs) + (points[0].pt_X * sn);
    points[0].pt_X = (new_x >> ML_FRACBITS_16) + pivot_x;
    points[0].pt_Y = (new_y >> ML_FRACBITS_16) + pivot_y;

    new_x = (points[1].pt_X * cs) - (points[1].pt_Y * sn);
    new_y = (points[1].pt_Y * cs) + (points[1].pt_X * sn);
    points[1].pt_X = (new_x >> ML_FRACBITS_16) + pivot_x;
    points[1].pt_Y = (new_y >> ML_FRACBITS_16) + pivot_y;

    new_x = (points[2].pt_X * cs) - (points[2].pt_Y * sn);
    new_y = (points[2].pt_Y * cs) + (points[2].pt_X * sn);
    points[2].pt_X = (new_x >> ML_FRACBITS_16) + pivot_x;
    points[2].pt_Y = (new_y >> ML_FRACBITS_16) + pivot_y;

    new_x = (points[3].pt_X * cs) - (points[3].pt_Y * sn);
    new_y = (points[3].pt_Y * cs) + (points[3].pt_X * sn);
    points[3].pt_X = (new_x >> ML_FRACBITS_16) + pivot_x;
    points[3].pt_Y = (new_y >> ML_FRACBITS_16) + pivot_y;

	MapCel(map_canvas, points);
}