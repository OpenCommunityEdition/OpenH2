/* ---------- headers */

#include <math.h>
#include <stdio.h>
#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_dynavobgeom.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "render/render_sprite.h"
#include "shaders/old_shader_definitions.h"
#include "shaders/shader_definitions.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_sprite.cpp"

enum
{
	_build_sprites_valid_bit = NUMBER_OF_BUILD_SPRITES_FLAGS,
	NUMBER_OF_BUILD_SPRITES_INTERNAL_FLAGS
};

enum
{
	k_vertices_per_quadrilateral_count = 4,
	MAXIMUM_BUILD_SPRITES = 1024
};

/* The vertex declaration of dynamic_unlit_billboarded_vertex. */
enum
{
	k_build_sprite_vertex_declaration_index = 40
};

/* ---------- prototypes */

static bool copy_from_storage(void *vertices, unsigned long expected_size_in_bytes, void *context);
static short build_sprite_get_group(build_sprite_data *data, long bitmap_group_index, long bitmap_index);
static void build_debug_sprite(build_sprite_data *data, short mode, short sequence_index, short sprite_index, real_point3d const *untransformed_origin, real_vector3d const *untransformed_direction, real rotation, real scale, unsigned long flags);

/* ---------- globals */

static real const one_over_full_circle = 1.0f / (2.0f * _pi);

bool debug_sprites;

struct
{
	bool initialized;
	real screen_coverage;
	short big_sprite_count;
	real screen_area_scale;
	real_vector3d viewer_space_world_up;
	real_vector3d viewer_space_world_forward;
	dynamic_unlit_billboarded_vertex vertices[MAXIMUM_BUILD_SPRITES * k_vertices_per_quadrilateral_count];
	long submission_sprite_count;
	long submission_group_index;
	long submission_group_count;
	long submission_mode;
} build_sprite_globals;

#ifdef TAG_BUILD

GLOBAL_TAG_ENUM(global_sprite_render_orientations_enum, NUMBER_OF_BUILD_SPRITE_ORIENTATIONS)
{
	"screen facing",
	"parallel to direction",
	"perpendicular to direction"
};

#endif

/* ---------- private code */

static inline void build_sprite_transform_origin_and_direction(build_sprite_data const *data, unsigned long flags, real_point3d const *untransformed_origin, real_vector3d const *untransformed_direction, real_point3d *transformed_origin, real_vector3d *transformed_direction, real_vector3d *worldspace_direction)
{
	match_assert(THIS_FILE, 92, data);
	match_assert(THIS_FILE, 93, untransformed_origin);
	match_assert(THIS_FILE, 94, transformed_origin);
	match_assert(THIS_FILE, 95, transformed_direction);

	if (TEST_FLAG(flags, _build_sprite_viewer_space_bit))
	{
		*transformed_origin = *untransformed_origin;
		if (untransformed_direction)
		{
			*transformed_direction = *untransformed_direction;
		}
		if (untransformed_direction)
		{
			matrix4x3_inverse_transform_normal(&render.projection.world_to_view, untransformed_direction, worldspace_direction);
		}
	}
	else
	{
		matrix4x3_transform_point(&render.projection.world_to_view, untransformed_origin, transformed_origin);
		if (untransformed_direction)
		{
			matrix4x3_transform_normal(&render.projection.world_to_view, untransformed_direction, transformed_direction);
		}
		if (untransformed_direction)
		{
			*worldspace_direction = *untransformed_direction;
		}
	}
}

