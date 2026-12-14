#include "matinicus.h"
#include "maths.h"

// private prototypes -------------------------------------------------------------

#define APPEND_BLOCK(block) (CURRENT_MAP->blockmap.queue[CURRENT_MAP->blockmap.queue_size++] = block)

void reset_block_queue(void);

// public -------------------------------------------------------------------------

block_tpp traverse_blockqueue(block_tpp iter)
{
	if (CURRENT_MAP->blockmap.queue_size == 0)
		return(NULL);

	if (!iter)
		return(NULL);

	if (iter + 1 > &CURRENT_MAP->blockmap.queue[CURRENT_MAP->blockmap.queue_size-1])
		return(NULL); // end reached 
	
	return(iter + 1);
}

void cast_ray(frac16 *ray_x, frac16 *ray_y, frac16 ray_angle, int32 max_blocks)
{
	int32 block_index;
	block_tp block;

	reset_block_queue();

	while (max_blocks > 0 && CURRENT_MAP->blockmap.queue_size < BLOCKMAP_QUEUE_MAX)
	{
        block_index = world_to_blockmap(*ray_x, *ray_y, CURRENT_MAP);

        if (block_index < 0) // nothing left to check    
            break;

        block = &CURRENT_MAP->blockmap.blocks[block_index];

		#if DEBUG_MODE
			if (!block)
			{
				printf("Valid block index %d but invalid block found\n", block_index);
				break;
			}
		#endif

		// we do not want to keep checking the same block
        if (block->traced == FALSE)
        {
			#if DEBUG_MODE 
				if (CURRENT_MAP->blockmap.queue_size >= BLOCKMAP_QUEUE_MAX)
					printf("Error! cast_ray() blockmap queue is too large.\n");
			#endif 
			
			block->traced = TRUE;
			APPEND_BLOCK(block);
			--max_blocks;
		}

		// advance ray
		*ray_x += CosF16(ray_angle); // ml_cos_lut[angle >> ML_FRACBITS_16];
		*ray_y += SinF16(ray_angle); // ml_sin_lut[angle >> ML_FRACBITS_16];
	}
}

void reset_block_queue(void)
{
	uint32 i;

	if (CURRENT_MAP->blockmap.queue_size > 0)
	{
		for (i = 0; i < CURRENT_MAP->blockmap.queue_size; i++)
		{
			if (CURRENT_MAP->blockmap.queue[i]) // just in case
				CURRENT_MAP->blockmap.queue[i]->traced = FALSE;
		}
	}

	CURRENT_MAP->blockmap.queue_size = 0;
}

void unlink_block_thing(gobj_tp thing)
{
	block_tp block = thing->block;

	#if DEBUG_MODE 
		if (!block)
		{
			printf("Error. unlink_block_thing() called for type %d, but it isn't in a block!\n", thing->type);
		}
	#endif

	// node could be at head, tail, or somewhere in between
	if (thing->prev_neighbor == NULL)
	{		
		// head or tail node with list size of 1
		block->gobj_head = thing->next_neighbor; // could be null

		if (block->gobj_head)
		{
			block->gobj_head->prev_neighbor = NULL; // new head 
		}
		else 
		{
			block->gobj_tail = NULL; // reset tail
		}
	}
	else if (thing->next_neighbor == NULL) 
	{		
		// tail node
		if (thing->prev_neighbor)
		{
			block->gobj_tail = thing->prev_neighbor;
			block->gobj_tail->next_neighbor = NULL;
		}
		else 
		{
			#if DEBUG_MODE 
				printf("Error: tail node not pointing to previous node\n");
			#endif
		}
	}
	else 
	{
		// somewhere in between
		thing->prev_neighbor->next_neighbor = thing->next_neighbor; // relink neighboring nodes
		thing->next_neighbor->prev_neighbor = thing->prev_neighbor;
	}

	thing->next_neighbor = NULL;
	thing->prev_neighbor = NULL;	
	thing->block = NULL;
}

