#include "matinicus.h"

// private

#define MAX_PAGE_LENGTH 200
#define LARROW_SPRITE_INDEX 0
#define RARROW_SPRITE_INDEX 1

typedef struct jpage_s
{
    char text[MAX_PAGE_LENGTH]; // 200 bytes
    struct jpage_s *next;       // 4 bytes
    struct jpage_s *prev;       // 4 bytes
} jpage_t;

static jpage_t *root_page = 0;
static jpage_t *current_page = 0;
static jpage_t *last_page = 0;
static uint32 active_journal_num;
static TextCel *text_cel = 0;
static bool draw_next = FALSE;
static unsigned char *journal_mem_pool = 0; // holds collection of pages
static unsigned char *journal_mem_ptr = 0;  // start of a page in collection
static unsigned char page_count = 0;
static char tag_value[11];                  // up to 11 digits + term

static void replace_template_tag(char s[], char tag[], char value[])
{
    int32 i, j, k;
    int32 oldlen = strlen(tag);
    int32 newlen = strlen(value);
    int32 len = strlen(s);

    if (newlen > oldlen)
        return;

    // loop per character in source string
    for (i = 0; s[i] != '\0'; i++)
    {
        // search for tag string match
        for (j = 0; tag[j] != '\0' && s[i + j] != '\0' && s[i + j] == tag[j]; j++)
            ;
        
        if (j == oldlen)
        {
            // we found a match of what we want to replace

            // shift string left
            for (k = i + oldlen; k <= len; k++)
                s[k - oldlen + newlen] = s[k];

            // copy replacement
            for (k = 0; k < newlen; k++)
                s[i + k] = value[k];

            return;
        }
    }
}

static jpage_t *add_page(jpage_t *parent_page)
{
    jpage_t *page = (jpage_t*) journal_mem_ptr; // grab mem from pool
    
    if (page_count >= MAX_JOURNAL_PAGES)
        printf("Fatal Error: Memory trample. Too many journal pages. %d out of %d available.\n", page_count, MAX_JOURNAL_PAGES);

    page->next = 0;
    page->prev = 0;

    if (parent_page)
    {
        parent_page->next = page; // child page
        page->prev = parent_page; // back page
    }

    // else, root_page page

    journal_mem_ptr += sizeof(jpage_t); // next mem chunk

    ++page_count;

    return(page);
}

// public 

void init_journals(void)
{
    // TCEL_TAG_UPDATE_TEXT_STRING and TCEL_TAG_FONT are set later

    TagArg tCelArgs[] =
    {
        {TCEL_TAG_FONT, (void*) 0},
        {TCEL_TAG_WIDTH, (void*) 200},
        {TCEL_TAG_HEIGHT, (void*) 200},
        {TCEL_TAG_FORMAT_FLAGS, (void*) (TC_FORMAT_LEFT_JUSTIFY|TC_FORMAT_WORDWRAP)},
        {TCEL_TAG_BG_COLOR, (void*) 0},
        {TCEL_TAG_FG_COLOR0, (void*) MakeRGB15(0,31,0)},
        {TCEL_TAG_CCB_X, (void*) 4325376},
        {TCEL_TAG_CCB_Y, (void*) 2359296},
        {TAG_END, 0}
    };

    // avoid illegal use in constant initialiser error
    tCelArgs[0].ta_Arg = (void*) eng_core.font_desc;
    text_cel = taCreateTextCel(tCelArgs);
    // LAST_CEL(text_cel->tc_CCB);

    // we don't need to worry about freeing this mem pool
    // it will be reused throughout the entire game
    journal_mem_pool = (unsigned char*) AllocMem(sizeof(jpage_t) * MAX_JOURNAL_PAGES, MEMTYPE_DRAM);

    // set up cels
    sprites[LARROW_SPRITE_INDEX]->ccb_XPos = 32 << ML_FRACBITS_16;
    sprites[LARROW_SPRITE_INDEX]->ccb_YPos = 100 << ML_FRACBITS_16;
    sprites[RARROW_SPRITE_INDEX]->ccb_XPos = 280 << ML_FRACBITS_16;
    sprites[RARROW_SPRITE_INDEX]->ccb_YPos = sprites[LARROW_SPRITE_INDEX]->ccb_YPos;

    UNLAST_CEL(text_cel->tc_CCB);
    LINK_CEL(text_cel->tc_CCB, sprites[LARROW_SPRITE_INDEX]);
    LINK_CEL(sprites[LARROW_SPRITE_INDEX], sprites[RARROW_SPRITE_INDEX]);
    LAST_CEL(sprites[RARROW_SPRITE_INDEX]);
}

void show_journal(uint32 journal_num)
{
    active_journal_num = journal_num;
    journal_mem_ptr = journal_mem_pool; // reset pointer to start of pool
    page_count = 0;
	run_app_module(apm_journal_start, apm_journal_update, apm_journal_end);	
}

