/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_spawning.h"
#include "game/game_engine_territories.h"
#include "game/game_engine_util.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud.h"
#include "interface/new_hud_waypoints.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "render/render.h"
#include "render/render_submit.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_engine_territories.h"
#include "tag_files/string_ids.h"
#include "text/unicode.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\game\\game_engine_territories.cpp"

enum
{
	k_territory_progress_maximum = 63,
	k_territory_progress_decay = 3
};

/* ---------- types */

class c_territories_engine :
	public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual bool initialize_for_new_round() const;
	virtual void player_activated(long player_index) const;
	virtual void player_changed_indices(long old_player_index, long new_player_index) const;
	virtual void player_changed_teams(long player_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual bool allow_weapon_pickup(long player_index, long weapon_index) const;
	virtual void update() const;
	virtual void multiplayer_weapon_register(long weapon_index) const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual void build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const;
	virtual bool test_flag(long flag) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
	virtual long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event_data, wchar_t *destination, long available_characters_to_write) const;
};

/* ---------- prototypes */

static void get_territory_color(long player_index, long territory_index, real_rgb_color *color);
static void territories_update_player_territory_indices(void);
static void territories_update_player_territory_timers(void);
static void set_territory_controller(long territory_index, long player_index, bool silent);
static long get_territory_controller(long territory_index);
static long create_territory_flag(long territory_index, long player_index);
static void update_territory(long territory_index);
static void update_scoring(void);
void territory_transparent_render_proc(byte *data);
static void territory_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long territory_index, s_rendered_geometry const *geometry);
static void territories_update_flag_color(long weapon_index);

/* ---------- globals */

static real const k_territory_ring_height = 0.4f;

s_territories_globals *territories_globals;
c_territories_engine internal_territories_engine;
c_game_engine *territories_engine = &internal_territories_engine;

/* ---------- code */

long c_territories_engine::get_type() const
{
	return _game_engine_type_territories;
}

bool c_territories_engine::initialize_for_new_map() const
{
	territories_globals = &game_engine_globals->territories_globals;
	csmemset(territories_globals, 0, sizeof(s_territories_globals));
	territories_globals->netpoint_indices.set_all(NONE);
	territories_globals->controller_player_indices.set_all(NONE);
	territories_globals->contest_ticks = MAX(1, current_game_variant()->game_engine_variant.territories.territory_contest_time) * game_tick_rate();
	territories_globals->capture_ticks = MAX(1, current_game_variant()->game_engine_variant.territories.territory_capture_time) * game_tick_rate();
	territories_globals->territory_count = current_game_variant()->game_engine_variant.territories.territory_count;

	return true;
}

bool c_territories_engine::initialize_for_new_round() const
{
	long territory_index;

	for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
	{
		if (territories_globals->netpoint_indices[territory_index] != NONE)
		{
			set_territory_controller(territory_index, NONE, true);
		}
	}

	return true;
}

void c_territories_engine::player_activated(long player_index) const
{
	s_game_engine_event_data event_data;

	game_engine_initialize_event(_game_engine_event_type_territories, _game_engine_territories_event_game_start, &event_data);
	event_data.audience_player_index = player_index;
	event_data.territory_index = NONE;
	game_engine_send_event(&event_data);
}

void c_territories_engine::player_changed_teams(long player_index) const
{
	if (!game_is_predicted())
	{
		long territory_index;

		for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
		{
			if (territories_globals->netpoint_indices[territory_index] != NONE && territories_globals->controller_player_indices[territory_index] == player_index)
			{
				set_territory_controller(territory_index, NONE, true);
			}
		}
	}
}

