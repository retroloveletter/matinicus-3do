#pragma once
#pragma force_top_level

#include "types.h"
#include "graphics.h"
#include "folio.h"


#define FOLIO_NAME "matinicus"

/*
  This value needs to be unique in the SWI space. It will be
  bitshifted left 16 and bitwise or'ed with the function offset.
  Known values used by kernel:
    - DebuggerFolio = 0
    - GraphicsFolio = 2
    - FileFolio = 3
    - AudioFolio = 4
    - MathFolio = 5
    - InternationalFolio = 9
 */
#define MATINICUS_FOLIO 6
#define MATINICUS_FOLIO_SWI (MATINICUS_FOLIO << 16)

#define SWI_DRAWCELSLIGHT (MATINICUS_FOLIO_SWI + 0)

typedef struct MatinicusFolio MatinicusFolio;

struct MatinicusFolio
{
	Folio folio;
};

#ifdef __cplusplus
extern "C" {
#endif

Err OpenMatinicusFolio(void);
Err CloseMatinicusFolio(void);

i32 DrawCelsLight (Item bitmapItem, CCB *ccb);

i32 __swi(SWI_DRAWCELSLIGHT) SWIDrawCelsLight(Bitmap *bitmap, CCB *ccb);

#ifdef __cplusplus
}
#endif
