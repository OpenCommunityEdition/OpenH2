/* ---------- headers */

#include "stdafx.h"
#include "cseries/cseries_errors.h"
#include "editor/editor_stubs.h"
#include "hs/hs.h"
#include "hs/hs_runtime.h"
#include "sapien/field_editing_blackboard.h"
#include "sapien/generic_blackboard.h"
#include "sapien/tag_block_interface.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"

#include <set>

/* ---------- classes */

/* Stops the scripts when elements of a block that they refer to are deleted or moved. */
class c_hs_referenced_block_edit_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
public:
	/* offsets of the blocks in the scenario */
	std::set<long> m_block_offsets;

private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor);
	virtual void process_post(field_editing_message const &message);
	virtual void cleanup_handler();
};

/* ---------- prototypes */

bool hs_scenario_clean(scenario *scenario);

/* ---------- globals */

static c_hs_referenced_block_edit_handler global_hs_referenced_block_edit_handler;

/* ---------- code */

void editor_reset_script_referenced_blocks(void)
{
	global_hs_referenced_block_edit_handler.m_block_offsets.clear();
}

void editor_register_script_referenced_block(tag_block *block)
{
	scenario *scenario = global_scenario_try_and_get();

	if (scenario && IN_RANGE((char *)block, (char *)scenario, (char *)(scenario + 1) - 1))
	{
		global_hs_referenced_block_edit_handler.m_block_offsets.insert((char *)block - (char *)scenario);
	}
}

void c_hs_referenced_block_edit_handler::process_post(field_editing_message const &message)
{
	switch (message.type)
	{
	case _field_editing_message_items_deleted:
	case _field_editing_message_items_moved:
		if (hs_scenario_clean(global_scenario_get()))
		{
			hs_runtime_dirty();
			error(_error_silent, "stopping HS due to content changes");
		}
		break;
	}
}

void c_hs_referenced_block_edit_handler::cleanup_handler()
{
}

bool c_hs_referenced_block_edit_handler::can_handle_type(field_editing_descriptor const &descriptor)
{
	bool result = false;

	if (descriptor.block)
	{
		scenario *scenario = global_scenario_get();
		std::set<long>::const_iterator end = m_block_offsets.end();

		for (std::set<long>::const_iterator offset = m_block_offsets.begin(); !result && offset != end; ++offset)
		{
			result = descriptor.block->matches_real_block((tag_block const *)((char *)scenario + *offset));
		}
	}

	return result;
}
