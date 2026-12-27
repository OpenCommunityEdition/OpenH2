/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "objects/widgets/light_volume_definitions.h"
#include "objects/widgets/light_volumes.h"
#include "objects/widgets/widgets.h"
#include "rasterizer/rasterizer_widgets.h"
#include "render/render.h"
#include "rasterizer/xbox/rasterizer_xbox_widgets.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\widgets\\light_volumes.cpp"

enum
{
	MAXIMUM_LIGHT_VOLUMES_PER_MAP = 256,
};

/* ---------- macros */

#define light_volume_get(index) ((light_volume_datum *)datum_get(light_volume_globals.light_volume_data, (index)))
#define light_volume_try_and_get(index) ((light_volume_datum *)datum_try_and_get(light_volume_globals.light_volume_data, (index)))

/* ---------- types */

struct light_volume_datum
{
	short identifier;
	word flags;
	long definition_index;
};

/* ---------- prototypes */

static light_volume_frame *light_volume_interpolate_frames(light_volume_definition const *definition, long object_index);
static real pow1(real z, real e);

/* ---------- globals */

static struct
{
	s_data_array *light_volume_data;
} light_volume_globals;

/* ---------- public code */

void light_volumes_initialize(void)
{
	light_volume_globals.light_volume_data = game_state_data_new("light volumes", MAXIMUM_LIGHT_VOLUMES_PER_MAP, sizeof(light_volume_datum));
	match_assert(THIS_FILE, 44, light_volume_globals.light_volume_data);
}

void light_volumes_dispose(void)
{
	return;
}

void light_volumes_initialize_for_new_map(void)
{
	if (light_volume_globals.light_volume_data)
	{
		data_make_valid(light_volume_globals.light_volume_data);
	}
}

void light_volumes_dispose_from_old_map(void)
{
	if (light_volume_globals.light_volume_data)
	{
		data_make_invalid(light_volume_globals.light_volume_data);
	}
}

long light_volume_new(long definition_index)
{
	long light_volume_index = datum_new(light_volume_globals.light_volume_data);

	if (light_volume_index != NONE)
	{
		light_volume_datum *light_volume = light_volume_get(light_volume_index);

		light_volume->definition_index = definition_index;
	}

	return light_volume_index;
}

void light_volume_delete(long light_volume_index)
{
	if (light_volume_index != NONE)
	{
		datum_delete(light_volume_globals.light_volume_data, light_volume_index);
	}
}

static light_volume_frame *light_volume_interpolate_frames(light_volume_definition const *definition, long object_index)
{
	static light_volume_frame frame_storage;
	light_volume_frame *frame = NULL;

	match_assert(THIS_FILE, 110, definition);

	frame = TAG_BLOCK_GET_ELEMENT(&definition->frames, 0, light_volume_frame);

	if (definition->frames.count > 1)
	{
		light_volume_frame *f0 = TAG_BLOCK_GET_ELEMENT(&definition->frames, 0, light_volume_frame);
		light_volume_frame *f1 = TAG_BLOCK_GET_ELEMENT(&definition->frames, 0, light_volume_frame);
		real q;

		if (object_get_function_value(object_index, definition->frame_animation_source - 1, &q))
		{
			frame = &frame_storage;
			frame->offset_from_marker = (1.0f - q) * f0->offset_from_marker + q * f1->offset_from_marker;
			frame->offset_exponent = (1.0f - q) * f0->offset_exponent + q * f1->offset_exponent;
			frame->length = (1.0f - q) * f0->length + q * f1->length;
			frame->radius_hither = (1.0f - q) * f0->radius_hither + q * f1->radius_hither;
			frame->radius_yon = (1.0f - q) * f0->radius_yon + q * f1->radius_yon;
			frame->radius_exponent = (1.0f - q) * f0->radius_exponent + q * f1->radius_exponent;
			frame->color_hither.alpha = (1.0f - q) * f0->color_hither.alpha + q * f1->color_hither.alpha;
			frame->color_hither.red = (1.0f - q) * f0->color_hither.red + q * f1->color_hither.red;
			frame->color_hither.green = (1.0f - q) * f0->color_hither.green + q * f1->color_hither.green;
			frame->color_hither.blue = (1.0f - q) * f0->color_hither.blue + q * f1->color_hither.blue;
			frame->color_yon.alpha = (1.0f - q) * f0->color_yon.alpha + q * f1->color_yon.alpha;
			frame->color_yon.red = (1.0f - q) * f0->color_yon.red + q * f1->color_yon.red;
			frame->color_yon.green = (1.0f - q) * f0->color_yon.green + q * f1->color_yon.green;
			frame->color_yon.blue = (1.0f - q) * f0->color_yon.blue + q * f1->color_yon.blue;
			frame->color_exponent = (1.0f - q) * f0->color_exponent + q * f1->color_exponent;
			frame->brightness_exponent = (1.0f - q) * f0->brightness_exponent + q * f1->brightness_exponent;
		}
	}
	else
	{
		frame = TAG_BLOCK_GET_ELEMENT(&definition->frames, 0, light_volume_frame);
	}

	return frame;
}

