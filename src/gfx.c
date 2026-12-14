#include "matinicus.h"
#include "maths.h"

void enable_line_sclip(void)
{
	unsigned char i;
	int32 cmask = 1 << 26; // only touch bit 26 (ASCALL on or off)

    if (!eng_core.sc)
        return;

	for (i = 0; i < eng_core.sc->sc_NumScreens; i++)
	{
		if (SetCEControl(eng_core.sc->sc_BitmapItems[i], 0xFFFFFFFF, cmask) != 0)
		{
			// Error
			break;
		}
	}
}

void clip_texture_left(renderable_tp rend_item, CCB *tex, quad_tp quad)
{
	frac16 tex_width = log2_from(tex->ccb_Width);
	frac16 tex_offset = (tex_width * quad->clip_left) >> ML_FRACBITS_16;
	int32 skipx = 0;
	uint32 *source;

	if (tex_offset < 2)
		tex_offset = 2; // min	

	if (tex_offset >= tex_width)
		tex_offset = tex_width - 1; // max

	// adjust source pointer
	source = (uint32*) rend_item->cel.ccb_SourcePtr;
	source += (tex_offset >> 3); // 8 pixels per word
    rend_item->cel.ccb_SourcePtr = (CelData*) source;

	// check for skipx
	if ((skipx = tex_offset % 8))
		rend_item->cel.ccb_PRE0 = rend_item->cel.ccb_PRE0 | (skipx << 24); // no need to clear first, it will be zero

	// set width 
	rend_item->cel.ccb_PRE1 = (rend_item->cel.ccb_PRE1 & 0xFFFFF800) | ((tex_width - tex_offset + skipx) - 1);  // minus 1 per docs

	tex_width = tex_width - tex_offset;
	
	if (tex_width < 2)
		tex_width = 2; // min

	rend_item->cel.ccb_Width = tex_width;
	rend_item->cel.ccb_Height = log2_from(tex->ccb_Height);
}

// much simpler than clipping from the left
void clip_texture_right(renderable_tp rend_item, CCB *tex, quad_tp quad)
{
	frac16 tex_width = log2_from(tex->ccb_Width);
	frac16 tex_offset = (tex_width * quad->clip_right) >> ML_FRACBITS_16;
	frac16 cel_width = tex_width - tex_offset; // need inverse when clipping right

	if (cel_width < 2) 
		cel_width = 2; // min

	// how can this even happen? add it anyway
	if (cel_width > tex_width)
		cel_width = tex_width; // max

	// set width 
	rend_item->cel.ccb_PRE1 = (rend_item->cel.ccb_PRE1 & 0xFFFFF800) | (cel_width - 1); // minus 1 per docs

	rend_item->cel.ccb_Width = cel_width;
	rend_item->cel.ccb_Height = log2_from(tex->ccb_Height);
}

/**
 * @brief This adjusts cel preambles to clip the top of a quad texture. This is generally used for
 * doors that open upwards. It works by analyzing the height of the quad, the height of the texture,
 * and figuring out the clipping point. 
 *
 * The formula used to find the clip point is: 1 / tex_height x (quad_height x 8) x tex_height
 *
 * Explanation: Each engine unit equals 16 UDB units. We get the ratio/scale of the texture, then
 * obtain a value between 0 and 1 to then multiply by the texture height.
 *
 * Only call this if the quad height will be smaller than the texture itself.
 * 
 * @param rend_item 
 * @param tex 
 * @param verts 
 */
