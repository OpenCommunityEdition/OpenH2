/* ---------- headers */

#include "stdafx.h"
#include "camera/editor_flying_camera.h"
#include "cseries/cseries_windows.h"
#include "memory/array.h"
#include "physics/collisions.h"
#include "render/render_debug.h"
#include "sapien/bit_vector.h"
#include "sapien/editor.h"
#include "sapien/editor_windows.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/game_view_message.h"
#include "sapien/hierarchy_view_message.h"
#include "sapien/structure_cluster_renderer.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "scenario/scenario_resource_definitions.h"
#include "structures/structure_bsp_definitions.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\cluster_paint_point_game_view_message_handler.cpp"

enum
{
	CLUSTER_QUERY_COLUMN_COUNT = 128,
	CLUSTER_QUERY_ROW_COUNT = 96,
	CLUSTER_QUERY_PIXEL_SIZE = 5,
	MAXIMUM_CLUSTER_QUERIES = (CLUSTER_QUERY_COLUMN_COUNT + 1) * (CLUSTER_QUERY_ROW_COUNT + 1)
};

/* ---------- types */

/* What the mouse does at the moment. process_post returns the next task, or NULL to go back to the default task. */
class c_structure_cluster_edit_task
{
public:
	virtual ~c_structure_cluster_edit_task()
	{
	}

	virtual c_structure_cluster_edit_task *process_post(game_view_message const &message, long cluster_index) = 0;
};

class c_structure_cluster_default_task : public c_structure_cluster_edit_task
{
public:
	virtual c_structure_cluster_edit_task *process_post(game_view_message const &message, long cluster_index);
};

/* Selects a cluster, or all clusters that are visible in a rectangle. */
class c_structure_cluster_select_task : public c_structure_cluster_edit_task
{
public:
	c_structure_cluster_select_task(game_view_message const &message);

	virtual c_structure_cluster_edit_task *process_post(game_view_message const &message, long cluster_index);

private:
	void select_items(game_view_interface *view, point2d const &mouse_position, rectangle2d const &view_bounds, bool final_selection);
	void normalize_device_point(point2d const &device_point, rectangle2d const &bounds, real_point2d *normalized_point);
	void get_device_point(real_point2d const &normalized_point, rectangle2d const &bounds, point2d *device_point);
	long update_query(game_view_interface *view, rectangle2d const &view_bounds, long column, long row);

	bool dragging;
	bit_vector selected_clusters;
	point2d start_position;
	point2d end_position;
	bit_vector valid_queries;
	array_template<long> query_cluster_indices;
};

typedef self_registered_post_handler<s_hierarchy_view_message, s_hierarchy_view_message_descriptor> self_registered_hierarchy_view_message_handler;

class c_cluster_paint_point_game_view_message_handler : public self_registered_game_view_message_handler, public self_registered_hierarchy_view_message_handler
{
private:
	virtual bool can_handle_type(s_hierarchy_view_message_descriptor const &descriptor);

	virtual void process_post(s_hierarchy_view_message const &message)
	{
	}

	/* cleanup_handler is overridden for each base alone: the two vtables have different functions */
	virtual void self_registered_hierarchy_view_message_handler::cleanup_handler()
	{
	}

	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void process_post(game_view_message const &message);

	virtual void self_registered_game_view_message_handler::cleanup_handler()
	{
		if (task && task != &default_task)
		{
			delete task;
		}

		reset_all_cluster_colors();
	}

	void render(game_view_message const &message, block_interface_wrapper<s_scenario_cluster_property> &cluster_properties, long cluster_index);

	c_structure_cluster_default_task default_task;
	c_structure_cluster_edit_task *task;
};

/* ---------- prototypes */

static long cluster_index_from_ray(real_point3d const *point, real_vector3d const *vector);
inline long get_query_index(long column, long row);

/* ---------- globals */

extern tag_block_definition scenario_cluster_background_sounds_block;
extern tag_block_definition scenario_cluster_sound_environments_block;
extern tag_block_definition scenario_cluster_weather_properties_block;
extern tag_block_definition scenario_cluster_atmospheric_fog_properties_block;
extern tag_block_definition structure_bsp_background_sound_palette_block;
extern tag_block_definition structure_bsp_sound_environment_palette_block;
extern tag_block_definition structure_bsp_weather_palette_block;
extern tag_block_definition scenario_atmospheric_fog_palette;

