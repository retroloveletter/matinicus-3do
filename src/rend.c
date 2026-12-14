#include "matinicus.h"
#include "maths.h"
#include "string.h"

// private ----------------------------------------------------------------------------------------

#define SEC_CAM_X(sector, quad, index) (sector->camera_vertices[quad->vertex_luts[index]][X_AXIS])
#define SEC_CAM_Y(sector, quad, index) (sector->camera_vertices[quad->vertex_luts[index]][Y_AXIS])
#define SEC_CAM_Z(sector, quad, index) (sector->camera_vertices[quad->vertex_luts[index]][Z_AXIS])
#define SET_SEC_CAM_X(sector, quad, index, value) (sector->camera_vertices[quad->vertex_luts[index]][X_AXIS] = value)
#define SET_SEC_CAM_Y(sector, quad, index, value) (sector->camera_vertices[quad->vertex_luts[index]][Y_AXIS] = value)
#define SET_SEC_CAM_Z(sector, quad, index, value) (sector->camera_vertices[quad->vertex_luts[index]][Z_AXIS] = value)
#define THING_CAM_X(thing, index) (sprite_camera[thing->quad.vertex_luts[index]][X_AXIS])
#define THING_CAM_Y(thing, index) (sprite_camera[thing->quad.vertex_luts[index]][Y_AXIS])
#define THING_CAM_Z(thing, index) (sprite_camera[thing->quad.vertex_luts[index]][Z_AXIS])

#define MAT44_BYTES 64

static mat44f16 view_matrix;
static int32 sprite_index;
static sector_tp marked_sectors[MAX_SEC_BATCH_SIZE]; // sectors analyzed by portal system
static sector_tp rend_sectors[MAX_SEC_BATCH_SIZE]; // sectors render-approved by portal system
static unsigned char marked_sec_count;
static uint32 rend_sec_count;
static uint32 sprite_count;
static vec4f16 sprite_world[SEC_SPRITE_BUFFER_SIZE];
static vec4f16 sprite_camera[SEC_SPRITE_BUFFER_SIZE];
static gobj_tp sector_things[MAX_SPRITES_PER_SEC];
static frac16 zlut[Z_LUT_SIZE];

static void clear_marked_sectors(void)
{
	unsigned char i;

	for (i = 0; i < marked_sec_count; i++)
		UNSET_FLAG(marked_sectors[i]->flags, SEC_FLAG_MARKED);

	marked_sec_count = 0;
	// batch_rejected = 0;
	// secs_culled = 0;
}

static int32 get_closest_sector(pov_tp pov)
{
	int32 closest_sector = -1;
	frac16 closest_dist = 2147483647; // some obscene starting value	
	frac16 dist;
	uint32 index = 0;

	// squared distance is good enough

	while (index < CURRENT_MAP->sector_count)
	{
		// dist = AbsVec3_F16(vector); AbsVec3_F16() is returning 0.. never worked?
		dist = SquareSF16(CURRENT_MAP->sectors[index]->world_center[X_AXIS] - pov->pos[X_AXIS]) 
			 + SquareSF16(CURRENT_MAP->sectors[index]->world_center[Y_AXIS] - pov->pos[Z_AXIS]); 

		if (dist < closest_dist)
		{
			closest_dist = dist; 
			closest_sector = index;
		}

		++index;
	}

	return(closest_sector);
}

/**
 * @brief Recursively batch sectors for rendering. Each linedef will 
 * be traversed to continue the scan. Sectors get marked to prevent 
 * the same ones from being processed repeatedly. Only parent sectors
 * are added to the rend list as child sectors are rendered when they 
 * are. This gives a little more control over the limited sorting 
 * logic. So this code only traverses child sector linedefs to further
 * the scan, otherwise nothing would render if the player stood inside
 * a child sector.
 * 
 * @param current_sector_index 
 * @param cam 
 */
static void batch_nearby_sectors(int32 current_sector_index, camera_tp cam)
{
	int32 i;
	sector_tp sector;	
	linedef_tp ldef;	

	// safety check
	if (current_sector_index < 0)
		return;

	if (marked_sec_count >= MAX_SEC_BATCH_SIZE)
	{
		printf("|||||||||||| Error: marked_sec_count full, skip batch. ||||||||||||\n");
		return;
	}
	
	sector = CURRENT_MAP->sectors[current_sector_index];

	// prevent processing more than once per frame
	if (IS_FLAG_SET(sector->flags, SEC_FLAG_MARKED))
		return;
	
	// mark this sector to let algo know we have analyzed it
	SET_FLAG(sector->flags, SEC_FLAG_MARKED);

	marked_sectors[marked_sec_count++] = sector;

	// check if sector has LOS to root sector 
	if (camera.pov->last_known_sector > -1 && camera.pov->last_known_sector != sector->index)
	{
		// try to cull entire sector
		if (!aabb_intersect(&sector->aabb, &camera.aabb))
		{
			// ++secs_culled;		
			return;
		}

		// cull without line of sight from sector A to B
		if (!sector_los(sector->index, camera.pov->last_known_sector))
		{
			// ++batch_rejected;
			return;
		}
	}

	if (!(sector->flags & SEC_FLAG_PARENT))
	{
		// child sector
		// don't add, just keep batching neighbors
		// the parent will pick this up during rendering
		for (i = 0; i < sector->linedef_count; i++)
		{
			ldef = get_linedef(sector->linedef_links[i], CURRENT_MAP);
			// for each sector linedef portal
			if (ldef->front_sector_index > -1 && ldef->front_sector_index != sector->index)
				batch_nearby_sectors(ldef->front_sector_index, cam);

			if (ldef->back_sector_index > -1 && ldef->back_sector_index != sector->index)
				batch_nearby_sectors(ldef->back_sector_index, cam);
		}

		return;
	}	

	sector->priority = ML_SQUARE(sector->world_center[X_AXIS]-cam->pov->pos[X_AXIS]) + ML_SQUARE(sector->world_center[Y_AXIS]-cam->pov->pos[Z_AXIS]);

	if (rend_sec_count >= MAX_SEC_BATCH_SIZE)
	{
		#if DEBUG_MODE
			printf("Error: batch_nearby_sectors() rend_sec_count out of bounds.\n");
		#endif

		return; // just in case
	}	

	rend_sectors[rend_sec_count++] = sector;
		
	// for each sector linedef
	for (i = 0; i < sector->linedef_count; i++)
	{
		ldef = get_linedef(sector->linedef_links[i], CURRENT_MAP);
		
		// for each sector linedef portal
		if (ldef->front_sector_index > -1 && ldef->front_sector_index != sector->index)
			batch_nearby_sectors(ldef->front_sector_index, cam);

		if (ldef->back_sector_index > -1 && ldef->back_sector_index != sector->index)
			batch_nearby_sectors(ldef->back_sector_index,  cam);
	}
}

