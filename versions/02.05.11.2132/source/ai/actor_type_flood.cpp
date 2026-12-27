/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_type_flood.h"
#include "ai/actor_types.h"
#include "ai/behavior.h"
#include "math/real_math.h"

/* ---------- globals */

actor_type_definition actor_type_flood =
{
	"flood",
	_race_floodcombat,
	false
};

/* ---------- code */

bool actor_type_flood_desire_shamble(long actor_index)
{
	bool shamble = false;

	return shamble;
}
