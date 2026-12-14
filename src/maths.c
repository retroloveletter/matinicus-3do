#include "maths.h"

frac16 ml_cos_lut[ML_MAX_ANGLES];
frac16 ml_sin_lut[ML_MAX_ANGLES];
frac16 ml_tan_lut[ML_MAX_ANGLES];
frac16 ml_intersect_x;
frac16 ml_intersect_y;

void ml_calc_normal(frac16 vecx_1, frac16 vecy_1, frac16 vecx_2, frac16 vecy_2, vec3f16 result)
{
	vec3f16 line_a;
	vec3f16 line_b;

	line_a[0] = vecx_1;
	line_a[1] = vecy_1;
	line_a[2] = 0;

	line_b[0] = vecx_2;
	line_b[1] = vecy_2;
	line_b[2] = 0;

	Cross3_F16(result, line_b, line_a);					
}

bool ml_line_intersect(ml_line_tp line_a, ml_line_tp line_b, bool save)
{
    frac16 s1_x, s1_y;
	frac16 s2_x, s2_y;
    frac16 s, t;

	// easy checks first, check extents of line

	if (line_a->y1 > line_b->y1 && line_a->y1 > line_b->y2 && line_a->y2 > line_b->y1 && line_a->y2 > line_b->y2)
		return(FALSE);

	if (line_a->y1 < line_b->y1 && line_a->y1 < line_b->y2 && line_a->y2 < line_b->y1 && line_a->y2 < line_b->y2)
		return(FALSE);

	if (line_a->x1 > line_b->x1 && line_a->x1 > line_b->x2 && line_a->x2 > line_b->x1 && line_a->x2 > line_b->x2)
		return(FALSE);

	if (line_a->x1 < line_b->x1 && line_a->x1 < line_b->x2 && line_a->x2 < line_b->x1 && line_a->x2 < line_b->x2)
		return(FALSE);

	// hard check last

    s1_x = line_a->x2 - line_a->x1;
	s1_y = line_a->y2 - line_a->y1;
    s2_x = line_b->x2 - line_b->x1;
	s2_y = line_b->y2 - line_b->y1;

	// reuse t to save stack
	t = MulSF16(-s2_x, s1_y) + MulSF16(s1_x, s2_y);

	if (t == 0)
	{
		// lines are parallel or collinear
		// easy checks above should catch this, but avoid divide by zero just in case
		return(FALSE);
	}

	s = DivSF16( MulSF16(-s1_y, line_a->x1 - line_b->x1) + MulSF16(s1_x, line_a->y1 - line_b->y1), t );

	if (s >= 0 && s <= 65536) // check first to save a calc
	{
		// reuse s to save stack 
		s = MulSF16(-s2_x, s1_y) + MulSF16(s1_x, s2_y);

		if (s == 0)
		{
			// lines are parallel or collinear
			// easy checks above should catch this, but avoid divide by zero just in case
			return(FALSE);
		}

		t = DivSF16( MulSF16(s2_x, line_a->y1 - line_b->y1) - MulSF16(s2_y, line_a->x1 - line_b->x1), s );

		if (t >= 0 && t <= 65536)
		{
			// collision detected

			if (save)
			{
				ml_intersect_x = line_a->x1 + MulSF16(t, s1_x);
				ml_intersect_y = line_a->y1 + MulSF16(t, s1_y);
			}

			return(TRUE);
		}
	}

    return(FALSE);
}

/**
 * Calculate the closest point on a line to the center of the circle.
 * Compare the distance between these two points and the radius.
 */
bool ml_line_circle_intersect(ml_line_tp line, ml_circle_tp circle)
{
    vec3f16 ab; // line vector
	vec3f16 ap; // vector from line to circle center
	frac16 d;
    frac16 px;  // closest point on the line
    frac16 py;

	ab[0] = line->x2 - line->x1;
	ab[1] = line->y2 - line->y1;
	ab[2] = 0; // not used

	ap[0] = circle->cx - line->x1;
	ap[1] = circle->cy - line->y1;
	ap[2] = 0; // not used

    d = SquareSF16(ab[0]) + SquareSF16(ab[1]);	

    if (d == 0)
        d = 65; // very small number to avoid divide by zero

    d = DivSF16(Dot3_F16(ap, ab), d);

	if (d <= 0)
	{
		// point a is closest       
        px = line->x1;
        py = line->y1;
	}
	else if (d >= 65536)
	{
		// point b is closest
		px = line->x2;
		py = line->y2;
	}
	else 
	{
		// somewhere between points A and B
		px = line->x1 + MulSF16(ab[0], d);
		py = line->y1 + MulSF16(ab[1], d);
	}	   

	if ( (SquareSF16(circle->cx - px) + SquareSF16(circle->cy - py)) <= SquareSF16(circle->r) )
	{
		return(TRUE);
	}

    return(FALSE);
}