/**
 * @brief Update view matrix from input camera. The view matrix is a single
 * matrix that holds the inverse of the camera's translation and rotation.
 * A 3D point/vertex in "world" space may be multiplied by this matrix to 
 * calculate "camera" space. Inverse data is used in order to rotate and 
 * translate geometry around the camera, such that the camera is virtually
 * at the origin with no rotation. Call this if camera is moved or rotated.
 * 
 * @param cam POV to build view matrix from
 */
static void update_view_matrix(camera_tp cam)
{
	mat44f16 trans;
	mat44f16 yrot;
	mat44f16 xrot;
	mat44f16 zrot;
	mat44f16 rot;
	uint32 flags = 0;
	cam->view_angles[X_AXIS] = cam->pov->angles[X_AXIS] + cam->angle_offset[X_AXIS];
	cam->view_angles[Y_AXIS] = ML_ANG_64_F16 - (cam->pov->angles[Y_AXIS] + cam->angle_offset[Y_AXIS]);
	cam->view_angles[Z_AXIS] = cam->pov->angles[Z_AXIS] + cam->angle_offset[Z_AXIS];

	trans[0][0] = ML_ONE_F16;
	trans[0][1] = 0;
	trans[0][2] = 0;
	trans[0][3] = 0;
	trans[1][0] = 0;
	trans[1][1] = ML_ONE_F16;
	trans[1][2] = 0;
	trans[1][3] = 0;
	trans[2][0] = 0;
	trans[2][1] = 0;
	trans[2][2] = ML_ONE_F16;
	trans[2][3] = 0;
	trans[3][0] = -(cam->pov->pos[X_AXIS] + cam->pos_offset[X_AXIS]);
	trans[3][1] = -(cam->pov->pos[Y_AXIS] + cam->pos_offset[Y_AXIS] + cam->pov->height);
	trans[3][2] = -(cam->pov->pos[Z_AXIS] + cam->pos_offset[Z_AXIS]);
	trans[3][3] = ML_ONE_F16;

	if (cam->view_angles[X_AXIS])
	{
		flags |= 1;

		ml_clamp_angle(&cam->view_angles[X_AXIS]);

		xrot[0][0] = ML_ONE_F16;
		xrot[0][1] = 0;
		xrot[0][2] = 0;
		xrot[0][3] = 0;
		xrot[1][0] = 0;
		xrot[1][1] = ( CosF16(cam->view_angles[X_AXIS]));
		xrot[1][2] = -(SinF16(cam->view_angles[X_AXIS]));
		xrot[1][3] = 0;
		xrot[2][0] = 0;
		xrot[2][1] = ( SinF16(cam->view_angles[X_AXIS]));
		xrot[2][2] = ( CosF16(cam->view_angles[X_AXIS]));
		xrot[2][3] = 0;
		xrot[3][0] = 0;
		xrot[3][1] = 0;
		xrot[3][2] = 0;
		xrot[3][3] = ML_ONE_F16;
	}

	if (cam->view_angles[Y_AXIS])
	{
		flags |= 2;

		ml_clamp_angle(&cam->view_angles[Y_AXIS]);

		yrot[0][0] = ( CosF16(cam->view_angles[Y_AXIS]));
		yrot[0][1] = 0;
		yrot[0][2] = -(-SinF16(cam->view_angles[Y_AXIS]));
		yrot[0][3] = 0;
		yrot[1][0] = 0;
		yrot[1][1] = ML_ONE_F16;
		yrot[1][2] = 0;
		yrot[1][3] = 0;
		yrot[2][0] = -( SinF16(cam->view_angles[Y_AXIS]));
		yrot[2][1] = 0;
		yrot[2][2] = ( CosF16(cam->view_angles[Y_AXIS]));
		yrot[2][3] = 0;
		yrot[3][0] = 0;
		yrot[3][1] = 0;
		yrot[3][2] = 0;
		yrot[3][3] = ML_ONE_F16;	
	}

	if (cam->view_angles[Z_AXIS])
	{
		flags |= 4;

		ml_clamp_angle(&cam->view_angles[Z_AXIS]);

		zrot[0][0] = CosF16(cam->view_angles[Z_AXIS]);
		zrot[0][1] = -(SinF16(cam->view_angles[Z_AXIS]));
		zrot[0][2] = 0;
		zrot[0][3] = 0;

		zrot[1][0] = SinF16(cam->view_angles[Z_AXIS]);
		zrot[1][1] = CosF16(cam->view_angles[Z_AXIS]);
		zrot[1][2] = 0;
		zrot[1][3] = 0;
		
		zrot[2][0] = 0;
		zrot[2][1] = 0;
		zrot[2][2] = ML_ONE_F16;
		zrot[2][3] = 0;
		
		zrot[3][0] = 0;
		zrot[3][1] = 0;
		zrot[3][2] = 0;
		zrot[3][3] = ML_ONE_F16;
	}

	switch (flags)
	{
		case 1: // x only
			memcpy(rot, xrot, MAT44_BYTES);
			break;
		case 2: // y only
			memcpy(rot, yrot, MAT44_BYTES);
			break;
		case 4: // z only
			memcpy(rot, zrot, MAT44_BYTES);
			break;
		case 3: // x and y
			MulMat44Mat44_F16(rot, yrot, xrot);
			break;
		case 5: // x and z
			MulMat44Mat44_F16(rot, xrot, zrot);
			break;
		case 6: // y and z
			MulMat44Mat44_F16(rot, yrot, zrot);
			break;
		case 7: // x y and z
		{
			mat44f16 res;
			MulMat44Mat44_F16(res, yrot, xrot);
			MulMat44Mat44_F16(rot, res, zrot);
			break;
		}
		default:			
			break;
	}

	if (flags == 0) // translate only
		memcpy(view_matrix, trans, MAT44_BYTES);
	else			// translate + rotation
		MulMat44Mat44_F16(view_matrix, trans, rot); // concat matrices
}

static void subsort_rend_list(int32 begin, int32 end)
{
	int32 inner, outer;
	renderable_tp key;

	for (outer = begin+1; outer < end; outer++)
	{
		key = rend_list[outer];
		inner = outer - 1;

		if (rend_list[inner]->z < key->z)
		{
			// sort in descending order
			while (inner >= begin && rend_list[inner]->z < key->z)
			{
				rend_list[inner+1] = rend_list[inner];
				--inner;
			}

			rend_list[inner+1] = key;
		}
	}	
}