void c_territories_engine::game_starting() const
{
	long territory_index;

	for (territory_index = 0; territory_index < k_maximum_territories_flags; territory_index++)
	{
		if (current_game_variant()->game_engine_variant.territories.territory_count == 0 || current_game_variant()->game_engine_variant.territories.territory_count > territory_index)
		{
			long const maximum_netpoints = k_maximum_territories_flags;
			long netpoint_indices[maximum_netpoints];
			long netpoint_count = find_netpoints(NULL, 0.0f, 0.0f, _netpoint_type_territories, NONE, territory_index, maximum_netpoints, netpoint_indices);

			if (netpoint_count >= 1)
			{
				real_point3d origin;
				long netpoint_index;

				territories_globals->netpoint_indices[territory_index] = netpoint_indices[0];
				scenario_netpoint_get_position_and_facing(netpoint_indices[0], &origin, NULL);
				territories_globals->territory_radii[territory_index] = 1.0f;
				territories_globals->territory_bottoms[territory_index] = 0.1f;
				territories_globals->territory_tops[territory_index] = 0.9f;

				for (netpoint_index = 1; netpoint_index < netpoint_count; netpoint_index++)
				{
					real_point3d other_point;
					real const top_margin = 0.8f;

					scenario_netpoint_get_position_and_facing(netpoint_indices[netpoint_index], &other_point, NULL);
					real distance = distance2d((real_point2d *)&origin, (real_point2d *)&other_point);
					real bottom = origin.z - other_point.z;
					real top = other_point.z - origin.z + top_margin;

					territories_globals->territory_radii[territory_index] = MAX(territories_globals->territory_radii[territory_index], distance);
					territories_globals->territory_bottoms[territory_index] = MAX(territories_globals->territory_bottoms[territory_index], bottom);
					territories_globals->territory_tops[territory_index] = MAX(territories_globals->territory_tops[territory_index], top);
				}
			}
		}
	}
}

void c_territories_engine::build_starting_location_influencers(long player_index, s_spawn_influencer_proxy_collection *influencers) const
{
	long territory_index;

	for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
	{
		if (territories_globals->netpoint_indices[territory_index] != NONE &&
			(territories_globals->controller_player_indices[territory_index] == player_index ||
			territories_globals->controller_player_indices[territory_index] != NONE &&
			datum_try_and_get(player_data, territories_globals->controller_player_indices[territory_index]) &&
			player_get(territories_globals->controller_player_indices[territory_index])->configuration.team_index == player_get(player_index)->configuration.team_index))
		{
			real_point3d position;

			scenario_netpoint_get_position_and_facing(territories_globals->netpoint_indices[territory_index], &position, NULL);
			build_dynamic_spawn_zone(&position, _dynamic_spawn_zone_controlled_territory, influencers);
		}
	}
}

void c_territories_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
}

void c_territories_engine::player_changed_indices(long old_player_index, long new_player_index) const
{
}

void c_territories_engine::render_nav_points(long user_index) const
{
	long territory_index;
	long player_index = player_index_from_user_index(user_index);

	for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
	{
		if (territories_globals->netpoint_indices[territory_index] != NONE)
		{
			s_waypoint_arrow_draw_data territory_arrow_data;
			real_point3d territory_position;
			real_rgb_color territory_color;

			get_territory_color(player_index, territory_index, &territory_color);
			scenario_netpoint_get_position_and_facing(territories_globals->netpoint_indices[territory_index], &territory_position, NULL);

			territory_arrow_data.force_full_alpha = false;
			territory_arrow_data.draw_border = false;
			territory_arrow_data.arrow_index = 1;
			territory_arrow_data.position = territory_position;
			territory_arrow_data.height_offset = 0.4f;
			territory_arrow_data.distance_height_offset_cap = 0.1f;
			territory_arrow_data.screen_y_offset = 0.0f;
			territory_arrow_data.object_index = NONE;
			if (territories_globals->controller_player_indices[territory_index] == NONE || !datum_try_and_get(player_data, territories_globals->controller_player_indices[territory_index]))
			{
				territory_arrow_data.height_offset = 0.0f;
			}
			territory_arrow_data.alpha = 1.0f;
			territory_arrow_data.theta = 1.0f;
			territory_arrow_data.icon_count = 1;
			territory_arrow_data.icons[0].waypoint_index = _waypoint_icon_territory;
			territory_arrow_data.icons[0].primary_color = territory_color;
			territory_arrow_data.icons[0].secondary_color = territory_color;
			territory_arrow_data.icons[0].theta = 1.0f;
			territory_arrow_data.icons[0].player_index = NONE;
			territory_arrow_data.primary_color = territory_color;
			territory_arrow_data.secondary_color = territory_color;
			draw_waypoint_group(&territory_arrow_data);
		}
	}

	if (player_index != NONE)
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			c_player_in_game_iterator iterator;

			iterator.begin();
			while (iterator.next())
			{
				player_datum *other_player = iterator.get_datum();
				s_waypoint_arrow_draw_data arrow_data;

				if (iterator.get_index() != player_index &&
					!game_engine_team_is_enemy(other_player->configuration.team_index, player->configuration.team_index) &&
					game_engine_build_player_nav_point(iterator.get_index(), &arrow_data))
				{
					draw_waypoint_group(&arrow_data);
				}
			}
		}
	}
}

