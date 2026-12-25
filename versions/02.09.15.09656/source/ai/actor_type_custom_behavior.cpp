/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_type_custom_behavior.h"

/* ---------- globals */

custom_child_entry elite_root[1] =
{
	{ _custom_entry_type_after, _self_preservation_behavior, { _flood_self_preservation_behavior, true, NONE, 0.0f } },
};

custom_child_entry elite_idle[1] =
{
	{ _custom_entry_type_pre, NONE, { _scared_by_leader_behavior, true, NONE, 0.0f } },
};

custom_child_list elite_behavior[2] =
{
	{ _root_behavior, elite_root, NUMBEROF(elite_root) },
	{ _idle_behavior, elite_idle, NUMBEROF(elite_idle) },
};

custom_child_entry grunt_root[1] =
{
	{ _custom_entry_type_after, _self_preservation_behavior, { _flood_self_preservation_behavior, true, NONE, 0.0f } },
};

custom_child_entry grunt_idle[1] =
{
	{ _custom_entry_type_pre, NONE, { _scared_by_leader_behavior, true, NONE, 0.0f } },
};

custom_child_entry grunt_engage[1] =
{
	{ _custom_entry_type_pre, NONE, { _deploy_turret_behavior, true, NONE, 0.0f } },
};

custom_child_list grunt_behavior[3] =
{
	{ _root_behavior, grunt_root, NUMBEROF(grunt_root) },
	{ _idle_behavior, grunt_idle, NUMBEROF(grunt_idle) },
	{ _engage_behavior, grunt_engage, NUMBEROF(grunt_engage) },
};

custom_child_entry jackal_root[1] =
{
	{ _custom_entry_type_after, _obey_behavior, { _formation_behavior, true, NONE, 0.0f } },
};

custom_child_list jackal_behavior[1] =
{
	{ _root_behavior, jackal_root, NUMBEROF(jackal_root) },
};

custom_child_entry bugger_self_preservation[1] =
{
	{ _custom_entry_type_pre, NONE, { _perch_behavior, true, _child_entry_timer_once, -1.0f } },
};

custom_child_entry bugger_idle[1] =
{
	{ _custom_entry_type_pre, NONE, { _flight_wander_behavior, true, NONE, 0.0f } },
};

custom_child_list bugger_behavior[2] =
{
	{ _self_preservation_behavior, bugger_self_preservation, NUMBEROF(bugger_self_preservation) },
	{ _idle_behavior, bugger_idle, NUMBEROF(bugger_idle) },
};

custom_child_entry marine_engage[1] =
{
	{ _custom_entry_type_pre, NONE, { _deploy_turret_behavior, true, NONE, 0.0f } },
};

custom_child_list marine_behavior[1] =
{
	{ _engage_behavior, marine_engage, NUMBEROF(marine_engage) },
};

custom_child_entry combat_form_root[2] =
{
	{ _custom_entry_type_pre, NONE, { _flood_eject_parasite_behavior, true, NONE, 0.0f } },
	{ _custom_entry_type_replace, _self_preservation_behavior, { _flood_self_preservation_behavior, true, NONE, 0.0f } },
};

custom_child_entry combat_form_presearch[1] =
{
	{ _custom_entry_type_replace, _guard_behavior, { NONE, true, NONE, 0.0f } },
};

custom_child_list combat_form_behavior[2] =
{
	{ _root_behavior, combat_form_root, NUMBEROF(combat_form_root) },
	{ _presearch_behavior, combat_form_presearch, NUMBEROF(combat_form_presearch) },
};

custom_child_entry sentinel_root[1] =
{
	{ _custom_entry_type_pre, NONE, { _sentinel_enforcer_weapon_control_impulse, true, NONE, 0.0f } },
};

custom_child_entry sentinel_engage[1] =
{
	{ _custom_entry_type_replace, _melee_charge_behavior, { _grapple_behavior, true, NONE, 0.0f } },
};

custom_child_list sentinel_behavior[2] =
{
	{ _root_behavior, sentinel_root, NUMBEROF(sentinel_root) },
	{ _engage_behavior, sentinel_engage, NUMBEROF(sentinel_engage) },
};

custom_child_entry juggernaut_root[1] =
{
	{ _custom_entry_type_replace, _self_preservation_behavior, { _juggernaut_flurry_behavior, true, NONE, 0.0f } },
};

custom_child_list juggernaut_behavior[1] =
{
	{ _root_behavior, juggernaut_root, NUMBEROF(juggernaut_root) },
};

custom_behavior_list global_custom_behavior_list[k_actor_type_count] =
{
	{ elite_behavior, NUMBEROF(elite_behavior) },
	{ jackal_behavior, NUMBEROF(jackal_behavior) },
	{ grunt_behavior, NUMBEROF(grunt_behavior) },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ marine_behavior, NUMBEROF(marine_behavior) },
	{ NULL, 0 },
	{ combat_form_behavior, NUMBEROF(combat_form_behavior) },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ sentinel_behavior, NUMBEROF(sentinel_behavior) },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ NULL, 0 },
	{ bugger_behavior, NUMBEROF(bugger_behavior) },
	{ juggernaut_behavior, NUMBEROF(juggernaut_behavior) },
};
