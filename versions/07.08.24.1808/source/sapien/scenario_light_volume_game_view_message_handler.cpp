/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "objects/lights.h"
#include "sapien/editor.h"
#include "sapien/editor_save.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_interface.h"
#include "sapien/game_view_message.h"
#include "sapien/light_volume_picker.h"
#include "sapien/object_editing_message_board.h"
#include "sapien/selection_updater.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario_lights.h"
#include "scenario/scenario_object_definitions.h"

/* ---------- prototypes/LIGHT_VOLUME_PICKER.CPP */

void initialize_scenario_light(s_scenario_light *light);

/* ---------- globals */

extern flags_definition scenario_light_flags_definition;

/* ---------- types */

/* Keeps the lights in the game up to date while the light volumes of the scenario are edited. */
class light_volume_game_view_message_handler :
	public self_registered_post_handler<field_editing_message, field_editing_descriptor>,
	public self_registered_post_handler<object_edit_message, object_edit_message_descriptor>,
	public self_registered_post_handler<game_view_message, game_view_message_descriptor>
{
public:
	~light_volume_game_view_message_handler()
	{
	}

	virtual bool can_handle_type(field_editing_descriptor const &descriptor)
	{
		tag_block_interface *block = descriptor.block;
		tag_field const *fields = block ? block->get_fields() : NULL;

		return fields == scenario_light_block.current_field_set->field_ptr && descriptor.active;
	}
	virtual void process_post(field_editing_message const &message)
	{
		switch (message.type)
		{
		case _field_editing_message_items_deleted:
		{
			long light_count = message.items.size();
			long lights_left = light_count;

			for (long light_index = message.items.last_set_flag(); light_index != NONE; light_index = message.items.prev_set_flag(light_index))
			{
				light_deleted_from_scenario(light_index);
				--lights_left;
			}

			break;
		}
		case _field_editing_message_item_added:
			break;
		case _field_editing_message_views_updated:
			break;
		case _field_editing_message_data_changed:
		{
			block_interface_wrapper<s_scenario_light> light_volumes(message.block);
			block_interface_wrapper<scenario_object_palette_entry> light_palette(light_volumes.resolve_block_reference(&scenario_light_palette_block));

			if (message.field)
			{
				switch (message.field->type)
				{
				case _field_real_euler_angles3d:
				{
					real_matrix4x3 new_transform;
					real_euler_angles3d angles = *(real_euler_angles3d const *)message.address;

					message.updater->update(message.field, &angles);
					matrix4x3_rotation_from_angles(&new_transform, angles.yaw, angles.pitch, angles.roll);

					for (long light_index = message.items.last_set_flag(); light_index != NONE; light_index = message.items.prev_set_flag(light_index))
					{
						s_scenario_light &light = light_volumes[light_index];
						real_matrix4x3 old_transform;
						real_point3d temp_point;

						matrix4x3_rotation_from_angles(&old_transform, light.object.rotation.yaw, light.object.rotation.pitch, light.object.rotation.roll);
						old_transform.position = new_transform.position = light.object.position;
						matrix4x3_inverse_transform_point(&old_transform, &light.light.target_point, &temp_point);
						matrix4x3_transform_point(&new_transform, &temp_point, &light.light.target_point);
					}
					break;
				}

				case _field_short_block_index:
					if (message.field->definition == &scenario_light_palette_block)
					{
						short new_index = *(short const *)message.address;

						message.updater->update(message.field, &new_index);

						for (long light_index = message.items.last_set_flag(); light_index != NONE; light_index = message.items.prev_set_flag(light_index))
						{
							s_scenario_light &light = light_volumes[light_index];
							long flags = light.light.flags;

							light.header.palette_entry_index = new_index;
							reset_light_to_definition(&light);
							light.light.flags = flags;
						}
					}
					break;

				case _field_long_flags:
				case _field_word_flags:
				case _field_byte_flags:
				{
					unsigned long old_flags = tag_field_get_flags(message.field, message.address);
					unsigned long new_flags;

					message.updater->update(message.field, &new_flags);

					if (message.field->definition == &scenario_light_flags_definition &&
						TEST_FLAG(old_flags, _scenario_light_custom_geometry_bit) != TEST_FLAG(new_flags, _scenario_light_custom_geometry_bit))
					{
						for (long light_index = message.items.last_set_flag(); light_index != NONE; light_index = message.items.prev_set_flag(light_index))
						{
							s_scenario_light &light = light_volumes[light_index];

							if (TEST_FLAG(light.light.flags, _scenario_light_custom_geometry_bit))
							{
								reset_light_to_definition(&light);
							}
							else
							{
								update_light_from_definition(&light);
							}
						}
					}
					break;
				}
				}
			}

			break;
		}
		}
	}
	virtual bool can_handle_type(object_edit_message_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.extractor->get_fields();

		return fields == scenario_light_block.current_field_set->field_ptr;
	}
	virtual void process_post(object_edit_message const &message)
	{
		switch (message.type)
		{
		case _object_edit_message_new_object:
		{
			block_interface_wrapper<s_scenario_light> light_volumes(message.extractor->get_tag_block());
			s_scenario_light &light = light_volumes[message.index];
			real_matrix4x3 matrix;
			real_quaternion rotation;

			matrix4x3_rotation_from_angles(&matrix, light.object.rotation.yaw, light.object.rotation.pitch, light.object.rotation.roll);
			matrix4x3_rotation_to_quaternion(&matrix, &rotation);
			csmemset(&light.object.rotation, 0, sizeof(light.object.rotation));
			set_light_to_position_and_orientation(light_volumes.size(), message.index, &light, light.object.position, rotation);
			break;
		}
		}
	}
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.field_extractor->get_fields();

		return fields == scenario_light_block.current_field_set->field_ptr;
	}
	virtual void process_post(game_view_message const &message)
	{
		bool handled = true;
		block_interface_wrapper<s_scenario_light> light_volumes(message.field_extractor->get_tag_block());

		switch (message.type)
		{
		case _game_view_message_key_down:
			handled = handle_key_press(message, light_volumes);
			break;
		default:
			handled = false;
			break;
		}

		if (handled)
		{
			message.view->update(true);
		}
	}
	virtual void cleanup_handler()
	{
	}