static void get_territory_color(long player_index, long territory_index, real_rgb_color *color)
{
	if (player_index == NONE || territories_globals->controller_player_indices[territory_index] == NONE || !datum_try_and_get(player_data, territories_globals->controller_player_indices[territory_index]))
	{
		*color = *global_real_rgb_grey;
	}
	else if (game_engine_has_teams())
	{
		player_datum *controller = player_get(territories_globals->controller_player_indices[territory_index]);

		game_engine_get_team_color(controller->configuration.team_index, color);
	}
	else
	{
		*color = *default_hud_color(render.user_index);
	}
}

bool c_territories_engine::allow_weapon_pickup(long player_index, long weapon_index) const
{
	bool allow_pick_up = true;

	if (TEST_BIT(_object_mask_weapon, object_get_type(weapon_index)) && weapon_get_multiplayer_type(weapon_index) == _weapon_multiplayer_type_ctf_flag)
	{
		allow_pick_up = false;
	}

	return allow_pick_up;
}

void c_territories_engine::player_update(long player_index) const
{
}

void c_territories_engine::update() const
{
	if (!game_is_predicted() && !game_is_finished())
	{
		long territory_index;

		territories_update_player_territory_indices();
		for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
		{
			update_territory(territory_index);
		}
		territories_update_player_territory_timers();
		update_scoring();
	}
}

