/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_type_definitions.h"
#include "ai/actor_types.h"
#include "ai/behavior.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\ai\\actor_types.cpp"

/* ---------- globals */

short const g_actor_type_default_team[NUMBER_OF_ACTOR_TYPES] =
{
	3,
	3,
	3,
	3,
	3,
	3,
	1,
	2,
	2,
	2,
	4,
	4,
	5,
	5,
	NONE,
	3
};

char const *global_actor_type_names[NUMBER_OF_ACTOR_TYPES] =
{
	"elite",
	"jackal",
	"grunt",
	"hunter",
	"engineer",
	"assassin",
	"player",
	"marine",
	"crew",
	"combat_form",
	"infection_form",
	"carrier_form",
	"monitor",
	"sentinel",
	"none",
	"mounted_weapon"
};

/* ---------- code */

void actor_types_initialize(void)
{
	match_assert(THIS_FILE, 64, NUMBER_OF_ACTOR_TYPES <= MAXIMUM_NUMBER_OF_ACTOR_TYPES);

	for (short actor_type = 0; actor_type < NUMBER_OF_ACTOR_TYPES; actor_type++)
	{
		actor_type_definition_get(actor_type);
	}
}

char const *actor_type_get_name(short actor_type)
{
	actor_type_definition *definition = actor_type_definition_get(actor_type);

	return definition->name;
}

short actor_type_get_race(short actor_type)
{
	actor_type_definition *definition = actor_type_definition_get(actor_type);

	return definition->race;
}

bool actor_type_get_swarm(short actor_type)
{
	actor_type_definition *definition = actor_type_definition_get(actor_type);

	return definition->swarm;
}