int32 apm_journal_start(void)
{
    int32 i, j;
    int32 len;
    journal_tp jentry = NULL;

    play_sfx(SFX_KEYBOARD, 100, 0);

    // find journal
    for (i = 0; i < CURRENT_MAP->journal_count; i++)
    {
        if (CURRENT_MAP->journals[i].key == active_journal_num)
        {
            // found it
            jentry = &CURRENT_MAP->journals[i];
            len = strlen(jentry->text);
            
            #if DEBUG_MODE 
                printf("Found journal entry %d, with length %d\n", jentry->key, len);
            #endif 

            break;
        }
    }

    ASSERT(jentry, "Error: Missing journal!\n");

    // start parsing

    root_page = add_page(0);
    current_page = root_page;

    for (i = 0, j = 0; i < len; i++)
    {
        if (j >= MAX_PAGE_LENGTH - 1)
        {
            // too much text
            printf("Error: Journal page text exceeds limit.. truncating..\n");

            j = MAX_PAGE_LENGTH - 1;
            break;
        }

        if (jentry->text[i] == '>')
        {
            // next page            
            current_page->text[j] = '\0'; // signal end
            current_page = add_page(current_page);
            last_page = current_page;
            j = 0; // reset
        }
        else
        {
            // update page text
            current_page->text[j++] = jentry->text[i];
        }
    }

    current_page->text[j] = '\0'; // signal end   

    current_page = root_page;
    draw_next = TRUE;

    #if DEBUG_MODE
        printf("Journal page count %d\n", page_count);
    #endif 

    return(0);
}

int32 apm_journal_update(void)
{
    bool ret = FALSE;

    TagArg textChangeArgs[] =
    {
        {TCEL_TAG_UPDATE_TEXT_STRING, (void*) 0}, // update later
        {TCEL_TAG_REPLACE_EXISTING, (void*) 1},
        {TAG_END, 0}
    };

    SetVRAMPages(eng_core.sport, CURR_SCREEN_BITMAP_BUFFER, 0, eng_core.sc->sc_NumBitmapPages, -1);

    if (draw_next && current_page)
    {
        // template replace
        if (strstr(current_page->text, "__BULLETSFIRED__") != NULL)
        {
            #if DEBUG_MODE
                printf("Replace __BULLETSFIRED__ tag.\n");
            #endif

            sprintf(tag_value, "%d", gamedb->bullets_fired);
            replace_template_tag(current_page->text, "__BULLETSFIRED__", tag_value);
        }

        if (strstr(current_page->text, "__MONSTERSKILLED__") != NULL)
        {
            #if DEBUG_MODE
                printf("Replace __MONSTERSKILLED__ tag.\n");
            #endif

            sprintf(tag_value, "%d", gamedb->monsters_killed);
            replace_template_tag(current_page->text, "__MONSTERSKILLED__", tag_value);
        }

        // update visuals

        textChangeArgs[0].ta_Arg = (void*) current_page->text;
        taModifyTextCel(text_cel, textChangeArgs);
        draw_next = FALSE;

        // do we have a previous page?
        if (current_page == root_page)
            SKIP_CEL(sprites[LARROW_SPRITE_INDEX]);
        else 
            UNSKIP_CEL(sprites[LARROW_SPRITE_INDEX]);

        // do we have a next page?
        if (current_page == last_page)
            SKIP_CEL(sprites[RARROW_SPRITE_INDEX]);
        else 
            UNSKIP_CEL(sprites[RARROW_SPRITE_INDEX]);        
    }
    
    if ( ((JOY_BUTTONS & ControlRight) && !(PREV_JOY_BUTTONS & ControlRight)) ||

         (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_MOUSE) 
            && (MOUSE_BUTTONS & MouseLeft) 
            && !(PREV_MOUSE_BUTTONS & MouseLeft)) )
    {
        current_page = current_page->next;

        if (current_page)
        {
            draw_next = TRUE;
            play_sfx(SFX_KEYBOARD, 100, 0);
        }
        else
        {           
            // no more pages
            ret = TRUE;
        }
    }
    else if ( ((JOY_BUTTONS & ControlLeft) && !(PREV_JOY_BUTTONS & ControlLeft)) ||
    
              (IS_FLAG_SET(eng_core.uconfig_flags, OPT_ENABLE_MOUSE) 
                && (MOUSE_BUTTONS & MouseRight) 
                && !(PREV_MOUSE_BUTTONS & MouseRight)) )
    {
        if (current_page->prev)
        {
            current_page = current_page->prev;
            draw_next = TRUE;
            play_sfx(SFX_KEYBOARD, 100, 0);
        }
    }

    DrawCels(CURR_SCREEN_BITMAP_ITEM, text_cel->tc_CCB);	
    DisplayScreen(CURR_SCREEN_ITEM, 0);
	eng_core.sc->sc_CurrentScreen = 1 - eng_core.sc->sc_CurrentScreen;

    return(ret);
}

int32 apm_journal_end(void) { return(0); }