static inline void build_sprite_compute_basis(build_sprite_data const *data, short mode, unsigned long flags, real_point3d const *origin, real_vector3d const *direction, real_matrix4x3 *basis)
{
	match_assert(THIS_FILE, 126, data);
	match_assert(THIS_FILE, 127, origin);
	match_assert(THIS_FILE, 128, basis);

	if (mode == _build_sprite_normal)
	{
		basis->forward.i = 1.0f;
		basis->forward.j = 0.0f;
		basis->forward.k = 0.0f;
		basis->left.i = 0.0f;
		basis->left.j = 1.0f;
		basis->left.k = 0.0f;
	}
	else if (mode == _build_sprite_parallel)
	{
		real_vector3d const *origin_vector = (real_vector3d const *)origin;

		basis->forward = *direction;
		normalize3d(&basis->forward);
		cross_product3d(origin_vector, &basis->forward, &basis->left);
		normalize3d(&basis->left);
	}
	else if (mode == _build_sprite_perpendicular)
	{
		real_vector3d const *second_direction = &build_sprite_globals.viewer_space_world_up;
		real direction_dot_second = dot_product3d(direction, second_direction);

		if (direction_dot_second * direction_dot_second > magnitude_squared3d(direction) * 0.99f)
		{
			second_direction = &build_sprite_globals.viewer_space_world_forward;
		}

		cross_product3d(direction, second_direction, &basis->forward);
		normalize3d(&basis->forward);
		basis->left = basis->forward;
		basis->up = *direction;
		normalize3d(&basis->up);
		rotate_vector_about_axis(&basis->left, &basis->up, -1.0f, 0.0f);
	}
	else
	{
		match_vassert(THIS_FILE, 170, false, NULL);
	}
}

static inline void build_sprite_compute_scale(build_sprite_data const *data, short mode, unsigned long flags, real_point3d const *origin, bitmap_data const *bitmap, real *scale)
{
	if (mode == _build_sprite_normal && *scale == 0.0f)
	{
		*scale = -origin->z / render.projection.world_to_screen_size.i;
	}

	*scale = bitmap->width * *scale;
}

/* ---------- public code */

inline real build_sprite_compute_vertex_fade(short fade_mode, real_point3d const *viewer_point, real_vector3d const *viewer_normal)
{
	real fade = 1.0f;

	if (fade_mode != _shader_framebuffer_fade_mode_none)
	{
		fade = fabs(dot_product3d((real_vector3d const *)viewer_point, viewer_normal) / magnitude3d((real_vector3d const *)viewer_point));

		if (fade_mode == _shader_framebuffer_fade_mode_fade_when_parallel)
		{
			fade = 1.0f - fade;
		}
	}

	return fade;
}

void build_sprite_prepare_for_window(void)
{
	if (debug_sprites)
	{
		char printbuffer[512];

		sprintf(printbuffer, "   coverage: %.1f big sprites: %d", build_sprite_globals.screen_coverage, build_sprite_globals.big_sprite_count);
		OLD_render_debug_string(printbuffer);
	}

	build_sprite_globals.screen_coverage = 0.0f;
	build_sprite_globals.big_sprite_count = 0;
	matrix4x3_transform_normal(&render.projection.world_to_view, global_up3d, &build_sprite_globals.viewer_space_world_up);
	matrix4x3_transform_normal(&render.projection.world_to_view, global_left3d, &build_sprite_globals.viewer_space_world_forward);
}

static short build_sprite_get_group(build_sprite_data *data, long bitmap_group_index, long bitmap_index)
{
	short group_index;

	for (group_index = 0; group_index < data->group_count; group_index++)
	{
		if (data->groups[group_index].bitmap_group_index == bitmap_group_index && data->groups[group_index].bitmap_index == bitmap_index)
		{
			break;
		}
	}

	match_vassert(THIS_FILE, 265, group_index < data->group_count || data->group_count < MAXIMUM_NUMBER_OF_BUILD_SPRITE_BITMAPS, csprintf(temporary, "a build_sprites_begin call can accomodate at most %d bitmaps", MAXIMUM_NUMBER_OF_BUILD_SPRITE_BITMAPS));

	if (group_index < data->group_count || data->group_count < MAXIMUM_NUMBER_OF_BUILD_SPRITE_BITMAPS)
	{
		if (group_index >= data->group_count)
		{
			build_sprite_group *group = &data->groups[group_index];
			bitmap_group *bitmap_group = bitmap_group_get(bitmap_group_index);
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, bitmap_index, bitmap_data);

			data->group_count++;
			group->bitmap_group_index = bitmap_group_index;
			group->bitmap_index = bitmap_index;

			if (texture_cache_bitmap_precache(bitmap, 0.0f))
			{
				group->vertices = build_sprite_globals.vertices;
			}
			else
			{
				group->vertices = NULL;
			}

			group->sprite_count = 0;
		}
	}
	else
	{
		group_index = NONE;
	}

	if (group_index != NONE && !data->groups[group_index].vertices)
	{
		group_index = NONE;
	}

	return group_index;
}

