/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/behavior.h"

/* ---------- globals */

long charge_impulse_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_definite, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

actor_type_definition actor_type_elite =
{
	"elite",
	_race_covenant,
	false
};

Behavior_impulse charge_when_cornered_impulse(
	_charge_when_cornered_impulse,
	charge_impulse_condition_flags,
	berserk_get_impulse);