void link_block_thing(gobj_tp thing, block_tp block)
{
	thing->block = block; // save

	if (block->gobj_head == NULL)
	{
		// first node
		block->gobj_head = thing;
		block->gobj_tail = thing;
		thing->next_neighbor = NULL;
		thing->prev_neighbor = NULL;	
	}
	else 
	{
		// add node
		block->gobj_tail->next_neighbor = thing;		
		thing->prev_neighbor = block->gobj_tail;
		thing->next_neighbor = NULL;
		block->gobj_tail = thing;
	}
}

// create remove_block_node()..

void world_to_blockmap_xy(frac16 *world_x, frac16 *world_y, map_tp map)
{
	/*
		We shift right by 19 as part of a micro-optimization.

		>> 16 	= converting 16.16 fixed point to non-fixed point.
		+
		>> 3 	= dividing by 8, the block size
	*/
	*world_x = (*world_x - CURRENT_MAP->blockmap.origin_x) >> 19;
	*world_y = (*world_y - CURRENT_MAP->blockmap.origin_y) >> 19;
}

int32 world_to_blockmap(frac16 world_x, frac16 world_y, map_tp map)
{
	int32 map_x, map_y;
	int32 index = -1;

	/*
		DOOM block size is 128×128 units and is scaled to 8x8 in this engine.
		x and y are in world space upon calling this function.
		We need to convert world space to blockmap space so that we may 
		calculate the location in the map. we must substract the blockmap
		origin x and y from world space and divide by 8. Dividing by 8 is
		needed since each block is the size of a 2x2 4 unit grid area.
		Once we convert world space to map space then we can now use a 
		standard formula to find the map index: y * width + x.

		We shift right by 19 as part of a micro-optimization.

		>> 16 	= converting 16.16 fixed point to non-fixed point.
		+
		>> 3 	= dividing by 8, the block size
	*/

	map_x = (world_x - map->blockmap.origin_x) >> 19;
	map_y = (world_y - map->blockmap.origin_y) >> 19;
	
	if (map_x >= 0 && map_x < map->blockmap.width)
	{
		if (map_y >= 0 && map_y < map->blockmap.height)
		{
			index = map_y * map->blockmap.width + map_x;
		}
	}

	return(index);
}

int32 world_map_to_blockmap(frac16 map_x, frac16 map_y, map_tp map)
{
	int32 index = -1;

	if (map_x >= 0 && map_x < map->blockmap.width)
	{
		if (map_y >= 0 && map_y < map->blockmap.height)
		{
			index = map_y * map->blockmap.width + map_x;
		}
	}

	return(index);
}

void closest_point_on_line(vec2f16 P, line_seg_tp line, vec2f16 result)
{
	vec3f16 ab;
	vec3f16 ap;
	frac16 proj;
	frac16 ab_len_sq;
	frac16 d;

	ab[X_AXIS] = line->x2 - line->x1;
	ab[Y_AXIS] = line->y2 - line->y1;
	ab[Z_AXIS] = 0; // not used

	ap[X_AXIS] = P[X_AXIS] - line->x1;
	ap[Y_AXIS] = P[Y_AXIS] - line->y1;
	ap[Z_AXIS] = 0; // not used

	proj = Dot3_F16(ap, ab);
	ab_len_sq = SquareSF16(ab[X_AXIS]) + SquareSF16(ab[Y_AXIS]);

	#if DEBUG_MODE
		if (ab_len_sq == 0) 
			printf("closest_point_on_line() DIV BY ZERO!\n");
	#endif 

	if (ab_len_sq == 0)
        ab_len_sq = 655; // very small number

	d = DivSF16(proj, ab_len_sq);

	if (d <= 0)
	{
		// point a
		result[X_AXIS] = line->x1;
		result[Y_AXIS] = line->y1;
	}
	else if (d >= ML_ONE_F16)
	{
		// point b
		result[X_AXIS] = line->x2;
		result[Y_AXIS] = line->y2;
	}
	else 
	{
		// somewhere between points A and B
		result[X_AXIS] = line->x1 + MulSF16(ab[X_AXIS], d);
		result[Y_AXIS] = line->y1 + MulSF16(ab[Y_AXIS], d);
	}	
}

