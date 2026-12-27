/* ---------- headers */

#include "stdafx.h"
#include "ai/ai_flocks.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_message.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"

/* ---------- classes */

/* Draws the flock that the edited block belongs to. */
class c_flock_reference_render_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void process_post(game_view_message const &message);

	virtual void cleanup_handler()
	{
	}
};

/* ---------- prototypes/AI_FLOCKS.CPP */

void flock_render(flock_definition const *flock);

/* ---------- globals */

extern tag_block_definition flock_definition_block;

static c_flock_reference_render_game_view_message_handler global_flock_reference_render_game_view_message_handler;

/* ---------- code */

bool c_flock_reference_render_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	tag_block_interface *block = descriptor.field_extractor ? descriptor.field_extractor->get_tag_block() : NULL;

	return block && block->resolve_element_reference(&flock_definition_block);
}

void c_flock_reference_render_game_view_message_handler::process_post(game_view_message const &message)
{
	if (message.type == _game_view_message_render)
	{
		tag_block_interface *flock_block = message.field_extractor->get_tag_block()->resolve_element_reference(&flock_definition_block);

		if (flock_block)
		{
			flock_render((flock_definition *)flock_block->get_element(0));
		}
	}
}