static c_cluster_paint_point_game_view_message_handler cluster_paint_point_game_view_message_handler;

/* ---------- code */

inline bool c_cluster_paint_point_game_view_message_handler::can_handle_type(s_hierarchy_view_message_descriptor const &descriptor)
{
	if (!descriptor.extractor)
	{
		return false;
	}

	tag_field const *fields = descriptor.extractor->get_fields();
	bool can_handle = false;

	if (fields == scenario_cluster_background_sounds_block.current_field_set->field_ptr ||
		fields == scenario_cluster_sound_environments_block.current_field_set->field_ptr ||
		fields == scenario_cluster_weather_properties_block.current_field_set->field_ptr ||
		fields == scenario_cluster_atmospheric_fog_properties_block.current_field_set->field_ptr)
	{
		can_handle = true;
		scenario_update_cluster_data(global_scenario_index, global_structure_bsp_index_get());
	}
	else if (fields == structure_bsp_background_sound_palette_block.current_field_set->field_ptr ||
		fields == structure_bsp_sound_environment_palette_block.current_field_set->field_ptr ||
		fields == structure_bsp_weather_palette_block.current_field_set->field_ptr ||
		fields == scenario_atmospheric_fog_palette.current_field_set->field_ptr)
	{
		scenario_update_cluster_data(global_scenario_index, global_structure_bsp_index_get());
	}

	return can_handle;
}

inline bool c_cluster_paint_point_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	tag_field const *fields = descriptor.field_extractor->get_fields();

	if (fields == scenario_cluster_background_sounds_block.current_field_set->field_ptr ||
		fields == scenario_cluster_sound_environments_block.current_field_set->field_ptr ||
		fields == scenario_cluster_weather_properties_block.current_field_set->field_ptr ||
		fields == scenario_cluster_atmospheric_fog_properties_block.current_field_set->field_ptr)
	{
		task = &default_task;
	}
	else
	{
		task = NULL;
	}

	reset_all_cluster_colors();

	return task != NULL;
}

inline c_structure_cluster_edit_task *c_structure_cluster_default_task::process_post(game_view_message const &message, long cluster_index)
{
	c_structure_cluster_edit_task *next_task = this;

	switch (message.type)
	{
	case _game_view_message_left_button_down:
		next_task = new c_structure_cluster_select_task(message);
		break;
	case _game_view_message_right_button_down:
		message.view->select_item(NONE, false);
		next_task = NULL;
		break;
	}

	return next_task;
}

inline c_structure_cluster_select_task::c_structure_cluster_select_task(game_view_message const &message) :
	dragging(false)
{
	selected_clusters.resize(global_structure_bsp_get()->clusters.count);
	selected_clusters.clear();
	start_position = end_position = message.mouse_position;
	query_cluster_indices.resize(MAXIMUM_CLUSTER_QUERIES);
	query_cluster_indices.fill(NONE);
	valid_queries.resize(MAXIMUM_CLUSTER_QUERIES);
	valid_queries.clear();
}

inline c_structure_cluster_edit_task *c_structure_cluster_select_task::process_post(game_view_message const &message, long cluster_index)
{
	c_structure_cluster_edit_task *next_task = this;

	switch (message.type)
	{
	case _game_view_message_mouse_move:
		if (start_position.x != message.mouse_position.x || start_position.y != message.mouse_position.y)
		{
			dragging = true;
		}

		if (dragging)
		{
			select_items(message.view, message.mouse_position, message.view_bounds, false);
		}
		break;
	case _game_view_message_left_button_up:
	case _game_view_message_right_button_up:
		if (dragging)
		{
			select_items(message.view, message.mouse_position, message.view_bounds, true);
		}
		else
		{
			message.view->select_item(cluster_index, false);
		}

		next_task = NULL;
		break;
	case _game_view_message_render:
		if (dragging)
		{
			real_point3d pos[4];
			point2d cursor[4];
			long point_index;

			cursor[0].x = start_position.x;
			cursor[0].y = start_position.y;
			cursor[1].x = end_position.x;
			cursor[1].y = start_position.y;
			cursor[2].x = end_position.x;
			cursor[2].y = end_position.y;
			cursor[3].x = start_position.x;
			cursor[3].y = end_position.y;

			for (point_index = 0; point_index < 4; point_index++)
			{
				real_vector3d vec;

				message.view->inverse_transform_screen_point(cursor[point_index], &pos[point_index], &vec);
				point_from_line3d(&pos[point_index], &vec,
					(editor_render_camera.z_near + 0.001f) / dot_product3d(&vec, &editor_render_camera.forward),
					&pos[point_index]);
			}

			for (point_index = 0; point_index < 4; point_index++)
			{
				render_debug_line(true, &pos[point_index], &pos[(point_index + 1) % 4], global_real_argb_yellow);
			}
		}
		break;
	}

	return next_task;
}

