#include "sfx.h"
#include "string.h"
#include "mem.h"
#include "stdio.h"
#include "audio.h" 

#define N_CHANNELS 4

typedef struct
{
    Item item;
} SoundSample;

typedef struct
{
	int32 id;
	bool busy;
	Item instrument;
	Item attachment;
	Item amplitudeKnob; /* Value between 0 and 0x7FFF */
    Item frequencyKnob;
} SFXChannel;

typedef struct
{
	Item instrument;
	Item gainsL[N_CHANNELS];
	Item gainsR[N_CHANNELS];
} SFXMixer;

static SFXMixer mixer;
static SFXChannel channels[N_CHANNELS];
static SoundSample **sound_samples = 0;
static TagArg tags[2];
static int32 sound_sample_counter;
static unsigned char max_sound_samples;

static int32 volume_from_source(frac16 x1, frac16 y1, frac16 x2, frac16 y2)
{
	frac16 dist_squared = ML_GET_SQUARED_DIST(x1, y1, x2, y2);
	int32 range = 8;
	int32 grid_size = 4;
	// frac16 distance = SqrtF16(dist_squared);	
	int32 volume = ((ML_ONE_F16 - DivSF16( dist_squared, SquareSF16((range * grid_size) << ML_FRACBITS_16) )) * 100) >> ML_FRACBITS_16;

	if (volume < 0)
		volume = 0;
	else if (volume > 100)
		volume = 100;

	return((int32)volume);
}

int32 load_sfx(char *path)
{
	SoundSample *sample;
	Item temp;
	int32 sound_index = -1;

	if (sound_sample_counter < max_sound_samples)
	{
		temp = LoadSample(path);
		
		if (temp < 0)
			printf("Error loading %s\n", path);

		sample = (SoundSample*) AllocMem(sizeof(SoundSample), MEMTYPE_DRAM);
        sample->item = temp; // this is just an int
		sound_index = sound_sample_counter;
		sound_samples[sound_sample_counter++] = sample;
	}
	
	return(sound_index);
}

static void stopChannel(int32 index)
{
	TagArg tags[2];
	int32 ampValue;

	if (channels[index].busy)
	{
		tags[0].ta_Tag = AF_TAG_CURRENT;
		tags[1].ta_Tag = TAG_END;
		tags[1].ta_Arg = 0;
		
		do // fade out amplitude to avoid pop
		{			
			GetAudioItemInfo(channels[index].amplitudeKnob, tags);
			ampValue = (int32)tags[0].ta_Arg;		
			ampValue -= 0x1F40;
			if (ampValue < 0) ampValue = 0;
			TweakKnob(channels[index].amplitudeKnob, ampValue);
		} while(ampValue > 0);

		StopInstrument(channels[index].instrument, NULL);
		DetachSample(channels[index].attachment);
		channels[index].busy = FALSE;
	}
}

void unload_sfx(void)
{
	int32 i;
	SoundSample *sample;

	// stop all channels

	stopChannel(0);
	stopChannel(1);
	stopChannel(2);
	stopChannel(3);

	// unload

	for (i = 0; i < sound_sample_counter; ++i)
	{		
		if (sound_samples[i])
		{
			sample = sound_samples[i];
			UnloadSample(sample->item);		
			FreeMem((void*)sample, sizeof(SoundSample));
		}
	}

	memset(sound_samples, 0, sizeof(SoundSample*) * max_sound_samples);
	sound_sample_counter = 0;
}