void ml_angle_to_vector(frac16 *vector, frac16 angle)
{
    // cos and sin tables are already unit vectors
    ml_clamp_angle(&angle); // just in case
    vector[0] = ml_cos_lut[angle >> ML_FRACBITS_16];
    vector[1] = ml_sin_lut[angle >> ML_FRACBITS_16];		
}

void ml_clamp_angle(frac16 *angle)
{
	if (*angle < 0)
		*angle += ML_MAX_ANGLES_F16;

	if (*angle >= ML_MAX_ANGLES_F16)
		*angle -= ML_MAX_ANGLES_F16;

	// just in case we get an egregious input
	if ((*angle) < 0 || (*angle) >= ML_MAX_ANGLES_F16)		
	{
		while ((*angle) < 0) *angle += ML_MAX_ANGLES_F16;
		while ((*angle) >= ML_MAX_ANGLES_F16) *angle -= ML_MAX_ANGLES_F16;

		#if DEBUG_MODE
			printf("WARNING: ml_clamp_angle() required multiple rotations.\n");
		#endif
	}	
}

void ml_init_maths(void)
{
	uint32 i;

	// build trig LUTs

	for (i = 0; i < ML_MAX_ANGLES; i++)
	{
		ml_cos_lut[i] = CosF16(i << ML_FRACBITS_16);
		ml_sin_lut[i] = SinF16(i << ML_FRACBITS_16);

		if (ml_cos_lut[i] != 0)
			ml_tan_lut[i] = DivSF16(ml_sin_lut[i], ml_cos_lut[i]);
		else 
			ml_tan_lut[i] = 0;
	}
}

void ml_rot_many_yaxis(vec3f16 *dest, vec3f16 *source, frac16 angle, int32 count)
{
	mat33f16 rot;
	
	// ml_clamp_angle(&angle);

	rot[0][0] = CosF16(angle);
	rot[0][1] = 0;
	rot[0][2] = -(-SinF16(angle));
	rot[1][0] = 0;
	rot[1][1] = ML_ONE_F16;
	rot[1][2] = 0;
	rot[2][0] = -(SinF16(angle));
	rot[2][1] = 0;
	rot[2][2] = CosF16(angle);

	MulManyVec3Mat33_F16(dest, source, rot, count);
}

void ml_normalize_vector(frac16 *x, frac16 *y, frac16 *mag)
{
    *mag = SqrtF16(SquareSF16(*x) + SquareSF16(*y));
    *x = DivSF16(*x, *mag);
    *y = DivSF16(*y, *mag);
}

void ml_normalize_vector3(frac16 *x, frac16 *y, frac16 *z, frac16 *mag)
{
    *mag = SqrtF16(SquareSF16(*x) + SquareSF16(*y) + SquareSF16(*z));
    *x = DivSF16(*x, *mag);
    *y = DivSF16(*y, *mag);
	*z = DivSF16(*z, *mag);
}

uint32 log2_from(uint32 x)
{
	switch(x)
	{
		case 1:
			x = 2;
			break;
		case 2:
			x = 4;
			break;
		case 3:
			x = 8;
			break;
		case 4:
			x = 16;
			break;
		case 5:
			x = 32;
			break;
		case 6:
			x = 64;
			break;
		case 7:
			x = 128;
			break;
		default:
			x = 0;
	}

	return(x);
}

// avoid using square root, compare squares
bool ml_circle_intersect(ml_circle_tp circle_1, ml_circle_tp circle_2)
{
	frac16 dist_squared = SquareSF16(circle_2->cx - circle_1->cx) + SquareSF16(circle_2->cy - circle_1->cy);
	frac16 radius_squared = SquareSF16(circle_1->r + circle_2->r);

	if (dist_squared <= radius_squared)
	{
		// overlapping circles
		return(TRUE);
	}

	return(FALSE);
}

bool ml_point_circle(frac16 px, frac16 py, frac16 cx, frac16 cy, frac16 cr2)
{
	frac16 dist_squared = SquareSF16(px - cx) + SquareSF16(py - cy);
	// circle radius is already squared
	if (dist_squared <= cr2)
	{
		// overlapping
		return(TRUE);
	}

	return(FALSE);
}