void build_sprites_submission_begin(build_sprite_data *data)
{
	build_sprite_globals.submission_group_index = NONE;
	build_sprite_globals.submission_group_count = 0;
	build_sprite_globals.submission_sprite_count = 0;
	build_sprite_globals.submission_mode = NONE;
}

void build_sprites_begin(build_sprite_data *data, short maximum_sprite_count, long bitmap_group_index, shader_effect const *shader, unsigned long flags)
{
	match_assert(THIS_FILE, 314, shader);
	match_assert(THIS_FILE, 315, !TEST_FLAG(flags, _build_sprites_valid_bit));

	data->bitmap_group_index = bitmap_group_index;
	data->group_count = 0;
	data->sprite_count = 0;
	data->maximum_sprite_count = maximum_sprite_count;
	data->flags = flags;
	data->shader = shader;
	data->centroid = *global_origin3d;
	SET_FLAG(data->flags, _build_sprites_valid_bit, true);
}

static bool copy_from_storage(void *vertices, unsigned long expected_size_in_bytes, void *context)
{
	long sprite_count = *(long *)context;

	match_assert(THIS_FILE, 335, expected_size_in_bytes==sprite_count*sizeof(dynamic_unlit_billboarded_vertex)*k_vertices_per_quadrilateral_count);

	csmemcpy(vertices, build_sprite_globals.vertices, expected_size_in_bytes);

	return true;
}

void build_sprites_end(build_sprite_data *data)
{
	match_assert(THIS_FILE, 347, data);
	match_assert(THIS_FILE, 348, TEST_FLAG(data->flags, _build_sprites_valid_bit));

	if (data->sprite_count == 0)
	{
		goto done;
	}

	{
		real one_over_sprite_count = 1.0f / data->sprite_count;
		short group_index;

		data->centroid.x *= one_over_sprite_count;
		data->centroid.y *= one_over_sprite_count;
		data->centroid.z *= one_over_sprite_count;
		matrix4x3_transform_point(&render.projection.view_to_world, &data->centroid, &data->centroid);

		for (group_index = 0; group_index < data->group_count; group_index++)
		{
			build_sprite_group *group = &data->groups[group_index];

			if (group->sprite_count && build_sprite_globals.submission_group_index == group_index)
			{
				unsigned long geometry_flags = FLAG(5) | FLAG(6);
				long count = group->sprite_count;
				long geometry_index = rasterizer_dynamic_geometry_new(
					_rasterizer_dynamic_geometry_type_temporary,
					_rasterizer_dynamic_geometry_usage_raw_primitives,
					_rasterizer_dynamic_geometry_primitive_type_quad_list,
					k_build_sprite_vertex_declaration_index,
					sizeof(dynamic_unlit_billboarded_vertex),
					count * k_vertices_per_quadrilateral_count,
					copy_from_storage,
					0,
					NULL,
					&count);

				if (geometry_index != NONE)
				{
					rasterizer_dynamic_unlit_geometry_draw_stopgate(
						(shader const *)data->shader,
						group->bitmap_group_index,
						group->bitmap_index,
						NULL,
						geometry_index,
						group->sprite_count * k_vertices_per_quadrilateral_count,
						&data->centroid,
						geometry_flags,
						(short)build_sprite_globals.submission_mode);
				}
			}
		}
	}

done:
	SET_FLAG(data->flags, _build_sprites_valid_bit, false);
}

bool build_sprites_submission_get_done(build_sprite_data *data)
{
	bool done = false;

	if (build_sprite_globals.submission_group_index == NONE)
	{
		build_sprite_globals.submission_group_count = data->group_count;
	}
	build_sprite_globals.submission_group_index++;
	if (build_sprite_globals.submission_group_index == build_sprite_globals.submission_group_count)
	{
		done = true;
	}

	return done;
}

