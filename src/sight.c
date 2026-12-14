#include "matinicus.h"
#include "maths.h"

frac16 point_pov_angle(point2_tp p, pov_tp pov)
{
    frac16 angle_a, angle_b;    

    angle_a = Atan2F16(p->x - pov->pos[X_AXIS], p->y - pov->pos[Z_AXIS]);
    angle_b = Atan2F16(ml_cos_lut[pov->angles[Y_AXIS] >> ML_FRACBITS_16], ml_sin_lut[pov->angles[Y_AXIS] >> ML_FRACBITS_16]);

    angle_a = angle_a - angle_b;
    ml_clamp_angle(&angle_a);    

    return(angle_a);
}

bool sector_los(int32 s1, int32 s2)
{
    int32 index;
    int32 reject_byte;
    int32 reject_bit;

    index = s1 * CURRENT_MAP->sector_count + s2;
    reject_byte = index >> 3;
    reject_bit = 1 << (index&7);

    if (CURRENT_MAP->reject_table[reject_byte] & reject_bit)
        return(FALSE);
	
    return(TRUE);
}

bool in_fov(gobj_tp t1, gobj_tp t2)
{
    frac16 t1_angle = t1->pov.angles[Y_AXIS];
    vec3f16 vec_a, vec_b;
    frac16 proj;

    ml_clamp_angle(&t1_angle);

    vec_a[X_AXIS] = ml_cos_lut[t1_angle >> ML_FRACBITS_16];
    vec_a[Y_AXIS] = 0;
    vec_a[Z_AXIS] = ml_sin_lut[t1_angle >> ML_FRACBITS_16];

    vec_b[X_AXIS] = t2->pov.pos[X_AXIS] - t1->pov.pos[X_AXIS];
    vec_b[Y_AXIS] = 0; 
    vec_b[Z_AXIS] = t2->pov.pos[Z_AXIS] - t1->pov.pos[Z_AXIS];

    proj = Dot3_F16(vec_a, vec_b);

    return(proj >= 0);
}

bool los(gobj_tp t1, gobj_tp t2)
{
    sector_tp sector;
    uint32 i;
    linedef_tp ldef;
    ml_line_t line_a, line_b;

    if (t1->pov.last_known_sector < 0 || t2->pov.last_known_sector < 0)
        return(FALSE);

    // target pov vector
    line_a.x1 = t1->pov.pos[X_AXIS];
    line_a.y1 = t1->pov.pos[Z_AXIS];
    line_a.x2 = t2->pov.pos[X_AXIS];
    line_a.y2 = t2->pov.pos[Z_AXIS];    

    // first check thing 1 sector

    sector = CURRENT_MAP->sectors[t1->pov.last_known_sector];

    for (i = 0; i < sector->linedef_count; i++)
    {
        ldef = &CURRENT_MAP->linedefs[sector->linedef_links[i]];

        if (IS_LDEF_TWOSIDED(ldef) && !IS_FLAG_SET(ldef->flags, LDEF_DOOR_MASK))
            continue;
        
        line_b.x1 = ldef->x1;
        line_b.y1 = ldef->y1;
        line_b.x2 = ldef->x2;
        line_b.y2 = ldef->y2;             

        if (ml_line_intersect(&line_a, &line_b, FALSE)) // FALSE = don't track hit location
        {
            // if ldef is part of a door, only pass if it's open
            if (IS_FLAG_SET(ldef->flags, LDEF_DOOR_MASK))
            {
                // sector will be forward sector
                if (ldef->front_sector_index > -1)
                {
                    if (IS_FLAG_SET(CURRENT_MAP->sectors[ldef->front_sector_index]->flags, (SEC_FLAG_DR_OPEN|SEC_FLAG_DR_OPENING|SEC_FLAG_DR_CLOSING)))
                        continue;
                }
            }

            return(FALSE);
        }
    }

    // do the same for thing 2 sector

    sector = CURRENT_MAP->sectors[t2->pov.last_known_sector];

    for (i = 0; i < sector->linedef_count; i++)
    {
        ldef = &CURRENT_MAP->linedefs[sector->linedef_links[i]];

        if (IS_LDEF_TWOSIDED(ldef) && !IS_FLAG_SET(ldef->flags, LDEF_DOOR_MASK))
            continue;
        
        line_b.x1 = ldef->x1;
        line_b.y1 = ldef->y1;
        line_b.x2 = ldef->x2;
        line_b.y2 = ldef->y2;
        
        if (ml_line_intersect(&line_a, &line_b, FALSE))
        {
            // sector will be forward sector
            if (ldef->front_sector_index > -1)
            {
                if (IS_FLAG_SET(CURRENT_MAP->sectors[ldef->front_sector_index]->flags, (SEC_FLAG_DR_OPEN|SEC_FLAG_DR_OPENING|SEC_FLAG_DR_CLOSING)))
                    continue;
            }

            return(FALSE);
        }
    }

    return(TRUE);
}