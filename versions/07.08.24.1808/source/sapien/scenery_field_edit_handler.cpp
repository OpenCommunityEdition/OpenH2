/* ---------- headers */

#include "stdafx.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"

/* ---------- classes */

/* Tells Havok that it has to build the shapes of the scenery again. */
class c_scenery_update_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);
	virtual void cleanup_handler();
};

/* ---------- prototypes */

/* in havok_shapes.cpp */
void havok_shapes_notify_scenery_placements_dirty();

/* ---------- globals */

extern tag_block_definition scenario_scenery_block;

static c_scenery_update_handler global_scenery_update_handler;

/* ---------- code */

bool c_scenery_update_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	tag_block_interface *block = descriptor.block;
	bool valid = block && block->get_definition() == &scenario_scenery_block;

	return valid;
}

void c_scenery_update_handler::process_post(field_editing_message const &message)
{
	switch (message.type)
	{
	case _field_editing_message_items_deleted:
	case _field_editing_message_views_updated:
	case _field_editing_message_items_moved:
		havok_shapes_notify_scenery_placements_dirty();
		break;
	}
}

void c_scenery_update_handler::cleanup_handler()
{
}
