/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: validate model names in the loaded tag data. */
#include "cache/cache_file_tag_blocks.h"
#include <stdexcept>
#endif
#include "input/controllers.h"
#include "interface/user_interface.h"
#include "interface/user_interface_channel.h"
#include "interface/user_interface_model_block.h"
#include "interface/user_interface_text.h"
#include "interface/user_interface_utilities.h"
#include "interface/user_interface_widget.h"
#include "interface/user_interface_widget_window.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "networking/network_utilities.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "render/render.h"
#include "render/render_section_visibility.h"
#include "render/render_visible_geometry.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "text/font_group.h"
#include "text/unicode.h"
#include "units/unit_animation.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\interface\\user_interface_model_block.cpp"

enum
{
	k_maximum_model_scene_objects = 32,
	k_maximum_model_scene_lights = 8
};

/* ---------- types */

struct s_ui_model_scene_name_reference
{
	char name[32];
};

#ifdef OPENH2_NATIVE
/* port: each resolved name can fill one entry in the renderer's index arrays. */
static bool model_scene_names_valid(tag_block const &names, long maximum)
{
	if (names.count > maximum || !cache_file_tag_block_valid<s_ui_model_scene_name_reference>(names))
		return false;

	for (long index = 0; index < names.count; index++)
	{
		s_ui_model_scene_name_reference const *reference = TAG_BLOCK_GET_ELEMENT(&names, index, s_ui_model_scene_name_reference);
		if (!memchr(reference->name, 0, sizeof(reference->name)))
			return false;
	}
	return true;
}
#endif

/* ---------- public code */

#ifdef OPENH2_NATIVE
/* port: the same objects are used for animation, appearance and rendering. */
void c_model_widget::check_model_scenes(tag_block const &scenes)
{
	if (!cache_file_tag_block_valid<s_ui_model_scene_reference>(scenes))
		throw std::runtime_error("Invalid model scenes");

	for (long index = 0; index < scenes.count; index++)
	{
		s_ui_model_scene_reference const *scene = TAG_BLOCK_GET_ELEMENT(&scenes, index, s_ui_model_scene_reference);
		if (!model_scene_names_valid(scene->objects, k_maximum_model_scene_objects) ||
			!model_scene_names_valid(scene->lights, k_maximum_model_scene_lights))
			throw std::runtime_error("Invalid model scene names");
	}
}
#endif

c_model_widget::c_model_widget(s_ui_model_scene_reference *tag_block) :
	c_user_interface_widget(_widget_type_model, 0),
	m_tag_block(tag_block)
{
	match_assert(THIS_FILE, 44, m_tag_block != NULL);
	m_animation_index = tag_block->animation_index - 1;
	set_bounds(&tag_block->bounds);
	set_render_depth_bias(tag_block->render_depth_bias);
}

void c_model_widget::initialize()
{
	c_user_interface_widget::initialize();
	set_biped_animation_state_by_name(_string_id_ui);
}

