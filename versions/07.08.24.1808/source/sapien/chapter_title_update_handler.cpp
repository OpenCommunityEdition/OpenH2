/* ---------- headers */

#include "stdafx.h"
#include "cutscene/cinematics.h"
#include "sapien/field_information_extractor.h"
#include "sapien/game_view_message.h"
#include "sapien/tag_block_interface.h"

/* ---------- types */

/* Shows the selected chapter title in the game view. */
class c_chapter_title_update_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void process_post(game_view_message const &message);

	virtual void cleanup_handler()
	{
	}
};

/* ---------- globals */

extern tag_block_definition scenario_cutscene_title_block;

static c_chapter_title_update_handler chapter_title_update_handler;

/* ---------- code */

bool c_chapter_title_update_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	tag_block_interface *block = descriptor.field_extractor ? descriptor.field_extractor->get_tag_block() : NULL;
	bool can_handle = block && block->get_definition() == &scenario_cutscene_title_block;

	return can_handle;
}

void c_chapter_title_update_handler::process_post(game_view_message const &message)
{
	switch (message.type)
	{
	case _game_view_message_set_selection:
		cinematic_force_title((short)message.focus_index);
		break;
	}
}
