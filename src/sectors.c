#include "matinicus.h"

// private

static void (*sector_special_cbs[MAX_SECTOR_SPECIALS])(sector_tp);

void preprocess_sector(sector_tp sector, map_tp map)
{
	uint32 i, j;
	frac16 length_x, length_y, length_z;
	frac16 radius;
	quad_tp quad;

	if (sector->special == SLOPED_VHALL_WRISER)
	{
		frac16 new_left_x = 0;
		frac16 new_right_x = 0;
		frac16 new_height = 0;
		
		sector->special = 0; // burn it

		for (i = 0; i < sector->quad_count; i++)
		{
			quad = &sector->quads[i];		

			if (quad->type == QT_FLAT)
				continue;

			if (sector->world_vertices[ quad->vertex_luts[0] ][X_AXIS] == sector->world_vertices[ quad->vertex_luts[1] ][X_AXIS]) // vertical wall
			{
				if (sector->world_vertices[ quad->vertex_luts[0] ][Z_AXIS] > sector->world_vertices[ quad->vertex_luts[1] ][Z_AXIS])
				{ // right outer wall
					if (!new_right_x)
						new_right_x = sector->world_vertices[ quad->vertex_luts[2] ][X_AXIS] - 98304;

					sector->world_vertices[ quad->vertex_luts[2] ][X_AXIS] = new_right_x;
					sector->world_vertices[ quad->vertex_luts[3] ][X_AXIS] = new_right_x;
				}
				else 
				{ // left outer wall
					if (!new_left_x)
						new_left_x = sector->world_vertices[ quad->vertex_luts[2] ][X_AXIS] + 98304;

					sector->world_vertices[ quad->vertex_luts[2] ][X_AXIS] = new_left_x;
					sector->world_vertices[ quad->vertex_luts[3] ][X_AXIS] = new_left_x;
				}

				if (!new_height)
					new_height = sector->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] + 32768;

				sector->world_vertices[ quad->vertex_luts[0] ][Y_AXIS] = new_height;
				sector->world_vertices[ quad->vertex_luts[1] ][Y_AXIS] = new_height;			
			}			
		}
	}

	if (sector->special == SLOPED_VHALL_WORISER)
	{
		frac16 new_left_x = 0;
		frac16 new_right_x = 0;
		
		sector->special = 0; // burn it

		for (i = 0; i < sector->quad_count; i++)
		{
			quad = &sector->quads[i];		

			if (quad->type == QT_FLAT)
				continue;

			if (sector->world_vertices[ quad->vertex_luts[0] ][X_AXIS] == sector->world_vertices[ quad->vertex_luts[1] ][X_AXIS]) // vertical wall
			{
				if (sector->world_vertices[ quad->vertex_luts[0] ][Z_AXIS] > sector->world_vertices[ quad->vertex_luts[1] ][Z_AXIS])
				{ // right outer wall
					if (!new_right_x)
						new_right_x = sector->world_vertices[ quad->vertex_luts[2] ][X_AXIS] - 98304;

					sector->world_vertices[ quad->vertex_luts[2] ][X_AXIS] = new_right_x;
					sector->world_vertices[ quad->vertex_luts[3] ][X_AXIS] = new_right_x;
				}
				else 
				{ // left outer wall
					if (!new_left_x)
						new_left_x = sector->world_vertices[ quad->vertex_luts[2] ][X_AXIS] + 98304;

					sector->world_vertices[ quad->vertex_luts[2] ][X_AXIS] = new_left_x;
					sector->world_vertices[ quad->vertex_luts[3] ][X_AXIS] = new_left_x;
				}					
			}			
		}
	}

	for (i = 0; i < sector->quad_count; i++)
	{
		quad = &sector->quads[i];		

		// find quad center 

		memset((void*) &quad->world_center, 0, 12);		

		for (j = 0; j < QUAD_VERT_COUNT; j++)
		{
			quad->world_center[X_AXIS] += sector->world_vertices[ quad->vertex_luts[j] ][X_AXIS];
			quad->world_center[Y_AXIS] += sector->world_vertices[ quad->vertex_luts[j] ][Y_AXIS];
			quad->world_center[Z_AXIS] += sector->world_vertices[ quad->vertex_luts[j] ][Z_AXIS];
		}

		quad->world_center[X_AXIS] = quad->world_center[X_AXIS] >> 2;
		quad->world_center[Y_AXIS] = quad->world_center[Y_AXIS] >> 2;
		quad->world_center[Z_AXIS] = quad->world_center[Z_AXIS] >> 2;

		// calc bounding sphere radius

		quad->bs_radius_a = 0;
		quad->bs_radius_b = 0;

		if (quad->type == QT_FLAT)
		{
			// floor or ceiling quad
			// bounding sphere will be equal all around
			for (j = 0; j < QUAD_VERT_COUNT; j++)
			{			
				length_x = sector->world_vertices[ quad->vertex_luts[j] ][X_AXIS] - quad->world_center[X_AXIS];
				length_y = sector->world_vertices[ quad->vertex_luts[j] ][Y_AXIS] - quad->world_center[Y_AXIS];
				length_z = sector->world_vertices[ quad->vertex_luts[j] ][Z_AXIS] - quad->world_center[Z_AXIS];

				radius = SqrtF16( SquareSF16(length_x) + SquareSF16(length_y) + SquareSF16(length_z) );

				if (radius > quad->bs_radius_a)
				{
					quad->bs_radius_a = radius + 11796; // tiny magic number added to prevent early culling in rounding errors
					quad->bs_radius_b = radius + 11796; // tiny magic number added to prevent early culling in rounding errors
				}
			}
		}
		else 
		{
			/* Magic numbers 32768 and 16384 below warrant an explanation. Each quad's radius is used during 
			frustum culling. Culling logic uses similar triangles and relies on the display size and projection
			distance. The math almost works perfectly, but sometimes a quad culls early. The solution for flats
			above works well, but that type of radius is overkill for walls since walls can be very tall and they
			will not cull horizontally when they should, increasing math operations per frame. This is especially
			true for something like pillars which are narrow but tall. These magic numbers increase the radius
			slightly, just enough to prevent the early culling on non-flat quads. They are 16.16 fixed point 
			values and represent just a fraction of added distance. */

			for (j = 0; j < QUAD_VERT_COUNT; j++)
			{
				length_x = sector->world_vertices[ quad->vertex_luts[j] ][X_AXIS] - quad->world_center[X_AXIS] + 32768;
				length_y = sector->world_vertices[ quad->vertex_luts[j] ][Y_AXIS] - quad->world_center[Y_AXIS] + 32768;

				// radius = SqrtF16( SquareSF16(length_x) + SquareSF16(length_y) );				

				if (length_y > quad->bs_radius_a)
					quad->bs_radius_a = length_y;

				length_z = sector->world_vertices[ quad->vertex_luts[j] ][Z_AXIS] - quad->world_center[Z_AXIS] + 16384;

				radius = SqrtF16( SquareSF16(length_x) + SquareSF16(length_z) );

				if (radius > quad->bs_radius_b)
					quad->bs_radius_b = radius;
			}		
			
			// help prevent thin vertical textures from culling early
			if (quad->bs_radius_a <= 65536 && quad->bs_radius_b > 65536)
			{
				quad->bs_radius_a = 81920;
				// printf("%d %d %d\n", quad->frame_num, quad->bs_radius_a, quad->bs_radius_b);
			}			
		}
	}

	calc_sector_aabb(sector, map);

	sector->next_door = NULL;
	sector->prev_door = NULL;
	sector->tick_delay = 0;
}

