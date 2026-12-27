/* ---------- headers */

#include "stdafx.h"
#include "decorators/decorators.h"
#include "sapien/editor_facade_interface.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/generic_blackboard.h"

/* ---------- constants */

enum
{
	PROJECTED_DECAL_NODE_TAG = 'prdc'
};

/* ---------- classes */

/* Updates the projected decals of the decorators when their fields are edited. */
class c_decorator_projected_decal_field_edit_message_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);

	virtual void cleanup_handler()
	{
	}
};

/* ---------- globals */

static c_decorator_projected_decal_field_edit_message_handler global_decorator_projected_decal_field_edit_message_handler;

/* ---------- code */

bool c_decorator_projected_decal_field_edit_message_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	bool can_handle = global_editor_facade->get_current_node_tag() == PROJECTED_DECAL_NODE_TAG;

	return can_handle;
}

void c_decorator_projected_decal_field_edit_message_handler::process_post(field_editing_message const &message)
{
	if (message.type == _field_editing_message_views_updated || message.type == _field_editing_message_data_changed)
	{
		c_decorator_placement_definition &placement = const_cast<c_decorator_placement_definition &>(c_decorator_placement_definition::get());

		for (long decal_index = message.items.last_set_flag(); decal_index != NONE; decal_index = message.items.prev_set_flag(decal_index))
		{
			placement.update_projected_decal(placement.get_projected_decal(decal_index), decal_index);
		}
	}
}
