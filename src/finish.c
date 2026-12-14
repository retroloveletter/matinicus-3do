#include "matinicus.h"
#include "string.h"
#include "soundfile.h"

static unsigned char *credits_bg;
static CCB *credits_bg_pal;

#define MAX_HEAD_LEN 30
#define MAX_BODY_LEN 50
#define MAX_CREDITS 4

typedef struct
{
	char heading_text[MAX_HEAD_LEN];
	char body_text[MAX_BODY_LEN];
} credit_block_t;

static credit_block_t credit_blocks[MAX_CREDITS];
static unsigned char credit_index;

static void set_credit_block(unsigned char index, char *heading_text, char *body_text)
{
	strcpy(credit_blocks[index].heading_text, heading_text);
	strcpy(credit_blocks[index].body_text, body_text);

	#if DEBUG_MODE
		printf("credit %d len %d %d\n", index, strlen(heading_text), strlen(body_text));
	#endif

	ASSERT((strlen(heading_text) < MAX_HEAD_LEN), "MAX_HEAD_LEN violated.\n");
	ASSERT((strlen(body_text) < MAX_BODY_LEN), "MAX_BODY_LEN violated.\n");
}

static TextCel *tcel_x;
static TextCel *tcel_y;

static void update_credit(unsigned char index)
{
	UpdateTextInCel(tcel_x, TRUE, credit_blocks[index].heading_text);
	UpdateTextInCel(tcel_y, TRUE, credit_blocks[index].body_text);
	tcel_x->tc_CCB->ccb_HDX = 0;
    tcel_x->tc_CCB->ccb_VDY = 0;
	tcel_y->tc_CCB->ccb_HDX = 0;
    tcel_y->tc_CCB->ccb_VDY = 0;
}

// PUBLIC ----------------------------------------------------------------

int32 apm_finish_game_start(void) 
{ 
    #if DEBUG_MODE
		printf("BEGIN CREDITS INIT\n");
 		dump_mem();
	#endif 

	lock_disc_drive();

	if (IS_PAL_REGION())
	{
		credits_bg_pal = (CCB*) LoadCel("Assets/Title/CreditsBGPAL.cel", MEMTYPE_CEL);  
		credits_bg_pal->ccb_HDX = 2 << 20;
		credits_bg_pal->ccb_VDY = 2 << 16;
		UNLAST_CEL(credits_bg_pal);

		#if DEBUG_MODE
			printf("Loading PAL background.\n");
		#endif
	}
	else 
	{
		credits_bg = (unsigned char*) LoadImage("Assets/Title/CreditsBG.imag", NULL, NULL, eng_core.sc);

		#if DEBUG_MODE
			printf("Loading NTSC background.\n");
		#endif
	}

	/* -------------------------------------- */
	/* ******** CHANGE CREDITS HERE ********* */
	/* -------------------------------------- */
	set_credit_block(0, "GAME STORY", "MIKE SMITH");
	set_credit_block(1, "PROGRAMMING", "JOHN ACME");
	set_credit_block(2, "MUSIC", "SASSY SALLY");
	set_credit_block(3, "ARTWORK", "STROPPY SUSAN");

	tcel_x = CreateTextCel(eng_core.font_desc, TC_FORMAT_LEFT_JUSTIFY, 0, 0);
    tcel_x->tc_CCB->ccb_HDX = 0;
    tcel_x->tc_CCB->ccb_VDY = 0;
    tcel_x->tc_CCB->ccb_XPos = 10 << ML_FRACBITS_16;
    tcel_x->tc_CCB->ccb_YPos = 10 << ML_FRACBITS_16;
    SetTextCelColor(tcel_x, 0, MakeRGB15Pair(0,31,0));  

	tcel_y = CreateTextCel(eng_core.font_desc, TC_FORMAT_LEFT_JUSTIFY, 0, 0);
    tcel_y->tc_CCB->ccb_HDX = 0;
    tcel_y->tc_CCB->ccb_VDY = 0;
    tcel_y->tc_CCB->ccb_XPos = 10 << ML_FRACBITS_16;
    tcel_y->tc_CCB->ccb_YPos = 28 << ML_FRACBITS_16;
    SetTextCelColor(tcel_y, 0, MakeRGB15Pair(31,31,31)); 

	UNLAST_CEL(tcel_x->tc_CCB);
	LINK_CEL(tcel_x->tc_CCB, tcel_y->tc_CCB);
	LAST_CEL(tcel_y->tc_CCB);
	
	unlock_disc_drive();	

	play_gen_music("Assets/Maps/Song00", FALSE); // run forever    

	credit_index = 0;

	update_credit(credit_index);

	#if DEBUG_MODE
		printf("END CREDITS INIT\n");
 		dump_mem();
	#endif 

	return(0); 
}