// use as a last resort. this could return a false positive.
static bool is_inside_sector_aabb(frac16 px, frac16 py, sector_tp sector)
{
	// check x axis
	if (px < sector->aabb.minx || px > sector->aabb.maxx)
		return(FALSE); // not inside

	if (py < sector->aabb.miny || py > sector->aabb.maxy)
		return(FALSE); // not inside

	return(TRUE);
}

// this code relies on preprocess_sector() running for each sector during
// map load so that the sector's AABB is defined.
static bool is_inside_sector(frac16 px, frac16 py, map_tp map, sector_tp sector)
{
	int32 i, k, j = 0;
	linedef_tp ldef;
	uint32 num_hits = 0;
	frac16 exclude[10] = {0};

	// the first check is the quickest
	// see if point is inside the sector's AABB
	if (px < sector->aabb.minx || px > sector->aabb.maxx)
		return(FALSE); // not inside

	if (py < sector->aabb.miny || py > sector->aabb.maxy)
		return(FALSE); // not inside

	// orthogonal line checks, slower

	for (i = 0; i < sector->linedef_count; i++)
	{
		ldef = get_linedef(sector->linedef_links[i], map);

		// is edge a horizontal line?
		if (ldef->y1 == ldef->y2)
			continue;

		// check y extents 

		if (py > ldef->y1 && py > ldef->y2)
			continue; // too high
		
		if (py < ldef->y1 && py < ldef->y2)
			continue; // too low

		// y within bounds
		
		// is edge a vertical line?
		if (ldef->x1 == ldef->x2)
		{		
			// is point within y bounds?
			// if ((py >= ldef->y1 && py <= ldef->y2) || (py >= ldef->y2 && py <= ldef->y1))
			
			// is point beyond x bounds?
			if (px >= ldef->x1)
			{
				// check exclude list
				if (j > 0)
				{
					k = j;
					
					while(--k > -1)
					{
						if (exclude[k] == ldef->x1)
						{
							// skip this line
							k = 0;
							break;
						}
					}

					if (!k) // -1 would mean list was exhausted
						continue;

					// fall through
				}				

				++num_hits;

				if (j < 10)
				{
					exclude[j++] = ldef->x1;
				}
				#if DEBUG_MODE 
				else 
				{
					printf("Error: is_inside_sector(), exclude limit reached.\n");
				}
				#endif
			}

			continue;
		}
				
		// slope check, slowest

		/*
			Line is not orthogonal and we must find the x intersection when y is equal to py.
			Solve using slope intercept form: y = mx + c 
			Find intercept (c) using known values.
			Solve for x using known values. x is the horizontal intersection.
			Finally, compare this intersection with px.
			If px is to the right of x then increment counter.
			If counter is odd after this loop then point is inside the shape.
		
			The formula below was shortened. Slope is used to find c and m, thus we cancel it.
			A more classic solution would look like this but cost an added multiplication:

			slope = DivSF16(ldef->y2 - ldef->y1, ldef->x2 - ldef->x1); // calc slope
			intercept = ldef->y1 - MulSF16(slope, ldef->x1); // calc y intercept
			x0 = DivSF16((py - intercept), slope); // find intersection x
		*/

		{
			frac16 slope;
			frac16 x0;

			slope = DivSF16(ldef->y2 - ldef->y1, ldef->x2 - ldef->x1);

			x0 = DivSF16((py - ldef->y1), slope) + ldef->x1;

			if (px >= x0) // is our test point beyond the intersection?
			{
				// check exclude list
				if (j > 0)
				{
					k = j;
					
					while(--k > -1)
					{
						if (exclude[k] == x0)
						{
							// skip this line
							k = 0;
							break;
						}
					}

					if (!k) // -1 would mean list was exhausted
						continue;

					// fall through
				}			

				++num_hits; // yes, inc counter

				if (j < 10)
				{
					exclude[j++] = x0;
				}
				#if DEBUG_MODE 
				else 
				{
					printf("Error: is_inside_sector(), exclude limit reached.\n");
				}
				#endif
			}
		}
	}		

	return((bool)(num_hits & 1));
}