private:
	bool handle_key_press(game_view_message const &message, block_interface_wrapper<s_scenario_light> &lights);
	void place_light_at_camera(s_scenario_light *light, render_camera const *camera);
};

/* ---------- globals */

static light_volume_game_view_message_handler global_light_volume_game_view_message_handler;

/* ---------- code */

bool light_volume_game_view_message_handler::handle_key_press(game_view_message const &message, block_interface_wrapper<s_scenario_light> &lights)
{
	bool handled = true;

	switch (message.key)
	{
	case VK_SPACE:
		/* a new light where the camera is; the constant is in the program, what it was in the source is not */
		if (FALSE)
		{
			long light_index = message.view->add_item();

			if (light_index != NONE)
			{
				message.view->select_item(light_index, true);

				s_scenario_light &light = lights[light_index];

				initialize_scenario_light(&light);
				place_light_at_camera(&lights[light_index], &editor_render_camera);
				editor_set_modified(NONE, true);
			}
			else
			{
				handled = false;
			}
		}
		break;

	default:
		handled = false;
		break;
	}

	return handled;
}

/* the name is ours */
void light_volume_game_view_message_handler::place_light_at_camera(s_scenario_light *light, render_camera const *camera)
{
	real_matrix4x3 light_space_transform;
	real_point3d local_target_point;

	matrix4x3_rotation_from_angles(&light_space_transform, light->object.rotation.yaw, light->object.rotation.pitch, light->object.rotation.roll);
	matrix4x3_inverse_transform_point(&light_space_transform, &light->light.target_point, &local_target_point);
	light->object.position = *global_origin3d;
	light->light.target_point.x = 0.0f;
	light->light.target_point.y = 0.0f;
	light->light.target_point.z = local_target_point.z;

	real_matrix4x3 camera_transform;
	real_quaternion rotation;

	matrix4x3_from_point_and_vectors(&camera_transform, &camera->position, &camera->up, &camera->forward);
	matrix4x3_rotation_to_quaternion(&camera_transform, &rotation);
	csmemset(&light->object.rotation, 0, sizeof(light->object.rotation));
	set_light_to_position_and_orientation(NONE, NONE, light, camera_transform.position, rotation);
}
