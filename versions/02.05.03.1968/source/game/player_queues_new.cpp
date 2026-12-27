/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/player_queues_new.h"
#include "game/players.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "networking/network_game_globals.h"
#include "networking/network_game_manager.h"
#include "units/unit_control.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\game\\player_queues_new.cpp"

enum
{
	MAXIMUM_NUMBER_OF_UPDATE_QUEUES = 16,
	MAXIMUM_NUMBER_OF_SERVER_UPDATES = 32,
	MAXIMUM_NUMBER_OF_CLIENT_UPDATES = 128
};

/* ---------- macros */

#define LATCHED_CONTROL_FLAGS (FLAG(_unit_control_integrated_light_bit) | FLAG(_unit_control_action_bit) | FLAG(_unit_control_use_equipment_bit) | FLAG(_unit_control_melee_attack_bit) | FLAG(_unit_control_weapon_reload_bit))

#define UPDATE_RECEIVED(update) ((update)->data.number_of_actions > 0 && (update)->data.number_of_actions <= NETWORK_GAME_MAXIMUM_PLAYER_COUNT)

/* ---------- types */

struct update
{
	long update_number;
	game_update data;
};

struct update_server_queue
{
	short identifier;
	word pad;
	long next_update_number;
	player_action current_action;
};

struct update_client_queue
{
	short identifier;
	word pad0;
	unsigned long control_flags;
	unsigned long latched_control_flags;
	real_euler_angles2d desired_facing;
	real_vector2d throttle;
	real primary_trigger;
	short desired_weapon_index;
	short desired_grenade_index;
	short desired_zoom_level;
	word pad1;
};

struct _update_server_globals
{
	bool initialized;
	bool active;
	long next_update_number_to_build;
	s_data_array *queues;
	update updates[MAXIMUM_NUMBER_OF_SERVER_UPDATES];
};

struct _update_client_globals
{
	bool initialized;
	bool active;
	long next_update_number_to_dequeue;
	long latest_update_number_received;
	bool pending_update_valid[k_number_of_users];
	player_action pending_updates[k_number_of_users];
	s_data_array *queues;
	update updates[MAXIMUM_NUMBER_OF_CLIENT_UPDATES];
};

/* ---------- prototypes */

static update *update_server_get_update(long update_number);
static update *update_client_get_update(long update_number);

/* ---------- globals */

static _update_server_globals update_server_globals;
static _update_client_globals update_client_globals;

/* ---------- code */

void update_queues_reset_time(void)
{
	switch (game_connection_get())
	{
	case _game_connection_none:
		break;
	case _game_connection_local:
		update_server_stop();
		update_server_start(game_time_get());
		break;
	case _game_connection_film_playback:
		update_client_stop();
		update_client_start(game_time_get());
		break;
	case _game_connection_network_client:
	case _game_connection_network_server:
		match_vassert(THIS_FILE, 129, false, "update_queues_reset_time is only safe for local games!");
		break;
	default:
		match_unreachable(THIS_FILE, 133);
	}
}

bool update_server_new(void)
{
	match_assert(THIS_FILE, 144, !update_server_globals.initialized);

	csmemset(&update_server_globals, 0, sizeof(update_server_globals));
	update_server_globals.queues = data_new("update server queues", MAXIMUM_NUMBER_OF_UPDATE_QUEUES, sizeof(update_server_queue));

	if (update_server_globals.queues)
	{
		if (update_client_new())
		{
			update_server_reset();
			update_server_globals.initialized = true;
		}
	}

	return update_server_globals.initialized;
}

void update_server_delete(void)
{
	if (update_server_globals.queues)
	{
		data_dispose(update_server_globals.queues);
		update_server_globals.queues = NULL;
	}

	update_server_globals.initialized = false;
	update_server_globals.active = false;
	update_client_delete();
}

void update_server_reset(void)
{
	update_server_globals.next_update_number_to_build = 0;
	csmemset(update_server_globals.updates, 0, sizeof(update_server_globals.updates));
}

