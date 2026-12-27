/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include "ai/ai.h"
#endif
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "memory/static_arrays.h"
#include "saved_games/game_state.h"

/* ---------- constants */

#define THIS_FILE "..\\game\\game_allegiance.cpp"

enum
{
	k_maximum_allegiances = 8
};

/* ---------- types */

struct game_allegiance
{
	short team1_index;
	short team2_index;
	short incident_threshold;
	short incident_decay_time;
	bool team1_suspicious;
	bool team2_suspicious;
	bool currently_broken;
	bool status_changed;
	short current_incidents;
	short current_incident_decay_time;
	long last_incident_time;
};

struct s_game_allegiance_globals
{
	short allegiance_count;
	game_allegiance allegiances[k_maximum_allegiances];
	c_static_flags<k_campaign_team_count * k_campaign_team_count> ally_bitvector;
	c_static_flags<k_campaign_team_count * k_campaign_team_count> friendly_bitvector;
};

/* ---------- prototypes */

static void game_allegiance_broken(game_allegiance *allegiance, bool currently_broken, bool permanently_broken);

/* ---------- globals */

char const *global_campaign_team_names[k_campaign_team_count] =
{
	"default",
	"player",
	"human",
	"covenant",
	"flood",
	"sentinel",
	"heretic",
	"prophet",
	"unused8",
	"unused9",
	"unused10",
	"unused11",
	"unused12",
	"unused13",
	"unused14",
	"unused15"
};

static s_game_allegiance_globals *game_allegiance_globals;

/* ---------- public code */

void game_allegiance_initialize(void)
{
	game_allegiance_globals = (s_game_allegiance_globals *)game_state_malloc("game allegiance globals", NULL, sizeof(s_game_allegiance_globals));
	csmemset(game_allegiance_globals, 0, sizeof(s_game_allegiance_globals));
}

void game_allegiance_dispose(void)
{
}

void game_allegiance_initialize_for_new_map(void)
{
	short index;

	match_assert(THIS_FILE, 96, game_allegiance_globals);

	csmemset(game_allegiance_globals, 0, sizeof(s_game_allegiance_globals));

	for (index = 0; index < k_campaign_team_count; index++)
	{
		game_allegiance_globals->friendly_bitvector.set(index * k_campaign_team_count + index, true);
	}
}

void game_allegiance_dispose_from_old_map(void)
{
}

void game_allegiance_update(void)
{
	game_allegiance *allegiance;
	short index;

	for (index = 0, allegiance = game_allegiance_globals->allegiances; index < game_allegiance_globals->allegiance_count; index++, allegiance++)
	{
		if (allegiance->current_incident_decay_time > 0)
		{
			allegiance->current_incident_decay_time -= 1;
			if (allegiance->current_incident_decay_time == 0)
			{
				match_assert(THIS_FILE, 128, allegiance->current_incidents > 0);

				if (--allegiance->current_incidents == 0)
				{
					game_allegiance_broken(allegiance, false, false);
				}
				else
				{
					allegiance->current_incident_decay_time = allegiance->incident_decay_time;
				}
			}
		}
	}
}

bool game_team_is_enemy(short our_team, short other_team)
{
	bool enemy = true;

	if (our_team == NONE || other_team == NONE)
	{
		enemy = true;
	}
	else if (game_is_campaign())
	{
		if (our_team >= 0 && our_team < k_campaign_team_count && other_team >= 0 && other_team < k_campaign_team_count)
		{
			enemy = !game_allegiance_globals->friendly_bitvector.test(our_team * k_campaign_team_count + other_team);
		}
		else
		{
			error(_error_silent, "game_team_is_enemy: bad teams %d, %d outside range [0, %d)", our_team, other_team, k_campaign_team_count);
		}
	}
	else if (game_is_multiplayer())
	{
		enemy = game_engine_team_is_enemy(our_team, other_team);
	}
	else
	{
		enemy = our_team != other_team;
	}

	return enemy;
}

bool game_team_is_ally(short our_team, short other_team)
{
	bool ally = false;

	if (our_team == NONE || other_team == NONE)
	{
		ally = false;
	}
	else if (game_is_campaign())
	{
		if (our_team >= 0 && our_team < k_campaign_team_count && other_team >= 0 && other_team < k_campaign_team_count)
		{
			ally = game_allegiance_globals->ally_bitvector.test(our_team * k_campaign_team_count + other_team);
		}
		else
		{
			error(_error_silent, "game_team_is_ally: bad teams %d, %d outside range [0, %d)", our_team, other_team, k_campaign_team_count);
		}
	}
	else if (game_is_multiplayer())
	{
		ally = !game_engine_team_is_enemy(our_team, other_team);
	}
	else
	{
		ally = our_team == other_team;
	}

	return ally;
}

