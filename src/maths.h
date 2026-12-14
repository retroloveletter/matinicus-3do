/**
 * @file maths.h
 * @brief ml_ prefix stands for math library. Ensure client opens math folio before calling any 
 * functions from this lib.
 */
#ifndef MATHS_H 
#define MATHS_H

// 3DO lib dependencies
#include "operamath.h"

#define ML_FRACBITS_16 16
#define ML_FRACBITS_20 20
#define ML_MAX_ANGLES 256
#define ML_MAX_ANGLES_F16 16777216
#define ML_ANG_0 0
#define ML_ANG_32_F16 2097152
#define ML_ANG_64_F16 4194304
#define ML_ANG_96_F16 6291456
#define ML_ANG_128_F16 8388608
#define ML_ANG_160_F16 10485760
#define ML_ANG_192_F16 12582912
#define ML_ANG_224_F16 14680064
#define ML_ONE_F16 65536
#define ML_ABS_VALUE(v) (((v) < 0) ? -(v) : (v))
// a2 + b2
#define ML_GET_SQUARED_DIST(x1, y1, x2, y2) (SquareSF16((x2) - (x1)) + SquareSF16((y2) - (y1)))
#define ML_MAGNITUDE(x,y) ( SqrtF16(SquareSF16(x) + SquareSF16(y)) )
#define ML_VECTOR_FROM(a, b) (a-b)

#define ML_SQUARE(a)((a)*((a)>>ML_FRACBITS_16))

#define IS_POW2(x) ((x > 0) && (x & (x - 1)) == 0)

// only pass variables in pure form, don't pass expressions to these macros
#define FAST_CLAMP_ZERO(x) (x &= ~(x >> 31))
#define FAST_CLAMP_MAX(x,max) (x -= (x - max) & ~((x - max) >> 31))

extern frac16 ml_cos_lut[ML_MAX_ANGLES];
extern frac16 ml_sin_lut[ML_MAX_ANGLES];
extern frac16 ml_tan_lut[ML_MAX_ANGLES];
extern frac16 ml_intersect_x;       // holds last recorded intersection point
extern frac16 ml_intersect_y;

typedef struct 
{
    frac16 x1;
    frac16 y1;
    frac16 x2;
    frac16 y2;
} ml_line_t, *ml_line_tp;

typedef struct 
{
    frac16 cx;
    frac16 cy;
    frac16 r;
} ml_circle_t, *ml_circle_tp;

typedef struct 
{
    frac16 x;   // upper left x
    frac16 y;   // upper left y
    frac16 w;   // width
    frac16 h;   // height
} ml_rect_t, *ml_rect_tp;

void ml_init_maths(void);
void ml_angle_to_vector(frac16 *vector, frac16 angle);
void ml_clamp_angle(frac16 *angle);
void ml_rot_many_yaxis(vec3f16 *dest, vec3f16 *source, frac16 angle, int32 count);
uint32 log2_from(uint32 x);

/**
 * @brief Convert vector into unit vector and store the original vector length in mag.
 * This function assumes 0,0 is the initial vector point and that it extends in 2 
 * dimenisons.
 * 
 * @param x Vector x
 * @param y Vector y
 * @param mag 
 */
void ml_normalize_vector(frac16 *x, frac16 *y, frac16 *mag);

/**
 * @brief 3D vector
 * 
 * @param x 
 * @param y 
 * @param z 
 * @param mag 
 */
void ml_normalize_vector3(frac16 *x, frac16 *y, frac16 *z, frac16 *mag);

/**
 * @brief Test if line intersects circle.
 * 
 * @param circle 
 * @param line 
 * @return bool 
 */
bool ml_line_circle_intersect(ml_line_tp line, ml_circle_tp circle);

/**
 * @brief Test if two circles are intersecting.
 * 
 * @param circle_1 
 * @param circle_2 
 * @return bool 
 */
bool ml_circle_intersect(ml_circle_tp circle_1, ml_circle_tp circle_2);

/**
 * @brief Test intersection between line a and b.
 * 
 * @param line_a 
 * @param line_b 
 * @param save Store results into ml_intersect_x/y
 * @return bool 
 */
bool ml_line_intersect(ml_line_tp line_a, ml_line_tp line_b, bool save);

void ml_calc_normal(frac16 vecx_1, frac16 vecy_1, frac16 vecx_2, frac16 vecy_2, vec3f16 result);

/**
 * @brief Test if point is inside circle.
 * @param px Test point x
 * @param py Test point y
 * @param cr2 Circle radius squared
 * @return bool
 */
bool ml_point_circle(frac16 px, frac16 py, frac16 cx, frac16 cy, frac16 cr2);

#endif // MATHS_H