int32 apm_finish_game_update(void)
{
	frac16 temp_f16;	

	// update display
	if (!IS_PAL_REGION()) // NTSC
	{
    	CopyVRAMPages(eng_core.sport, CURR_SCREEN_BITMAP_BUFFER, credits_bg, eng_core.sc->sc_NumBitmapPages, -1);
	}

	if (credit_index < MAX_CREDITS)
	{
		if (tcel_x->tc_CCB->ccb_HDX < (1 << ML_FRACBITS_20))
		{
			tcel_x->tc_CCB->ccb_HDX += 16384;
			tcel_x->tc_CCB->ccb_VDY += 1024;

			tcel_y->tc_CCB->ccb_HDX += 16384;
			tcel_y->tc_CCB->ccb_VDY += 1024;		

			temp_f16 = tcel_x->tc_CCB->ccb_HDX >> 4; // convert to 16:16
	
			temp_f16 = MulSF16(temp_f16, tcel_x->tc_CCB->ccb_Width << ML_FRACBITS_16);
			tcel_x->tc_CCB->ccb_XPos = (160 << ML_FRACBITS_16) - (temp_f16 >> 1);

			temp_f16 = tcel_x->tc_CCB->ccb_VDY;
			temp_f16 = MulSF16(temp_f16, tcel_x->tc_CCB->ccb_Height << ML_FRACBITS_16);
			tcel_x->tc_CCB->ccb_YPos = (100 << ML_FRACBITS_16) - (temp_f16 >> 1);

			tcel_y->tc_CCB->ccb_XPos = tcel_x->tc_CCB->ccb_XPos;
			tcel_y->tc_CCB->ccb_YPos = tcel_x->tc_CCB->ccb_YPos + (18 << ML_FRACBITS_16);

			if (tcel_x->tc_CCB->ccb_HDX >= (1 << ML_FRACBITS_20))
			{
				tcel_x->tc_CCB->ccb_HDX = 1 << ML_FRACBITS_20;
				tcel_x->tc_CCB->ccb_VDY = 1 << ML_FRACBITS_16;
				tcel_y->tc_CCB->ccb_HDX = 1 << ML_FRACBITS_20;
				tcel_y->tc_CCB->ccb_VDY = 1 << ML_FRACBITS_16;

				SleepMSec(eng_core.timeio, 3500);
			}
		}
		else
		{
			tcel_x->tc_CCB->ccb_YPos += 2 << ML_FRACBITS_16;
			tcel_y->tc_CCB->ccb_YPos += 2 << ML_FRACBITS_16;

			if (tcel_x->tc_CCB->ccb_YPos >= (240 << ML_FRACBITS_16))
			{
				if (++credit_index < MAX_CREDITS)
				{
					update_credit(credit_index);
				}				
			}
		}

		if (IS_PAL_REGION())
		{
			LINK_CEL(credits_bg_pal, tcel_x->tc_CCB);
			DrawCels(CURR_SCREEN_BITMAP_ITEM, credits_bg_pal);
			WaitVBL(eng_core.vbl, 1);
		}
		else 
		{
			DrawCels(CURR_SCREEN_BITMAP_ITEM, tcel_x->tc_CCB);			
		}
	}	
    
	DisplayScreen(CURR_SCREEN_ITEM, 0);
    eng_core.sc->sc_CurrentScreen = 1 - eng_core.sc->sc_CurrentScreen;

    return(0);
}

int32 apm_finish_game_end(void) { return(0); } // will never run
