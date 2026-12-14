#ifndef REGMEM_H
#define REGMEM_H

#include "types.h"

typedef struct mem_region_s
{
    unsigned char *ptr;
    void *block;
    uint32 block_bytes;
    uint32 bytes_used;
    struct mem_region_s *next;
} mem_region_t, *mem_region_tp;

/**
 * @brief Region-based memory manager
 */

mem_region_tp alloc_mem_region(uint32 num_bytes, uint32 mem_type);

void free_mem_regions(void);

void reset_mem_region(mem_region_tp region);

void *grab_mem(mem_region_tp region, uint32 num_bytes);

#endif // REGMEM_H