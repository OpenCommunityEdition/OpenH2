/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/behavior.h"
#include "math/real_math.h"

/* ---------- globals */

static long charge_impulse_condition_flags = 0x7E0;

Behavior_impulse charge_when_cornered_impulse(
	_charge_when_cornered_impulse,
	charge_impulse_condition_flags,
	berserk_get_impulse);