static void territories_update_player_territory_indices(void)
{
	c_player_in_game_iterator iterator;

	iterator.begin();
	while (iterator.next())
	{
		long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.get_index());

		if (iterator.get_datum()->unit_index != NONE)
		{
			bool inside_territory = false;
			real_point3d player_position;
			long territory_index;

			object_get_origin(iterator.get_datum()->unit_index, &player_position);
			for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
			{
				if (territories_globals->netpoint_indices[territory_index] != NONE)
				{
					real_point3d territory_position;

					scenario_netpoint_get_position_and_facing(territories_globals->netpoint_indices[territory_index], &territory_position, NULL);
					if (game_engine_point_within_disc(&player_position, &territory_position, territories_globals->territory_radii[territory_index], territories_globals->territory_bottoms[territory_index], territories_globals->territory_tops[territory_index]))
					{
						inside_territory = true;
						if (territories_globals->players[absolute_player_index].territory_index != territory_index)
						{
							territories_globals->players[absolute_player_index].territory_index = (char)territory_index;
							if (territories_globals->players[absolute_player_index].last_territory_index != territory_index)
							{
								territories_globals->players[absolute_player_index].contest_ticks = 0;
								territories_globals->players[absolute_player_index].capture_ticks = 0;
								territories_globals->players[absolute_player_index].progress = 0;
							}
							territories_globals->players[absolute_player_index].last_territory_index = NONE;
							simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_first_player_bit + absolute_player_index));
						}
					}
				}
			}

			if (!inside_territory)
			{
				if (territories_globals->players[absolute_player_index].territory_index != NONE)
				{
					territories_globals->players[absolute_player_index].last_territory_index = territories_globals->players[absolute_player_index].territory_index;
					territories_globals->players[absolute_player_index].territory_index = NONE;
					simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_first_player_bit + absolute_player_index));
				}

				if (territories_globals->players[absolute_player_index].contest_ticks > 0)
				{
					territories_globals->players[absolute_player_index].contest_ticks = MAX(territories_globals->players[absolute_player_index].contest_ticks - k_territory_progress_decay, 0);
					territories_globals->players[absolute_player_index].capture_ticks = 0;
					long progress = k_territory_progress_maximum * territories_globals->players[absolute_player_index].contest_ticks / territories_globals->contest_ticks;

					territories_globals->players[absolute_player_index].progress = (byte)progress;
					simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_first_player_bit + absolute_player_index));
				}
				else if (territories_globals->players[absolute_player_index].capture_ticks > 0)
				{
					territories_globals->players[absolute_player_index].capture_ticks = MAX(territories_globals->players[absolute_player_index].capture_ticks - k_territory_progress_decay, 0);
					territories_globals->players[absolute_player_index].contest_ticks = 0;
					long progress = k_territory_progress_maximum * territories_globals->players[absolute_player_index].capture_ticks / territories_globals->capture_ticks;

					territories_globals->players[absolute_player_index].progress = (byte)progress;
					simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_first_player_bit + absolute_player_index));
				}
			}
		}
		else
		{
			territories_globals->players[absolute_player_index].last_territory_index = NONE;
			if (territories_globals->players[absolute_player_index].territory_index != NONE)
			{
				territories_globals->players[absolute_player_index].territory_index = NONE;
				territories_globals->players[absolute_player_index].contest_ticks = 0;
				territories_globals->players[absolute_player_index].capture_ticks = 0;
				territories_globals->players[absolute_player_index].progress = 0;
				simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_first_player_bit + absolute_player_index));
			}
		}
	}
}

static void territories_update_player_territory_timers(void)
{
	c_player_in_game_iterator iterator;
	unsigned long captured_territories = 0;

	iterator.begin();
	while (iterator.next())
	{
		long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.get_index());
		long territory_index = territories_globals->players[absolute_player_index].territory_index;

		if (territory_index != NONE && iterator.get_datum()->unit_index != NONE)
		{
			long controller_player_index = territories_globals->controller_player_indices[territory_index];

			if (controller_player_index != NONE)
			{
				long controller_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(controller_player_index);

				if (controller_absolute_index == absolute_player_index ||
					!game_engine_team_is_enemy(player_get(controller_player_index)->configuration.team_index, iterator.get_datum()->configuration.team_index))
				{
				}
				else
				{
					if (territories_globals->players[controller_absolute_index].territory_index == territory_index)
					{
						territories_globals->players[absolute_player_index].contest_ticks = 0;
						territories_globals->players[absolute_player_index].capture_ticks = 0;
						territories_globals->players[absolute_player_index].progress = 0;
						simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_first_player_bit + absolute_player_index));
					}
					else
					{
						territories_globals->players[absolute_player_index].capture_ticks = 0;
						territories_globals->players[absolute_player_index].contest_ticks++;
						if (territories_globals->players[absolute_player_index].contest_ticks < territories_globals->contest_ticks)
						{
							long progress = k_territory_progress_maximum * territories_globals->players[absolute_player_index].contest_ticks / territories_globals->contest_ticks;

							territories_globals->players[absolute_player_index].progress = (byte)progress;
							simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_first_player_bit + absolute_player_index));
						}
						else
						{
							set_territory_controller(territory_index, NONE, false);
							SET_BIT(captured_territories, territory_index, true);
						}
					}
				}
			}
			else
			{
				territories_globals->players[absolute_player_index].contest_ticks = 0;
				territories_globals->players[absolute_player_index].capture_ticks++;
				if (territories_globals->players[absolute_player_index].capture_ticks < territories_globals->capture_ticks)
				{
					long progress = k_territory_progress_maximum * territories_globals->players[absolute_player_index].capture_ticks / territories_globals->capture_ticks;

					territories_globals->players[absolute_player_index].progress = (byte)progress;
					simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_first_player_bit + absolute_player_index));
				}
				else
				{
					set_territory_controller(territory_index, iterator.get_index(), false);
					SET_BIT(captured_territories, territory_index, true);
				}
			}
		}
	}

	iterator.begin();
	while (iterator.next())
	{
		long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.get_index());
		long territory_index = territories_globals->players[absolute_player_index].territory_index;

		if (territory_index != NONE && iterator.get_datum()->unit_index != NONE && TEST_BIT(captured_territories, territory_index))
		{
			territories_globals->players[absolute_player_index].capture_ticks = 0;
			territories_globals->players[absolute_player_index].contest_ticks = 0;
			territories_globals->players[absolute_player_index].progress = 0;
			simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_first_player_bit + absolute_player_index));
		}
	}
}

