#include "matinicus.h"

#include "string.h"
#include "soundfile.h"

/* PRIVATE -------------------------------------------------- */

static char music_filepath[28];
static SoundFilePlayer* sfp;
static Item gmusic_thread_ready;
static Item gmusic_thread_done;
static Item parent_task_item;
static Item child_task_item;
static bool abort_gen_music;
static bool gen_music_busy;
static Item amplitude_knob;
static bool gen_run_once;

static void gen_music_thread(void)
{
	int32 sig_in;
	int32 sigs_needed;
	int32 service_result;	

	lock_disc_drive();

	OpenAudioFolio();

	// setup music
	// run-once code
	sfp = CreateSoundFilePlayer(NUMBUFFS, BUFSIZE, NULL);
	sfp->sfp_Flags |= (SFP_NO_SAMPLER);	
	
	sfp->sfp_SamplerIns = LoadInstrument("system/audio/dsp/fixedmonosample.dsp", 0, 100);
	amplitude_knob = GrabKnob(sfp->sfp_SamplerIns, "Amplitude");

	ASSERT(disc_lock_sem > -1, "Initialized disc semaphore.\n");

	LoadSoundFile(sfp, music_filepath);

	unlock_disc_drive();

	// let client know we are ready
    SendSignal(parent_task_item, gmusic_thread_ready);
play_again:
	#if DEBUG_MODE
		printf("Begin gen music at amp %d\n", music_amplitudes[eng_core.uconfig_amp_slot]);
	#endif

	// TweakKnob(amplitude_knob, last_amp);
	StartSoundFile(sfp, music_amplitudes[eng_core.uconfig_amp_slot]);

	sig_in = 0;
	sigs_needed = 0;

	// spool music
	do
	{
		// sig_in is the mask that tells ServiceSoundFile() which buffers the spooler should write to. A starting
		// value of 0 means don't spool to any buffers, yet. It will still update sigs_needed for the wait signal.

		// sigs_needed is used by ServiceSoundFile() to receive the signals the task should wait for.

		// service_result is unused
		LockSemaphore(disc_lock_sem, SEM_WAIT);
		service_result = ServiceSoundFile(sfp, sig_in, &sigs_needed);
		UnlockSemaphore(disc_lock_sem);		

		if (sigs_needed) // for music spooling
			sig_in = WaitSignal(sigs_needed);
        
        if (abort_gen_music) break;
	} while(sigs_needed);

	// make sure nothing is left in the queue
	// reuse amp_value here as a 'sig result' value
	sig_in = GetCurrentSignals() & sigs_needed;
	if (sig_in)	WaitSignal(sig_in);

	StopSoundFile(sfp); // no matter what, call this

    if (!abort_gen_music)
    {
		if (!gen_run_once)
		{
			// rewind
			#if DEBUG_MODE
				printf("Restarting song.\n");
			#endif
			RewindSoundFile(sfp);
			goto play_again;
		}
	}

	UnloadSoundFile(sfp);
	
	// calling UnloadInstrument() causes an error within DeleteSoundFilePlayer()
	// UnloadSoundFile() appears to call UnloadInstrument() per Portfolio code.
	// UnloadInstrument(sfp->sfp_SamplerIns);
	
	DeleteSoundFilePlayer(sfp);

    ScavengeMem();    

	CloseAudioFolio();

	gen_music_busy = FALSE;

    SendSignal(parent_task_item, gmusic_thread_done);   

	#if DEBUG_MODE
		printf("Exiting gen music thread.\n");
	#endif	
}

/* PUBLIC -------------------------------------------------- */

bool is_gen_music_busy(void)
{
	return(gen_music_busy);
}

void play_gen_music(char *filepath, bool run_once)
{
	if (gen_music_busy)
	{
		printf("Warning: play_gen_music() called while gen music thread is busy.\n");
		return;
	}

	gen_run_once = run_once;
    gen_music_busy = TRUE;
    abort_gen_music = FALSE;
    gmusic_thread_ready = AllocSignal(0);
	gmusic_thread_done = AllocSignal(0);
    strcpy(music_filepath, filepath);
    parent_task_item = CURRENTTASK->t.n_Item;
	child_task_item = CreateThread("gen_music_thread", CURRENTTASK->t.n_Priority, gen_music_thread, 4000);
	WaitSignal(gmusic_thread_ready);
}

void stop_gen_music(void)
{		
    abort_gen_music = TRUE;

    // wait for thread to finish up
    WaitSignal(gmusic_thread_done);

	if (gen_music_busy)
		printf("Error: gen_music_busy is set after gen thread ended.\n");

	FreeSignal(gmusic_thread_ready);
	FreeSignal(gmusic_thread_done);

    ScavengeMem();
}

void update_gen_amp(signed char amp_slot)
{	
	if (amp_slot < 0) amp_slot = 0;
	else if (amp_slot >= MAX_MUSIC_AMP_OPTIONS) amp_slot = MAX_MUSIC_AMP_OPTIONS - 1;

	eng_core.uconfig_amp_slot = amp_slot;

	#if DEBUG_MODE
		printf("update_gen_amp() Set amp slot %d -> amp %d\n", eng_core.uconfig_amp_slot, music_amplitudes[eng_core.uconfig_amp_slot]);
	#endif
	
	TweakKnob(amplitude_knob, music_amplitudes[eng_core.uconfig_amp_slot]);
}