static inline void build_debug_sprite(build_sprite_data *data, short mode, short sequence_index, short sprite_index, real_point3d const *untransformed_origin, real_vector3d const *untransformed_direction, real rotation, real scale, unsigned long flags)
{
	bitmap_group *bitmap_group = bitmap_group_get(data->bitmap_group_index);
	bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, bitmap_group_sequence);
	bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);
	bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite->bitmap_index, bitmap_data);
	real rotation_sine = 0.0f;
	real rotation_cosine = 1.0f;
	real_point3d origin;
	real_vector3d direction;
	real_vector3d worldspace_direction;
	real_matrix4x3 basis;
	real_point3d vertices[k_vertices_per_quadrilateral_count];
	short vertex_index;

	if (rotation != 0.0f)
	{
		rotation_sine = sine(rotation);
		rotation_cosine = cosine(rotation);
	}

	build_sprite_transform_origin_and_direction(data, flags, untransformed_origin, untransformed_direction, &origin, &direction, &worldspace_direction);
	build_sprite_compute_basis(data, mode, flags, &origin, &direction, &basis);
	build_sprite_compute_scale(data, mode, flags, &origin, bitmap, &scale);

	for (vertex_index = 0; vertex_index < k_vertices_per_quadrilateral_count; vertex_index++)
	{
		real u = (vertex_index ^ (vertex_index >> 1)) & 1 ? sprite->bounds.x1 : sprite->bounds.x0;
		real v = TEST_FLAG(vertex_index, 1) ? sprite->bounds.y0 : sprite->bounds.y1;
		real delta_x = u - (sprite->bounds.x0 + sprite->registration_point.x);
		real delta_y = sprite->bounds.y0 + sprite->registration_point.y - v;
		real x_sin = delta_x * rotation_sine;
		real_point3d viewer_point;

		delta_x = delta_x * rotation_cosine - delta_y * rotation_sine;
		delta_y = delta_y * rotation_cosine + x_sin;

		if (TEST_FLAG(flags, _build_sprite_u_mirror_bit))
		{
			delta_x = -delta_x;
		}
		if (TEST_FLAG(flags, _build_sprite_v_mirror_bit))
		{
			delta_y = -delta_y;
		}

		viewer_point.x = (basis.forward.i * delta_x + basis.left.i * delta_y) * scale + origin.x;
		viewer_point.y = (basis.forward.j * delta_x + basis.left.j * delta_y) * scale + origin.y;
		viewer_point.z = (basis.forward.k * delta_x + basis.left.k * delta_y) * scale + origin.z;
		matrix4x3_transform_point(&render.projection.view_to_world, &viewer_point, &vertices[vertex_index]);
	}

	OLD_render_debug_polygon_edges(vertices, NUMBEROF(vertices), global_real_argb_green);
}