bool c_territories_engine::test_flag(long flag) const
{
	bool result = false;

	return result;
}

bool c_territories_engine::test_trait(long player_index, long trait) const
{
	bool result = c_game_engine::test_trait(player_index, trait);

	return result;
}

void c_territories_engine::render(long player_index) const
{
}

long c_territories_engine::parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event_data, wchar_t *destination, long available_characters_to_write) const
{
	long characters_written = 0;

	if (ustrncmp(L"#territory_name", token, token_length) == 0 && event_data && event_data->territory_index != NONE)
	{
		long territory_index = event_data->territory_index;
		string_id name;

		match_assert(THIS_FILE, 696, territory_index>=0 && territory_index<k_maximum_territories_flags);

		switch (territory_index)
		{
		case 0:
			name = _string_id_ge_territories_territory_0;
			break;
		case 1:
			name = _string_id_ge_territories_territory_1;
			break;
		case 2:
			name = _string_id_ge_territories_territory_2;
			break;
		case 3:
			name = _string_id_ge_territories_territory_3;
			break;
		case 4:
			name = _string_id_ge_territories_territory_4;
			break;
		case 5:
			name = _string_id_ge_territories_territory_5;
			break;
		case 6:
			name = _string_id_ge_territories_territory_6;
			break;
		case 7:
			name = _string_id_ge_territories_territory_7;
			break;
		}

		c_static_wchar_string<256> name_string;

		game_engine_get_scenario_string(name, &name_string);
		characters_written = usnprintf(destination, available_characters_to_write, L"%s", name_string.get_string());
		if (characters_written < 0)
		{
			characters_written = available_characters_to_write;
		}
	}

	return characters_written;
}

void c_territories_engine::multiplayer_weapon_register(long weapon_index) const
{
	territories_update_flag_color(weapon_index);
}

long c_territories_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_territories_engine_globals;
}

void c_territories_engine::promote_to_simulation_authority() const
{
}

void c_territories_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_territories_engine_state_data *territories_state_data = (s_territories_engine_state_data *)state_data;

	match_assert(THIS_FILE, 759, state_data_size==sizeof(struct s_territories_engine_state_data));
	match_assert(THIS_FILE, 760, state_data);

	csmemset(territories_state_data, 0, sizeof(struct s_territories_engine_state_data));
	csmemset(territories_state_data->territory_controller_player_indices, NONE, sizeof(territories_state_data->territory_controller_player_indices));
	build_global_baseline(&territories_state_data->global_state);
}