/**
 * Make sure to prune all you can before calling this. A wall quad should
 * be partially visible with z values behind the camera on one side.
 * Here, 'wall' is synonymous with 'quad'. It is just named this way
 * for context. Only 'walls' need to be z-clipped as floor and ceiling quads
 * get culled prior to causing overflows.
 * 
 * Math explanation:
 * 
 * P0 + t(P1 - P0)
 * Ax + By + Cz = 0
 * 
 * 1. Calc vector P1 - P0
 * 2. Solve for t
 * 3. Solve for clip xyz
 * 
 * Since the camera's normal is 0,0,1, Ax and By go away. This makes math simpler.
*/
static ufrac16 clip_wall_near(vec3f16 a, vec3f16 b, frac16 z_clip)
{
	vec3f16 qpv;
	frac16 t;
	frac16 rvalue;
	frac16 x_clip;
	
	// calc vector heading into screen
	qpv[0] = b[0] - a[0];
	qpv[1] = b[1] - a[1];
	qpv[2] = b[2] - a[2];
	
	// printf("%d %d %d\n", qpv[0], qpv[1], qpv[2]);

	rvalue = -(a[2]); // flip sign (equivalent of isolating t ahead of divide)
	
	rvalue += z_clip;

	t = DivSF16(rvalue, qpv[2]); // find t

	// clamp
	b[0] = a[0] + MulSF16(qpv[0], t);
	b[1] = a[1] + MulSF16(qpv[1], t);
	b[2] = z_clip;
	// b[2] = a[2] + MulSF16(qpv[2], t);

	x_clip = a[2] - b[2];

	if (x_clip < 0)
		x_clip = -(x_clip);

	return((ufrac16)x_clip);
}

static void gobj_to_screen(sector_tp sector, gobj_tp thing)
{
	renderable_tp rend_item;
	frac16 z;
	uint32 j;
	Point *screen_ptr;
	int32 sprite_quantized_value;

	if (IS_QUAD_CULLED(&thing->quad))
		return;
	
	if (rend_count >= MAX_REND_LIST_CELS)
	{
		printf("rend list full, skipping thing.\n");

		return;
	}

	rend_item = rend_list[rend_count];

	rend_item->z = 0;
		
	screen_ptr = &thing->quad.screen[3];

	for (j = 0; j < QUAD_VERT_COUNT; j++)
	{
		z = THING_CAM_Z(thing, j);

		if (z <= ML_ONE_F16)
		{
			CULL_QUAD(&thing->quad);
			break;
		}

		rend_item->z += z;
		
		z >>= 13; // 6 - 9 + 16 = 13		

		#if DEBUG_MODE
			if (z < 0)
			{ 
				printf("gobj z lut < 0, out of bounds! %d\n", z);
				printf("gobj type %d\n", thing->type);
				z = 0;
			}
			else if (z >= Z_LUT_SIZE)
			{
				printf("gobj z lut >= %d, out of bounds! %d\n", Z_LUT_SIZE, z);
				printf("gobj type %d\n", thing->type);
				z = Z_LUT_SIZE - 1;
			}
		#endif

		z = zlut[z];
		
		screen_ptr->pt_X = ( THING_CAM_X(thing, j) >> 8) * z + HALF_SCREEN_WIDTH_F16;
		screen_ptr->pt_Y = (-THING_CAM_Y(thing, j) >> 8) * z + HALF_SCREEN_HEIGHT_F16;

		--screen_ptr;
	}

	if (IS_QUAD_CULLED(&thing->quad))	
		return;
		
	rend_item->quad = &thing->quad;		
	rend_item->z >>= 2;

	if (thing->type == GO_IMPACT)
		rend_item->z = 0; // ensure z sort wins on impact objects

	sprite_quantized_value = quantize_sprite_dir(&thing->pov);
	
	if (set_go_sprite(&rend_item->cel, rend_item->quad->frame_num, sprite_quantized_value))
	{
		Point temp;
		
		// flip sprite
		
		temp.pt_X = rend_item->quad->screen[0].pt_X;
		temp.pt_Y = rend_item->quad->screen[0].pt_Y;
		rend_item->quad->screen[0].pt_X = rend_item->quad->screen[1].pt_X;
		rend_item->quad->screen[0].pt_Y = rend_item->quad->screen[1].pt_Y;
		rend_item->quad->screen[1].pt_X = temp.pt_X;
		rend_item->quad->screen[1].pt_Y = temp.pt_Y;

		temp.pt_X = rend_item->quad->screen[2].pt_X;
		temp.pt_Y = rend_item->quad->screen[2].pt_Y;
		rend_item->quad->screen[2].pt_X = rend_item->quad->screen[3].pt_X;
		rend_item->quad->screen[2].pt_Y = rend_item->quad->screen[3].pt_Y;
		rend_item->quad->screen[3].pt_X = temp.pt_X;
		rend_item->quad->screen[3].pt_Y = temp.pt_Y;

		rend_item->cel.ccb_Flags |= CCB_ACCW;	
	}

	// shade
	if (!IS_FLAG_SET(thing->go_info->flags, GO_SKIP_SHADING_FLAG))
	{
		// having pixc takes precedence
		if (thing->go_info->pixc > 0 && thing->health > MIN_HEALTH)
		{
			rend_item->cel.ccb_PIXC = thing->go_info->pixc;
		}
		else
		{
			// z is free at this point, reuse it
			z = AMBIENT_LIGHT_LEVEL + sector->light_level;

			// faster way to do the same thing without branches
			z -= (rend_item->z >= LIGHT_SHADE_DIST_2);
			z -= (rend_item->z >= LIGHT_SHADE_DIST_3);
			z -= (rend_item->z >= LIGHT_SHADE_DIST_4);
			/*
			if (rend_item->z >= LIGHT_SHADE_DIST_4)			z -= 3;
			else if (rend_item->z >= LIGHT_SHADE_DIST_3)	z -= 2;
			else if (rend_item->z >= LIGHT_SHADE_DIST_2)	--z;
			*/
			
			// optimization: use bit-level clamp to avoid branches (if else)
			FAST_CLAMP_ZERO(z);

			z += muzzle_flash;

			FAST_CLAMP_MAX(z, LIGHT_LEVEL_5);		

			rend_item->cel.ccb_PIXC = light_table_pixc[z];
		}
	}

	// check for tint
	if (IS_FLAG_SET(sector->flags, SEC_FLAG_TINT))
	{
		if (IS_FLAG_SET(thing->flags, GO_TINTABLE_FLAG))
		{
			#if DEBUG_MODE
				ASSERT((sector->tint >= 0 && sector->tint < TINT_MAX), "Invalid sector tint option.");
			#endif

			rend_item->cel.ccb_PLUTPtr = (void*)go_info[thing->type].plut_swap[sector->tint];
		}
	}

	FastMapCelf16(&rend_item->cel, rend_item->quad->screen);

	// all game objects are vertical quads
	if (sector->rend_qtverts_begin_index < 0)
		sector->rend_qtverts_begin_index = rend_count;
	
	++rend_count;
}