// used by update_block_things()
#define UPDATE_BLOCK_THINGS_UNROLLED(map_x, map_y) \
	if (map_x >= 0 && map_x < CURRENT_MAP->blockmap.width) { \
		if (map_y >= 0 && map_y < CURRENT_MAP->blockmap.height) { \
			thing = CURRENT_MAP->blockmap.blocks[ map_y * CURRENT_MAP->blockmap.width + map_x ].gobj_head; \
			while (thing) { \
				if (thing != GO_PLAYER) { \
					if (!(IS_FLAG_SET(thing->flags, (GO_GLOBAL_UP_FLAG|GO_SKIP_FLAG)))) update_thing(thing); \
				} \
				thing = thing->next_neighbor; \
			} \
		} \
	}
	
void update_block_things(frac16 x, frac16 z)
{
	// unsigned char row, col;
	// block_tp block;
	gobj_tp thing;
	int32 index;

	// find current blockmap xz based on input position
	world_to_blockmap_xy(&x, &z, CURRENT_MAP);

	#if 0
	// top left blockmap position
	x -= 3;
	z -= 3;

	for (row = 0; row <= 6; row++)
	{
		for (col = 0; col <= 6; col++)
		{
			if (x >= 0 && x < CURRENT_MAP->blockmap.width)
			{
				if (z >= 0 && z < CURRENT_MAP->blockmap.height)
				{
					block = &CURRENT_MAP->blockmap.blocks[z * CURRENT_MAP->blockmap.width + x];
					thing = block->gobj_head;

					while (thing)
					{
						if (thing != GO_PLAYER)
						{
							if (!(IS_FLAG_SET(thing->flags, (GO_GLOBAL_UP_FLAG|GO_SKIP_FLAG))))
							{
								update_thing(thing);
							}
						}

						thing = thing->next_neighbor;
					}
				}
			}

			++x;
		}

		x -= 7;
		++z;
	}
	#else 
		// outer nested loop unrolled
		z -= 3;

		UPDATE_BLOCK_THINGS_UNROLLED(x - 3, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 3, z);

		++z;
		UPDATE_BLOCK_THINGS_UNROLLED(x - 3, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 3, z);

		++z;
		UPDATE_BLOCK_THINGS_UNROLLED(x - 3, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 3, z);

		++z;
		UPDATE_BLOCK_THINGS_UNROLLED(x - 3, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 3, z);

		++z;
		UPDATE_BLOCK_THINGS_UNROLLED(x - 3, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 3, z);

		++z;
		UPDATE_BLOCK_THINGS_UNROLLED(x - 3, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 3, z);

		++z;
		UPDATE_BLOCK_THINGS_UNROLLED(x - 3, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x - 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 1, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 2, z);
		UPDATE_BLOCK_THINGS_UNROLLED(x + 3, z);
	#endif
}

void scan_blockm(frac16 cx, frac16 cy, frac16 radius)
{
	uint32 i;
	int32 map_index;
	point2_t points[5];
	block_tp block;

	reset_block_queue();

	// build bounding box around desired position in order to
	// obtain list of linedef segments surrounding it

	points[0].x = cx;
    points[0].y = cy;

    points[1].x = cx - radius;
    points[1].y = cy + radius;

    points[2].x = cx - radius;
    points[2].y = cy - radius;

	points[3].x = cx + radius;
    points[3].y = cy - radius;

	points[4].x = cx + radius;
    points[4].y = cy + radius;
	
	// get unique data only!
	for (i = 0; i < 5; i++)
    {	
		map_index = world_to_blockmap(points[i].x, points[i].y, CURRENT_MAP);

		if (map_index < 0)
			continue;
		
		block = &CURRENT_MAP->blockmap.blocks[map_index];

		#if DEBUG_MODE
			if (!block)
			{
				printf("Valid block map index %d but invalid block found\n", map_index);
				break;
			}
		#endif

		if (block->traced == FALSE)
		{          
			#if DEBUG_MODE 
				if (CURRENT_MAP->blockmap.queue_size >= BLOCKMAP_QUEUE_MAX)
					printf("Error! scan_blockm() blockmap queue is too large.\n");
			#endif 

			block->traced = TRUE;
			APPEND_BLOCK(block);
		}
	}
}