void c_model_widget::render(rectangle2d const *window_bounds)
{
	if (user_interface_get_current_rendered_window() == _console_window)
	{
		scenario *current_scenario = global_scenario_get();
		long object_count = 0;
		long light_count = 0;
		long object_indices[k_maximum_model_scene_objects];
		long light_indices[k_maximum_model_scene_lights];
		long index;

		for (index = 0; index < m_tag_block->objects.count; index++)
		{
			s_ui_model_scene_name_reference *object_reference =
				(s_ui_model_scene_name_reference *)m_tag_block->objects.address + index;
			if (object_reference->name[0] != '\0')
			{
				short name_index = scenario_object_name_index_from_string(current_scenario, object_reference->name);
				if (name_index != NONE)
				{
					long object_index = object_index_from_name_index(name_index);
					if (object_index != NONE)
					{
						object_indices[object_count++] = object_index;
						object_cinematic_lod(object_index, true);
					}
				}
			}
		}

		for (index = 0; index < m_tag_block->lights.count; index++)
		{
			s_ui_model_scene_name_reference *light_reference =
				(s_ui_model_scene_name_reference *)m_tag_block->lights.address + index;
			if (light_reference->name[0] != '\0')
			{
				short name_index = scenario_object_name_index_from_string(current_scenario, light_reference->name);
				if (name_index != NONE)
				{
					long light_index = light_index_from_name_index(name_index);
					if (light_index != NONE)
					{
						light_indices[light_count++] = light_index;
					}
				}
			}
		}

		if (object_count > 0)
		{
			long viewport_width = window_bounds->x1 - window_bounds->x0;
			long window_height = window_bounds->y1 - window_bounds->y0;
			long view_min_x = m_tag_block->bounds.x0 + (viewport_width >> 1);
			long render_y0 = (window_height >> 1) - m_tag_block->bounds.y0;
			long screen_x1 = m_tag_block->bounds.x1 + (viewport_width >> 1);
			long bottom = (window_height >> 1) - m_tag_block->bounds.y1;
			real adjusted_fov = PIN(m_tag_block->fov_degrees, 1.0f, 359.0f);
			real field_of_view_radians = adjusted_fov * (_pi * 0.5f) / 180.0f;
			bool render_debug_bounds = get_debug_frame_element_bounds() &&
				can_determine_channel() &&
				get_channel() != _user_interface_channel_gameshell_background;
			short render_dx;
			short render_offset_y;

			user_interface_splitscreen_title_safe_calculate_render_offsets(window_bounds, &render_dx, &render_offset_y);

			real_point3d current_animated_pos;
			get_current_animated_position(&current_animated_pos);

			real_point3d camera_position;
			camera_position.x = m_tag_block->camera_position.x + -current_animated_pos.x * m_tag_block->camera_offset_scale.i;
			camera_position.y = m_tag_block->camera_position.y + -current_animated_pos.z * m_tag_block->camera_offset_scale.j;
			camera_position.z = m_tag_block->camera_position.z + -current_animated_pos.y * m_tag_block->camera_offset_scale.k;

			real_vector3d cam_fwd;
			cam_fwd.i = 0.0f;
			cam_fwd.j = 1.0f;
			cam_fwd.k = 0.0f;

			real_vector3d camera_up;
			camera_up.i = 0.0f;
			camera_up.j = 0.0f;
			camera_up.k = 1.0f;

			normalize3d(&cam_fwd);
			normalize3d(&camera_up);

			c_visibility_collection *cur_collection = visibility_collection_get_global_camera_collection();
			render_visible_geometry_visibility_frame_begin(cur_collection);
			cur_collection->postprocess_filter_overwrite_index_lists(
				NULL, 0,
				light_indices, light_count,
				object_indices, object_count,
				NULL, 0,
				false);
			render_visible_geometry_create_sections_from_visibility(true);
			render_section_visibility_compute();
			render_ui_view(
				(short)(render_dx + view_min_x),
				(short)(render_offset_y + render_y0),
				(short)(render_dx + screen_x1),
				(short)(render_offset_y + bottom),
				&cam_fwd,
				&camera_up,
				&camera_position,
				field_of_view_radians);

			if (render_debug_bounds)
			{
				c_small_user_interface_text text;
				real depth = get_rendered_depth();
				real alpha = get_render_alpha();
				wchar_t buffer[16];

				usnzprintf(buffer, NUMBEROF(buffer), L"%d", m_tag_block_index);
				text.initialize(
					buffer,
					NUMBEROF(buffer),
					_terminal_font,
					global_real_rgb_red,
					0,
					_text_style_plain,
					_text_justification_left,
					k_no_controller);

				rectangle2d widget_bounds;
				widget_bounds.x0 = m_bounds.x0;
				widget_bounds.x1 = m_bounds.x1;
				widget_bounds.y0 = m_bounds.y0;
				widget_bounds.y1 = m_bounds.y1;

				text.render(&widget_bounds, &widget_bounds, depth, alpha, window_bounds);
				offset_rectangle2d(&widget_bounds, render_dx, render_offset_y);
				frame_rectangle2d(&widget_bounds, depth, global_real_argb_red, window_bounds);
			}
		}
	}
}