// public -------------------------------------------------------------------------------

void set_sector_special_cb(sector_special_t type, void(*cb)(sector_tp))
{
    int32 index = (int32)type;

    if (index < 0 || index >= MAX_SECTOR_SPECIALS)
        printf("Error: set_sector_special_cb() Invalid index %d\n", index);
    else
        sector_special_cbs[index] = cb;
}

void do_sector_special(sector_tp sector)
{
    if (sector->special > IGNORE_SS && sector->special < MAX_SECTOR_SPECIALS)
    {
        if (sector_special_cbs[sector->special])
		{
            sector_special_cbs[sector->special](sector);    
		}		
    }
}

int32 find_sector_by_coord(frac16 x, frac16 z, map_tp map)
{
	int32 id = -1;
	sector_tpp sp;
	uint32 i = map->sector_count;
	
	if (i > 0)
	{
		sp = &map->sectors[0];

		while (i--)
		{
			if (is_inside_sector(x, z, map, *sp) )
			{
				id = (*sp)->index;
				break;
			}	
			
			++sp;
		}	
	}

	return(id);
}

/**
 * @brief "Things" start off with a last_known_sector value of -1. This will instruct the
 * algorithm to scan all loaded sectors looking for the thing. This algorithm will change
 * to scan nearby sectors once a thing has a valid last_known_sector value and has moved
 * out of it. Little work is performed while thing remains in a sector or traverses 
 * nearby sectors.
 * 
 * @param thing The thing you are trying to locate
 * @return int32 Sector index thing is in or -1 if outside of all sectors
 */