void update_server_start(long update_number)
{
	match_assert(THIS_FILE, 188, update_server_globals.initialized);
	match_assert(THIS_FILE, 189, !update_server_globals.active);

	update_server_globals.next_update_number_to_build = update_number;

	data_make_valid(update_server_globals.queues);
	data_delete_all(update_server_globals.queues);

	c_data_iterator<player_datum> iterator;

	iterator.begin(player_data);

	while (iterator.next())
	{
		long queue_index = datum_new_at_index(update_server_globals.queues, iterator.get_index());

		match_assert(THIS_FILE, 206, queue_index!=NONE);

		update_server_queue *queue = (update_server_queue *)datum_get(update_server_globals.queues, queue_index);

		queue->next_update_number = update_number;
	}

	update_server_globals.active = true;
	update_client_start(update_number);
}

void update_server_stop(void)
{
	match_assert(THIS_FILE, 222, update_server_globals.initialized);
	match_assert(THIS_FILE, 223, update_server_globals.active);

	update_client_stop();
	update_server_reset();
	update_server_globals.active = false;
}

void update_server_add_player(long player_index)
{
	long queue_index = datum_new_at_index(update_server_globals.queues, player_index);

	match_assert(THIS_FILE, 239, queue_index!=NONE);
}

void update_server_next_update(void)
{
	long update_number = update_server_globals.next_update_number_to_build;
	update *update;
	update_server_queue *queue;
	short queue_index;

	match_assert(THIS_FILE, 252, update_server_globals.active);

	update_server_globals.next_update_number_to_build++;
	update = update_server_get_update(update_number);

	match_assert(THIS_FILE, 258, update);

	update->update_number = update_number;
	update->data.number_of_actions = 0;

	for (queue_index = 0, queue = (update_server_queue *)update_server_globals.queues->data; queue_index < update_server_globals.queues->count; queue_index++, queue++)
	{
		csmemcpy(&update->data.actions[queue_index], &queue->current_action, sizeof(player_action));
		update->data.number_of_actions += 1;
	}

	update_client_handle_server_update(&update->data, update_number);
}

void update_server_build_server_update(long machine_index, game_update *update, long *update_number)
{
	update_server_queue *queue = NULL;

	match_assert(THIS_FILE, 282, update && update_number && update_server_globals.active);

	if (machine_index != NONE)
	{
		match_assert(THIS_FILE, 286, machine_index<MAXIMUM_NETWORK_MACHINE_COUNT);

		queue = (update_server_queue *)datum_get(update_server_globals.queues, machine_index);

		if (queue->next_update_number < update_server_globals.next_update_number_to_build)
		{
			*update_number = queue->next_update_number;
		}
		else
		{
			*update_number = NONE;
		}
	}

	if (*update_number != NONE)
	{
		struct update *server_update = update_server_get_update(*update_number);

		if (server_update)
		{
			csmemcpy(update, &server_update->data, sizeof(*update));
		}

		if (queue)
		{
			queue->next_update_number++;
		}
	}
}

bool update_client_new(void)
{
	match_assert(THIS_FILE, 326, !update_client_globals.initialized);

	csmemset(&update_client_globals, 0, sizeof(update_client_globals));
	update_client_globals.queues = data_new("update client queues", MAXIMUM_NUMBER_OF_UPDATE_QUEUES, sizeof(struct update_client_queue));

	if (update_client_globals.queues)
	{
		update_client_reset();
		update_client_globals.initialized = true;
	}

	return update_client_globals.initialized;
}

void update_client_delete(void)
{
	if (update_client_globals.queues)
	{
		data_dispose(update_client_globals.queues);
		update_client_globals.queues = NULL;
	}

	update_client_globals.latest_update_number_received = NONE;
	update_client_globals.next_update_number_to_dequeue = 0;
	update_client_globals.active = false;
	update_client_globals.initialized = false;
}

void update_client_reset(void)
{
	csmemset(update_client_globals.updates, NONE, sizeof(update_client_globals.updates));
	csmemset(update_client_globals.pending_update_valid, 0, sizeof(update_client_globals.pending_update_valid));
	update_client_globals.latest_update_number_received = NONE;
	update_client_globals.next_update_number_to_dequeue = 0;
}

