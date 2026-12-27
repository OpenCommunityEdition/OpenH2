/* ---------- headers */

#include "stdafx.h"
#include "sapien/game_view_message.h"
#include "sapien/generic_blackboard.h"

/* ---------- classes */

/* Drew the flock that the edited block belongs to; the flocks are gone with the AI. */
class c_flock_reference_render_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor);
	virtual void process_post(game_view_message const &message);

	virtual void cleanup_handler()
	{
	}
};

/* ---------- globals */

static c_flock_reference_render_game_view_message_handler global_flock_reference_render_game_view_message_handler;

/* ---------- code */

bool c_flock_reference_render_game_view_message_handler::can_handle_type(game_view_message_descriptor const &descriptor)
{
	return false;
}

void c_flock_reference_render_game_view_message_handler::process_post(game_view_message const &message)
{
	switch (message.type)
	{
	default:
		break;
	}
}