void c_territories_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_territories_engine_state_data *territories_state_data = (s_territories_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;
	long absolute_player_index;

	match_assert(THIS_FILE, 781, update_mask);
	match_assert(THIS_FILE, 782, *update_mask!=0);
	match_assert(THIS_FILE, 783, state_data_size==sizeof(struct s_territories_engine_state_data));
	match_assert(THIS_FILE, 784, state_data);

	unsigned long global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count);
	if (global_update_mask)
	{
		build_global_update(global_update_mask, &actual_update_mask, &territories_state_data->global_state);
	}

	if (TEST_BIT(*update_mask, _simulation_territories_update_controller_indices_bit))
	{
		bool anything_changed = false;
		long territory_index;

		for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
		{
			if (territories_globals->netpoint_indices[territory_index] != NONE)
			{
				long controller_absolute_index = territories_globals->controller_player_indices[territory_index] == NONE ? NONE : DATUM_INDEX_TO_ABSOLUTE_INDEX(territories_globals->controller_player_indices[territory_index]);

				if (territories_state_data->territory_controller_player_indices[territory_index] != controller_absolute_index)
				{
					territories_state_data->territory_controller_player_indices[territory_index] = controller_absolute_index;
					anything_changed = true;
				}
			}
		}

		SET_BIT(actual_update_mask, _simulation_territories_update_controller_indices_bit, anything_changed);
	}

	for (absolute_player_index = 0; absolute_player_index < k_maximum_territory_players; absolute_player_index++)
	{
		if (TEST_BIT(*update_mask, _simulation_territories_update_first_player_bit + absolute_player_index))
		{
			if (territories_state_data->player_territory_indices[absolute_player_index] != territories_globals->players[absolute_player_index].territory_index ||
				territories_state_data->player_territory_fractions[absolute_player_index] != territories_globals->players[absolute_player_index].progress)
			{
				territories_state_data->player_territory_indices[absolute_player_index] = territories_globals->players[absolute_player_index].territory_index;
				territories_state_data->player_territory_fractions[absolute_player_index] = territories_globals->players[absolute_player_index].progress;
				SET_BIT(actual_update_mask, _simulation_territories_update_first_player_bit + absolute_player_index, true);
			}
		}
	}

	*update_mask = actual_update_mask;
}

bool c_territories_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_territories_engine_state_data const *territories_state_data = (s_territories_engine_state_data const *)state_data;
	bool update_success = true;
	unsigned long global_update_mask;
	bool global_success;
	long absolute_player_index;

	match_assert(THIS_FILE, 848, update_mask!=0);
	match_assert(THIS_FILE, 849, state_data_size==sizeof(struct s_territories_engine_state_data));
	match_assert(THIS_FILE, 850, state_data);

	if (global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count))
	{
		global_success = apply_global_update(global_update_mask, &territories_state_data->global_state);
		update_success = update_success && global_success;
	}

	if (TEST_BIT(update_mask, _simulation_territories_update_controller_indices_bit))
	{
		long territory_index;

		for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
		{
			if (territories_globals->netpoint_indices[territory_index] != NONE)
			{
				void *player = datum_try_and_get_absolute(player_data, territories_state_data->territory_controller_player_indices[territory_index]);
				long player_index = NONE;

				if (player)
				{
					player_index = player_index_from_absolute_player_index(territories_state_data->territory_controller_player_indices[territory_index]);
				}
				territories_globals->controller_player_indices[territory_index] = player_index;

				s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get((short)territory_index);
				if (flag_tracker && flag_tracker->weapon_index != NONE)
				{
					territories_update_flag_color(flag_tracker->weapon_index);
				}
			}
		}
	}

	for (absolute_player_index = 0; absolute_player_index < k_maximum_territory_players; absolute_player_index++)
	{
		if (TEST_BIT(update_mask, _simulation_territories_update_first_player_bit + absolute_player_index))
		{
			territories_globals->players[absolute_player_index].territory_index = territories_state_data->player_territory_indices[absolute_player_index];
			territories_globals->players[absolute_player_index].progress = territories_state_data->player_territory_fractions[absolute_player_index];
		}
	}

	return update_success;
}