void clip_texture_top(renderable_tp rend_item, CCB *tex, vec4f16 *verts)
{
	frac16 tex_width = log2_from(tex->ccb_Width);
	frac16 tex_height = log2_from(tex->ccb_Height); 
	frac16 height_scale;
	frac16 x; // reused to limit local vars

	#if DEBUG_MODE
		if (!tex_height)
		{
			printf("Error: clip_texture_top() log2 from tex height was not found %d\n", tex->ccb_Height);
			dump_cel(tex);
			return;
		}

		if (!tex_width)
		{
			printf("Error: clip_texture_top() log2 from tex width was not found %d\n", tex->ccb_Width);
			dump_cel(tex);
			return;
		}
	#endif

	// height_scale = DivSF16(ML_ONE_F16, (tex_height << ML_FRACBITS_16));

	// a switch to remove need for 64-bit divide
	switch (tex_height)
	{		
		case 32:
		case 64:
			height_scale = 1024;
			x = 4;
			break;		
		case 128:
			height_scale = 512;
			x = 4;
			break;
		default:
			return;
	}

	// quad height in f16 UDB units
	x = (verts[rend_item->quad->vertex_luts[3]][Y_AXIS] - verts[rend_item->quad->vertex_luts[0]][Y_AXIS]) << x;
	
	x = height_scale * (x >> ML_FRACBITS_16);

	// x is now between 0 and 1

	// just in case height is unexpectedly set
	if (x >= ML_ONE_F16)
		return;
	
	x *= tex_height;

	// x is now between 0 and tex height in f16

	// -------------------------------------------------------------------------------------------------

	// don't bother if scale is too small or too large (>= 1 < 64)

	if (x < ML_ONE_F16 || x >= ((tex_height - 1) << ML_FRACBITS_16))
	{	
		rend_item->cel.ccb_Width = log2_from(tex->ccb_Width);
		rend_item->cel.ccb_Height = log2_from(tex->ccb_Height);
	}
	else 
	{
		// clip, x still represents tex height scale f16
		uint32 *source;
		int32 vcnt;

		// set vcnt
		vcnt = (x >> ML_FRACBITS_16) - 1; // minus 1 per preamble spec

		if (vcnt < 0)
			vcnt = 0; // height of 1

		// find starting row
		source = (uint32*) rend_item->cel.ccb_SourcePtr;
		// since we are clipping the top, we need the inverse of our height calculation here
		// e.g., if the scale height is 16 units, we need to skip (64 - 16) rows so that
		// we clip starting from the top

		source += (tex_width * (tex_height - (vcnt+1))) >> 3; // shift right 3 times to divide by 8 pixels per word
		rend_item->cel.ccb_SourcePtr = (CelData*) source;

		rend_item->cel.ccb_PRE0 = SET_CEL_VCNT(rend_item->cel.ccb_PRE0, vcnt);
		
		// I took this conversion from 3DO documentation of FastMapCelInit()
		// rend_item->cel.ccb_Width = -(0x10000/tex_width);
		// rend_item->cel.ccb_Height = 0x10000/(vcnt+1);

		rend_item->cel.ccb_Width = tex_width;
		rend_item->cel.ccb_Height = vcnt+1;
	}
}

/**
 * @brief This adjusts cel preambles to clip the bottom of a quad texture. This is generally used for
 * doors that open upwards. It works by analyzing the height of the quad, the height of the texture,
 * and figuring out the clipping point. 
 *
 * The formula used to find the clip point is: 1 / tex_height x (quad_height x 16) x tex_height
 *
 * Explanation: Each engine unit equals 16 UDB units. We get the ratio/scale of the texture, then
 * obtain a value between 0 and 1 to then multiply by the texture height.
 *
 * Only call this if the quad height will be smaller than the texture itself.
 * 
 * @param rend_item 
 * @param tex 
 * @param verts 
 */
void clip_texture_bot(renderable_tp rend_item, CCB *tex, vec4f16 *verts)
{
	frac16 tex_width = log2_from(tex->ccb_Width);
	frac16 tex_height = log2_from(tex->ccb_Height); 
	frac16 x; // reused to limit local
	frac16 height_scale;	

	#if DEBUG_MODE
		if (!tex_height)
		{
			printf("Error: log2 from tex height was not found %d\n", tex->ccb_Height);
			dump_cel(tex);
			return;
		}

		if (!tex_width)
		{
			printf("Error: log2 from tex width was not found %d\n", tex->ccb_Width);
			dump_cel(tex);
			return;
		}
	#endif 

	// a switch to remove need for 64-bit divide
	switch (tex_height)
	{		
		case 32:
		case 64:
			height_scale = 1024;
			x = 4;
			break;		
		case 128:
			height_scale = 512;
			x = 4;
			break;
		default:
			return;
	}

	// quad height in f16 UDB units

	x = (verts[rend_item->quad->vertex_luts[3]][Y_AXIS] - verts[rend_item->quad->vertex_luts[0]][Y_AXIS]) << x;

	x = height_scale * (x >> ML_FRACBITS_16);

	// x is now between 0 and 1

	// just in case height is unexpectedly set
	if (x >= ML_ONE_F16)
		return;
	
	x *= tex_height;

	// x is now between 0 and tex height in f16

	// -------------------------------------------------------------------------------------------------

	// don't bother if scale is too small or too large (>= 1 < 64)
	if (x < ML_ONE_F16 || x >= ((tex_height - 1) << ML_FRACBITS_16))
	{
		rend_item->cel.ccb_Width = log2_from(tex->ccb_Width);
		rend_item->cel.ccb_Height = log2_from(tex->ccb_Height);
	}
	else 
	{
		// set vcnt
		int32 vcnt = (x >> ML_FRACBITS_16) - 1; // minus 1 for cel engine spec
		
		if (vcnt < 0) 
			vcnt = 0;

		rend_item->cel.ccb_PRE0 = SET_CEL_VCNT(rend_item->cel.ccb_PRE0, vcnt);
		
		// I took this conversion from 3DO documentation of FastMapCelInit()
		// rend_item->cel.ccb_Width = -(0x10000/tex_width);
		// rend_item->cel.ccb_Height = 0x10000/(vcnt+1);

		rend_item->cel.ccb_Width = tex_width;
		rend_item->cel.ccb_Height = vcnt+1;
	}
}