int32 find_sector(gobj_tp thing, map_tp map)
{
	int32 i;
	int32 last_known_sector = -1;
	sector_tp sector;
	linedef_tp ldef;

	if (thing->pov.last_known_sector < 0)
	{
		// unset, scan and check each sector
		for (i = 0; i < map->sector_count; i++)
		{
			if (is_inside_sector(THING_WX(thing), THING_WZ(thing), map, map->sectors[i]) )
			{
				last_known_sector = i;
				break;
			}					
		}		
	}
	else 
	{
		// set, check if thing left the last known sector
		sector = map->sectors[thing->pov.last_known_sector];		

		if (is_inside_sector(THING_WX(thing), THING_WZ(thing), map, sector))
		{
			// nothing to do
			last_known_sector = thing->pov.last_known_sector;			
		}
		else 
		{					
			// thing moved, scan neighbors
			for (i = 0; i < sector->linedef_count; i++)
			{
				ldef = get_linedef(sector->linedef_links[i], map);

				if (!IS_LDEF_TWOSIDED(ldef))
					continue;			

				if (ldef->front_sector_index > -1 && ldef->front_sector_index != sector->index)
				{
					if (is_inside_sector(THING_WX(thing), THING_WZ(thing), map, map->sectors[ldef->front_sector_index]) )
					{
						// found thing
						last_known_sector = ldef->front_sector_index;					
						break;
					}
				}

				if (ldef->back_sector_index > -1 && ldef->back_sector_index != sector->index)
				{					
					if (is_inside_sector(THING_WX(thing), THING_WZ(thing), map, map->sectors[ldef->back_sector_index]) )
					{
						// found thing
						last_known_sector = ldef->back_sector_index;						
						break;
					}
				}
			}	
			
			// try to rebase the check if still not found
			// this can happen if thing crossed a sector corner or moved too fast
			if (last_known_sector < 0)
			{	
				for (i = 0; i < map->sector_count; i++)
				{
					if (is_inside_sector(THING_WX(thing), THING_WZ(thing), map, map->sectors[i]) )
					{
						last_known_sector = i;
						break;
					}					
				}
			}
		}
	}

	// if still not found, try loosely checking sector AABBs
	if (last_known_sector < 0)
	{
		#if DEBUG_MODE
			printf("Last ditch effort to locate thing %d sector from pos %dx%d.\n", thing->type, THING_WX(thing), THING_WZ(thing));
		#endif 

		for (i = 0; i < map->sector_count; i++)
		{
			if (is_inside_sector_aabb(THING_WX(thing), THING_WZ(thing), map->sectors[i]) )
			{
				last_known_sector = i;
				break;
			}					
		}
	}

	if (last_known_sector < 0)
		printf("ERROR! THING %d NOT FOUND IN SECTOR LIST. POS: %dx%d", thing->type, THING_WX(thing), THING_WZ(thing));

	return(last_known_sector);
}