void update_client_start(long next_update_number)
{
	match_assert(THIS_FILE, 369, update_client_globals.initialized);
	match_assert(THIS_FILE, 370, !update_client_globals.active);

	data_make_valid(update_client_globals.queues);
	data_delete_all(update_client_globals.queues);

	c_data_iterator<player_datum> iterator;

	iterator.begin(player_data);

	while (iterator.next())
	{
		long queue_index = datum_new_at_index(update_client_globals.queues, iterator.get_index());

		match_assert(THIS_FILE, 384, queue_index!=NONE);
	}

	update_client_globals.latest_update_number_received = next_update_number - 1;
	update_client_globals.next_update_number_to_dequeue = next_update_number;

	{
		long oldest_update_number = FLOOR(next_update_number - MAXIMUM_NUMBER_OF_CLIENT_UPDATES, 0);
		long update_number;
		update *update;

		for (update_number = oldest_update_number, update = update_client_globals.updates; update_number < next_update_number; update_number++, update++)
		{
			update->update_number = update_number;
			update->data.number_of_actions = 1;
			csmemset(update->data.actions, 0, sizeof(update->data.actions));
		}
	}

	update_client_globals.active = true;
}

void update_client_stop(void)
{
	match_assert(THIS_FILE, 417, update_client_globals.initialized);
	match_assert(THIS_FILE, 418, update_client_globals.active);

	update_client_reset();
	update_client_globals.active = false;
}

void update_client_add_player(long player_index)
{
	long queue_index = datum_new_at_index(update_client_globals.queues, player_index);

	match_assert(THIS_FILE, 433, queue_index!=NONE);
}

void update_client_queue(long user_index, player_action *action)
{
	match_assert(THIS_FILE, 445, user_index>=0 && user_index<k_number_of_users);
	match_assert(THIS_FILE, 446, player_action_valid(action));
	match_assert(THIS_FILE, 449, !update_client_globals.pending_update_valid[user_index]);

	update_client_globals.pending_updates[user_index] = *action;
	update_client_globals.pending_update_valid[user_index] = true;
}

void update_client_queue_push(void)
{
	csmemset(update_client_globals.pending_update_valid, 0, sizeof(update_client_globals.pending_update_valid));
}

long update_client_get_maximum_actions(void)
{
	long maximum_actions = update_client_globals.latest_update_number_received - update_client_globals.next_update_number_to_dequeue + 1;

	return maximum_actions;
}

void update_client_dequeue(player_action *actions)
{
	update *update;
	struct update_client_queue *queue;
	short queue_index;

	match_assert(THIS_FILE, 478, update_client_globals.active);
	match_assert(THIS_FILE, 481, update_client_globals.next_update_number_to_dequeue<=update_client_globals.latest_update_number_received);

	update = update_client_get_update(update_client_globals.next_update_number_to_dequeue);

	match_assert(THIS_FILE, 485, update && UPDATE_RECEIVED(update));

	for (queue_index = 0, queue = (struct update_client_queue *)update_client_globals.queues->data; queue_index < update_client_globals.queues->count; queue_index++, queue++)
	{
		if (queue_index < update->data.number_of_actions)
		{
			player_action *action = &update->data.actions[queue_index];

			match_assert(THIS_FILE, 496, player_action_valid(action));

			queue->control_flags = action->control_flags;
			queue->desired_facing = action->desired_facing_angles;
			queue->throttle = action->throttle;
			queue->primary_trigger = action->primary_trigger;
			queue->desired_weapon_index = action->desired_weapon_index;
			queue->desired_grenade_index = action->desired_grenade_index;
			queue->desired_zoom_level = action->desired_zoom_level;
		}
	}

	for (queue_index = 0, queue = (struct update_client_queue *)update_client_globals.queues->data; queue_index < update_client_globals.queues->count; queue_index++, queue++)
	{
		actions[queue_index].control_flags = queue->control_flags & ~queue->latched_control_flags;
		queue->latched_control_flags = queue->control_flags & LATCHED_CONTROL_FLAGS;
		actions[queue_index].desired_facing_angles = queue->desired_facing;
		actions[queue_index].throttle = queue->throttle;
		actions[queue_index].primary_trigger = queue->primary_trigger;
		actions[queue_index].desired_weapon_index = queue->desired_weapon_index;
		actions[queue_index].desired_grenade_index = queue->desired_grenade_index;
		actions[queue_index].desired_zoom_level = queue->desired_zoom_level;

		match_assert(THIS_FILE, 524, player_action_valid(&actions[queue_index]));
	}

	update_client_globals.next_update_number_to_dequeue++;
}

