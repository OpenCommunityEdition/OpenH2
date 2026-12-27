#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "cseries/cseries_errors.h"
#include "camera/observer.h"
#include "cutscene/cinematics.h"
#include "math/real_math.h"
#include "models/render_models.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_texture_camera.h"
#include "scenario/scenario.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_texture_camera.cpp"

/* ---------- types */

struct s_render_texture_camera_globals
{
	long object_index;
	char object_name[32];
	string_id marker_name;
	real vertical_field_of_view_degrees;
	bool warned_about_missing_marker;
	bool warned_about_multiple_markers;
};

/* ---------- prototypes */

bool render_texture_camera_get_matrix(real_matrix4x3 *out_matrix);

/* ---------- globals */

real g_render_texture_camera_scale = 1.0f;
s_render_texture_camera_globals render_texture_camera_globals;
bool g_render_texture_camera_view;

/* ---------- code */

void render_texture_camera_initialize_for_new_map(void)
{
	memset(&render_texture_camera_globals, 0, sizeof(render_texture_camera_globals));
	render_texture_camera_globals.object_index = NONE;
	g_render_texture_camera_view = false;
}

void render_texture_camera_set_object_marker(long object_index, string_id marker_id, real vertical_field_of_view_degrees)
{
	scenario const *scenario = global_scenario_get();

	render_texture_camera_initialize_for_new_map();

	if (scenario)
	{
		if (object_index != NONE)
		{
			object_datum *object = object_get(object_index);
			scenario_object_name *object_name_element = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 67, scenario)->object_names, object->object.name_index, scenario_object_name);

			csstrnzcpy(render_texture_camera_globals.object_name, object_name_element->name, sizeof(render_texture_camera_globals.object_name));
			render_texture_camera_globals.marker_name = marker_id;
			render_texture_camera_globals.object_index = object_index;

			if (vertical_field_of_view_degrees != 0.0f)
			{
				render_texture_camera_globals.vertical_field_of_view_degrees = PIN(vertical_field_of_view_degrees, 10.0f, 160.0f);
			}
			else
			{
				render_texture_camera_globals.vertical_field_of_view_degrees = 0.0f;
			}
		}
		else
		{
			memset(&render_texture_camera_globals, 0, sizeof(render_texture_camera_globals));
			render_texture_camera_globals.object_index = NONE;
		}
	}

	if (render_texture_camera_globals.object_index == NONE && object_index != NONE)
	{
		error(_error_silent, "### WARNING texture camera can't attach to object! detaching ...");
	}
}

void render_texture_camera_off(void)
{
	render_texture_camera_initialize_for_new_map();
}

bool render_texture_camera_window(render_window const *inherited_window_stuff)
{
	bool result = false;
	real_matrix4x3 matrix;

	match_assert(THIS_FILE, 211, inherited_window_stuff);

	if (inherited_window_stuff->window_type == _render_window_type_player && render_texture_camera_get_matrix(&matrix))
	{
		static render_window texture_camera_window = *inherited_window_stuff;

		texture_camera_window.user_index = NONE;
		texture_camera_window.render_camera.position = matrix.position;
		texture_camera_window.render_camera.forward = matrix.forward;
		texture_camera_window.render_camera.up = matrix.up;

		if (render_texture_camera_globals.vertical_field_of_view_degrees != 0.0f)
		{
			texture_camera_window.render_camera.vertical_field_of_view = k_degrees_to_radians * render_texture_camera_globals.vertical_field_of_view_degrees;
			match_assert(THIS_FILE, 228, texture_camera_window.render_camera.vertical_field_of_view < _pi - _real_epsilon);
			match_assert(THIS_FILE, 229, texture_camera_window.render_camera.vertical_field_of_view > _real_epsilon);
		}

		texture_camera_window.rasterizer_camera = texture_camera_window.render_camera;
		render_player_window(&texture_camera_window, true);

		rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit) | FLAG(_rasterizer_clear_z_bit) | FLAG(_rasterizer_clear_stencil_bit), 0, 1.0f, 0);
		rasterizer_globals.unknownD5 = false;
		rasterizer_set_target(_rasterizer_target_render_primary, 0, true);
		rasterizer_clear(FLAG(_rasterizer_clear_target_bit) | FLAG(_rasterizer_clear_z_bit) | FLAG(_rasterizer_clear_stencil_bit), 0, 1.0f, 0);

		result = true;
	}

	if (!cinematic_in_progress())
	{
		render_texture_camera_off();
	}

	return result;
}

bool render_texture_camera_get_matrix(real_matrix4x3 *out_matrix)
{
	scenario const *scenario = global_scenario_get();
	real_matrix4x3 matrix = *global_identity4x3;
	bool success = false;

	if (scenario && render_texture_camera_globals.object_index != NONE)
	{
		long object_index = render_texture_camera_globals.object_index;
		object_datum *object = object_try_and_get(object_index);

		if (object && object->object.name_index != NONE)
		{
			scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 126, scenario)->object_names, object->object.name_index, scenario_object_name);

			if (strncmp(object_name->name, render_texture_camera_globals.object_name, _tmpl_MIN(sizeof(object_name->name), sizeof(render_texture_camera_globals.object_name))) == 0)
			{
			}
			else
			{
				error(_error_silent, "### WARNING texture camera object index changed! detaching ...");
				render_texture_camera_initialize_for_new_map();
				return false;
			}

			if (render_texture_camera_globals.marker_name != 0)
			{
				object_marker markers[2];
				long marker_count = object_get_markers_by_string_id(object_index, render_texture_camera_globals.marker_name, markers, NUMBEROF(markers));

				if (marker_count > 0)
				{
					matrix = markers[0].matrix;
					success = true;

					if (marker_count > 1 && !render_texture_camera_globals.warned_about_multiple_markers)
					{
						error(_error_silent, "### WARNING texture camera found multiple markers!");
						render_texture_camera_globals.warned_about_multiple_markers = true;
					}
				}
			}

			if (!success)
			{
				long count = 0;
				real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &count);

				if (!render_texture_camera_globals.warned_about_missing_marker && render_texture_camera_globals.marker_name != 0)
				{
					error(_error_silent, "### WARNING texture camera can't attach to marker! trying root node ...");
					render_texture_camera_globals.warned_about_missing_marker = true;
				}

				if (count > 0)
				{
					matrix = node_matrices[0];
					success = true;
				}
				else
				{
					error(_error_silent, "### WARNING texture camera can't attach to root node! detaching ...");
					render_texture_camera_initialize_for_new_map();
				}
			}
		}
	}

	match_assert_valid_real_matrix4x3(THIS_FILE, 194, &matrix);

	if (out_matrix)
	{
		*out_matrix = matrix;
	}

	return success;
}

bool render_texture_camera_is_active(void)
{
	return render_texture_camera_globals.object_index != NONE && render_texture_camera_globals.object_index != 0;
}

long render_texture_camera_get_target(void)
{
	long const k_mcc_texture_camera_target = 20;
	long const k_mcc_render_secondary_target = 18;
	long rasterizer_target = NONE;

	if (rasterizer_target_is_usable(k_mcc_texture_camera_target))
	{
		rasterizer_target = k_mcc_texture_camera_target;
	}
	else if (rasterizer_target_is_usable(k_mcc_render_secondary_target))
	{
		rasterizer_target = k_mcc_render_secondary_target;
	}

	return rasterizer_target;
}