inline void c_structure_cluster_select_task::select_items(game_view_interface *view, point2d const &mouse_position, rectangle2d const &view_bounds, bool final_selection)
{
	real_point2d normalized_anchor_point;
	real_point2d normalized_floating_point;
	real_point2d upper_left;
	real_point2d lower_right;
	point2d upper_left_screen;
	point2d lower_right_screen;
	long first_column;
	long last_column;
	long first_row;
	long last_row;
	long column;
	long row;

	end_position = mouse_position;
	normalize_device_point(start_position, view_bounds, &normalized_anchor_point);
	normalize_device_point(end_position, view_bounds, &normalized_floating_point);
	upper_left.x = MAX(MIN(normalized_anchor_point.x, normalized_floating_point.x), -1.0f);
	upper_left.y = MAX(MIN(normalized_anchor_point.y, normalized_floating_point.y), -1.0f);
	lower_right.x = MIN(MAX(normalized_anchor_point.x, normalized_floating_point.x), 1.0f);
	lower_right.y = MIN(MAX(normalized_anchor_point.y, normalized_floating_point.y), 1.0f);
	get_device_point(upper_left, editor_render_camera.viewport_bounds, &upper_left_screen);
	get_device_point(lower_right, editor_render_camera.viewport_bounds, &lower_right_screen);
	first_column = MAX(upper_left_screen.x / CLUSTER_QUERY_PIXEL_SIZE, 0);
	last_column = MIN((lower_right_screen.x + CLUSTER_QUERY_PIXEL_SIZE - 1) / CLUSTER_QUERY_PIXEL_SIZE, CLUSTER_QUERY_COLUMN_COUNT);
	first_row = MAX(upper_left_screen.y / CLUSTER_QUERY_PIXEL_SIZE, 0);
	last_row = MIN((lower_right_screen.y + CLUSTER_QUERY_PIXEL_SIZE - 1) / CLUSTER_QUERY_PIXEL_SIZE, CLUSTER_QUERY_ROW_COUNT);
	selected_clusters.clear();

	for (column = first_column; column <= last_column; column++)
	{
		for (row = first_row; row <= last_row; row++)
		{
			long cluster_index = update_query(view, view_bounds, column, row);

			if (cluster_index != NONE)
			{
				selected_clusters.set_flag(cluster_index, true);
			}
		}
	}

	global_game_view->select_multiple_items(selected_clusters, final_selection, false);
}

inline void c_structure_cluster_select_task::normalize_device_point(point2d const &device_point, rectangle2d const &bounds, real_point2d *normalized_point)
{
	real width = (real)(bounds.x1 - bounds.x0);
	real height = (real)(bounds.y1 - bounds.y0);

	normalized_point->x = 2.0f * (device_point.x / width - bounds.x0 - 0.5f);
	normalized_point->y = 2.0f * (device_point.y / height - bounds.y0 - 0.5f);
}

inline void c_structure_cluster_select_task::get_device_point(real_point2d const &normalized_point, rectangle2d const &bounds, point2d *device_point)
{
	real width = (real)(bounds.x1 - bounds.x0);
	real height = (real)(bounds.y1 - bounds.y0);

	device_point->x = (short)(((normalized_point.x / 2.0f + bounds.x0) + 0.5f) * width);
	device_point->y = (short)(((normalized_point.y / 2.0f + bounds.y0) + 0.5f) * height);
}

inline long c_structure_cluster_select_task::update_query(game_view_interface *view, rectangle2d const &view_bounds, long column, long row)
{
	long query_index = get_query_index(column, row);

	if (!valid_queries.get_flag(query_index))
	{
		point2d screen_point;
		real_point3d world_pos;
		real_vector3d world_ray;

		screen_point.x = (short)real_to_long_round((view_bounds.x1 - view_bounds.x0) * column / (real)CLUSTER_QUERY_COLUMN_COUNT);
		screen_point.y = (short)real_to_long_round((view_bounds.y1 - view_bounds.y0) * row / (real)CLUSTER_QUERY_ROW_COUNT);
		view->inverse_transform_screen_point(screen_point, &world_pos, &world_ray);
		query_cluster_indices.element(query_index) = cluster_index_from_ray(&world_pos, &world_ray);
		valid_queries.set_flag(query_index, true);
	}

	return query_cluster_indices.element(query_index);
}