static void sector_to_screen(sector_tp sector)
{
	uint32 i = 0;
	quad_tp quad;
	renderable_tp rend_item;
	frac16 z;
	CCB *tex;
	vec4f16 *cam_verts = sector->camera_vertices;
	uint32 vert_lut;

	if (!IS_FLAG_SET(sector->flags, SEC_FLAG_SEEN))
	{
		update_map_canvas(sector);
		GD_MARK_SEEN(sector->index);
	}

	quad = sector->quads;

	while (i++ < sector->quad_count)
	{
		if (IS_QUAD_CULLED(quad))
		{
			++quad;
			continue;		
		}

		if (rend_count >= MAX_REND_LIST_CELS)
		{
			#if DEBUG_MODE
				printf("rend list full, skipping quad %d.\n", rend_count+1);
			#endif

			break;
		}		 

		rend_item = rend_list[rend_count];

		rend_item->z = 0;
		
		// this code is unrolled from loops for optimization purposes
		
		// quad vertex 1 -------------------------------------

		vert_lut = quad->vertex_luts[0];
		z = cam_verts[vert_lut][Z_AXIS];

		if (z <= ML_ONE_F16 && quad->type == QT_VERT)
		{
			CULL_QUAD(quad);
			goto quad_cull_check;
		}	

		// this makes flats that are closer to the camera look better.
		if (z < 67502 && quad->type == QT_FLAT)
			z = 67502;

		rend_item->z += z;

		z >>= 13;
	
		if (z >= Z_LUT_SIZE) z = Z_LUT_SIZE - 1;

		z = zlut[z];
		quad->screen[3].pt_X = ( cam_verts[vert_lut][X_AXIS] >> 8) * z + HALF_SCREEN_WIDTH_F16;
		quad->screen[3].pt_Y = (-cam_verts[vert_lut][Y_AXIS] >> 8) * z + HALF_SCREEN_HEIGHT_F16;

		// quad vertex 2 -------------------------------------

		vert_lut = quad->vertex_luts[1];
		z = cam_verts[vert_lut][Z_AXIS];

		if (z <= ML_ONE_F16 && quad->type == QT_VERT)
		{
			CULL_QUAD(quad);
			goto quad_cull_check;
		}

		// this makes flats that are closer to the camera look better.
		if (z < 67502 && quad->type == QT_FLAT)
			z = 67502;

		rend_item->z += z;

		z >>= 13;
	
		if (z >= Z_LUT_SIZE) z = Z_LUT_SIZE - 1;

		z = zlut[z];
		quad->screen[2].pt_X = ( cam_verts[vert_lut][X_AXIS] >> 8) * z + HALF_SCREEN_WIDTH_F16;
		quad->screen[2].pt_Y = (-cam_verts[vert_lut][Y_AXIS] >> 8) * z + HALF_SCREEN_HEIGHT_F16;

		// quad vertex 3 -------------------------------------

		vert_lut = quad->vertex_luts[2];
		z = cam_verts[vert_lut][Z_AXIS];

		if (z <= ML_ONE_F16 && quad->type == QT_VERT)
		{
			CULL_QUAD(quad);
			goto quad_cull_check;
		}	

		// this makes flats that are closer to the camera look better.
		if (z < 67502 && quad->type == QT_FLAT)
			z = 67502;

		rend_item->z += z;

		z >>= 13;
	
		if (z >= Z_LUT_SIZE) z = Z_LUT_SIZE - 1;

		z = zlut[z];
		quad->screen[1].pt_X = ( cam_verts[vert_lut][X_AXIS] >> 8) * z + HALF_SCREEN_WIDTH_F16;
		quad->screen[1].pt_Y = (-cam_verts[vert_lut][Y_AXIS] >> 8) * z + HALF_SCREEN_HEIGHT_F16;

		// quad vertex 4 -------------------------------------

		vert_lut = quad->vertex_luts[3];
		z = cam_verts[vert_lut][Z_AXIS];	

		if (z <= ML_ONE_F16 && quad->type == QT_VERT)
		{
			CULL_QUAD(quad);
			goto quad_cull_check;
		}	

		// this makes flats that are closer to the camera look better.
		if (z < 67502 && quad->type == QT_FLAT)
			z = 67502;

		rend_item->z += z;

		z >>= 13;
	
		if (z >= Z_LUT_SIZE) z = Z_LUT_SIZE - 1;

		z = zlut[z];

		quad->screen[0].pt_X = ( cam_verts[vert_lut][X_AXIS] >> 8) * z + HALF_SCREEN_WIDTH_F16;
		quad->screen[0].pt_Y = (-cam_verts[vert_lut][Y_AXIS] >> 8) * z + HALF_SCREEN_HEIGHT_F16;

quad_cull_check:
		if (IS_QUAD_CULLED(quad))
		{
			++quad;
			continue;
		}

		rend_item->quad = quad;	
		rend_item->z >>= 2;

		tex = set_quad_tex(&rend_item->cel, rend_item->quad->frame_num, rend_item->z);

		if (quad->flags & QUAD_FLAG_CLIP_TOP)
		{	
			clip_texture_top(rend_item, tex, sector->world_vertices);
		}
		else if (quad->flags & QUAD_FLAG_CLIP_BOT || (sector->special == ELEVATOR_SS && quad->type == QT_VERT))
		{
			clip_texture_bot(rend_item, tex, sector->world_vertices);
		}

		if (quad->clip_left != 0)
		{			
			clip_texture_left(rend_item, tex, quad);
		}
		else if (quad->clip_right != 0)
		{
			clip_texture_right(rend_item, tex, quad);
		}
		// I don't think a case will hit where we need to support both left and right clip at the same time
		
		// shade quad?
		
		if (rend_item->cel.ccb_PIXC != TEXTURE_TRANS_PIXC)
		{
			// z is free at this point, reuse it
			z = AMBIENT_LIGHT_LEVEL + sector->light_level;

			// faster way to do the same thing without branches
			z -= (rend_item->z >= LIGHT_SHADE_DIST_2);
			z -= (rend_item->z >= LIGHT_SHADE_DIST_3);
			z -= (rend_item->z >= LIGHT_SHADE_DIST_4);
			
			// optimization: use bit-level clamp to avoid branches (if else)
			FAST_CLAMP_ZERO(z);
			
			z += muzzle_flash;

			FAST_CLAMP_MAX(z, LIGHT_LEVEL_5);

			rend_item->cel.ccb_PIXC = light_table_pixc[z];		
			
			// check for tint
			if (IS_FLAG_SET(sector->flags, SEC_FLAG_TINT))
			{
				#if DEBUG_MODE
					ASSERT((sector->tint >= 0 && sector->tint < TINT_MAX), "Invalid sector tint option.");
				#endif

				rend_item->cel.ccb_PLUTPtr = (void*)texture_map[rend_item->quad->frame_num]->plut_swaps[sector->tint];
			}
		}

		// were preambles modified for clipping?
		if ((rend_item->cel.ccb_Width == tex->ccb_Width) && (rend_item->cel.ccb_Height == tex->ccb_Height))
		{
			// will be true 99% of the time
			FastMapCelf16(&rend_item->cel, rend_item->quad->screen);
		}
		else 
		{		
			// wall was clipped
			// convert from f16 coords to standard
			// avoid using loop for micro optimization
			rend_item->quad->screen[0].pt_X >>= ML_FRACBITS_16;
			rend_item->quad->screen[0].pt_Y >>= ML_FRACBITS_16;

			rend_item->quad->screen[1].pt_X >>= ML_FRACBITS_16;
			rend_item->quad->screen[1].pt_Y >>= ML_FRACBITS_16;

			rend_item->quad->screen[2].pt_X >>= ML_FRACBITS_16;
			rend_item->quad->screen[2].pt_Y >>= ML_FRACBITS_16;

			rend_item->quad->screen[3].pt_X >>= ML_FRACBITS_16;
			rend_item->quad->screen[3].pt_Y >>= ML_FRACBITS_16;			

			MapCel(&rend_item->cel, rend_item->quad->screen);
		}

		if (quad->type == QT_VERT)
		{
			if (sector->rend_qtverts_begin_index < 0)
				sector->rend_qtverts_begin_index = rend_count;
		}

		++rend_count;
		++quad;		
	}	
}

