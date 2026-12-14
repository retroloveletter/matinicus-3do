#include "timers.h"
#include "timerutils.h"
#include "mem.h"

simple_timer_s create_simple_timer(uint32 delay)
{
    simple_timer_s stimer;
    stimer.msec_delay = delay;
    stimer.active = FALSE;
    return(stimer);
}

void reset_simple_timer(simple_timer_sp ptr, Item timeio)
{
    ptr->last_msec_time = GetMSecTime(timeio);
    ptr->active = TRUE;
}

bool is_simple_timer_ready(simple_timer_sp ptr, Item timeio)
{
    uint32 current_time;

    if (!ptr->active)
        return(FALSE);

    current_time = GetMSecTime(timeio);

    if (current_time - ptr->last_msec_time >= ptr->msec_delay)
    {
        ptr->active = FALSE;
        return(TRUE);
    }

    return(FALSE);
}
