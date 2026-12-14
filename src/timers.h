#ifndef TIMERS_H
#define TIMERS_H

#include "types.h"

typedef struct 
{
    bool active;
    uint32 msec_delay;
    uint32 last_msec_time;
} simple_timer_s, *simple_timer_sp;

simple_timer_s create_simple_timer(uint32 delay);

void reset_simple_timer(simple_timer_sp ptr, Item timeio);

bool is_simple_timer_ready(simple_timer_sp ptr, Item timeio);

#endif // TIMERS_H
