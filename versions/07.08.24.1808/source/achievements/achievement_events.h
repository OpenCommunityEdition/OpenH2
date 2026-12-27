#ifndef __ACHIEVEMENT_EVENTS_H__
#define __ACHIEVEMENT_EVENTS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "main/levels.h"

/* ---------- constants */

/* The names are ours, after the places that send the events. */
enum e_achievement_event_type
{
	_achievement_event_campaign_level_complete = 0,
	_achievement_event_enemy_killed,
	_achievement_event_player_noticed,
	_achievement_event_player_died,
	_achievement_event_weapon_picked_up,
	_achievement_event_multiplayer_kill,
	_achievement_event_unused6,
	_achievement_event_multiplayer_level_complete,
	_achievement_event_player_quit,
	_achievement_event_game_engine_event,
	_achievement_event_vehicle_boarded,
	_achievement_event_level_reverted,
	_achievement_event_medals_received,
	_achievement_event_new_campaign_difficulty,
	_achievement_event_all_maps_played,
	_achievement_event_all_variants_played
};

/* ---------- types */

struct s_achievement_event
{
	s_achievement_event(void)
	{
	}

	s_achievement_event(e_achievement_event_type new_type)
	{
		type = new_type;
	}

	e_achievement_event_type get_type(void) const
	{
		return type;
	}

	e_achievement_event_type type;
};

struct s_achievement_event_campaign_level_complete : s_achievement_event
{
	s_achievement_event_campaign_level_complete(void)
	{
	}

	s_achievement_event_campaign_level_complete(e_map_id new_map_id)
	{
		type = _achievement_event_campaign_level_complete;
		map_id = new_map_id;
	}

	e_map_id map_id;
};

struct s_achievement_event_enemy_killed : s_achievement_event
{
	long unit_index;
	long damage_category;
	bool berserking_brute;
};

struct s_achievement_event_player_noticed : s_achievement_event
{
	s_achievement_event_player_noticed(long new_actor_index)
	{
		type = _achievement_event_player_noticed;
		actor_index = new_actor_index;
	}

	long actor_index;
};

struct s_achievement_event_player_died : s_achievement_event
{
	s_achievement_event_player_died(void)
	{
		type = _achievement_event_player_died;
	}
};

struct s_achievement_event_weapon_picked_up : s_achievement_event
{
	s_achievement_event_weapon_picked_up(long new_weapon_index)
	{
		type = _achievement_event_weapon_picked_up;
		weapon_index = new_weapon_index;
	}

	long weapon_index;
};

struct s_achievement_event_multiplayer_kill : s_achievement_event
{
	s_achievement_event_multiplayer_kill(long new_general_event, long new_dead_player_index)
	{
		type = _achievement_event_multiplayer_kill;
		general_event = new_general_event;
		dead_player_index = new_dead_player_index;
	}

	long general_event;
	long dead_player_index;
};

struct s_achievement_event_player_quit : s_achievement_event
{
	s_achievement_event_player_quit(void)
	{
		type = _achievement_event_player_quit;
	}
};

struct s_achievement_event_game_engine_event : s_achievement_event
{
	s_achievement_event_game_engine_event(long new_event_type, long new_event)
	{
		type = _achievement_event_game_engine_event;
		event_type = new_event_type;
		event = new_event;
	}

	long event_type;
	long event;
};

struct s_achievement_event_vehicle_boarded : s_achievement_event
{
	s_achievement_event_vehicle_boarded(void)
	{
		type = _achievement_event_vehicle_boarded;
	}
};

struct s_achievement_event_medals_received : s_achievement_event
{
	s_achievement_event_medals_received(long new_medal_count)
	{
		type = _achievement_event_medals_received;
		medal_count = new_medal_count;
	}

	long medal_count;
};

struct s_achievement_event_new_campaign_difficulty : s_achievement_event
{
	s_achievement_event_new_campaign_difficulty(short new_difficulty)
	{
		type = _achievement_event_new_campaign_difficulty;
		difficulty = new_difficulty;
	}

	long difficulty;
};

#endif // __ACHIEVEMENT_EVENTS_H__