static void cull_gobj(gobj_tp thing)
{
	frac16 axis_extents;
	vec3f16 bs_center;

	INSERT_QUAD(&thing->quad); // reset prior cull flag
		
	bs_center[X_AXIS] = (THING_CAM_X(thing, 0) + 
		THING_CAM_X(thing, 1) + 
		THING_CAM_X(thing, 2) + 
		THING_CAM_X(thing, 3)) >> 2;

	bs_center[Y_AXIS] = (THING_CAM_Y(thing, 0) + 
		THING_CAM_Y(thing, 1) + 
		THING_CAM_Y(thing, 2) + 
		THING_CAM_Y(thing, 3)) >> 2;

	bs_center[Z_AXIS] = (THING_CAM_Z(thing, 0) +
		THING_CAM_Z(thing, 1) +
		THING_CAM_Z(thing, 2) +
		THING_CAM_Z(thing, 3)) >> 2;

	// far check
	// I'm not happy about using a slightly larger zfar value only for things
	// If I were rendering pixels then a single zfar would be consistent, but
	// the things disappear just before the environment does due to how radius
	// checks are made.
	if (bs_center[Z_AXIS] - thing->quad.bs_radius_a > Z_FAR2_F16/*Z_FAR_F16*/)
	{
		CULL_QUAD(&thing->quad);			
		return;
	}

	// near check
	if (bs_center[Z_AXIS] + thing->quad.bs_radius_a <= Z_NEAR_F16)
	{
		CULL_QUAD(&thing->quad);
		return;
	}
		
	axis_extents = ((bs_center[Z_AXIS] << 7) + (bs_center[Z_AXIS] << 5)) >> 8;

	if (bs_center[X_AXIS] + thing->quad.bs_radius_b < -axis_extents || 
		bs_center[X_AXIS] - thing->quad.bs_radius_b > axis_extents)
	{
		CULL_QUAD(&thing->quad);
		return;
	}
		
	axis_extents = ((bs_center[Z_AXIS] << 7) - (bs_center[Z_AXIS] << 3)) >> 8;

	if (bs_center[Y_AXIS] + thing->quad.bs_radius_a < -axis_extents || 
		bs_center[Y_AXIS] - thing->quad.bs_radius_a > axis_extents)
	{
		CULL_QUAD(&thing->quad);
		return;
	}	
}

/**
 * @brief Check quads against viewing frustum. This newer version removes various pointer
 * dereferences for optimization and does not cull Y extents.
 * 
 * @param sector 
 * @param cam 
 */