void build_sprite(build_sprite_data *data, short mode, short sequence_index, short sprite_index, real_point3d const *untransformed_origin, real_vector3d const *untransformed_direction, real rotation, real scale, real_argb_color const *color, real fade, unsigned long flags)
{
	bitmap_group *bitmap_group = bitmap_group_get(data->bitmap_group_index);
	real untransformed_scale = scale;

	match_assert(THIS_FILE, 571, data);
	match_assert(THIS_FILE, 572, untransformed_origin);
	match_assert(THIS_FILE, 573, mode==_build_sprite_normal || (untransformed_direction && magnitude_squared3d(untransformed_direction)));

	if (!color)
	{
		color = global_real_argb_white;
	}

	if (data->sprite_count < data->maximum_sprite_count)
	{
		if (sequence_index >= 0 && sequence_index < bitmap_group->sequences.count)
		{
			bitmap_group_sequence *sequence = TAG_BLOCK_GET_ELEMENT(&bitmap_group->sequences, sequence_index, bitmap_group_sequence);

			if (sequence->first_bitmap_index != NONE && sprite_index >= 0 && sprite_index < sequence->sprites.count)
			{
				bitmap_group_sprite *sprite = TAG_BLOCK_GET_ELEMENT(&sequence->sprites, sprite_index, bitmap_group_sprite);
				bitmap_data *bitmap;
				short group_index;

				match_vassert(THIS_FILE, 589, sprite->bitmap_index != NONE, csprintf(temporary, "the bitmap group %s sequence %d sprite %d references bitmap -1 (tell matt).", tag_get_name(data->bitmap_group_index), sequence_index, sprite_index));

				group_index = build_sprite_get_group(data, data->bitmap_group_index, sprite->bitmap_index);
				bitmap = TAG_BLOCK_GET_ELEMENT(&bitmap_group->bitmaps, sprite->bitmap_index, bitmap_data);

				if (group_index != NONE && build_sprite_globals.submission_group_index == group_index)
				{
					build_sprite_group *group = &data->groups[group_index];

					if (group->sprite_count < data->maximum_sprite_count)
					{
						real_point3d origin;
						real_vector3d direction;
						real_vector3d worldspace_direction;
						byte pixel_alpha;
						short vertex_index;
						short first_vertex = k_vertices_per_quadrilateral_count * group->sprite_count;
						pixel32 color_pixel;

						build_sprite_transform_origin_and_direction(data, flags, untransformed_origin, untransformed_direction, &origin, &direction, &worldspace_direction);
						build_sprite_compute_scale(data, mode, flags, &origin, bitmap, &scale);

						if (data->shader && data->shader->effect.framebuffer_fade_mode != _shader_framebuffer_fade_mode_none && mode != _build_sprite_normal)
						{
							real_matrix4x3 basis;

							build_sprite_compute_basis(data, mode, flags, &origin, &direction, &basis);
							cross_product3d(&basis.forward, &basis.left, &basis.up);
							fade *= build_sprite_compute_vertex_fade(data->shader->effect.framebuffer_fade_mode, &origin, &basis.up);
						}

						color_pixel = real_argb_color_to_pixel32(color);

						if (data->shader && data->shader->effect.framebuffer_blend_function != _shader_framebuffer_blend_function_alpha_blend && !TEST_FLAG(data->shader->effect.flags, _shader_effect_uses_nonlinear_tint_bit))
						{
							pixel_alpha = (byte)(fade * UNSIGNED_CHAR_MAX);
						}
						else
						{
							pixel_alpha = (byte)(PIXEL32_ALPHA(color_pixel) * fade);
						}

						color_pixel = PIXEL32_FROM_ARGB(pixel_alpha, PIXEL32_RED(color_pixel), PIXEL32_GREEN(color_pixel), PIXEL32_BLUE(color_pixel));

						if (build_sprite_globals.submission_group_index != NONE)
						{
							build_sprite_globals.submission_mode = mode;

							if (false)
							{
								build_debug_sprite(data, mode, sequence_index, sprite_index, untransformed_origin, untransformed_direction, rotation, untransformed_scale, flags);
							}

							for (vertex_index = 0; vertex_index < k_vertices_per_quadrilateral_count; vertex_index++)
							{
								real u = (vertex_index ^ (vertex_index >> 1)) & 1 ? sprite->bounds.x1 : sprite->bounds.x0;
								real v = TEST_FLAG(vertex_index, 1) ? sprite->bounds.y0 : sprite->bounds.y1;
								real delta_x = u - (sprite->bounds.x0 + sprite->registration_point.x);
								real delta_y = sprite->bounds.y0 + sprite->registration_point.y - v;
								dynamic_unlit_billboarded_vertex *billboarded_vertex;

								if (TEST_FLAG(flags, _build_sprite_u_mirror_bit))
								{
									delta_x = -delta_x;
								}
								if (TEST_FLAG(flags, _build_sprite_v_mirror_bit))
								{
									delta_y = -delta_y;
								}

								billboarded_vertex = &group->vertices[first_vertex];
								billboarded_vertex->corner.x = delta_x;
								billboarded_vertex->corner.y = delta_y;
								billboarded_vertex->origin = origin;
								billboarded_vertex->direction = worldspace_direction;
								billboarded_vertex->color = color_pixel;
								billboarded_vertex->rotation = rotation;
								billboarded_vertex->scale = scale;
								billboarded_vertex->unknown1c = 0.0f;
								billboarded_vertex->texcoord.x = u;
								billboarded_vertex->texcoord.y = v;
								first_vertex++;
							}
						}

						data->centroid.x += origin.x;
						data->centroid.y += origin.y;
						data->centroid.z += origin.z;
						group->sprite_count++;
						data->sprite_count++;
					}
				}
			}
		}
	}
	else
	{
		error(_error_silent, "build_sprite sprite count exceeded.");
	}
}