bool game_team_is_traitor(short our_team, short other_team)
{
	bool traitor = false;

	if (our_team == NONE || other_team == NONE || our_team == other_team)
	{
		traitor = false;
	}
	else if (game_is_campaign())
	{
		if (our_team >= 0 && our_team < k_campaign_team_count && other_team >= 0 && other_team < k_campaign_team_count)
		{
			traitor = game_allegiance_globals->ally_bitvector.test(our_team * k_campaign_team_count + other_team) &&
				!game_allegiance_globals->friendly_bitvector.test(our_team * k_campaign_team_count + other_team);
		}
		else
		{
			error(_error_silent, "game_team_is_ally: bad teams %d, %d outside range [0, %d)", our_team, other_team, k_campaign_team_count);
		}
	}

	return traitor;
}

bool game_team_ally_status_changed(short our_team_index, short other_team_index)
{
	bool changed = false;
	game_allegiance *allegiance;
	short index;

	if (game_is_campaign())
	{
		for (index = 0, allegiance = game_allegiance_globals->allegiances; index < game_allegiance_globals->allegiance_count; index++, allegiance++)
		{
			if ((allegiance->team1_index == our_team_index && allegiance->team2_index == other_team_index) ||
				(allegiance->team2_index == our_team_index && allegiance->team1_index == other_team_index))
			{
				changed = allegiance->status_changed;
				break;
			}
		}
	}

	return changed;
}

short game_allegiance_get_incidents(short our_team_index, short other_team_index, short *incident_threshold)
{
	short count = 0;
	short incident_limit = NONE;
	game_allegiance *allegiance;
	short index;

	if (game_is_campaign())
	{
		for (index = 0, allegiance = game_allegiance_globals->allegiances; index < game_allegiance_globals->allegiance_count; index++, allegiance++)
		{
			if ((allegiance->team1_index == our_team_index && allegiance->team2_index == other_team_index) ||
				(allegiance->team2_index == our_team_index && allegiance->team1_index == other_team_index))
			{
				count = allegiance->current_incidents;
				incident_limit = allegiance->incident_threshold;
				break;
			}
		}
	}

	if (incident_threshold)
	{
		*incident_threshold = incident_limit;
	}

	return count;
}

void game_allegiance_create(short team1_index, bool team1_suspicious, short team2_index, bool team2_suspicious, short incident_threshold, short incident_decay_time)
{
	game_allegiance *allegiance;
	short index;

	if (game_is_campaign())
	{
		for (index = 0, allegiance = game_allegiance_globals->allegiances; index < game_allegiance_globals->allegiance_count; index++, allegiance++)
		{
			if ((allegiance->team1_index == team1_index && allegiance->team2_index == team2_index) ||
				(allegiance->team2_index == team1_index && allegiance->team1_index == team2_index))
			{
				break;
			}
		}

		if (index >= game_allegiance_globals->allegiance_count)
		{
			if (game_allegiance_globals->allegiance_count < k_maximum_allegiances)
			{
				index = game_allegiance_globals->allegiance_count++;
			}
			else
			{
				error(_error_silent, "game_allegiance_create: too many allegiances (maximum is %d)", k_maximum_allegiances);
			}
		}

		if (index < game_allegiance_globals->allegiance_count)
		{
			allegiance = &game_allegiance_globals->allegiances[index];
			allegiance->team1_index = team1_index;
			allegiance->team1_suspicious = team1_suspicious;
			allegiance->team2_index = team2_index;
			allegiance->team2_suspicious = team2_suspicious;
			allegiance->incident_threshold = incident_threshold;
			allegiance->incident_decay_time = incident_decay_time;
			allegiance->current_incidents = 0;
			allegiance->current_incident_decay_time = 0;
			allegiance->currently_broken = true;
			game_allegiance_broken(allegiance, false, false);
			allegiance->status_changed = false;
		}
	}
}

bool game_allegiance_remove(short team1_index, short team2_index)
{
	bool found = false;
	game_allegiance *allegiance;
	short index;

	if (game_is_campaign())
	{
		for (index = 0, allegiance = game_allegiance_globals->allegiances; index < game_allegiance_globals->allegiance_count; index++, allegiance++)
		{
			if ((allegiance->team1_index == team1_index && allegiance->team2_index == team2_index) ||
				(allegiance->team2_index == team1_index && allegiance->team1_index == team2_index))
			{
				game_allegiance_broken(allegiance, true, true);
				game_allegiance_globals->allegiance_count -= 1;

				if (game_allegiance_globals->allegiance_count > index)
				{
					game_allegiance_globals->allegiances[index] = game_allegiance_globals->allegiances[game_allegiance_globals->allegiance_count];
				}

				found = true;
				break;
			}
		}
	}

	return found;
}

