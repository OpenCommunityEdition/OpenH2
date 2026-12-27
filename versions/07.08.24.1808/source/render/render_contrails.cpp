/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmap_macros.h"
#include "cache/cache_files.h"
#include "cache/texture_cache.h"
#include "cseries/cseries_errors.h"
#include "effects/contrail_definitions.h"
#include "effects/contrails.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/real_math.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_dynamic_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_dynavobgeom.h"
#include "render/render.h"
#include "render/render_contrails.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "..\\render\\render_contrails.cpp"

/* ---------- types */

struct s_contrail_vertex
{
	c_vertex_fragment_real_vector3d position;
	c_vertex_fragment_real_vector2d texcoord;
	c_vertex_fragment_color color;
};

struct s_contrail_submit_context
{
	contrail_datum *contrail;
	contrail_definition *definition;
	short instance_index;
	shader_effect *shader;
	bool compute_normals;
	long vertex_count;
	long bitmap_group_index;
	long bitmap_index;
};

/* ---------- prototypes */

static void render_contrails(unsigned long render_type_flags);
static void render_contrail(contrail_datum *contrail, contrail_definition *contrail_definition, short instance_index);
static bool contrail_vertex_builder(void *data, unsigned long size, void *context);
static void render_contrail_begin_proc(byte *context);

inline real contrail_fade(contrail_definition *contrail_definition, short fade_mode, real_point3d const *world_point, real_vector3d const *world_normal)
{
	real fade = 1.0f;

	if (fade_mode != _shader_framebuffer_fade_mode_none)
	{
		real_vector3d eye_to_point;

		vector_from_points3d(world_point, &render.camera.position, &eye_to_point);
		fade = fabs(dot_product3d(&eye_to_point, world_normal) / magnitude3d(&eye_to_point));

		if (TEST_FLAG(contrail_definition->flags, _contrail_fades_slowly_bit))
		{
			fade = transition_function_evaluate(_transition_function_very_early, fade);
		}

		if (fade_mode == _shader_framebuffer_fade_mode_fade_when_parallel)
		{
			fade = 1.0f - fade;
		}
	}

	return fade;
}

/* ---------- public code */

void render_contrails_ground_mapped(void)
{
	render_contrails(FLAG(_contrail_render_type_ground));
}

void render_contrails_media_mapped(void)
{
	render_contrails(FLAG(_contrail_render_type_media));
}

void render_contrails_normal(void)
{
	render_contrails(~(FLAG(_contrail_render_type_media) | FLAG(_contrail_render_type_ground)));
}

/* ---------- private code */

static void render_contrails(unsigned long render_type_flags)
{
	if (render_contrails_enabled)
	{
		long contrail_index;

		for (contrail_index = data_next_index(contrail_data, NONE);
			contrail_index != NONE;
			contrail_index = data_next_index(contrail_data, contrail_index))
		{
			contrail_datum *contrail = contrail_get(contrail_index);
			contrail_definition *contrail_definition = contrail_definition_get(contrail->definition_index);
			short instance_index;

			for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
			{
				match_assert(THIS_FILE, 80, contrail_definition);

				if (TEST_FLAG(render_type_flags, contrail_definition->render_type) && contrail->contrail_point_counts[instance_index] >= 2)
				{
					render_contrail(contrail, contrail_definition, instance_index);
				}
			}
		}
	}
}

