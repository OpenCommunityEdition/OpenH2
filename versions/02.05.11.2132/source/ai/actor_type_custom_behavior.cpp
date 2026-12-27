/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actor_types.h"
#include "ai/behavior.h"

/* ---------- globals */

custom_child_entry elite_self_preserve[1] =
{
	{ _custom_entry_type_post, NONE, { _charge_when_cornered_impulse, true, NONE, NONE } }
};

custom_child_entry elite_idle[1] =
{
	{ _custom_entry_type_pre, NONE, { _scared_by_leader_behavior, true, NONE, NONE } }
};

custom_child_list elite_behavior[2] =
{
	{ _self_preservation_behavior, elite_self_preserve, NUMBEROF(elite_self_preserve) },
	{ _idle_behavior, elite_idle, NUMBEROF(elite_idle) }
};

custom_child_entry grunt_idle[1] =
{
	{ _custom_entry_type_pre, NONE, { _scared_by_leader_behavior, true, NONE, NONE } }
};

custom_child_list grunt_behavior[1] =
{
	{ _idle_behavior, grunt_idle, NUMBEROF(grunt_idle) }
};

custom_child_entry jackal_root[1] =
{
	{ _custom_entry_type_after, _obey_behavior, { _formation_behavior, true, NONE, NONE } }
};

custom_child_list jackal_behavior[1] =
{
	{ _root_behavior, jackal_root, NUMBEROF(jackal_root) }
};

custom_behavior_list global_custom_behavior_list[NUMBER_OF_ACTOR_TYPES] =
{
	{ elite_behavior, NUMBEROF(elite_behavior) },
	{ jackal_behavior, NUMBEROF(jackal_behavior) },
	{ grunt_behavior, NUMBEROF(grunt_behavior) },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 }
};