static void set_territory_controller(long territory_index, long player_index, bool silent)
{
	long old_controller_player_index = get_territory_controller(territory_index);

	match_assert(THIS_FILE, 924, !game_is_predicted());

	if (old_controller_player_index != player_index)
	{
		territories_globals->controller_player_indices[territory_index] = player_index;
		simulation_action_game_engine_globals_update(FLAG(_simulation_territories_update_controller_indices_bit));

		s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get((short)territory_index);
		if (flag_tracker && flag_tracker->weapon_index != NONE)
		{
			long flag_index = flag_tracker->weapon_index;

			game_engine_multiplayer_weapon_deregister(flag_index);
			object_delete(flag_index);
		}

		if (!silent)
		{
			if (old_controller_player_index != NONE)
			{
				void *old_controller = datum_try_and_get(player_data, old_controller_player_index);
				if (old_controller)
				{
					game_engine_adjust_player_results_statistic(old_controller_player_index, game_engine_has_teams(), _game_results_statistic_territories_lost, 1);
				}
			}

			if (player_index != NONE)
			{
				void *new_controller = datum_try_and_get(player_data, player_index);
				if (new_controller)
				{
					game_engine_adjust_player_results_statistic(player_index, game_engine_has_teams(), _game_results_statistic_territories_taken, 1);
				}
			}
		}

		if (player_index != NONE)
		{
			create_territory_flag(territory_index, player_index);
		}

		if (!silent && old_controller_player_index != NONE && datum_try_and_get(player_data, old_controller_player_index))
		{
			s_game_engine_event_data event_data;

			game_engine_initialize_event(_game_engine_event_type_territories, game_engine_has_teams() ? _game_engine_territories_event_territory_lost_team : _game_engine_territories_event_territory_lost, &event_data);
			event_data.cause_player_index = player_index;
			event_data.effect_player_index = old_controller_player_index;
			if (game_engine_has_teams())
			{
				if (player_index != NONE)
				{
					event_data.cause_team_index = player_get(player_index)->configuration.team_index;
				}
				event_data.effect_team_index = player_get(old_controller_player_index)->configuration.team_index;
			}
			event_data.territory_index = (short)territory_index;
			game_engine_send_event(&event_data);
		}

		if (!silent && player_index != NONE)
		{
			s_game_engine_event_data event_data;

			game_engine_initialize_event(_game_engine_event_type_territories, game_engine_has_teams() ? _game_engine_territories_event_territory_captured_team : _game_engine_territories_event_territory_captured, &event_data);
			event_data.cause_player_index = player_index;
			if (game_engine_has_teams())
			{
				event_data.cause_team_index = player_get(player_index)->configuration.team_index;
			}
			event_data.territory_index = (short)territory_index;
			game_engine_send_event(&event_data);
		}
	}
}

static long get_territory_controller(long territory_index)
{
	return territories_globals->controller_player_indices[territory_index];
}

static long create_territory_flag(long territory_index, long player_index)
{
	long flag_index = NONE;

	if (territories_globals->netpoint_indices[territory_index] != NONE)
	{
		object_placement_data placement_data;
		long definition_index = game_engine_get_game_object_definition_index(_game_engine_game_object_flag);

		object_placement_data_new(&placement_data, definition_index, NONE, NULL);
		scenario_netpoint_get_position_and_facing(territories_globals->netpoint_indices[territory_index], &placement_data.position, NULL);

		player_datum *controller = player_get(player_index);

		SET_BIT(placement_data.change_color_override_mask, _object_change_color_primary, true);
		SET_BIT(placement_data.change_color_override_mask, _object_change_color_secondary, true);
		SET_BIT(placement_data.change_color_override_mask, _object_change_color_tertiary, true);
		SET_BIT(placement_data.change_color_override_mask, _object_change_color_quaternary, true);
		game_engine_get_change_colors(&controller->configuration.appearance, controller->configuration.team_index, placement_data.change_color_overrides);
		placement_data.emblem_info = controller->configuration.appearance.emblem_info;

		flag_index = object_new(&placement_data);
		if (flag_index != NONE)
		{
			simulation_action_object_create(flag_index);
			game_engine_multiplayer_weapon_register(flag_index, (short)territory_index);
		}
	}

	return flag_index;
}