/* The name is a guess. */
inline long get_query_index(long column, long row)
{
	return row * (CLUSTER_QUERY_COLUMN_COUNT + 1) + column;
}

static long cluster_index_from_ray(real_point3d const *point, real_vector3d const *vector)
{
	long cluster_index = NONE;
	unsigned long flags = FLAG(_collision_test_front_facing_surfaces_bit) | FLAG(_collision_test_structure_bit);
	collision_result result;

	if (collision_test_vector(flags, point, vector, NONE, NONE, &result))
	{
		cluster_index = result.location.cluster_index;
	}

	return cluster_index;
}

inline void c_cluster_paint_point_game_view_message_handler::process_post(game_view_message const &message)
{
	bool update_view = false;
	tag_block_interface *block_interface = message.field_extractor->get_tag_block();
	long cluster_index = cluster_index_from_ray(&message.ray_origin, &message.ray_vector);

	if (block_interface)
	{
		block_interface_wrapper<s_scenario_cluster_property> cluster_properties(block_interface);

		switch (message.type)
		{
		case _game_view_message_render:
			render(message, cluster_properties, cluster_index);
			update_view = false;
			break;
		case _game_view_message_activate_selection:
			if (message.focus_index != NONE)
			{
				structure_bsp *structure = global_structure_bsp_get();
				structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 413, structure)->clusters, message.focus_index, structure_cluster);
				real_point3d cluster_centroid;

				rectangle3d_center(&cluster->bounds, &cluster_centroid);
				editor_camera_move_to_point(&cluster_centroid);
			}
			break;
		}

		c_structure_cluster_edit_task *next_task = task->process_post(message, cluster_index);

		if (!next_task)
		{
			update_view = true;

			if (task != &default_task)
			{
				delete task;
			}

			task = &default_task;
		}
		else
		{
			task = next_task;
		}
	}

	if (update_view)
	{
		message.view->update(true);
	}
}

inline void c_cluster_paint_point_game_view_message_handler::render(game_view_message const &message, block_interface_wrapper<s_scenario_cluster_property> &cluster_properties, long cluster_index)
{
	array_template<real_rgb_color> cluster_colors;
	array_template<real> cluster_intensities;

	cluster_colors.resize(cluster_properties.size());
	cluster_intensities.resize(cluster_properties.size());
	std::fill(cluster_intensities.begin(), cluster_intensities.end(), 0.5f);

	{
		bit_vector render_these_clusters(message.selection);

		if (task == &default_task && editor_has_focus() &&
			IN_RANGE(message.mouse_position.x, message.view_bounds.x0, message.view_bounds.x1) &&
			IN_RANGE(message.mouse_position.y, message.view_bounds.y0, message.view_bounds.y1) &&
			cluster_index != NONE && !message.selection.get_flag(cluster_index))
		{
			cluster_intensities.element(cluster_index) = (1.0f + sine(system_milliseconds() * (2.0f * _pi) / 1000.0f)) / 4.0f + 0.15f;
			render_these_clusters.set_flag(cluster_index, true);
		}

		for (long property_index = 0; property_index < cluster_properties.size(); property_index++)
		{
			editor_get_palette_color(cluster_properties[property_index].palette_index + 1, cluster_colors.get_element(property_index));

			if (render_these_clusters.get_flag(property_index))
			{
				real_rgb_color overlay_color;

				scale_vector3d((real_vector3d const *)cluster_colors.get_element(property_index), cluster_intensities.element(property_index), (real_vector3d *)&overlay_color);

				real_rgb_color output_color = { 0.2f, 0.2f, 0.2f };

				output_color.red = (1.0f - output_color.red) * overlay_color.red + output_color.red;
				output_color.green = (1.0f - output_color.green) * overlay_color.green + output_color.green;
				output_color.blue = (1.0f - output_color.blue) * overlay_color.blue + output_color.blue;
				set_cluster_color(property_index, output_color);
			}
			else
			{
				reset_cluster_color(property_index);
			}
		}

		render_cluster_data(render_these_clusters, cluster_colors, cluster_intensities, false);
	}
}