void build_sprite_rotational(build_sprite_data *data, unsigned long flags, short first_sequence_index, short sprite_index, real_point3d const *untransformed_origin, real_vector3d const *untransformed_axis_of_rotation, real rotation, real scale, real_argb_color const *color, real fade)
{
	real_point3d origin;
	real_vector3d axis_of_rotation;
	real_vector3d worldspace_axis_of_rotation;
	real_euler_angles3d incident_angles;
	real_vector3d const *origin_vector;
	real sprite_epsilon = 0.05f;
	real sideways_fraction;

	match_assert(THIS_FILE, 821, data);
	match_assert(THIS_FILE, 822, untransformed_origin);
	match_assert(THIS_FILE, 823, untransformed_axis_of_rotation);

	if (!color)
	{
		color = global_real_argb_white;
	}

	build_sprite_transform_origin_and_direction(data, flags & FLAG(_build_sprite_rotational_viewer_space_bit), untransformed_origin, untransformed_axis_of_rotation, &origin, &axis_of_rotation, &worldspace_axis_of_rotation);
	origin_vector = (real_vector3d const *)&origin;
	incident_angles.pitch = angle_between_vectors3d(origin_vector, &axis_of_rotation) - (_pi / 2.0f);
	sideways_fraction = incident_angles.pitch * incident_angles.pitch / ((_pi / 2.0f) * (_pi / 2.0f));
	sideways_fraction = PIN(sideways_fraction, 0.0f, 1.0f);

	if (sideways_fraction > sprite_epsilon)
	{
		unsigned long viewer_flags = FLAG(_build_sprite_viewer_space_bit);
		short sprite_count = (short)TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(data->bitmap_group_index)->sequences, first_sequence_index + 1, bitmap_group_sequence)->sprites.count;
		short sprite;
		real out_rotation;

		if (TEST_FLAG(flags, _build_sprite_rotational_sideways_rotation_animates_bit))
		{
			sprite = (short)(sprite_index + fmod(sprite_count * rotation * one_over_full_circle + 0.5f, sprite_count));
			out_rotation = 0.0f;

			if (incident_angles.pitch < 0.0f)
			{
				sprite = sprite_count - sprite_index;
			}
		}
		else
		{
			sprite = sprite_index;
			out_rotation = rotation;

			if (incident_angles.pitch < 0.0f)
			{
				SET_FLAG(viewer_flags, _build_sprite_u_mirror_bit, true);
			}
		}

		build_sprite(data, _build_sprite_normal, first_sequence_index + 1, sprite, &origin, NULL, out_rotation, scale, color, sideways_fraction * fade, viewer_flags);
	}

	if (1.0f - sideways_fraction > sprite_epsilon)
	{
		unsigned long viewer_flags = FLAG(_build_sprite_viewer_space_bit);
		short sprite_count = (short)TAG_BLOCK_GET_ELEMENT(&bitmap_group_get(data->bitmap_group_index)->sequences, first_sequence_index, bitmap_group_sequence)->sprites.count;
		short sprite = (short)fmod(sprite_count * rotation * one_over_full_circle + 0.5f, sprite_count);

		incident_angles.roll = arctangent(axis_of_rotation.j, axis_of_rotation.i);
		build_sprite(data, _build_sprite_normal, first_sequence_index, sprite, &origin, NULL, incident_angles.roll, scale, color, (1.0f - sideways_fraction) * fade, viewer_flags);
	}
}
