/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "memory/array.h"
#include "objects/objects.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario_definitions.h"

/* ---------- constants */

#define THIS_FILE "e:\\h2v\\main\\source\\h2sapien\\netgame_equipment_field_edit_handler.cpp"

/* ---------- classes */

/* The object in the game that shows an entry of the netgame equipment. */
class c_netgame_equipment_object
{
public:
	c_netgame_equipment_object() :
		m_object_index(NONE)
	{
	}

	~c_netgame_equipment_object()
	{
		destroy();
	}

	void update(scenario_netgame_equipment const *equipment);

private:
	void create(scenario_netgame_equipment const *equipment);
	void destroy();

	long m_object_index;
};

/* Keeps the objects of the netgame equipment in the game like the block of the scenario that is edited. */
class c_netgame_equipment_update_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &msg);
	virtual void cleanup_handler();

	array_template<c_netgame_equipment_object> m_objects;
};

/* ---------- prototypes */

bool editor_structure_bsp_is_active(void);
long first_object_from_collection(long collection_tag_index);

/* ---------- globals */

extern tag_block_definition scenario_netgame_equipment_block;

static c_netgame_equipment_update_handler global_netgame_equipment_update_handler;

/* ---------- code */

inline void c_netgame_equipment_object::destroy()
{
	if (m_object_index != NONE && object_try_and_get(m_object_index))
	{
		object_delete_immediately(m_object_index);
		m_object_index = NONE;
	}
}

inline bool c_netgame_equipment_update_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	tag_block_interface *block = descriptor.block;

	bool valid = block && block->get_definition() == &scenario_netgame_equipment_block;

	if (valid)
	{
		m_objects.resize(block->count());

		for (long index = 0; index < block->count(); ++index)
		{
			scenario_netgame_equipment const *equipment = (scenario_netgame_equipment const *)block->get_element(index);

			m_objects.element(index).update(equipment);
		}
	}

	return valid;
}

inline void c_netgame_equipment_object::update(scenario_netgame_equipment const *equipment)
{
	long definition_index = first_object_from_collection(equipment->item_vehicle_collection.index);

	if (m_object_index != NONE)
	{
		object_datum const *object = object_try_and_get(m_object_index);

		if (object)
		{
			if (object->definition_index != definition_index)
			{
				destroy();
			}
		}
		else
		{
			m_object_index = NONE;
		}
	}

	if (m_object_index == NONE)
	{
		create(equipment);
	}
	else
	{
		real_vector3d forward;
		real_vector3d up;

		vectors3d_from_euler_angles3d(&forward, &up, &equipment->orientation);
		object_reset(m_object_index);
		object_set_position(m_object_index, &equipment->position, &forward, &up, NULL);
		object_set_at_rest(m_object_index, TEST_FLAG(equipment->flags, 0));
	}
}

inline void c_netgame_equipment_object::create(scenario_netgame_equipment const *equipment)
{
	long definition_index = first_object_from_collection(equipment->item_vehicle_collection.index);

	if (definition_index != NONE && editor_structure_bsp_is_active())
	{
		object_placement_data placement_data;

		object_placement_data_new(&placement_data, definition_index, NONE, NULL);
		placement_data.position = equipment->position;
		vectors3d_from_euler_angles3d(&placement_data.forward, &placement_data.up, &equipment->orientation);
		SET_FLAG(placement_data.flags, 3, TEST_FLAG(equipment->flags, 0));
		SET_FLAG(placement_data.flags, 1, true);
		m_object_index = object_new(&placement_data);
	}
}

inline void c_netgame_equipment_update_handler::process_post(field_editing_message const &msg)
{
	tag_block_interface *block = msg.block;

	switch (msg.type)
	{
	case _field_editing_message_item_added:
		{
			long new_index = m_objects.new_element_index();

			match_assert(THIS_FILE, 140, new_index==msg.focus_index);

			scenario_netgame_equipment const *equipment = (scenario_netgame_equipment const *)block->get_element(new_index);

			m_objects.element(new_index).update(equipment);
		}
		break;

	case _field_editing_message_items_deleted:
		{
			for (long index = msg.items.last_set_flag(); index != NONE; index = msg.items.prev_set_flag(index))
			{
				m_objects.delete_element(index);
			}
		}
		break;

	case _field_editing_message_data_changed:
	case _field_editing_message_views_updated:
		{
			for (long index = msg.items.first_set_flag(); index != NONE; index = msg.items.next_set_flag(index))
			{
				scenario_netgame_equipment const *equipment = (scenario_netgame_equipment const *)block->get_element(index);

				m_objects.element(index).update(equipment);
			}
		}
		break;
	}
}

inline void c_netgame_equipment_update_handler::cleanup_handler()
{
	m_objects.clear();
}