static void render_contrail(contrail_datum *contrail, contrail_definition *contrail_definition, short instance_index)
{
	if (contrail_definition->bitmap.index != NONE)
	{
		bitmap_group *bitmap_group = bitmap_group_get(contrail_definition->bitmap.index);
		long bitmap_index = bitmap_group_get_bitmap_index_from_sequence(contrail_definition->bitmap.index, contrail->sequence_index, contrail->frame_index);
		bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 473, bitmap_group)->bitmaps, bitmap_index, bitmap_data);

		if (texture_cache_bitmap_load(bitmap, 0.0f))
		{
			short segment_count = contrail->contrail_point_counts[instance_index] - 1;
			short vertex_count = 2 * segment_count + 2;
			char const *name = NULL;
			s_contrail_submit_context builder_data;
			contrail_point_datum *contrail_point = contrail_point_get(contrail->first_contrail_point_indices[instance_index]);

			if (global_rasterizer_state.transparent_node_names_enabled)
			{
				name = "contrail";
			}

			builder_data.shader = &contrail_definition->shader;
			builder_data.contrail = contrail;
			builder_data.definition = contrail_definition;
			builder_data.compute_normals = builder_data.shader->effect.framebuffer_fade_mode != _shader_framebuffer_fade_mode_none;
			builder_data.instance_index = instance_index;
			builder_data.vertex_count = vertex_count;
			builder_data.bitmap_group_index = contrail_definition->bitmap.index;
			builder_data.bitmap_index = bitmap_index;
			rasterizer_submit_transparent_dynamic_geometry(
				render_contrail_begin_proc,
				contrail_vertex_builder,
				NULL,
				_rasterizer_dynamic_geometry_primitive_type_triangle_strip,
				_rasterizer_vertex_declaration_dynamic_unlit,
				sizeof(s_contrail_vertex),
				vertex_count,
				&builder_data,
				sizeof(builder_data),
				&contrail_point->position,
				name);
		}
	}
}

