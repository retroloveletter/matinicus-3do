#include "matinicus.h"

void print_ldef(linedef_tp ldef)
{
    // print in UDB format (scaled back up to UDB units)
    printf("%d %d -> %d %d %d\n", (ldef->x1*16)>>16, (ldef->y1*16)>>16, 
        (ldef->x2*16)>>16, (ldef->y2*16)>>16, LDEF_TAG(ldef));
}

linedef_tp get_linedef(int32 index, map_tp map)
{
	#if DEBUG_MODE
		if (index < 0 || index >= map->linedef_count)
			printf("Error - invalid linedef index %d out of %d linedefs\n", index, map->linedef_count);
	#endif 
	
	return(&map->linedefs[index]);
}

void dec_texture(linedef_tp ldef)
{
	if (ldef->front_sector_index > -1)
	{
		sector_tp sector = CURRENT_MAP->sectors[ldef->front_sector_index];
		uint32 i;

		for (i = 0; i < sector->quad_count; i++)
		{
			if (sector->quads[i].ldef_index == ldef->index)
			{
				// found it, dec texture
				--sector->quads[i].frame_num;
				break;
			}
		}
	}
}

void inc_texture(linedef_tp ldef)
{
	if (ldef->front_sector_index > -1)
	{
		sector_tp sector = CURRENT_MAP->sectors[ldef->front_sector_index];
		uint32 i;

		for (i = 0; i < sector->quad_count; i++)
		{
			if (sector->quads[i].ldef_index == ldef->index)
			{
				// found it, inc texture
				++sector->quads[i].frame_num;
				break;
			}
		}
	}
}

linedef_tp find_ldef_by_tag(uint32 tag)
{
	linedef_tp ldef = NULL;
	uint32 i;

	for (i = 0; i < CURRENT_MAP->linedef_count; i++)
	{
		if (LDEF_TAG(&CURRENT_MAP->linedefs[i]) == tag)
		{
			ldef = &CURRENT_MAP->linedefs[i];
			break;
		}
	}

	return(ldef);
}