void light_volume_submit(long object_index, long widget_index, render_lighting const *lighting, render_animation const *animation)
{
	if (object_index != NONE && widget_index != NONE)
	{
		light_volume_datum *light_volume = light_volume_get(widget_index);
		light_volume_definition *definition = light_volume_definition_get(light_volume->definition_index);

		if (definition->count > 0 && definition->frames.count > 0 &&
			(!definition->brightness_scale_source || !animation || animation->values[definition->brightness_scale_source - 1] > 0.0f))
		{
			object_marker marker;
			real_vector3d eye_to_marker_vector;

			object_get_markers_by_name(object_index, definition->attachment_marker, &marker, 1);
			vector_from_points3d(&render.camera.position, &marker.matrix.position, &eye_to_marker_vector);

			if (definition->far_fade_distance == 0.0f || dot_product3d(&render.camera.forward, &eye_to_marker_vector) < definition->far_fade_distance)
			{
				rasterizer_widget_submit(object_index, widget_index, &marker.matrix.position, light_volume_render);
			}
		}
	}
}

static real pow1(real z, real e)
{
	return e != 1.0f ? pow(z, e) : z;
}

void light_volume_render(long object_index, long widget_index)
{
	if (object_index != NONE && widget_index != NONE)
	{
		light_volume_datum *light_volume = light_volume_get(widget_index);
		light_volume_definition *definition = light_volume_definition_get(light_volume->definition_index);

		if (definition->count > 0 && definition->frames.count > 0)
		{
			light_volume_frame *frame = light_volume_interpolate_frames(definition, object_index);
			object_marker marker;
			real_vector3d eye_to_marker_vector;

			object_get_markers_by_name(object_index, definition->attachment_marker, &marker, 1);

			real brightness_scale = 1.0f;

			vector_from_points3d(&render.camera.position, &marker.matrix.position, &eye_to_marker_vector);

			{
				real cos_angle = ABS(dot_product3d(&render.camera.forward, &marker.matrix.forward));
				real external_scale = 1.0f;

				if (definition->far_fade_distance > 0.0f)
				{
					brightness_scale *= PIN(
						(dot_product3d(&render.camera.forward, &eye_to_marker_vector) - definition->far_fade_distance) / (definition->near_fade_distance - definition->far_fade_distance),
						0.0f,
						1.0f);
				}

				brightness_scale *= PIN(
					(1.0f - cos_angle) * definition->perpendicular_brightness_scale + cos_angle * definition->parallel_brightness_scale,
					0.0f,
					1.0f);

				if (object_get_function_value(object_index, definition->brightness_scale_source - 1, &external_scale))
				{
					brightness_scale *= external_scale;
				}
			}

			if (brightness_scale > 0.0f &&
				(frame->color_hither.alpha > 0.0f || frame->color_yon.alpha > 0.0f) &&
				(frame->radius_hither > 0.0f || frame->radius_yon > 0.0f))
			{
				bool failed;

				rasterizer_widget_begin(_widget_type_internal_sprite, FLAG(_widget_internal_zbuffer_bit));
				failed = rasterizer_widget_set_texture(0, definition->map.index, definition->sequence_index);
				if (!failed)
				{
					short count = definition->count;
					short index;

					for (index = 0; index < count; index++)
					{
						real offset = pow1((real)index / (count - 1), frame->offset_exponent);
						real radius_gradient = pow1(offset, frame->radius_exponent);
						real radius = (1.0f - radius_gradient) * frame->radius_hither + radius_gradient * frame->radius_yon;
						real color_gradient = pow1(offset, frame->color_exponent);
						real_point3d position;
						real brightness_gradient = pow1(offset, frame->brightness_exponent);
						real_argb_color color;

						point_from_line3d(&marker.matrix.position, &marker.matrix.forward, offset * frame->length + frame->offset_from_marker, &position);
						rgb_colors_interpolate(
							&color.rgb,
							definition->flags & (FLAG(_light_volume_color_interpolate_in_hsv_bit) | FLAG(_light_volume_color_interpolate_along_farthest_hue_path_bit)),
							&frame->color_hither.rgb,
							&frame->color_yon.rgb,
							color_gradient);
						color.alpha = ((1.0f - brightness_gradient) * frame->color_hither.alpha + brightness_gradient * frame->color_yon.alpha);
						color.alpha *= brightness_scale;
						rasterizer_widget_draw_sprite3d(&position, radius, NULL, 0.0f, real_argb_color_to_pixel32(&color));
					}
				}

				rasterizer_widget_end();
			}
		}
	}
}
