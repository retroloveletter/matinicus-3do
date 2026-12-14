#ifndef SFX_H 
#define SFX_H 

#define NORMAL_RATE (0x8000)
#define SAMPLE_RATE (44100)
#define RECORDED_RATE (11025)
#define PLAYBACK_RATE ((RECORDED_RATE * NORMAL_RATE) / SAMPLE_RATE) // 11025 Hz

#include "types.h"
#include "maths.h"

void init_sfx(unsigned char max_sfx);

int32 load_sfx(char *path);

/**
 * @brief Play a sample
 * 
 * @param id sound index, see load_sfx()
 * @param volume 1 to 100, 0 will be ignored and > 100 will be clamped to max
 * @param rate Set to 0 for default playback rate
 */
void play_sfx(int32 id, int32 volume, int32 rate); 

/**
 * @brief Attenuation variant. Volume will be based on distance between x1 y1 and x2 y2.
 * 
 * @param id 
 * @param x1 
 * @param y1 
 * @param x2 
 * @param y2 
 */
void play_sfx_from_source(int32 id, frac16 x1, frac16 y1, frac16 x2, frac16 y2);


void update_sounds(void);

#endif // SFX_H