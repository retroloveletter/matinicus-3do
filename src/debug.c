#include "matinicus.h"

#if DEBUG_MODE

void dump_linedef(linedef_tp ldef)
{
    // print in UDB format
    printf("\t(%d,%d) -> (%d,%d) Flags %d\n", 
        (ldef->x1*16)>>16, (ldef->y1*16)>>16, (ldef->x2*16)>>16, (ldef->y2*16)>>16, ldef->flags);

    printf("\tfront sector index %d\n", ldef->front_sector_index);
    printf("\tback sector index %d\n", ldef->back_sector_index);
    /*
    if ((ldef->x1*16)>>16 == 640 && (ldef->y1*16)>>16 == -680)
    {
        printf("THIS^\n");
    }
    */
}

void dump_quad(sector_tp sector, quad_tp quad)
{
    unsigned char i;

    printf("quad sector %d\n", sector->index);

    if (quad->type == QT_FLAT) printf("is flat\n");
    else printf("is wall\n");

    for (i = 0; i < 4; i++)
    {
        // scaled back to UDB units
        printf("%d: %d %d %d\n", i,
            ((sector->world_vertices[ quad->vertex_luts[i] ][X_AXIS])*16)>>16, 
            ((sector->world_vertices[ quad->vertex_luts[i] ][Y_AXIS])*16)>>16,
            ((sector->world_vertices[ quad->vertex_luts[i] ][Z_AXIS])*16)>>16);
    }
}

void dump_sector(sector_tp sector)
{
    uint32 i;

    printf("[DUMP SECTOR]\n");
    printf("Index %d\n", sector->index);
    printf("Quad count %d\n", sector->quad_count);
    printf("Linedef count %d\n", sector->linedef_count);
    printf("Tag %d\n", sector->tag);
    printf("Special %d\n", sector->special);
    printf("Flags %d\n", sector->flags);
    printf("Last flat quad index %d\n", sector->last_flat_quad_index);
    printf("Rend verts begin %d\n", sector->rend_qtverts_begin_index);

    print_aabb(&sector->aabb, TRUE);

    printf("Linedefs (%d):\n", sector->linedef_count);

    for (i = 0; i < sector->linedef_count; i++)
    {
        dump_linedef(&CURRENT_MAP->linedefs[sector->linedef_links[i]]);
    }

    printf("Quads (%d)\n", sector->quad_count);

    for (i = 0; i < sector->quad_count; i++)
    {
        dump_quad(sector, &sector->quads[i]);
    }
}

void dump_block_at(uint32 index)
{
    block_tp block = &CURRENT_MAP->blockmap.blocks[index];
    gobj_tp thing;

    printf("Block index %d\n", index);
    
    if (!block->gobj_head)
    {
        printf("0 game objects inside\n");
    }
    else 
    {
        printf("Game objects inside:\n");
        thing = block->gobj_head;

        while (thing)
        {
            printf("Thing type %d\n", thing->type);
            thing = thing->next_neighbor;
        }
    }
}

void print_aabb(aabb_tp aabb, bool udb_units)
{
    printf("Print AABB\n");
    
    if (udb_units)
    {
        printf("UDB minx %d\n", (aabb->minx*16)>>16);
        printf("UDB miny %d\n", (aabb->miny*16)>>16);
        printf("UDB maxx %d\n", (aabb->maxx*16)>>16);
        printf("UDB maxy %d\n\n", (aabb->maxy*16)>>16);
    }
    else 
    {
        printf("minx %d\n", aabb->minx);
        printf("miny %d\n", aabb->miny);
        printf("maxx %d\n", aabb->maxx);
        printf("maxy %d\n\n", aabb->maxy);
    }
}

void dump_things(map_tp map)
{
    gobj_tp thing = map->gobj_head;

    printf("Dump things begin\n");

    while (thing)
    {
        printf("Type %d\n", thing->type);
        thing = thing->next;
    }

    printf("Dump things end\n");
}

uint32 count_map_things(map_tp map, gobj_type_t type)
{
    gobj_tp thing = map->gobj_head;
    uint32 count = 0;

    // loop through all things
	while (thing)
	{
        if (thing->type == type)
            ++count;

        thing = thing->next;
    }

    return(count);
}

