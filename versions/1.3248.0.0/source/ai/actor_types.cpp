#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "game/game.h"
#include "memory/data.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\actor_types.cpp"

/* ---------- globals */

extern short const g_actor_type_default_team[k_actor_type_count] =
{
	_campaign_team_covenant,
	_campaign_team_prophet,
	_campaign_team_covenant,
	_campaign_team_covenant,
	_campaign_team_covenant,
	_campaign_team_covenant,
	_campaign_team_player,
	_campaign_team_human,
	_campaign_team_human,
	_campaign_team_flood,
	_campaign_team_flood,
	_campaign_team_flood,
	_campaign_team_sentinel,
	_campaign_team_sentinel,
	NONE,
	_campaign_team_covenant,
	_campaign_team_prophet,
	_campaign_team_prophet,
	_campaign_team_prophet,
	_campaign_team_flood
};

char const *global_actor_type_names[k_actor_type_count] =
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
	"mounted_weapon",
	"brute",
	"prophet",
	"bugger",
	"juggernaut"
};

actor_type_definition actor_type_brute =
{
	"brute",
	false,
	_actor_prophet
};

actor_type_definition actor_type_carrier =
{
	"flood carrier",
	false,
	NONE
};

actor_type_definition actor_type_crew =
{
	"crew",
	false,
	NONE
};

actor_type_definition actor_type_elite =
{
	"elite",
	false,
	NONE
};

actor_type_definition actor_type_engineer =
{
	"engineer",
	false,
	NONE
};

actor_type_definition actor_type_flood =
{
	"flood",
	false,
	NONE
};

actor_type_definition actor_type_grunt =
{
	"grunt",
	false,
	_actor_elite
};

actor_type_definition actor_type_hunter =
{
	"hunter",
	false,
	NONE
};

actor_type_definition actor_type_infection =
{
	"infection",
	true,
	NONE
};

actor_type_definition actor_type_jackal =
{
	"jackal",
	false,
	NONE
};

actor_type_definition actor_type_marine =
{
	"marine",
	false,
	NONE
};

actor_type_definition actor_type_mounted_weapon =
{
	"mounted_weapon",
	false,
	NONE
};

actor_type_definition actor_type_prophet =
{
	"prophet",
	false,
	NONE
};

actor_type_definition actor_type_bugger =
{
	"bugger",
	false,
	NONE
};

actor_type_definition actor_type_sentinel =
{
	"sentinel",
	false,
	NONE
};

actor_type_definition actor_type_juggernaut =
{
	"juggernaut",
	false,
	NONE
};

static actor_type_definition *actor_type_definitions[k_actor_type_count] =
{
	&actor_type_elite,
	&actor_type_jackal,
	&actor_type_grunt,
	&actor_type_hunter,
	&actor_type_engineer,
	&actor_type_elite,
	&actor_type_marine,
	&actor_type_marine,
	&actor_type_crew,
	&actor_type_flood,
	&actor_type_infection,
	&actor_type_carrier,
	&actor_type_sentinel,
	&actor_type_sentinel,
	&actor_type_grunt,
	&actor_type_mounted_weapon,
	&actor_type_brute,
	&actor_type_prophet,
	&actor_type_bugger,
	&actor_type_juggernaut
};

/* ---------- public code */

actor_type_definition *actor_type_definition_get(short actor_type)
{
	match_assert(THIS_FILE, 210, actor_type>=0 && actor_type<k_actor_type_count);
	match_assert(THIS_FILE, 211, actor_type_definitions[actor_type]);
	match_assert(THIS_FILE, 212, actor_type_definitions[actor_type]->name);

	return actor_type_definitions[actor_type];
}

char const *actor_type_get_name(short actor_type)
{
	actor_type_definition *definition = actor_type_definition_get(actor_type);

	return definition->name;
}

bool actor_type_get_swarm(short actor_type)
{
	actor_type_definition *definition = actor_type_definition_get(actor_type);

	return definition->swarm;
}

bool actor_is_leader(long follower_actor_index, long leader_actor_index)
{
	actor_datum *follower_datum = actor_get(follower_actor_index);
	actor_datum *leader_datum = actor_get(leader_actor_index);
	actor_type_definition *actor_type_definition = actor_type_definition_get(follower_datum->meta.type);
	bool result = false;

	if (actor_type_definition->leader_type == leader_datum->meta.type)
	{
		result = true;
	}

	return result;
}