static bool contrail_vertex_builder(void *data, unsigned long size, void *context)
{
	s_contrail_vertex *unlit_vertices = (s_contrail_vertex *)data;
	s_contrail_submit_context *submit_context = (s_contrail_submit_context *)context;
	contrail_datum *contrail = submit_context->contrail;
	contrail_definition *definition = submit_context->definition;
	real u = contrail->texture_offset_u;
	real du = -contrail_scale_value(contrail->density, definition->texture_repeats_u, definition->scale_flags, _contrail_texture_repeats_u_bit);
	real v0 = contrail->texture_offset_v;
	real v1 = contrail_scale_value(contrail->density, definition->texture_repeats_v, definition->scale_flags, _contrail_texture_repeats_v_bit) + v0;
	real_point2d texcoord0;
	real_point2d texcoord1;
	contrail_point_datum *last_contrail_point;
	long point_index;

	texcoord0.x = u;
	texcoord0.y = v1;
	texcoord1.x = u;
	texcoord1.y = v0;
	last_contrail_point = NULL;
	point_index = contrail->first_contrail_point_indices[submit_context->instance_index];

	while (point_index != NONE)
	{
		contrail_point_datum *contrail_point = contrail_point_get(point_index);
		real_argb_color rgbcolor;
		real_vector3d normal;
		pixel32 color;
		real_point3d point0;
		real_point3d point1;
		real width;

		if (PIN(contrail_point->state_index, 0, definition->states.count - 1) != contrail_point->state_index)
		{
			width = 0.0f;
			csmemset(&rgbcolor, 0, sizeof(rgbcolor));
		}
		else
		{
			contrail_point_state *state = TAG_BLOCK_GET_ELEMENT(&definition->states, contrail_point->state_index, contrail_point_state);
			real color_scale = contrail_scale_value(contrail_point->density, 1.0f, state->scale_flags, _contrail_state_color_bit);

			width = contrail_scale_value(contrail_point->density, state->width, state->scale_flags, _contrail_state_width_bit);
			rgbcolor.alpha = (state->color_upper_bound.alpha - state->color_lower_bound.alpha) * color_scale + state->color_lower_bound.alpha;
			rgbcolor.red = (state->color_upper_bound.red - state->color_lower_bound.red) * color_scale + state->color_lower_bound.red;
			rgbcolor.green = (state->color_upper_bound.green - state->color_lower_bound.green) * color_scale + state->color_lower_bound.green;
			rgbcolor.blue = (state->color_upper_bound.blue - state->color_lower_bound.blue) * color_scale + state->color_lower_bound.blue;

			if (TEST_FLAG(contrail_point->flags, _contrail_point_transitioning_bit))
			{
				contrail_point_state *next_state = TAG_BLOCK_GET_ELEMENT(&definition->states, contrail_point->state_index + 1, contrail_point_state);
				real next_width;
				real_argb_color next_color;
				real t = contrail_point->time;

				next_width = contrail_scale_value(contrail_point->density, next_state->width, next_state->scale_flags, _contrail_state_width_bit);

				/* an original bug: color_scale comes from the flags of the current state; the color of the next one is scaled wrongly if they differ */
				next_color.alpha = (next_state->color_upper_bound.alpha - next_state->color_lower_bound.alpha) * color_scale + next_state->color_lower_bound.alpha;
				next_color.red = (next_state->color_upper_bound.red - next_state->color_lower_bound.red) * color_scale + next_state->color_lower_bound.red;
				next_color.green = (next_state->color_upper_bound.green - next_state->color_lower_bound.green) * color_scale + next_state->color_lower_bound.green;
				next_color.blue = (next_state->color_upper_bound.blue - next_state->color_lower_bound.blue) * color_scale + next_state->color_lower_bound.blue;
				width = (next_width - width) * t + width;
				rgbcolor.alpha = (next_color.alpha - rgbcolor.alpha) * t + rgbcolor.alpha;
				rgbcolor.red = (next_color.red - rgbcolor.red) * t + rgbcolor.red;
				rgbcolor.green = (next_color.green - rgbcolor.green) * t + rgbcolor.green;
				rgbcolor.blue = (next_color.blue - rgbcolor.blue) * t + rgbcolor.blue;
			}
		}

		if (contrail->object_index != NONE && !TEST_FLAG(definition->flags, _contrail_ignore_object_change_color_bit))
		{
			object_datum *object = object_get(contrail->object_index);
			::object_definition const *object_definition = object_definition_get(object->definition_index);
			object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 217, object_definition)->object.attachments, contrail->attachment_index, object_attachment_definition);
			real_rgb_color change_color = *global_real_rgb_white;

			object_get_change_color(contrail->object_index, attachment->change_color_reference, &change_color);
			rgbcolor.red *= change_color.red;
			rgbcolor.green *= change_color.green;
			rgbcolor.blue *= change_color.blue;
		}

		width *= 0.5f;
		unlit_vertices[0].texcoord.set(texcoord1.n);
		unlit_vertices[1].texcoord.set(texcoord0.n);

		switch (definition->render_type)
		{
		case _contrail_render_type_vertical:
			point0.x = contrail_point->position.x;
			point0.y = contrail_point->position.y;
			point0.z = contrail_point->position.z - width;
			point1.x = contrail_point->position.x;
			point1.y = contrail_point->position.y;
			point1.z = contrail_point->position.z + width;

			if (submit_context->compute_normals)
			{
				if (last_contrail_point)
				{
					normal.i = last_contrail_point->position.y - contrail_point->position.y;
					normal.j = contrail_point->position.x - last_contrail_point->position.x;
				}
				else
				{
					contrail_point_datum *next_point = contrail_point_get(contrail_point->next_contrail_point_index);

					normal.i = contrail_point->position.y - next_point->position.y;
					normal.j = next_point->position.x - contrail_point->position.x;
				}

				normal.k = 0.0f;
				normalize3d(&normal);
			}
			break;
		case _contrail_render_type_horizontal:
		case _contrail_render_type_media:
		{
			real_vector2d vector;

			if (last_contrail_point)
			{
				vector.i = last_contrail_point->position.y - contrail_point->position.y;
				vector.j = contrail_point->position.x - last_contrail_point->position.x;
			}
			else
			{
				contrail_point_datum *next_point = contrail_point_get(contrail_point->next_contrail_point_index);

				vector.i = contrail_point->position.y - next_point->position.y;
				vector.j = next_point->position.x - contrail_point->position.x;
			}

			normalize2d(&vector);
			point0.x = contrail_point->position.x - width * vector.i;
			point0.y = contrail_point->position.y - width * vector.j;
			point0.z = contrail_point->position.z;
			point1.x = width * vector.i + contrail_point->position.x;
			point1.y = width * vector.j + contrail_point->position.y;
			point1.z = contrail_point->position.z;

			if (submit_context->compute_normals)
			{
				normal = *global_up3d;
			}
			break;
		}
		case _contrail_render_type_viewer:
		{
			real_vector3d camera_vector;
			real_vector3d point_vector;
			real_vector3d vector;

			if (last_contrail_point)
			{
				camera_vector.i = render.camera.position.x - last_contrail_point->position.x;
				camera_vector.j = render.camera.position.y - last_contrail_point->position.y;
				camera_vector.k = render.camera.position.z - last_contrail_point->position.z;
				point_vector.i = contrail_point->position.x - last_contrail_point->position.x;
				point_vector.j = contrail_point->position.y - last_contrail_point->position.y;
				point_vector.k = contrail_point->position.z - last_contrail_point->position.z;
			}
			else
			{
				contrail_point_datum *next_point = contrail_point_get(contrail_point->next_contrail_point_index);

				camera_vector.i = render.camera.position.x - contrail_point->position.x;
				camera_vector.j = render.camera.position.y - contrail_point->position.y;
				camera_vector.k = render.camera.position.z - contrail_point->position.z;
				point_vector.i = next_point->position.x - contrail_point->position.x;
				point_vector.j = next_point->position.y - contrail_point->position.y;
				point_vector.k = next_point->position.z - contrail_point->position.z;
			}

			cross_product3d(&camera_vector, &point_vector, &vector);
			normalize3d(&vector);
			point0.x = contrail_point->position.x - width * vector.i;
			point0.y = contrail_point->position.y - width * vector.j;
			point0.z = contrail_point->position.z - width * vector.k;
			point1.x = width * vector.i + contrail_point->position.x;
			point1.y = width * vector.j + contrail_point->position.y;
			point1.z = width * vector.k + contrail_point->position.z;

			if (submit_context->compute_normals)
			{
				cross_product3d(&point_vector, &vector, &normal);
				normalize3d(&normal);
			}
			break;
		}
		default:
			error(_error_silent, "contrail %s uses an unsupported render type.", tag_get_name(contrail->definition_index));
			return false;
		}

		unlit_vertices[0].position.set(point1.n);
		unlit_vertices[1].position.set(point0.n);

		rgbcolor.alpha *= contrail_fade(definition, submit_context->shader->effect.framebuffer_fade_mode, &contrail_point->position, &normal);
		rgbcolor.alpha = PIN(rgbcolor.alpha, 0.0f, 1.0f);
		color = real_argb_color_to_pixel32(&rgbcolor);
		unlit_vertices[0].color.set(&color);
		unlit_vertices[1].color.set(&color);

		unlit_vertices += 2;
		u += du;
		texcoord0.x = texcoord1.x = u;
		last_contrail_point = contrail_point;
		point_index = contrail_point->next_contrail_point_index;
	}

	unlit_vertices -= submit_context->vertex_count;

	if (!TEST_FLAG(definition->flags, _contrail_first_point_unfaded_bit) && contrail->contrail_point_counts[submit_context->instance_index] > 2)
	{
		pixel32 color;

		unlit_vertices[0].color.get(&color);
		color = PIXEL32_RGB_BITS(color);
		unlit_vertices[0].color.set(&color);
		unlit_vertices[1].color.set(&color);
	}

	if (!TEST_FLAG(definition->flags, _contrail_last_point_unfaded_bit))
	{
		pixel32 color;

		unlit_vertices[submit_context->vertex_count - 1].color.get(&color);
		color = PIXEL32_RGB_BITS(color);
		unlit_vertices[submit_context->vertex_count - 1].color.set(&color);
		unlit_vertices[submit_context->vertex_count - 2].color.set(&color);
	}

	return true;
}

static void render_contrail_begin_proc(byte *context)
{
	s_contrail_submit_context *submit_context = (s_contrail_submit_context *)context;

	rasterizer_submit_legacy_shader((shader const *)submit_context->shader, submit_context->bitmap_group_index, submit_context->bitmap_index, 0, 0);
}