void dump_cel(CCB *cel)
{
    printf("CCB data -----------------------------\n");
    printf("ccb_Width %d\n", cel->ccb_Width);
    printf("ccb_Height %d\n", cel->ccb_Height);

    if (cel->ccb_Flags & CCB_PACKED) printf("Packed\n");
    else printf("Unpacked\n");
    
    if (cel->ccb_Flags & CCB_LDPLUT) printf("Load plut from plutptr\n");
    else printf("Use existing plut values\n");

    printf("PLUTPtr address %x\n", cel->ccb_PLUTPtr);
    printf("SourcePtr address %x\n", cel->ccb_SourcePtr);

    printf("xy %d %d\n", cel->ccb_XPos>>16, cel->ccb_YPos>>16);

    if (cel->ccb_PRE0 & 0x10) printf("Uncoded\n");
    else printf("Coded\n");

    printf("bpp 3do format %d\n", cel->ccb_PRE0 & 0x7);
}

/*
    - minfo_SysFree
    The amount of memory of the specified memory type in the system-wide free memory pool, in bytes. The pool contains only full pages of memory.

    - minfo_SysLargest
    The size, in bytes, of the largest series of contiguous pages of the specified memory type in the system-wide free memory pool.

    - minfo_TaskFree
    The amount of memory of the specified type in the task's free memory pool, in bytes.

    - minfo_TaskLargest
    The size, in bytes, of the largest contiguous block of the specified memory type that can be allocated from the task's free memory pool.
*/

#define LOW_MEM_THRESHOLD 204800

static void print_mem_info(MemInfo *memInfo, char *print_heading)
{
    printf("%s\n", print_heading);
    printf("minfo_SysFree %d\n", memInfo->minfo_SysFree);
    printf("minfo_SysLargest %d\n", memInfo->minfo_SysLargest);
    printf("minfo_TaskFree %d\n", memInfo->minfo_TaskFree);
    printf("minfo_TaskLargest %d\n", memInfo->minfo_TaskLargest);

    if (memInfo->minfo_SysFree <= LOW_MEM_THRESHOLD)
    {
        printf("******** WARNING! *******\n");
        printf("MEMORY LOW %u BYTES\n", memInfo->minfo_SysFree);
        printf("*************************\n");
    }
}

void dump_mem(void)
{
    MemInfo memInfo;

    AvailMem(&memInfo, MEMTYPE_VRAM);
    print_mem_info(&memInfo, "|| VRAM DUMP ||");

    AvailMem(&memInfo, MEMTYPE_DRAM);
    print_mem_info(&memInfo, "|| DRAM DUMP ||");
}

/*
    Colors are represented as 3DO format RGB555

    typedef struct RGB555 {
        unsigned            alpha : 1;
        unsigned            red : 5;
        unsigned            green : 5;
        unsigned            blue : 5;
    } RGB555;
*/
void dump_4bpp_plut(void *cel_plut_ptr)
{
    uint16 *ptr = (uint16*) cel_plut_ptr;
    uint16 coded_value;
    unsigned char i;
    unsigned char r, g, b;
    uint32 r2, g2, b2;

    printf("Dumping plut begin\n");

    for (i = 0; i < 16; i++)
    {
        coded_value = *ptr++;        

        // 0-31 scale
        r = (coded_value >> 10) & 0x1F;
        g = (coded_value >> 5) & 0x1F;
        b = coded_value & 0x1F;
        
        // convert to RGB 0-255 scale
        // color value x 255 / 31
        r2 = (r << 3) | (r >> 2);
        g2 = (g << 3) | (g >> 2);
        b2 = (b << 3) | (b >> 2);
       
        printf("%d: %x [%d %d %d] RGB [%d %d %d]\n", i, coded_value, r, g, b, r2, g2, b2);
    }
    
    printf("\nDumping plut end\n");
}

void dump_weapons(void)
{
    int32 i;

    for (i = 0; i < W_MAX; i++)
    {
        if (PLAYER_HAS_ITEM(weapon_info[i].imask)) printf("%d yes\n", i);
        else printf("%d no\n", i);
    }
}

void dump_settings(void)
{
    printf("\nUSER SETTINGS:\n");

    if (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_MOUSE)) printf("\tPad + Mouse\n");
    else printf("\tPad only\n");

    if (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_EASY)) printf("\tEasy difficulty\n");
        else printf("\tNormal difficulty\n");

    if (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_CAM_BOB)) printf("\tCam bob enabled\n");
        else printf("\tCam bob disabled\n");

    printf("\tMusic ampliitude slot and value %d -> %d\n", eng_core.uconfig_amp_slot, music_amplitudes[eng_core.uconfig_amp_slot]);

    printf("\tMouse sens slot and value %d -> %d\n", eng_core.uconfig_sens_slot, mouse_sensitivity[eng_core.uconfig_sens_slot]);
    
    printf("****************************************\n");
}

#endif