static void update_territory(long territory_index)
{
	if (territories_globals->netpoint_indices[territory_index] != NONE && territories_globals->controller_player_indices[territory_index] != NONE)
	{
		player_datum *controller = (player_datum *)datum_try_and_get(player_data, territories_globals->controller_player_indices[territory_index]);

		if (controller)
		{
			if (TEST_BIT(controller->flags, _player_left_game_bit))
			{
				set_territory_controller(territory_index, NONE, false);
			}
		}
		else
		{
			set_territory_controller(territory_index, NONE, false);
		}
	}
}

static void update_scoring(void)
{
	bool second_elapsed = game_time_get() % game_tick_rate() == 0;

	match_assert(THIS_FILE, 1183, !game_is_predicted());

	if (game_engine_in_round() && second_elapsed)
	{
		long territory_index;

		for (territory_index = 0; territory_index < territories_globals->territory_count; territory_index++)
		{
			if (territories_globals->netpoint_indices[territory_index] != NONE && territories_globals->controller_player_indices[territory_index] != NONE)
			{
				long player_index = territories_globals->controller_player_indices[territory_index];
				long old_score = player_get_composite_score(player_index);

				game_engine_adjust_player_score(player_index, 1);

				long new_score = player_get_composite_score(player_index);
				if (new_score != old_score)
				{
					game_engine_handle_time_messages(player_index, new_score);
				}
			}
		}
	}
}

void territory_transparent_render_proc(byte *data)
{
	render_submit_render_transparent(data, widgets_render_build_default, territory_opaque_render_proc);
}

static void territory_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long territory_index, s_rendered_geometry const *geometry)
{
	long const ring_point_count = 32;
	real radius = territories_globals->territory_radii[territory_index];
	real_point3d origin;
	real_point2d points[ring_point_count];
	long k;
	real perimeter;
	real_rgb_color color;

	scenario_netpoint_get_position_and_facing(territories_globals->netpoint_indices[territory_index], &origin, NULL);
	for (k = 0; k < ring_point_count / 4; k++)
	{
		real theta = k * (2.0f * _pi) / ring_point_count;
		real sin_angle = sine(theta);
		real cos_angle = cosine(theta);

		set_real_point2d(&points[k], radius * sin_angle + origin.x, radius * cos_angle + origin.y);
		set_real_point2d(&points[k + 8], radius * cos_angle + origin.x, origin.y - radius * sin_angle);
		set_real_point2d(&points[k + 16], origin.x - radius * sin_angle, origin.y - radius * cos_angle);
		set_real_point2d(&points[k + 24], origin.x - radius * cos_angle, radius * sin_angle + origin.y);
	}

	perimeter = distance2d(&points[0], &points[1]) * ring_point_count;
	get_territory_color(player_index_from_user_index(render.user_index), territory_index, &color);
	game_engine_render_ring(shader_index, part_index, level_of_detail, layer_index, pass_index, territory_index, geometry, points, ring_point_count, &origin, radius, perimeter, &color, k_territory_ring_height);
}

static void territories_update_flag_color(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	long territory_index = weapon->weapon.multiplayer_weapon_identifier;

	if (territory_index >= 0 && territory_index < territories_globals->territory_count && territories_globals->controller_player_indices[territory_index] != NONE)
	{
		player_datum *controller = (player_datum *)datum_try_and_get(player_data, territories_globals->controller_player_indices[territory_index]);

		if (controller)
		{
			unsigned long change_color_flags = 0;
			real_rgb_color change_colors[k_object_change_color_count];

			SET_BIT(change_color_flags, _object_change_color_primary, true);
			SET_BIT(change_color_flags, _object_change_color_secondary, true);
			SET_BIT(change_color_flags, _object_change_color_tertiary, true);
			SET_BIT(change_color_flags, _object_change_color_quaternary, true);
			game_engine_get_change_colors(&controller->configuration.appearance, controller->configuration.team_index, change_colors);
			object_set_initial_change_colors(weapon_index, change_color_flags, change_colors);
		}
	}
}
