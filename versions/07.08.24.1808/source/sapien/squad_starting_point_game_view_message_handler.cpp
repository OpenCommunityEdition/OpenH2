/* ---------- headers */

#include "stdafx.h"
#include "sapien/game_view_message.h"
#include "sapien/generic_blackboard.h"

/* ---------- classes */

/* Wrote the names of the character and of the weapon next to the starting locations of the selected squads; the squads are gone with the AI. */
class c_squad_starting_point_name_render_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		return false;
	}

	virtual void process_post(game_view_message const &message)
	{
		switch (message.type)
		{
		default:
			break;
		}
	}

	virtual void cleanup_handler()
	{
	}
};

/* ---------- globals */

static c_squad_starting_point_name_render_game_view_message_handler global_squad_starting_point_name_render_handler;