static void cull_sector(sector_tp sector)
{
	uint32 i = sector->quad_count;
	quad_tp quad;
	frac16 axis_extents;
	vec3f16 bs_center;
	vec4f16 *cam_verts;
	uint32 *vert_luts;
	quad = sector->quads;
	cam_verts = sector->camera_vertices;

	while (i-- > 0)
	{
		INSERT_QUAD(quad); // reset prior cull flag

		quad->clip_left = quad->clip_right = 0;

		if (!(quad->flags & QUAD_FLAG_ACTIVE))
		{
			CULL_QUAD(quad);
			++quad;
			continue;
		}

		vert_luts = quad->vertex_luts;

		bs_center[Z_AXIS] = (cam_verts[vert_luts[0]][Z_AXIS] 
			+ cam_verts[vert_luts[1]][Z_AXIS] 
			+ cam_verts[vert_luts[2]][Z_AXIS] 
			+ cam_verts[vert_luts[3]][Z_AXIS]) >> 2;

		// far check
		if (bs_center[Z_AXIS] - quad->bs_radius_a > Z_FAR_F16)
		{		
			CULL_QUAD(quad);
			++quad;
			continue;
		}
		
		// near check
		if (bs_center[Z_AXIS] + quad->bs_radius_a <= Z_NEAR_F16)
		{
			CULL_QUAD(quad);
			++quad;
			continue;
		}

		// x axis check	
		bs_center[X_AXIS] = (cam_verts[vert_luts[0]][X_AXIS]
			+ cam_verts[vert_luts[1]][X_AXIS]
			+ cam_verts[vert_luts[2]][X_AXIS]
			+ cam_verts[vert_luts[3]][X_AXIS]) >> 2;			
				
		// axis_extents = MulSF16( MulSF16(bs_center[Z_AXIS], HALF_SCREEN_WIDTH_F16), INVERSE_VIEW_DIST_F16 );

		// this warrants an explanation.. I'm breaking apart half of the screen's width into the sum of two 
		// individual powers of two, then adding products of shifting. half screen width is 160, which is
		// the same as 2^7 + 2^5. this becomes (value * 2^7 + value * 2^5), or value * 160. I'm then shifting
		// right by 8 which is the same as multiplying by INVERSE_VIEW_DIST_F16 since that constant equals 256.
		axis_extents = ((bs_center[Z_AXIS] << 7) + (bs_center[Z_AXIS] << 5)) >> 8;
		
		if (bs_center[X_AXIS] + quad->bs_radius_b < -axis_extents)
		{
			CULL_QUAD(quad);
			++quad;
			continue;
		}

		if (bs_center[X_AXIS] - quad->bs_radius_b > axis_extents)
		{
			CULL_QUAD(quad);
			++quad;
			continue;
		}

		// y axis check
		bs_center[Y_AXIS] = (cam_verts[vert_luts[0]][Y_AXIS] 
			+ cam_verts[vert_luts[1]][Y_AXIS] 
			+ cam_verts[vert_luts[2]][Y_AXIS] 
			+ cam_verts[vert_luts[3]][Y_AXIS]) >> 2;
		
		// axis_extents = MulSF16( MulSF16(bs_center[Z_AXIS], HALF_SCREEN_HEIGHT_F16), INVERSE_VIEW_DIST_F16 );

		// similar to above, but I'm subtracting after over compensating the first shift. the alternative would 
		// require adding up 4 shifts (2^6, 5, 4, and 3).
		// axis_extents = MulSF16( (bs_center[Z_AXIS] << 7) - (bs_center[Z_AXIS] << 3), INVERSE_VIEW_DIST_F16 );
		axis_extents = ((bs_center[Z_AXIS] << 7) - (bs_center[Z_AXIS] << 3)) >> 8;

		if (bs_center[Y_AXIS] + quad->bs_radius_a < -axis_extents)
		{
			CULL_QUAD(quad);			
			++quad;
			continue;
		}

		if (bs_center[Y_AXIS] - quad->bs_radius_a > axis_extents)
		{
			CULL_QUAD(quad);			
			++quad;
			continue;
		}
		
		if (quad->type == QT_VERT)
		{
			if (cam_verts[vert_luts[0]][Z_AXIS] < Z_WALL_CLIP_F16 || cam_verts[vert_luts[1]][Z_AXIS] < Z_WALL_CLIP_F16)
			{
				vec3f16 back, front;

				// need to clip line segments
				// one side is clipping, which side?
				if (cam_verts[vert_luts[0]][Z_AXIS] < Z_WALL_CLIP_F16 && cam_verts[vert_luts[1]][Z_AXIS] > cam_verts[vert_luts[0]][Z_AXIS]) 
				{	
					// left side
					// edge 1
					back[X_AXIS] =  cam_verts[vert_luts[1]][X_AXIS];
					back[Y_AXIS] =  cam_verts[vert_luts[1]][Y_AXIS];
					back[Z_AXIS] =  cam_verts[vert_luts[1]][Z_AXIS];

					front[X_AXIS] = cam_verts[vert_luts[0]][X_AXIS];
					front[Y_AXIS] = cam_verts[vert_luts[0]][Y_AXIS];
					front[Z_AXIS] = cam_verts[vert_luts[0]][Z_AXIS];

					clip_wall_near(back, front, Z_WALL_CLIP_F16);

					// clipped width divided by original width
					quad->clip_left = ML_ABS_VALUE( DivSF16(front[X_AXIS] - cam_verts[vert_luts[0]][X_AXIS], 
						cam_verts[vert_luts[0]][X_AXIS] - cam_verts[vert_luts[1]][X_AXIS]) );
					
					cam_verts[vert_luts[0]][X_AXIS] = front[X_AXIS];
					cam_verts[vert_luts[0]][Y_AXIS] = front[Y_AXIS];
					cam_verts[vert_luts[0]][Z_AXIS] = front[Z_AXIS];

					// edge 2
					back[X_AXIS] =  cam_verts[vert_luts[2]][X_AXIS];
					back[Y_AXIS] =  cam_verts[vert_luts[2]][Y_AXIS];
					back[Z_AXIS] =  cam_verts[vert_luts[2]][Z_AXIS];

					front[X_AXIS] = cam_verts[vert_luts[3]][X_AXIS];
					front[Y_AXIS] = cam_verts[vert_luts[3]][Y_AXIS];
					front[Z_AXIS] = cam_verts[vert_luts[3]][Z_AXIS];

					clip_wall_near(back, front, Z_WALL_CLIP_F16);

					cam_verts[vert_luts[3]][X_AXIS] = front[X_AXIS];
					cam_verts[vert_luts[3]][Y_AXIS] = front[Y_AXIS];
					cam_verts[vert_luts[3]][Z_AXIS] = front[Z_AXIS];
				}
				else 
				{			
					// right side
					// edge 1
					back[X_AXIS] =  cam_verts[vert_luts[0]][X_AXIS];
					back[Y_AXIS] =  cam_verts[vert_luts[0]][Y_AXIS];
					back[Z_AXIS] =  cam_verts[vert_luts[0]][Z_AXIS];

					front[X_AXIS] = cam_verts[vert_luts[1]][X_AXIS];
					front[Y_AXIS] = cam_verts[vert_luts[1]][Y_AXIS];
					front[Z_AXIS] = cam_verts[vert_luts[1]][Z_AXIS];

					clip_wall_near(back, front, Z_WALL_CLIP_F16);

					// clipped width divided by original width
					quad->clip_right = ML_ABS_VALUE( DivSF16(front[X_AXIS] - cam_verts[vert_luts[1]][X_AXIS], 
						cam_verts[vert_luts[0]][X_AXIS] - cam_verts[vert_luts[1]][X_AXIS]) );

					cam_verts[vert_luts[1]][X_AXIS] = front[X_AXIS];
					cam_verts[vert_luts[1]][Y_AXIS] = front[Y_AXIS];
					cam_verts[vert_luts[1]][Z_AXIS] = front[Z_AXIS];

					// edge 2
					back[X_AXIS] =  cam_verts[vert_luts[3]][X_AXIS];
					back[Y_AXIS] =  cam_verts[vert_luts[3]][Y_AXIS];
					back[Z_AXIS] =  cam_verts[vert_luts[3]][Z_AXIS];

					front[X_AXIS] = cam_verts[vert_luts[2]][X_AXIS];
					front[Y_AXIS] = cam_verts[vert_luts[2]][Y_AXIS];
					front[Z_AXIS] = cam_verts[vert_luts[2]][Z_AXIS];

					clip_wall_near(back, front, Z_WALL_CLIP_F16);

					cam_verts[vert_luts[2]][X_AXIS] = front[X_AXIS];
					cam_verts[vert_luts[2]][Y_AXIS] = front[Y_AXIS];
					cam_verts[vert_luts[2]][Z_AXIS] = front[Z_AXIS];
				}	
			}
		}					

		++quad;
	}
}