CCB *set_quad_tex(CCB *cel, uint32 frame_num, frac16 z)
{
	CCB *tex = NULL;

	#if MIPMAP
		if (z >= MIPMAP_NEAR_F16 && texture_map[frame_num]->cels[MIPMAP_2])
		{
			tex = texture_map[frame_num]->cels[MIPMAP_2];	
		}			
		else 
		{			
			tex = texture_map[frame_num]->cels[MIPMAP_1];
		}
	#else 
		tex = texture_map[frame_num]->cels[MIPMAP_1];
	#endif
	
	cel->ccb_SourcePtr = tex->ccb_SourcePtr;
	cel->ccb_PLUTPtr = tex->ccb_PLUTPtr;	
// cel->ccb_PLUTPtr = (void*)texture_map[frame_num]->plut_swaps[0];
	cel->ccb_PRE0 = tex->ccb_PRE0;
	cel->ccb_PRE1 = tex->ccb_PRE1;
	cel->ccb_Width = tex->ccb_Width;
	cel->ccb_Height = tex->ccb_Height;		
	cel->ccb_Flags = tex->ccb_Flags & ~CCB_ACCW;
	cel->ccb_PIXC = tex->ccb_PIXC;

	return(tex);
}

bool set_go_sprite(CCB *cel, uint32 frame_num, int32 quantized_dir)
{
    CCB *tex = NULL;
	bool flip = FALSE;

    // it is possible that the quantized cel does not exist
	// this is the case for symmetrical sprites
	// if this happens, grab its mirror and flip it
	// we are checking mip map level 1 (or high res)
	// if high res doesn't exist, mid and low won't	
	if (sprite_textures[frame_num][quantized_dir].cels[MIPMAP_1] == NULL)
	{
		// catch mirror cases
		if (quantized_dir == 1)
			quantized_dir = 7;
		else if (quantized_dir == 2)
			quantized_dir = 6;
		else if (quantized_dir == 3)
			quantized_dir = 5;

		flip = TRUE;

		// if we are still NULL, try to grab the first entry
		// this will happen during enemy melee attacks
		// they will always be facing you when attacking, regardless of quantized value
		if (sprite_textures[frame_num][quantized_dir].cels[MIPMAP_1] == NULL)
		{
			quantized_dir = 0;
			flip = FALSE;
		}		
	}

	tex = sprite_textures[frame_num][quantized_dir].cels[MIPMAP_1];
	
	cel->ccb_SourcePtr = tex->ccb_SourcePtr;
	cel->ccb_PLUTPtr = tex->ccb_PLUTPtr;
	cel->ccb_PRE0 = tex->ccb_PRE0;
	cel->ccb_PRE1 = tex->ccb_PRE1;
	cel->ccb_Width = tex->ccb_Width;
	cel->ccb_Height = tex->ccb_Height;
	cel->ccb_Flags = tex->ccb_Flags & ~CCB_ACCW;
	cel->ccb_PIXC = tex->ccb_PIXC;

	return(flip);
}

CCB *get_cel_at(CCB *cel_list, int32 index)
{
    CCB *cel = cel_list;

    while (cel && --index > -1)
        cel = cel->ccb_NextPtr;

    return(cel);
}

static void fade_step(int32 k)
{
	int32	j;
	ubyte	color;
	int32	index;
	uint32	color_entries[32];

	for (index = 0; index <= 31; index++)
    {
		color = (ubyte)((k * index) / 31);
		color_entries[index] = MakeCLUTColorEntry(index, color, color, color);
	}

	for (j = 0; j < eng_core.sc->sc_NumScreens; j++)
        SetScreenColors(eng_core.sc->sc_ScreenItems[j], color_entries, 32);
}