void init_sfx(unsigned char max_sfx)
{
    int32 i;
    char buffer[50];
	
    mixer.instrument = LoadInstrument("mixer4x2.dsp", 0, 100);

    for (i = 0; i < N_CHANNELS; ++i)
    {
        sprintf(buffer, "LeftGain%d", i);
        mixer.gainsL[i] = GrabKnob(mixer.instrument, buffer);
        sprintf(buffer, "RightGain%d", i);
        mixer.gainsR[i] = GrabKnob(mixer.instrument, buffer);

        TweakKnob(mixer.gainsL[i], 0x6000);
        TweakKnob(mixer.gainsR[i], 0x6000);

        channels[i].instrument = LoadInstrument("sampler.dsp", 0, 100); // Rate-variable sample player
        channels[i].amplitudeKnob = GrabKnob(channels[i].instrument, "Amplitude");
        channels[i].frequencyKnob = GrabKnob(channels[i].instrument, "Frequency");
		channels[i].busy = FALSE;
		channels[i].id = 0;
		channels[i].attachment = -1;

        TweakKnob(channels[i].frequencyKnob, PLAYBACK_RATE);

        sprintf(buffer, "Input%d", i);
        ConnectInstruments(channels[i].instrument, "Output", mixer.instrument, buffer);
    }

	StartInstrument(mixer.instrument, NULL);

	sound_samples = (SoundSample**) AllocMem(sizeof(SoundSample*) * max_sfx, MEMTYPE_DRAM);
	memset(sound_samples, 0, sizeof(SoundSample*) * max_sfx);
	sound_sample_counter = 0;
	max_sound_samples = max_sfx;
}

void play_sfx(int32 id, int32 volume, int32 freq)
{
    int32 i;
	TagArg tags[2];
	int32 ampValue;

	/* Check for invalid sound id */
	if (id < 0 || id >= sound_sample_counter)
	{
		printf("id >= sound_sample_counter %d %d\n", id, sound_sample_counter);
		return;
	}

	/* Check for invalid slot */
	if (!sound_samples[id])
	{
		printf("invalid slot %d\n", id);
		return;
	}

    /* Check volume limits */
	if (volume <= 0) return;
	else if (volume > 100) volume = 100;

	volume = DivSF16(volume << 16, 100 << 16);
	volume = MulSF16(volume, 32767 << 16) >> 16;

	/* Play from available channel */
	for (i = 0; i < N_CHANNELS; ++i)
	{
        if (channels[i].busy && channels[i].id == id)
            stopChannel(i); /* Same sound wants to play, end previous sound early. */

        if (!channels[i].busy)
		{	
            /* Channel is free */
			channels[i].busy = TRUE;
			channels[i].id = id;
			channels[i].attachment = AttachSample(channels[i].instrument, sound_samples[id]->item, NULL);

			if (channels[i].attachment > -1)
			{		
				tags[0].ta_Tag = AF_TAG_SET_FLAGS;
				tags[0].ta_Arg = (void*)AF_ATTF_FATLADYSINGS;
				tags[1].ta_Tag = TAG_END;
	            tags[1].ta_Arg = 0;

				SetAudioItemInfo(channels[i].attachment, tags);
				
				if (freq != 0)
					TweakKnob(channels[i].frequencyKnob, freq);
				else 
					TweakKnob(channels[i].frequencyKnob, PLAYBACK_RATE);

				#if 1
					// fade in amplitude to avoid pop
					ampValue = 0;
					TweakKnob(channels[i].amplitudeKnob, ampValue);
					StartInstrument(channels[i].instrument, NULL);

					while (ampValue != volume)
					{	
						ampValue += 0x0FA0;
						if (ampValue > volume) ampValue = volume;
						TweakKnob(channels[i].amplitudeKnob, ampValue);
					}
				#else 
					TweakKnob(channels[i].amplitudeKnob, volume);
					StartInstrument(channels[i].instrument, NULL);
				#endif
			}

            break;
		}
	}
}

void update_sounds(void)
{
	int32 i;

	for (i = 0; i < N_CHANNELS; ++i)
	{
		if (channels[i].busy)
		{
			tags[0].ta_Tag = AF_TAG_STATUS;
			tags[1].ta_Tag = TAG_END;
            tags[1].ta_Arg = 0;

			GetAudioItemInfo(channels[i].instrument, tags);

			if ((int32)(tags[0].ta_Arg) == AF_STOPPED)
				stopChannel(i);
		}
	}
}

void play_sfx_from_source(int32 id, frac16 x1, frac16 y1, frac16 x2, frac16 y2)
{
	int32 volume;
	
	if (id > -1)
	{
		volume = volume_from_source(x1, y1, x2, y2);
		play_sfx(id, volume, 0);
	}
}