static void sort_sectors(void)
{
	int32 inner, outer;
	sector_tp key;

	if (rend_sec_count < 2)
		return;	

	if (PLAYER_SECTOR_INDEX > -1)	
	{
		// ensure pov sector is rendered last.
		// this fixes issues when you are near the extents of a sector and
		// the distance between that sector's center becomes larger than the
		// neighboring sector causing overdraw.
		CURRENT_MAP->sectors[PLAYER_SECTOR_INDEX]->priority = 0;
	}

	for (outer = 1; outer < rend_sec_count; outer++)
	{
		key = rend_sectors[outer];
		inner = outer - 1;

		// sort in descending order
		while (inner >= 0 && rend_sectors[inner]->priority < key->priority)
		{
			rend_sectors[inner+1] = rend_sectors[inner];
			--inner;
		}

		rend_sectors[inner+1] = key;
	}
}

static void link_rend_list(void)
{
	int32 i;

	for (i = 0; i < rend_count; i++)
	{
		//UNLAST_CEL((&rend_list[i]->cel));			
		rend_list[i]->cel.ccb_Flags &= ~CCB_LAST;

		if (i > 0)
			rend_list[i-1]->cel.ccb_NextPtr = &rend_list[i]->cel;
	}	
}

// public -----------------------------------------------------------------------------------------

renderable_tpp rend_list;
renderable_tp renderables;
int32 rend_count;

signed char muzzle_flash;
unsigned char muzzle_flash_ticks;

// these pixc values set MF and DF with primary source as pixel decoder
uint32 light_table_pixc[LIGHT_LEVEL_MAX] = 
{
	0x02000200,	// 1/4 darkest
	0x1000100,	// 1/2 darker
	0xA000A00,	// 3/4 dark
	0x05000500, // 1 normal
	0x12001200	// 1.25 bright
	// 0x16001600	// 1.5 bright
};

// 0x03000300 1/8 too dark
// 0x13001300 5/8 meh

void init_game_rend(void)
{
	marked_sec_count = 0;
}

