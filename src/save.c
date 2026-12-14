#include "matinicus.h"

static bool draw_once;

int32 apm_save_start(void)
{
    save_hud->ccb_XPos = 115 << ML_FRACBITS_16;
    save_hud->ccb_YPos = 76 << ML_FRACBITS_16;
    LAST_CEL(save_hud);
    draw_once = TRUE;
    return(0);
}

int32 apm_save_update(void)
{
    bool ret = FALSE;

    if ((JOY_BUTTONS & ControlX) && !(PREV_JOY_BUTTONS & ControlX))
        ret = TRUE;		

    if ((JOY_BUTTONS & ControlStart) && !(PREV_JOY_BUTTONS & ControlStart))
    {
        if (!IS_FLAG_SET(eng_core.map_state.flags, NEXT_MAP_LOADING_FLAG))
        {
            gd_save_game();
            play_sfx(SFX_SAVE, 100, 0);
        }

        ret = TRUE;
    }

    if (draw_once)
    {
        DrawCels(eng_core.sc->sc_BitmapItems[1 - eng_core.sc->sc_CurrentScreen], save_hud);
        DisplayScreen(eng_core.sc->sc_ScreenItems[1 - eng_core.sc->sc_CurrentScreen], 0);
        draw_once = FALSE;
    }

    return(ret);
}

int32 apm_save_end(void) { return(0); }