long update_client_get_maximum_possible_server_time(void)
{
	long update_number = update_client_globals.next_update_number_to_dequeue;
	update *update;

	while (update_number <= update_client_globals.latest_update_number_received && (update = update_client_get_update(update_number)) != NULL && UPDATE_RECEIVED(update))
	{
		update_number++;
	}

	return update_number;
}

void update_client_local_ticks(short ticks_elapsed)
{
	player_action_collection client_update;
	long machine_index = 0;

	match_assert(THIS_FILE, 558, !game_is_networked());
	match_assert(THIS_FILE, 559, update_server_globals.active);
	match_assert(THIS_FILE, 560, update_client_globals.active);

	update_client_build_client_update(&client_update);
	update_server_handle_client_update(machine_index, &client_update);

	while (ticks_elapsed-- > 0)
	{
		game_update update;
		long update_number;

		update_server_next_update();
		update_server_build_server_update(machine_index, &update, &update_number);
	}
}

void update_server_handle_client_update(long machine_index, player_action_collection *action_collection)
{
	long action_index = 0;
	long user_index;

	match_assert(THIS_FILE, 593, update_server_globals.active);

	for (user_index = 0; user_index < MAXIMUM_NUMBER_OF_LOCAL_PLAYERS; user_index++)
	{
		long player_index = player_get_by_machine(machine_index, user_index);

		if (player_index != NONE)
		{
			player_action *action = &action_collection->actions[action_index++];
			update_server_queue *queue = (update_server_queue *)datum_get(update_server_globals.queues, player_index);

			match_assert(THIS_FILE, 608, player_action_valid(action));

			queue->current_action = *action;
		}
	}
}

void update_client_build_client_update(player_action_collection *action_collection)
{
	long action_index = 0;
	long user_index;

	match_assert(THIS_FILE, 623, action_collection);
	match_assert(THIS_FILE, 624, update_client_globals.active);

	for (user_index = 0; user_index < k_number_of_users; user_index++)
	{
		if (update_client_globals.pending_update_valid[user_index])
		{
			player_action *action = &update_client_globals.pending_updates[user_index];

			match_assert(THIS_FILE, 633, player_action_valid(action));

			action_collection->actions[action_index] = *action;
			action_index++;
		}
	}

	match_assert(THIS_FILE, 639, action_index==players_user_active_count());
}

void update_client_handle_server_update(game_update *new_update, long update_number)
{
	update *update = update_client_get_update(update_number);

	match_assert(THIS_FILE, 650, update_client_globals.active);

	if (update)
	{
		update->update_number = update_number;
		csmemcpy(&update->data, new_update, sizeof(update->data));

		if (update_number > update_client_globals.latest_update_number_received)
		{
			long missed_update_number;

			for (missed_update_number = update_client_globals.latest_update_number_received + 1; missed_update_number < update_number; missed_update_number++)
			{
				update->data.number_of_actions = NONE;
			}

			update_client_globals.latest_update_number_received = update_number;
		}
	}
	else if (global_network_game_client_get() && global_network_game_server_get())
	{
	}
	else if (game_is_multiplayer())
	{
		error(_error_silent, "failed to get an update (#%d)", update_number);
		error(_error_silent, "you're in a multiplayer game, you might be out of sync now");
	}
	else if (game_is_campaign())
	{
		error(_error_silent, "failed to get an update (#%d)", update_number);
		error(_error_silent, "you're playing single player/coop, so you can probably ignore this");
	}
}

static update *update_server_get_update(long update_number)
{
	match_assert(THIS_FILE, 705, update_server_globals.active);

	return (update_number < update_server_globals.next_update_number_to_build && update_number >= update_server_globals.next_update_number_to_build - MAXIMUM_NUMBER_OF_SERVER_UPDATES) ? &update_server_globals.updates[update_number & (MAXIMUM_NUMBER_OF_SERVER_UPDATES - 1)] : NULL;
}

static update *update_client_get_update(long update_number)
{
	match_assert(THIS_FILE, 726, update_client_globals.active);

	return (update_number >= update_client_globals.next_update_number_to_dequeue && update_number < update_client_globals.next_update_number_to_dequeue + MAXIMUM_NUMBER_OF_CLIENT_UPDATES) ? &update_client_globals.updates[update_number & (MAXIMUM_NUMBER_OF_CLIENT_UPDATES - 1)] : NULL;
}