sector_tp find_sector_by_tag(uint32 tag)
{
	sector_tpp sector_iter = CURRENT_MAP->sectors;
	uint32 i = 0;

	while (i++ < CURRENT_MAP->sector_count)
	{
		if ((*sector_iter)->tag == tag)
			return(*sector_iter);
		
		++sector_iter;
	}

	return(NULL);
}

void calc_sector_aabb(sector_tp sector, map_tp map)
{
	uint32 i;
	linedef_tp ldef;

	sector->aabb.minx = 2147483647;
	sector->aabb.maxx = -2147483645;
	sector->aabb.miny = 2147483647;
	sector->aabb.maxy = -2147483645;

	for (i = 0; i < sector->linedef_count; i++)
	{
		ldef = get_linedef(sector->linedef_links[i], map);
		
		// find min max x
		if (ldef->x1 < sector->aabb.minx)
			sector->aabb.minx = ldef->x1;
		
		if (ldef->x2 < sector->aabb.minx)
			sector->aabb.minx = ldef->x2;

		if (ldef->x1 > sector->aabb.maxx)
			sector->aabb.maxx = ldef->x1;			

		if (ldef->x2 > sector->aabb.maxx)
			sector->aabb.maxx = ldef->x2;	

		// find min max y
		if (ldef->y1 < sector->aabb.miny)
			sector->aabb.miny = ldef->y1;
		
		if (ldef->y2 < sector->aabb.miny)
			sector->aabb.miny = ldef->y2;

		if (ldef->y1 > sector->aabb.maxy)
			sector->aabb.maxy = ldef->y1;	

		if (ldef->y2 > sector->aabb.maxy)
			sector->aabb.maxy = ldef->y2;			
	}

	sector->aabb.width = ML_ABS_VALUE(sector->aabb.maxx - sector->aabb.minx);
	sector->aabb.height = ML_ABS_VALUE(sector->aabb.maxy - sector->aabb.miny);
	sector->aabb.area = MulSF16(sector->aabb.width, sector->aabb.height);

	#if DEBUG_MODE
		ASSERT(sector->aabb.width > 0, "Invalid sector aabb size.");
		ASSERT(sector->aabb.height > 0, "Invalid sector aabb size.");
		ASSERT(sector->aabb.area > 0, "Invalid sector aabb size.");
	#endif

	sector->world_center[X_AXIS] = DivSF16(sector->aabb.minx + sector->aabb.maxx, 2 << ML_FRACBITS_16);
	sector->world_center[Y_AXIS] = DivSF16(sector->aabb.miny + sector->aabb.maxy, 2 << ML_FRACBITS_16);

	// printf("WIDTH HEIGHT AREA OF SEC %d, %d %d %d\n", sector->index, sector->aabb.width>>16, sector->aabb.height>>16, sector->aabb.area>>16);
}

bool is_sector_busy(sector_tp sector)
{
	bool ret = FALSE;
	int32 block_index = world_to_blockmap(sector->world_center[X_AXIS], sector->world_center[Y_AXIS], CURRENT_MAP);

	if (block_index > -1)
	{
		block_tp block = &CURRENT_MAP->blockmap.blocks[block_index];
		gobj_tp thing = block->gobj_head;

		while (thing)
		{               
			if (IS_FLAG_SET(thing->flags, GO_ANIMATE_FLAG) && IS_THING_ALIVE(thing))
			{
				if (thing->pov.last_known_sector == sector->index)
				{
					ret = TRUE;
					break;
				}
			}

			thing = thing->next_neighbor;
		}
	}
	else
	{
		printf("Error. is_sector_busy() XZ out of blockmap bounds. %dx%d %d\n", sector->world_center[X_AXIS], sector->world_center[Y_AXIS], block_index);
	}

	return (ret);
}

frac16 get_floor_delta(int32 sector_index1, int32 sector_index2)
{
	if (sector_index1 < 0 || sector_index2 < 0)
	{
		#if DEBUG_MODE 
			printf("Error: get_floor_delta() Invalid sector index.\n");
		#endif
	}

	return (ML_ABS_VALUE(CURRENT_MAP->sectors[sector_index1]->floor_height - 
		CURRENT_MAP->sectors[sector_index2]->floor_height));
}