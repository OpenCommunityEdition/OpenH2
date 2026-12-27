/* ---------- headers */

#include "stdafx.h"
#include "math/real_math.h"
#include "sapien/assert_cast.h"
#include "sapien/game_view_message.h"
#include "sapien/scenario_block_field_extractor.h"

/* ---------- types */

class scenario_object_game_view_message_handler : public self_registered_game_view_message_handler
{
private:
	virtual bool can_handle_type(game_view_message_descriptor const &descriptor)
	{
		return dynamic_cast<scenario_block_field_extractor *>(descriptor.field_extractor) != NULL;
	}

	virtual void process_post(game_view_message const &message)
	{
		scenario_block_field_extractor *field_extractor = assert_cast<scenario_block_field_extractor *>(message.field_extractor);
	}

	virtual void cleanup_handler();
};

/* ---------- globals */

static scenario_object_game_view_message_handler scenario_object_handler;

/* ---------- code */

void scenario_object_game_view_message_handler::cleanup_handler()
{
}
