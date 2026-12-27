/* ---------- headers */

#include "stdafx.h"

#include "math/real_math.h"
#include "sapien/assert_cast.h"
#include "sapien/create_tool_move.h"
#include "sapien/game_view_message.h"
#include "sapien/scenario_block_field_extractor.h"
#include "scenario/scenario.h"

/* ---------- types */

/* Draws the markers of the structure while a block of the scenario is open in the game view. */
class structure_markers_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void process_post(game_view_message const &message);
	virtual void cleanup_handler();

	void render(structure_bsp *bsp, scenario_block_field_extractor *field_extractor, game_view_message const &message);
};

/* ---------- globals */

static structure_markers_game_view_message_handler structure_markers_handler;

/* ---------- code */

bool structure_markers_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	return dynamic_cast<scenario_block_field_extractor *>(descriptor.field_extractor) != NULL;
}

void structure_markers_game_view_message_handler::process_post(game_view_message const &message)
{
	if (global_structure_bsp_index_get() != NONE)
	{
		scenario_block_field_extractor *field_extractor = assert_cast<scenario_block_field_extractor *>(message.field_extractor);
		structure_bsp *bsp = global_structure_bsp_get();

		switch (message.type)
		{
		case _game_view_message_render:
			render(bsp, field_extractor, message);
			break;
		}
	}
}

void structure_markers_game_view_message_handler::cleanup_handler()
{
}

void structure_markers_game_view_message_handler::render(structure_bsp *bsp, scenario_block_field_extractor *field_extractor, game_view_message const &message)
{
	render_structure_markers();
}
