/* ---------- headers */

#include "stdafx.h"
#include "architect/h2alang/h2alang.h"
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

/* ---------- prototypes */

bool hs_scenario_clean(scenario *scenario);

/* ---------- classes */

/* Stops the scripts when elements of a block that they refer to are deleted or moved. */
class c_hs_referenced_block_edit_handler : public self_registered_post_handler<field_editing_message, field_editing_descriptor>
{
public:
	void clear()
	{
		m_block_offsets.clear();
	}

	void add(long block_offset)
	{
		m_block_offsets.insert(block_offset);
	}

private:
	virtual bool can_handle_type(field_editing_descriptor const &descriptor)
	{
		bool result = false;

		if (descriptor.block)
		{
			scenario *scenario = global_scenario_get();

			for (std::set<long>::const_iterator iter = m_block_offsets.begin(), end = m_block_offsets.end(); !result && iter != end; ++iter)
			{
				tag_block const *block = (tag_block const *)offset_pointer(scenario, *iter);

				result = descriptor.block->matches_real_block(block);
			}
		}

		return result;
	}

	virtual void cleanup_handler()
	{
	}

	virtual void process_post(field_editing_message const &message)
	{
		switch (message.type)
		{
		case _field_editing_message_items_deleted:
		case _field_editing_message_items_moved:
			if (hs_scenario_clean(global_scenario_get()))
			{
				hs_runtime_dirty();
				error(_error_silent, c_string_resource(0x1015).c_str()); // stopping HS due to content changes
			}
			break;
		}
	}

	/* offsets of the blocks in the scenario */
	std::set<long> m_block_offsets;
};

/* ---------- globals */

static c_hs_referenced_block_edit_handler global_hs_referenced_block_edit_handler;

/* ---------- code */

void editor_reset_script_referenced_blocks(void)
{
	global_hs_referenced_block_edit_handler.clear();
}

void editor_register_script_referenced_block(tag_block *block)
{
	scenario *scenario = global_scenario_try_and_get();

	if (scenario && IN_RANGE((void *)block, (void *)scenario, offset_pointer(scenario, sizeof(*scenario) - 1)))
	{
		global_hs_referenced_block_edit_handler.add(pointer_difference(scenario, block));
	}
}
