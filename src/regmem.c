#include "regmem.h"
#include "mem.h"

static mem_region_tp region_head = NULL;

static void add_region(mem_region_tp region)
{
    if (region_head == NULL)
    {
        region->next = NULL;
        region_head = region;
    }
    else 
    {
        region->next = region_head;
        region_head = region;
    }
}

void free_mem_regions(void)
{
    mem_region_tp temp;

    while (region_head)
    {
        temp = region_head;
        region_head = region_head->next;

        FreeMem(temp->block, temp->block_bytes);
        FreeMem(temp, sizeof(mem_region_t));
    }
}

void reset_mem_region(mem_region_tp region)
{
    if (region)
    {
        region->bytes_used = 0;
        region->ptr = (unsigned char*) region->block;
        memset((void*)region->block, 0, region->block_bytes);
    }
}

mem_region_tp alloc_mem_region(uint32 num_bytes, uint32 mem_type)
{
    mem_region_tp region = (mem_region_tp) AllocMem(sizeof(mem_region_t), mem_type);
    region->block_bytes = num_bytes;
    region->block = (void*) AllocMem(num_bytes, mem_type);
    reset_mem_region(region);
    add_region(region);

    return(region);
}



void *grab_mem(mem_region_tp region, uint32 num_bytes)
{
    void *ret = NULL;
   
    if (region->bytes_used + num_bytes >= region->block_bytes)
    {
        printf("Error grab_mem(): No more bytes available. %d >= %d\n", region->bytes_used + num_bytes, region->block_bytes);
    }
    else 
    {
        ret = (void*) region->ptr;
        region->ptr += num_bytes;
        region->bytes_used += num_bytes;

        // keep pointer word aligned
        if (num_bytes % 4 != 0)
        {
            region->bytes_used += (4 - (num_bytes % 4));
            region->ptr += (4 - (num_bytes % 4));
        }       
    }

    return(ret);
}