long c_model_widget::get_intro_animation_delay_milliseconds()
{
	return m_tag_block != NULL ?
		m_tag_block->intro_animation_delay_milliseconds :
		c_user_interface_widget::get_intro_animation_delay_milliseconds();
}

void c_model_widget::set_biped_animation_state_by_name(string_id seat_name)
{
	if (m_tag_block != NULL && m_tag_block->objects.count > 0)
	{
		scenario *current_scenario = global_scenario_get();

		for (long i = 0; i < m_tag_block->objects.count; i++)
		{
			s_ui_model_scene_name_reference *object_reference =
				(s_ui_model_scene_name_reference *)m_tag_block->objects.address + i;
			if (object_reference->name[0] != '\0')
			{
				short name_index = scenario_object_name_index_from_string(current_scenario, object_reference->name);
				if (name_index != NONE)
				{
					long object_index = object_index_from_name_index(name_index);
					if (object_index != NONE)
					{
						e_object_type object_type = object_get_type(object_index);
						if (object_type == _object_type_biped)
						{
							match_vassert(
								THIS_FILE,
								258,
								current_scenario->type == _scenario_type_main_menu,
								"cannot have character models on ui that is not in the main menu scenario, because its animations touch the global random seed");
							random_seed_allow_use();
							long unit_index = object_index;
							bool success = unit_animation_set_seat_and_state(unit_index, seat_name, _string_id_current, 0.0f, 2);
							random_seed_disallow_use();
						}
					}
				}
			}
		}
	}
}

void c_model_widget::set_object_base_change_color_by_index(long color_index, real_rgb_color const *color)
{
	scenario *current_scenario = global_scenario_get();

	match_assert(THIS_FILE, 287, color!=NULL);

	for (long i = 0; i < m_tag_block->objects.count; i++)
	{
		s_ui_model_scene_name_reference *object_reference =
			(s_ui_model_scene_name_reference *)m_tag_block->objects.address + i;
		if (object_reference->name[0] != '\0')
		{
			short name_index = scenario_object_name_index_from_string(current_scenario, object_reference->name);
			if (name_index != NONE)
			{
				long object_index = object_index_from_name_index(name_index);
				if (object_index != NONE)
				{
					e_object_type object_type = object_get_type(object_index);
					if (object_type == _object_type_biped)
					{
						bool success = object_set_base_change_color_by_index(object_index, color_index, color);
						object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);
						object_definition *obj_def = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
						SET_FLAG(obj_def->object.runtime_flags, _object_does_not_cast_shadow_bit, true);
					}
				}
			}
		}
	}
}

void c_model_widget::set_object_emblem_info(s_emblem_info const *emblem_info)
{
	scenario *current_scenario = global_scenario_get();

	match_assert(THIS_FILE, 335, emblem_info!=NULL);

	for (long i = 0; i < m_tag_block->objects.count; i++)
	{
		s_ui_model_scene_name_reference *object_reference =
			(s_ui_model_scene_name_reference *)m_tag_block->objects.address + i;
		if (object_reference->name[0] != '\0')
		{
			short name_index = scenario_object_name_index_from_string(current_scenario, object_reference->name);
			if (name_index != NONE)
			{
				long object_index = object_index_from_name_index(name_index);
				if (object_index != NONE)
				{
					e_object_type object_type = object_get_type(object_index);
					if (object_type == _object_type_biped)
					{
						object_datum *object = (object_datum *)object_get_and_verify_type(object_index, _object_mask_all);
						object->object.emblem_info = *emblem_info;
					}
				}
			}
		}
	}
}

void c_model_widget::set_appearance(s_player_appearance const *appearance, e_player_character_type character_type)
{
	bool visible = false;

	if (appearance != NULL)
	{
		visible = (appearance->player_character_type == character_type);
	}

	set_visible(visible);

	if (visible)
	{
		real_rgb_color colors[4];

		network_get_player_colors(NONE, false, appearance, colors);
		set_object_emblem_info(&appearance->emblem_info);
		set_object_base_change_color_by_index(0, &colors[0]);
		set_object_base_change_color_by_index(1, &colors[1]);
		set_object_base_change_color_by_index(2, &colors[2]);
		set_object_base_change_color_by_index(3, &colors[3]);
	}
}
