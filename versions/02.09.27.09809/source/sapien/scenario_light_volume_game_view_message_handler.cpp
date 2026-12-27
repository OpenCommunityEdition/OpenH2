/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "networking/tools/remote_command.h"
#include "objects/lights.h"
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

/* ---------- constants */

#define THIS_FILE ".\\scenario_light_volume_game_view_message_handler.cpp"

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
	~light_volume_game_view_message_handler();

	virtual bool can_handle_type(field_editing_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.block ? descriptor.block->get_fields() : NULL;
		tag_field const *light_fields = scenario_light_block.current_field_set->field_ptr;

		return fields == light_fields && descriptor.active;
	}

	virtual bool can_handle_type(object_edit_message_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.extractor->get_fields();
		tag_field const *light_fields = scenario_light_block.current_field_set->field_ptr;

		return fields == light_fields;
	}

	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		tag_field const *fields = descriptor.field_extractor->get_fields();
		tag_field const *light_fields = scenario_light_block.current_field_set->field_ptr;

		return fields == light_fields;
	}

	virtual void cleanup_handler()
	{
	}

	virtual void process_post(field_editing_message const &message)
	{
		switch (message.type)
		{
		case _field_editing_message_items_deleted:
		{
			long light_count = message.items.size();
			long light_index;

			for (light_index = message.items.last_set_flag(); light_index != NONE; light_index = message.items.prev_set_flag(light_index))
			{
				light_deleted_from_scenario(light_index);
				remote_delete_light(light_count, light_index);
				light_count--;
			}

			break;
		}
		case _field_editing_message_item_added:
		{
			long light_index = message.focus_index;

			remote_add_light(light_index);
			remote_modify_light(light_index + 1, light_index, true);

			break;
		}
		case _field_editing_message_views_updated:
		{
			long light_count = message.items.size();
			long light_index;

			for (light_index = message.items.last_set_flag(); light_index != NONE; light_index = message.items.prev_set_flag(light_index))
			{
				remote_modify_light(light_count, light_index, true);
			}

			break;
		}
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
					long light_index;

					{
						real_euler_angles3d angles = *(real_euler_angles3d const *)message.address;

						message.updater->update(message.field, &angles);
						matrix4x3_rotation_from_angles(&new_transform, angles.yaw, angles.pitch, angles.roll);
					}

					for (light_index = message.items.last_set_flag(); light_index != NONE; light_index = message.items.prev_set_flag(light_index))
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
						long light_index;

						message.updater->update(message.field, &new_index);

						for (light_index = message.items.last_set_flag(); light_index != NONE; light_index = message.items.prev_set_flag(light_index))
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
						TEST_FLAG(old_flags ^ new_flags, _scenario_light_custom_geometry_bit))
					{
						long light_index;

						for (light_index = message.items.last_set_flag(); light_index != NONE; light_index = message.items.prev_set_flag(light_index))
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

	virtual void process_post(object_edit_message const &message)
	{
		if (message.type == _object_edit_message_new_object)
		{
			block_interface_wrapper<s_scenario_light> light_volumes(message.extractor->get_tag_block());
			s_scenario_light &light = light_volumes[message.index];
			real_matrix4x3 matrix;
			real_quaternion rotation;

			matrix4x3_rotation_from_angles(&matrix, light.object.rotation.yaw, light.object.rotation.pitch, light.object.rotation.roll);
			matrix4x3_rotation_to_quaternion(&matrix, &rotation);
			csmemset(&light.object.rotation, 0, sizeof(light.object.rotation));
			set_light_to_position_and_orientation(light_volumes.size(), message.index, &light, light.object.position, rotation);
		}
	}

	virtual void process_post(game_view_message const &message)
	{
		block_interface_wrapper<s_scenario_light> light_volumes(message.field_extractor->get_tag_block());

		switch (message.type)
		{
		case _game_view_message_key_down:
			if (handle_key_press(message, light_volumes))
			{
				message.view->update(true);
			}
			break;
		}
	}

private:
	bool handle_key_press(game_view_message const &message, block_interface_wrapper<s_scenario_light> &lights);
};

/* ---------- globals */

static light_volume_game_view_message_handler global_light_volume_game_view_message_handler;

/* ---------- code */

light_volume_game_view_message_handler::~light_volume_game_view_message_handler()
{
}

inline bool light_volume_game_view_message_handler::handle_key_press(game_view_message const &message, block_interface_wrapper<s_scenario_light> &lights)
{
	bool handled = true;

	switch (message.key)
	{
	case VK_SPACE:
		/* always true, so the program does not have its text: that and the line are inferred */
		match_assert(THIS_FILE, 228, handled);
		break;

	default:
		handled = false;
		break;
	}

	return handled;
}