// full intensity R,G,B in standard system CLUT entry
#define STD_FULL_INTENSITY 0x00F8

// Darkens over time without holding up the main thread
void fade_to_black2(int32 frame)
{
	int32 i = frame - 1;
	i = (i * STD_FULL_INTENSITY) / frame;
	fade_step(i);
}

void fade_to_black(int32 n_frames)
{
    int32 	i;
	int32	j;
	int32	k;

	// first blast the special background register to zeroes.  this only
	// needs to be done once (assuming it needs to be done at all

	//for (j = 0; j < eng_core.sc->sc_NumScreens; j++)
    //    SetScreenColor(eng_core.sc->sc_ScreenItems[j], MakeCLUTColorEntry(32, 0, 0, 0)); /* 32 = bg index */

	// now run the fade from the first step thru the last fade step
	// before full color.

	for (i = n_frames-1; i > 0; i--)
    {
		WaitVBL(eng_core.vbl, 1);
		k = (i * STD_FULL_INTENSITY) / n_frames;
		fade_step(k);
	}

	// now do the last step which zeroes all the CLUTs.  this is done outside
	// the loop in case the frame count is less than 2 (causing us to skip the
	// loop altogether)

	fade_step(0);

    // Reset CLUT, screens will still be black.
    for (j = 0; j < eng_core.sc->sc_NumScreens; j++)
    {
        SetVRAMPages(eng_core.sport, eng_core.sc->sc_Bitmaps[j]->bm_Buffer, 0, eng_core.sc->sc_NumBitmapPages, -1);
        ResetScreenColors(eng_core.sc->sc_ScreenItems[j]);
    }
}

void create_plut_swap_4bpp(void *source_plut, uint16 *dest_plut, uchar weight_index)
{
	uint16 *plut_ptr = (uint16*) source_plut;
	uint16 coded_value;
	uchar i;
	uchar r, g, b;
	uint32 strength = 64;

	uchar rgb_weights[TINT_MAX][3] = 
	{
		{16, 0, 0},	// red tint
		{0, 16, 0},	// green tint
		{0, 0, 16}	// blue tint
	};

	for (i = 0; i < 16; i++) // 16 colors, 4 bpp
	{
		coded_value = *plut_ptr++;

		if (coded_value > 0) // don't tint black values, black is transparent
		{
			// 0-31 scale
			r = (coded_value >> 10) & 0x1F;
			g = (coded_value >> 5) & 0x1F;
			b = coded_value & 0x1F;						

			// tint
			r = r + (((rgb_weights[weight_index][0] - r) * strength) >> 8);
			g = g + (((rgb_weights[weight_index][1] - g) * strength) >> 8);
			b = b + (((rgb_weights[weight_index][2] - b) * strength) >> 8);

			if (r > 31) r = 31;
			if (g > 31) g = 31;
			if (b > 31) b = 31;				

			dest_plut[i] = MakeRGB15(r, g, b);
		}
		else 
		{
			dest_plut[i] = 0;
		}
	}
}

// these have 32 colors, not 16 like the 4bpp case
void create_plut_swap_8bpp(void *source_plut, uint16 *dest_plut, uchar weight_index)
{
	uint16 *plut_ptr = (uint16*) source_plut;
	uint16 coded_value;
	uchar i;
	uchar r, g, b;
	uint32 strength = 64;

	uchar rgb_weights[TINT_MAX][3] = 
	{
		{16, 0, 0},	// red tint
		{0, 16, 0},	// green tint
		{0, 0, 16}	// blue tint		
	};

	for (i = 0; i < 32; i++) // 32 colors, 8 bpp
	{
		coded_value = *plut_ptr++;

		if (coded_value > 0) // don't tint black values, black is transparent
		{
			// 0-31 scale
			r = (coded_value >> 10) & 0x1F;
			g = (coded_value >> 5) & 0x1F;
			b = coded_value & 0x1F;						

			// tint
			r = r + (((rgb_weights[weight_index][0] - r) * strength) >> 8);
			g = g + (((rgb_weights[weight_index][1] - g) * strength) >> 8);
			b = b + (((rgb_weights[weight_index][2] - b) * strength) >> 8);

			if (r > 31) r = 31;
			if (g > 31) g = 31;
			if (b > 31) b = 31;		
			
			dest_plut[i] = MakeRGB15(r, g, b);
		}
		else
		{
			dest_plut[i] = 0;
		}
	}
}