bool game_allegiance_incident(short aggressor_team_index, short victim_team_index, short type)
{
	bool became_broken = false;
	game_allegiance *allegiance;
	short index;

	if (game_is_campaign())
	{
		for (index = 0, allegiance = game_allegiance_globals->allegiances; index < game_allegiance_globals->allegiance_count; index++, allegiance++)
		{
			if ((allegiance->team1_index == aggressor_team_index && allegiance->team2_index == victim_team_index && allegiance->team2_suspicious) ||
				(allegiance->team2_index == aggressor_team_index && allegiance->team1_index == victim_team_index && allegiance->team1_suspicious))
			{
				short incident_delta = 0;
				long time = game_time_get();

				if (time - allegiance->last_incident_time > game_seconds_to_ticks_round(0.2f))
				{
					allegiance->last_incident_time = time;

					switch (type)
					{
					case _allegiance_incident_accident:
						incident_delta = 1;
						break;
					case _allegiance_incident_betrayal:
						incident_delta = 3;
						break;
					case _allegiance_incident_forgive:
						incident_delta = -1;
						break;
					}

					allegiance->current_incidents += incident_delta;

					if (allegiance->incident_decay_time != NONE)
					{
						allegiance->current_incident_decay_time = allegiance->incident_decay_time;
					}

					if (allegiance->incident_threshold != NONE && allegiance->current_incidents >= allegiance->incident_threshold)
					{
						game_allegiance_broken(allegiance, true, false);
#ifndef TAG_BUILD
						ai_handle_allegiance_status_changed(allegiance->team1_index, allegiance->team2_index, true, false);
#endif
						became_broken = true;
					}

					break;
				}
			}
		}
	}

	return became_broken;
}

void game_allegiance_provoke(short aggressor_team_index, short victim_team_index)
{
	game_allegiance *allegiance;
	short index;

	if (game_is_campaign())
	{
		for (index = 0, allegiance = game_allegiance_globals->allegiances; index < game_allegiance_globals->allegiance_count; index++, allegiance++)
		{
			if ((allegiance->team1_index == aggressor_team_index && allegiance->team2_index == victim_team_index && allegiance->team2_suspicious) ||
				(allegiance->team2_index == aggressor_team_index && allegiance->team1_index == victim_team_index && allegiance->team1_suspicious))
			{
				if (allegiance->current_incidents > 0 && allegiance->incident_decay_time != NONE)
				{
					allegiance->current_incident_decay_time = allegiance->incident_decay_time;
				}

				break;
			}
		}
	}
}

void game_allegiance_notify_change(short aggressor_team_index, short victim_team_index)
{
	game_allegiance *allegiance;
	short index;

	if (game_is_campaign())
	{
		for (index = 0, allegiance = game_allegiance_globals->allegiances; index < game_allegiance_globals->allegiance_count; index++, allegiance++)
		{
			if ((allegiance->team1_index == aggressor_team_index && allegiance->team2_index == victim_team_index) ||
				(allegiance->team2_index == aggressor_team_index && allegiance->team1_index == victim_team_index))
			{
				allegiance->status_changed = false;
				break;
			}
		}
	}
}

/* ---------- private code */

static void game_allegiance_broken(game_allegiance *allegiance, bool currently_broken, bool permanently_broken)
{
	match_assert(THIS_FILE, 509, game_is_campaign());

	if (permanently_broken || allegiance->currently_broken != currently_broken)
	{
		allegiance->currently_broken = currently_broken;

		if (allegiance->team1_index < k_campaign_team_count && allegiance->team2_index < k_campaign_team_count)
		{
			game_allegiance_globals->ally_bitvector.set(allegiance->team1_index * k_campaign_team_count + allegiance->team2_index, !permanently_broken);
			game_allegiance_globals->ally_bitvector.set(allegiance->team2_index * k_campaign_team_count + allegiance->team1_index, !permanently_broken);
			game_allegiance_globals->friendly_bitvector.set(allegiance->team1_index * k_campaign_team_count + allegiance->team2_index, !currently_broken);
			game_allegiance_globals->friendly_bitvector.set(allegiance->team2_index * k_campaign_team_count + allegiance->team1_index, !currently_broken);
		}

		allegiance->status_changed = true;
#ifndef TAG_BUILD
		ai_handle_allegiance_status_changed(allegiance->team1_index, allegiance->team2_index, currently_broken, permanently_broken);
#endif
	}
}