void build_scene(void)
{
	int32 i, j;
	sector_tp sector;
	int32 rend_start;	
	gobj_tp thing;
	frac16 temp;
	bool add_thing;
	// block_tpp iter;

	rend_sec_count = 0;
	rend_count = 0;

	update_cam_aabb(&camera);

	// clear_marked_sectors();
	if (camera.pov->last_known_sector > -1)
	{
		batch_nearby_sectors(camera.pov->last_known_sector, &camera);
		// printf("time %d\n", GetMSecTime(eng_core.timeio) - i);
	}
	else 
	{
		// determine what to show if we leave the map			
		// this will be slow but is only used for debugging / noclip
		batch_nearby_sectors(get_closest_sector(camera.pov), &camera);			
	}

	update_view_matrix(&camera);

	sort_sectors();

	// This new implementation of updating things takes 1 ms to run. It used to take 2 ms.
	update_block_things(THING_WX(player.thing), THING_WZ(player.thing));

	// begin processing all marked sectors
	// this is part of rendering
	for (i = 0; i < rend_sec_count; i++)
	{
		sector = rend_sectors[i];		

		// ignore children from a top level
		if (!(sector->flags & SEC_FLAG_PARENT))
			continue;

		rend_start = rend_count; // starts off at 0 when i is 0
		sector->rend_qtverts_begin_index = -1;
	
		MulManyVec4Mat44_F16(sector->camera_vertices, sector->world_vertices, view_matrix, sector->vertex_count);	

		cull_sector(sector);
		sector_to_screen(sector);

		sprite_count = 0;
		sprite_index = 0;	
		
		// process things
		thing = CURRENT_MAP->gobj_head;		

		while (thing)
		{
			add_thing = FALSE; 			

			/**
			 * We need to add a conditional check for child sector things since
			 * main sector loop includes parent sectors only.
			 */
			if (!(IS_FLAG_SET(thing->flags, GO_SKIP_FLAG))) // skip hidden things
			{
				if (thing->pov.last_known_sector > -1 && thing->pov.last_known_sector == sector->index)
					add_thing = TRUE;					

				if (!add_thing) 
				{
					if (sector->child_count > 0)
					{
						for (j = 0; j < sector->child_count; j++)
							if (thing->pov.last_known_sector == sector->child_sectors[j])
								add_thing = TRUE;
					}
				}
			}

			if (add_thing)
			{
				thing->up[X_AXIS] = thing->up[Z_AXIS] = 0;
				thing->up[Y_AXIS] = ML_ONE_F16;

				if (sprite_count < MAX_SPRITES_PER_SEC)
				{
					thing->forward[X_AXIS] = THING_WX(thing) - camera.pov->pos[X_AXIS];
					thing->forward[Y_AXIS] = 0;
					thing->forward[Z_AXIS] = THING_WZ(thing) - camera.pov->pos[Z_AXIS];

					// get CW perpendicular vector to forward
					thing->right[X_AXIS] = thing->forward[Z_AXIS];
					thing->right[Y_AXIS] = 0;
					thing->right[Z_AXIS] = -thing->forward[X_AXIS];

					j =	SqrtF16( MulSF16(thing->right[X_AXIS], thing->right[X_AXIS]) + MulSF16(thing->right[Z_AXIS], thing->right[Z_AXIS]) );

					if (!j)
					{
						// is the player in the very center of the other object?
						goto end_thing_check;
					}

					#if 0
					Cross3_F16(thing->right, thing->up, thing->forward);
					
					/*
					j = SqrtF16(MulSF16(thing->right[X_AXIS], thing->right[X_AXIS]) 
						+ MulSF16(thing->right[Y_AXIS], thing->right[Y_AXIS]) 
						+ MulSF16(thing->right[Z_AXIS], thing->right[Z_AXIS]));
					*/
					
					// reduce dimension since we don't need Y-axis for this calculation
					j =	SqrtF16( MulSF16(thing->right[X_AXIS], thing->right[X_AXIS]) + MulSF16(thing->right[Z_AXIS], thing->right[Z_AXIS]) );

					// handle special case when right vector is zero
					if (!j)
					{
						// get perpendicular vector to forward
						thing->right[X_AXIS] = thing->forward[Z_AXIS];
						thing->right[Y_AXIS] = 0;
						thing->right[Z_AXIS] = -thing->forward[X_AXIS];
					}
					#endif 

					// shift down by 4 to 20:12 fixed point
					// this will replace 64-bit math without overflows
					// shift right 8 times to get back to 16:16 fixed point
					// this gets a very close normalized vector.. 0.99
					// we also multiply by 1/j to avoid 2 additional divides
					temp = DivSF16(ML_ONE_F16, j) >> 4;
					thing->right[X_AXIS] = ((thing->right[X_AXIS]>>4) * temp) >> 8; // MulSF16(thing->right[X_AXIS], temp);
					thing->right[Y_AXIS] = ((thing->right[Y_AXIS]>>4) * temp) >> 8; // MulSF16(thing->right[Y_AXIS], temp);
					thing->right[Z_AXIS] = ((thing->right[Z_AXIS]>>4) * temp) >> 8; // MulSF16(thing->right[Z_AXIS], temp);

					// scale
					if (thing->rend_scale_x != ML_ONE_F16)
					{				
						temp = thing->rend_scale_x >> 2;
						thing->right[X_AXIS] = ((thing->right[X_AXIS]>>4) * temp) >> 10; // MulSF16(thing->right[X_AXIS], thing->rend_scale_x);
						thing->right[Y_AXIS] = ((thing->right[Y_AXIS]>>4) * temp) >> 10; // MulSF16(thing->right[Y_AXIS], thing->rend_scale_x);
						thing->right[Z_AXIS] = ((thing->right[Z_AXIS]>>4) * temp) >> 10; // MulSF16(thing->right[Z_AXIS], thing->rend_scale_x);

						thing->up[X_AXIS] = ((thing->up[X_AXIS]>>4) * temp) >> 10; // MulSF16(thing->up[X_AXIS], thing->rend_scale_x);
						thing->up[Y_AXIS] = ((thing->up[Y_AXIS]>>4) * temp) >> 10; // MulSF16(thing->up[Y_AXIS], thing->rend_scale_x);
						thing->up[Z_AXIS] = ((thing->up[Z_AXIS]>>4) * temp) >> 10; // MulSF16(thing->up[Z_AXIS], thing->rend_scale_x);
					}

					// supporting scale x and y separately allows for non-square sprite sizes, such as 64x32 or 32x16
					// scale_x defines half of the thing's renderable scale
					// xz mapping starts from the origin and adds/subtracts scale_x, creating a full scale (half scale X 2)
					// scale_y also defines half of the thing's renderable scale
					// y mapping starts at the thing's feet, so scale_y X 2 equals the full scale height
					
					// bottom left
					sprite_world[sprite_index/*+ 0*/][X_AXIS] = THING_WX(thing) + (-thing->up[X_AXIS] - thing->right[X_AXIS]);
					sprite_world[sprite_index/*+ 0*/][Y_AXIS] = THING_WY(thing);
					sprite_world[sprite_index/*+ 0*/][Z_AXIS] = THING_WZ(thing) + (-thing->up[Z_AXIS] - thing->right[Z_AXIS]);
					sprite_world[sprite_index/*+ 0*/][W_AXIS] = ML_ONE_F16;
					
					// bottom right
					sprite_world[sprite_index + 1][X_AXIS] = THING_WX(thing) + (-thing->up[X_AXIS] + thing->right[X_AXIS]);
					sprite_world[sprite_index + 1][Y_AXIS] = THING_WY(thing);
					sprite_world[sprite_index + 1][Z_AXIS] = THING_WZ(thing) + (-thing->up[Z_AXIS] + thing->right[Z_AXIS]);
					sprite_world[sprite_index + 1][W_AXIS] = ML_ONE_F16;

					// top right
					sprite_world[sprite_index + 2][X_AXIS] = THING_WX(thing) + (thing->up[X_AXIS] + thing->right[X_AXIS]);
					sprite_world[sprite_index + 2][Y_AXIS] = THING_WY(thing) + (thing->rend_scale_y << 1);
					sprite_world[sprite_index + 2][Z_AXIS] = THING_WZ(thing) + (thing->up[Z_AXIS] + thing->right[Z_AXIS]);
					sprite_world[sprite_index + 2][W_AXIS] = ML_ONE_F16;

					// top left 
					sprite_world[sprite_index + 3][X_AXIS] = THING_WX(thing) + (thing->up[X_AXIS] - thing->right[X_AXIS]);
					sprite_world[sprite_index + 3][Y_AXIS] = THING_WY(thing) + (thing->rend_scale_y << 1);
					sprite_world[sprite_index + 3][Z_AXIS] = THING_WZ(thing) + (thing->up[Z_AXIS] - thing->right[Z_AXIS]);
					sprite_world[sprite_index + 3][W_AXIS] = ML_ONE_F16;					
					
					thing->quad.vertex_luts[0] = sprite_index/*+ 0*/;
					thing->quad.vertex_luts[1] = sprite_index + 1;
					thing->quad.vertex_luts[2] = sprite_index + 2;
					thing->quad.vertex_luts[3] = sprite_index + 3;

					thing->quad.world_center[X_AXIS] = THING_WX(thing);
					thing->quad.world_center[Y_AXIS] = THING_WY(thing);
					thing->quad.world_center[Z_AXIS] = THING_WZ(thing);

					sector_things[sprite_count++] = thing;
					sprite_index += 4;	
				}
				else 
				{
					printf("Error: sprite_count at max %d\n", sprite_count);
				}
			}
end_thing_check:			
			thing = thing->next;
		}	

		// transform data
		if (sprite_count > 0)
		{
			MulManyVec4Mat44_F16(sprite_camera, sprite_world, view_matrix, sprite_index);

			// we already know the list of things to process
			for (j = 0; j < sprite_count; j++)
			{
				thing = sector_things[j];

				cull_gobj(thing);

				if (!IS_QUAD_CULLED(&thing->quad))
					gobj_to_screen(sector, thing);				
			}
		}

		
		// check if this sector needs sorting
		if (sector->flags & SEC_FLAG_REND_SORTED || sprite_count > 0 || sector->child_count > 0)
		{			
			// if sector has child sectors it cannot also have inner walls
			// if so, sorting order is not guaranteed 
			if (sector->child_count > 0)
			{
				sector_tp child_sector;
				int32 k;

				for (k = 0; k < sector->child_count; k++)
				{
					child_sector = CURRENT_MAP->sectors[ sector->child_sectors[k] ];
					
					MulManyVec4Mat44_F16(child_sector->camera_vertices, child_sector->world_vertices, view_matrix, child_sector->vertex_count);	

					cull_sector(child_sector);
					sector_to_screen(child_sector);
				}
			}
			
			// it is possible that we won't sort
			// we skip if a sector has a vertical quad, such as interior walls or sprites, but get culled
			// we add 1 to our rend count check to ensure we skip sorting one thing against itself..
			if (sector->rend_qtverts_begin_index > -1 && (sector->rend_qtverts_begin_index + 1) < rend_count)
			{
				// printf("sort %d %d-%d\n\n", sector->index, sector->rend_qtverts_begin_index, rend_count);
				subsort_rend_list(sector->rend_qtverts_begin_index, rend_count);
			}			
		}		

		if (sector->special > -1)
			do_sector_special(sector);
	}

	link_rend_list();

	clear_marked_sectors();
}

void init_rend_tables(void)
{
	uint32 i;
	frac16 z = 8192; // .125

	for (i = 0; i < Z_LUT_SIZE; i++)
	{
		zlut[i] = DivSF16(ML_ONE_F16, z);
		z += 8192;
	}	
}