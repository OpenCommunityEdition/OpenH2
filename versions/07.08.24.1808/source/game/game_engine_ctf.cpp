/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_engine_ctf.h"
#include "game/game_engine_events.h"
#include "game/game_engine_internal.h"
#include "game/game_engine_util.h"
#include "game/game_globals.h"
#include "game/game_results.h"
#include "game/game_time.h"
#include "game/multiplayer_definitions.h"
#include "game/players.h"
#include "interface/new_hud.h"
#include "interface/new_hud_dashlights.h"
#include "interface/new_hud_waypoints.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "items/weapons.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/damage_reporting.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "render/render.h"
#include "render/render_submit.h"
#include "saved_games/game_variant.h"
#include "scenario/scenario.h"
#include "scenario/scenario_definitions.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_engine_ctf.h"
#include "simulation/game_interface/simulation_game_engine_globals.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_weapons.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\game\\game_engine_ctf.cpp"

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

enum
{
	k_maximum_ctf_netpoints = 8
};

/* scenario_netpoint.flags */
enum
{
	_netpoint_multiple_flag_bit = 0,
	_netpoint_single_flag_bit,
	_netpoint_neutral_flag_bit
};

/* s_ctf_globals.flag_weapon_flags */
enum
{
	_ctf_engine_flag_weapon_has_been_touched_bit = 0,
	_ctf_engine_flag_bomb_planted_bit,
	_ctf_engine_flag_contested_bit,
	_ctf_engine_flag_bomb_armed_bit
};

/* s_ctf_globals.helper_flags */
enum
{
	_ctf_helper_suppress_flag_dropped_message_bit = 0
};

/* ---------- types */

struct s_rendered_geometry;

class c_ctf_engine :
	public c_game_engine
{
public:
	virtual long get_type() const;
	virtual bool initialize_for_new_map() const;
	virtual bool validate_team_designator_for_new_map(long team_designator) const;
	virtual void player_activated(long player_index) const;
	virtual void game_starting() const;
	virtual void render(long player_index) const;
	virtual void render_nav_points(long user_index) const;
	virtual void player_update(long player_index) const;
	virtual bool allow_weapon_pickup(long player_index, long weapon_index) const;
	virtual void player_nearby_multiplayer_weapon(long player_index, long weapon_index) const;
	virtual void update() const;
	virtual real get_desired_player_speed(long player_index) const;
	virtual long object_get_emblem_player(long object_index) const;
	virtual void multiplayer_weapon_register(long weapon_index) const;
	virtual void multiplayer_weapon_picked_up(long weapon_index, long unit_index) const;
	virtual void multiplayer_weapon_dropped(long weapon_index, long unit_index) const;
	virtual long get_time_left_in_ticks(long time_left, bool during_update, bool allow_overtime) const;
	virtual long get_primary_team_index() const;
	virtual void player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const;
	virtual long player_killed_player_get_kill_message(long killing_player_index, long dead_player_index, bool friendly_fire) const;
	virtual bool static_spawn_zone_is_valid_for_player(long player_index, s_static_spawn_zone const *spawn_zone) const;
	virtual bool test_flag(long flag) const;
	virtual bool test_trait(long player_index, long trait) const;
	virtual void prepare_for_new_state(long new_state) const;
	virtual long get_player_state_index(long player_index, bool *state_is_overridable) const;
	virtual long get_simulation_entity_type() const;
	virtual void promote_to_simulation_authority() const;
	virtual void build_simulation_baseline(long state_data_size, void *state_data) const;
	virtual void build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const;
	virtual bool apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const;
	virtual long parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event, wchar_t *destination, long available_characters_to_write) const;
};

/* ---------- prototypes */

bool assault(void);
bool side_switch_ctf(void);
bool neutral_flag_ctf(void);
short flag_identifier_to_team_index(short flag_identifier);
static void update_flag(long weapon_index);
static void update_flag_emblem(long weapon_index);
static bool player_is_helping_flag_carrier(long player_index);
static void create_all_flags(void);
static void create_flag(long flag_identifier);
static long get_flag_spawn_netpoint_index(long flag_identifier);
static long create_flag_at_position(real_point3d const *position);
static long assault_find_bomb_placed_post_team_index(long weapon_index);
static void flag_reset(long weapon_index, bool defused);
static void bomb_place_on_enemy_post(long weapon_index, long player_index, long return_netpoint_index);
static long team_index_from_return_netpoint_index(long netpoint_index);
static void player_score(long player_index, long scored_upon_team_index);
static long get_post_in_scoring_range(real_point3d *position, long team_index);
static void ctf_flag_failure(long player_index, bool trying_to_capture);
static bool player_has_flag(long player_index);
static void update_timer_freezability(void);
static void side_switch_ctf_generate_side_event(long audience_player_index);
static void side_switch_ctf_switch_sides(long new_defensive_team_index);
static long ctf_get_initial_defensive_team_index(void);
static void update_flag_color(long weapon_index);
static bool flag_should_exist(long flag_identifier);
static long find_ctf_netpoint(long team_designator, bool spawn, long *alternate_netpoint_index);
static void ctf_determine_arming_zone_data(long team_designator);
static bool ctf_engine_build_goal_nav_point(s_waypoint_arrow_draw_data *arrow_data, real_point3d *position);
static bool ctf_engine_add_flag_nav_point(s_waypoint_arrow_draw_data *arrow_data, long weapon_index, real_rgb_color *color);
static bool ctf_engine_build_flag_nav_point(s_waypoint_arrow_draw_data *arrow_data, long weapon_index, real_rgb_color *color);
static bool ctf_relevant_player_near_flag(long weapon_index, long *player_index);
void assault_transparent_render_proc(byte *data);
static void assault_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long zone_index, s_rendered_geometry const *geometry);
static void draw_disc(long zone_index, real_point3d const *center);
static bool ctf_unit_can_arm_this_tick(long unit_index, long team_index);
static bool ctf_verify_state(void);
static bool ensure_all_flags_exist(void);

/* ---------- globals */

static real const k_sudden_death_seconds = 5.0f;
static real const k_assault_ring_alpha = 0.4f;

s_ctf_globals *ctf_globals;
c_ctf_engine internal_ctf_engine;
c_game_engine *ctf_engine = &internal_ctf_engine;

/* ---------- code */

long c_ctf_engine::get_type() const
{
	return assault() ? _game_engine_type_assault : _game_engine_type_ctf;
}

inline bool assault(void)
{
	return current_game_variant()->game_engine_index == _game_engine_type_assault;
}

bool c_ctf_engine::initialize_for_new_map() const
{
	if (!game_engine_has_teams())
	{
		error(_error_silent, "ctf started up without teams");
	}

	ctf_globals = &game_engine_globals->ctf_globals;
	csmemset(ctf_globals, 0, sizeof(s_ctf_globals));
	ctf_globals->alternate_return_netpoint_indices.set_all(NONE);

	for (long team_designator = 0; team_designator < k_ctf_flag_count; team_designator++)
	{
		long alternate_netpoint_index = NONE;

		ctf_globals->flag_spawn_netpoint_indices[team_designator] = find_ctf_netpoint(team_designator, true, NULL);
		ctf_globals->return_netpoint_indices[team_designator] = find_ctf_netpoint(team_designator, false, &alternate_netpoint_index);
		ctf_globals->alternate_return_netpoint_indices[team_designator] = alternate_netpoint_index;
		ctf_determine_arming_zone_data(team_designator);
	}

	ctf_globals->neutral_flag_spawn_netpoint_index = find_ctf_netpoint(NONE, true, NULL);
	ctf_globals->netpoints_initialized = true;
	ctf_globals->flag_reset_timer.set_all(NONE);
	ctf_globals->player_emblem_for_flag.set_all(NONE);
	ctf_globals->player_that_placed_bomb.set_all(NONE);

	return true;
}

void c_ctf_engine::game_starting() const
{
	if (game_is_authoritative())
	{
		if (side_switch_ctf())
		{
			ctf_globals->defensive_team_index = ctf_get_initial_defensive_team_index();
			simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_defensive_team_bit));
		}

		create_all_flags();
	}
}

inline bool side_switch_ctf(void)
{
	return current_game_variant()->game_engine_variant.ctf.game_type == _ctf_variant_game_type_single_flag;
}

void c_ctf_engine::player_activated(long player_index) const
{
	player_datum *player = player_get(player_index);

	if (game_is_predicted())
	{
		return;
	}

	if (player->configuration.team_index != NONE)
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, assault() ? _game_engine_assault_event_game_start : _game_engine_ctf_event_game_start, &event_data);
		event_data.audience_player_index = player_index;
		game_engine_send_event(&event_data);

		if (side_switch_ctf())
		{
			side_switch_ctf_generate_side_event(player_index);
		}
	}
}

void c_ctf_engine::player_update(long player_index) const
{
	if (game_is_authoritative() && game_engine_in_round())
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			unit_datum *unit = unit_get(player->unit_index);
			long current_weapon_index = unit_get_current_primary_weapon(player->unit_index);

			if (unit->unit.parent_seat_index == NONE &&
				current_weapon_index != NONE &&
				(short)current_weapon_index != NONE &&
				weapon_get_multiplayer_type(current_weapon_index) == _weapon_multiplayer_type_ctf_flag &&
				!game_is_finished())
			{
				weapon_datum *carried_flag = weapon_get(current_weapon_index);
				long flag_identifier = carried_flag->weapon.multiplayer_weapon_identifier;

				if (flag_identifier != NONE)
				{
					if (!current_game_engine()->test_trait(player_index, _game_trait_invisible) && !game_is_predicted())
					{
						game_engine_player_depower_active_camo(player_index);
					}

					if (assault() && !TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_armed_bit))
					{
						if (player->configuration.team_index != NONE)
						{
							if (ctf_unit_can_arm_this_tick(player->unit_index, player->configuration.team_index))
							{
								if (ctf_globals->flag_arming_timer[flag_identifier] == NONE)
								{
									s_game_engine_event_data event_data;

									game_engine_initialize_event(_game_engine_event_type_assault, _game_engine_assault_event_bomb_arming_started, &event_data);
									game_engine_set_event_cause_player_and_team(player_index, &event_data);
									game_engine_send_event(&event_data);
								}

								long arming_ticks = game_tick_rate() * current_game_variant()->game_engine_variant.ctf.bomb_arming_time;

								ctf_globals->flag_arming_timer[flag_identifier] = MIN(ctf_globals->flag_arming_timer[flag_identifier] + 1, arming_ticks);
								if (ctf_globals->flag_arming_timer[flag_identifier] == arming_ticks)
								{
									SET_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_armed_bit, true);
									SET_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit, true);

									s_game_engine_event_data event_data;

									game_engine_initialize_event(_game_engine_event_type_assault, _game_engine_assault_event_bomb_arming_completed, &event_data);
									game_engine_set_event_cause_player_and_team(player_index, &event_data);
									game_engine_send_event(&event_data);
									simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_weapon_flags_bit));
								}
							}
							else
							{
								ctf_globals->flag_arming_timer[flag_identifier] = MAX(ctf_globals->flag_arming_timer[flag_identifier] - 3, NONE);
							}

							simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_arming_timers_bit));
						}
					}
					else
					{
						real_point3d unit_position;

						object_get_origin(player->unit_index, &unit_position);
						long post_netpoint_index = get_post_in_scoring_range(&unit_position, player->configuration.team_index);

						if (post_netpoint_index != NONE)
						{
							bool can_score = true;

							if (TEST_BIT(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_flag_at_home_to_score_bit) &&
								!side_switch_ctf() &&
								!neutral_flag_ctf() &&
								!assault())
							{
								s_multiplayer_weapon_tracker const *home_flag_tracker = game_engine_multiplayer_weapon_get(player->configuration.team_index);

								if (home_flag_tracker)
								{
									can_score = !TEST_BIT(ctf_globals->flag_weapon_flags[player->configuration.team_index], _ctf_engine_flag_weapon_has_been_touched_bit);
								}
								else
								{
									can_score = false;
								}
							}

							if (can_score)
							{
								if (game_is_authoritative())
								{
									if (assault())
									{
										bomb_place_on_enemy_post(current_weapon_index, player_index, post_netpoint_index);
									}
									else
									{
										long scored_upon_team_index = flag_identifier_to_team_index(flag_identifier);

										game_results_insert_score_event(player_index, assault() ? _game_results_event_score_type_bomb : _game_results_event_score_type_flag, flag_identifier);
										player_score(player_index, scored_upon_team_index);
										flag_reset(current_weapon_index, false);
									}
								}
							}
							else
							{
								ctf_flag_failure(player_index, true);
							}
						}
					}
				}
			}
		}
	}
}

inline bool neutral_flag_ctf(void)
{
	return current_game_variant()->game_engine_variant.ctf.game_type == _ctf_variant_game_type_neutral_flag;
}

inline short flag_identifier_to_team_index(short flag_identifier)
{
	return flag_identifier == k_neutral_ctf_flag_identifier ? NONE : flag_identifier;
}

void c_ctf_engine::update() const
{
	if (game_engine_in_round())
	{
		if (!game_is_predicted() && !ctf_verify_state())
		{
			error(_error_category_multiplayer, _error_silent, "ctf_verify_state had to make changes!");
		}

		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get(flag_identifier);

			if (flag_tracker)
			{
				update_flag(flag_tracker->weapon_index);
			}
		}

		if (!game_is_predicted())
		{
			update_timer_freezability();
		}

		if (!game_is_predicted() &&
			side_switch_ctf() &&
			ctf_globals->defensive_team_index >= 0 &&
			ctf_globals->defensive_team_index < k_maximum_multiplayer_teams &&
			!game_engine_is_team_active(ctf_globals->defensive_team_index))
		{
			game_engine_end_round_with_winner(NONE, false);
		}
	}
}

static void update_flag(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	long flag_identifier = weapon->weapon.multiplayer_weapon_identifier;
	unsigned long flag_reset_time = current_game_variant()->game_engine_variant.ctf.flag_reset_time;

	if (flag_identifier != NONE)
	{
		s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get(flag_identifier);

		match_assert(THIS_FILE, 520, weapon_get_multiplayer_type(weapon_index)==_weapon_multiplayer_type_ctf_flag);

		flag_reset_time = MAX(flag_reset_time, 5);

		if (!game_is_predicted() && flag_identifier >= 0 && flag_identifier < k_ctf_flag_count && flag_tracker)
		{
			bool carried = flag_tracker->owner_player_index != NONE;
			bool at_home = !TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit);
			bool contested = false;
			bool armed = assault() && TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_armed_bit);
			long player_index = NONE;

			if (carried)
			{
				game_results_insert_carry_event(flag_tracker->owner_player_index, assault() ? _game_results_event_carry_type_bomb : _game_results_event_carry_type_flag, flag_tracker->multiplayer_weapon_identifier);
			}

			if (carried || at_home)
			{
				if (ctf_globals->flag_reset_timer[flag_identifier] != NONE)
				{
					error(_error_category_multiplayer, _error_silent, "###WARNING: flag timer should have been NONE but wasn't!");
					ctf_globals->flag_reset_timer[flag_identifier] = NONE;
					simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_reset_timers_bit));
				}
			}

			if ((!assault() || !at_home) && ctf_relevant_player_near_flag(weapon_index, &player_index))
			{
				long contested_ticks = 4 * game_tick_rate();

				if (!TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_contested_bit) && ctf_globals->touch_return_timer[flag_identifier] > contested_ticks)
				{
					s_game_engine_event_data event_data;

					game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, assault() ? _game_engine_assault_event_bomb_contested : _game_engine_ctf_event_flag_contested, &event_data);
					event_data.effect_team_index = flag_identifier_to_team_index(flag_identifier);
					game_engine_set_event_cause_player_and_team(player_index, &event_data);
					game_engine_send_event(&event_data);
				}

				SET_FLAG(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_contested_bit, true);
				contested = true;
				ctf_globals->touch_return_timer[flag_identifier] = 0;
				simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_weapon_flags_bit));
			}
			else
			{
				if (!at_home && !carried)
				{
					ctf_globals->touch_return_timer[flag_identifier]++;
				}
				else
				{
					ctf_globals->touch_return_timer[flag_identifier] = 0;
				}

				SET_FLAG(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_contested_bit, false);
				simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_weapon_flags_bit));
			}

			if (ctf_globals->flag_reset_timer[flag_identifier] != NONE)
			{
				if (!(assault() && armed) && contested)
				{
					/* a contested flag holds its reset timer, unless it is an armed bomb */
				}
				else
				{
					ctf_globals->timeout_return_second_counter[flag_identifier] = _tmpl_PIN<long>(ctf_globals->timeout_return_second_counter[flag_identifier] - 1, 0, game_seconds_integer_to_ticks(1));

					if (ctf_globals->timeout_return_second_counter[flag_identifier] == 0)
					{
						ctf_globals->flag_reset_timer[flag_identifier] = PIN(ctf_globals->flag_reset_timer[flag_identifier] - 1, 0, flag_reset_time);
						simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_reset_timers_bit));

						if (ctf_globals->flag_reset_timer[flag_identifier] == 0)
						{
							if (!carried && weapon->object.flags.test(_object_connected_to_map_bit))
							{
								if ((!assault() || !TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_planted_bit)) && TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit))
								{
									s_game_engine_event_data event_data;

									game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, assault() ? _game_engine_assault_event_bomb_returned_by_timeout : _game_engine_ctf_event_flag_returned_by_timeout, &event_data);
									event_data.effect_team_index = flag_identifier_to_team_index(flag_identifier);
									game_engine_send_event(&event_data);
								}

								flag_reset(weapon_index, false);
							}
							else
							{
								ctf_globals->timeout_return_second_counter[flag_identifier] = game_seconds_integer_to_ticks(1);
							}
						}
						else
						{
							ctf_globals->timeout_return_second_counter[flag_identifier] = game_seconds_integer_to_ticks(1);
						}
					}
				}
			}

			if (game_engine_game_object_has_fallen_too_far(weapon_index))
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, assault() ? _game_engine_assault_event_bomb_returned_by_timeout : _game_engine_ctf_event_flag_returned_by_timeout, &event_data);
				event_data.effect_team_index = flag_identifier_to_team_index(flag_identifier);
				game_engine_send_event(&event_data);
				flag_reset(weapon_index, false);
			}

			update_flag_emblem(weapon_index);
		}

		if (!assault())
		{
			if (flag_tracker)
			{
				bool carried = flag_tracker->owner_player_index != NONE;
				bool dropped = !carried && TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit);

				for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
				{
					long player_index = player_index_from_user_index(user_index);

					if (player_index != NONE)
					{
						player_datum *player = player_get(player_index);

						if (player->configuration.team_index == flag_identifier)
						{
							if (carried)
							{
								new_hud_pulse_dashlight(user_index, _hud_dashlight_flag_taken, 1, _hud_dashlight_flag_dropped);
							}

							if (dropped)
							{
								new_hud_pulse_dashlight(user_index, _hud_dashlight_flag_dropped, 1, _hud_dashlight_flag_taken);
							}
						}
					}
				}
			}
		}
		else
		{
			bool planted = TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_planted_bit);

			if (planted)
			{
				long post_team_index = assault_find_bomb_placed_post_team_index(weapon_index);

				if (post_team_index != NONE)
				{
					for (long user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
					{
						long player_index = player_index_from_user_index(user_index);

						if (player_index != NONE)
						{
							player_datum *player = player_get(player_index);

							if (player->configuration.team_index == post_team_index)
							{
								new_hud_pulse_dashlight(user_index, _hud_dashlight_bomb_planted, 1, NONE);
							}
						}
					}
				}
			}
		}
	}
}

static void update_flag_emblem(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	long flag_identifier = weapon->weapon.multiplayer_weapon_identifier;
	long best_player_index = NONE;
	long best_player_kills = LONG_MIN;
	c_player_in_game_iterator player_iterator;

	player_iterator.begin();
	while (player_iterator.next())
	{
		if (flag_identifier == k_neutral_ctf_flag_identifier || player_iterator.get_datum()->configuration.team_index == flag_identifier)
		{
			long player_kills = game_engine_get_player_kills(player_iterator.get_index());

			if (player_kills > best_player_kills)
			{
				best_player_index = player_iterator.get_index();
				best_player_kills = player_kills;
			}
		}
	}

	if (flag_identifier >= 0 && flag_identifier < k_ctf_flag_count)
	{
		ctf_globals->player_emblem_for_flag[flag_identifier] = best_player_index;
	}
}

real c_ctf_engine::get_desired_player_speed(long player_index) const
{
	bool carrying = player_has_flag(player_index);
	real speed = 1.0f;

	match_assert(THIS_FILE, 792, !game_is_predicted());

	if (carrying)
	{
		switch (current_game_variant()->game_engine_variant.ctf.speed_with_flag)
		{
		default:
			speed = 0.75f;
			break;
		case _ctf_speed_with_flag_normal:
			speed = 1.0f;
			break;
		case _ctf_speed_with_flag_fast:
			speed = 1.25f;
			break;
		}
	}

	return speed;
}

long c_ctf_engine::object_get_emblem_player(long object_index) const
{
	long player_index = NONE;
	object_datum *flag_object = object_get(object_index);

	if (TEST_BIT(_object_mask_weapon, flag_object->object.object_identifier.get_type()))
	{
		weapon_datum *weapon = (weapon_datum *)flag_object;

		if (weapon->weapon.multiplayer_weapon_identifier >= 0 && weapon->weapon.multiplayer_weapon_identifier < k_ctf_flag_count)
		{
			player_index = ctf_globals->player_emblem_for_flag[weapon->weapon.multiplayer_weapon_identifier];
		}
	}

	return player_index;
}

void c_ctf_engine::player_killed_player(long killing_player_index, long dead_player_index, bool friendly_fire, long kill_announcement) const
{
	if (killing_player_index != NONE &&
		dead_player_index != NONE &&
		!friendly_fire &&
		game_engine_get_carried_multiplayer_weapon_index(dead_player_index, _weapon_multiplayer_type_ctf_flag) != NONE)
	{
		player_datum *killing_player = player_get(killing_player_index);
		long killing_player_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(killing_player_index);

		if (assault())
		{
			game_results_statistic_increment(killing_player_absolute_index, killing_player->configuration.team_index, _game_results_statistic_ctf_bomb_carrier_kills, 1);
			game_results_medal_increment(killing_player_absolute_index, _game_results_medal_ctf_bomb_carrier_kill, 1);
		}
		else
		{
			game_results_statistic_increment(killing_player_absolute_index, killing_player->configuration.team_index, _game_results_statistic_ctf_flag_carrier_kills, 1);
			game_results_medal_increment(killing_player_absolute_index, _game_results_medal_ctf_flag_carrier_kill, 1);
		}
	}
}

long c_ctf_engine::player_killed_player_get_kill_message(long killing_player_index, long dead_player_index, bool friendly_fire) const
{
	long event_index = NONE;

	if (killing_player_index != NONE &&
		dead_player_index != NONE &&
		!friendly_fire &&
		game_engine_get_carried_multiplayer_weapon_index(dead_player_index, _weapon_multiplayer_type_ctf_flag) != NONE)
	{
		event_index = assault() ? _game_engine_general_event_kill_bomb_carrier : _game_engine_general_event_kill_flag_carrier;
	}

	return event_index;
}

void c_ctf_engine::multiplayer_weapon_register(long weapon_index) const
{
	update_flag_color(weapon_index);
}

void c_ctf_engine::multiplayer_weapon_picked_up(long weapon_index, long unit_index) const
{
	if (!game_is_predicted() && weapon_get_multiplayer_type(weapon_index) == _weapon_multiplayer_type_ctf_flag)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		unit_datum *unit = unit_get(unit_index);
		long flag_identifier = weapon->weapon.multiplayer_weapon_identifier;

		if (flag_identifier != NONE)
		{
			if (unit->unit.player_index != NONE)
			{
				player_datum *player = player_get(unit->unit.player_index);

				if (TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit))
				{
				}
				else
				{
					if (!assault())
					{
						long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index);

						game_results_statistic_increment(absolute_player_index, player->configuration.team_index, _game_results_statistic_ctf_flag_grabs, 1);
						game_results_medal_increment(absolute_player_index, _game_results_medal_ctf_flag_grab, 1);
					}
					else
					{
						long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(unit->unit.player_index);

						game_results_statistic_increment(absolute_player_index, player->configuration.team_index, _game_results_statistic_ctf_bomb_grabs, 1);
					}

					if (assault())
					{
					}
				}
			}

			SET_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit, true);
			SET_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_planted_bit, false);
			simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_weapon_flags_bit));

			if (flag_identifier >= 0 && flag_identifier < k_ctf_flag_count)
			{
				ctf_globals->flag_reset_timer[flag_identifier] = NONE;
				ctf_globals->timeout_return_second_counter[flag_identifier] = 0;
				simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_reset_timers_bit));
			}

			if (unit->unit.player_index != NONE && flag_identifier >= 0 && flag_identifier < k_ctf_flag_count)
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, assault() ? _game_engine_assault_event_bomb_taken : _game_engine_ctf_event_flag_taken, &event_data);
				game_engine_set_event_cause_player_and_team(unit->unit.player_index, &event_data);
				event_data.effect_team_index = flag_identifier_to_team_index(flag_identifier);
				game_engine_send_event(&event_data);
			}
		}
	}
}

void c_ctf_engine::multiplayer_weapon_dropped(long weapon_index, long unit_index) const
{
	if (!game_is_predicted() && weapon_get_multiplayer_type(weapon_index) == _weapon_multiplayer_type_ctf_flag)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		long flag_identifier = weapon->weapon.multiplayer_weapon_identifier;

		if (flag_identifier >= 0 && flag_identifier < k_ctf_flag_count)
		{
			unit_datum *unit = unit_get(unit_index);

			if (TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit))
			{
				ctf_globals->flag_reset_timer[flag_identifier] = current_game_variant()->game_engine_variant.ctf.flag_reset_time;
				ctf_globals->timeout_return_second_counter[flag_identifier] = game_seconds_integer_to_ticks(1);
			}
			else
			{
				ctf_globals->flag_reset_timer[flag_identifier] = NONE;
				ctf_globals->timeout_return_second_counter[flag_identifier] = 0;
			}
			simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_reset_timers_bit));

			if (assault())
			{
				if (TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit))
				{
					if (!TEST_BIT(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_sticky_arming_bit))
					{
						ctf_globals->flag_arming_timer[flag_identifier] = NONE;
					}
				}
				else
				{
					ctf_globals->flag_arming_timer[flag_identifier] = NONE;
				}
				simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_arming_timers_bit));
			}

			if (unit->unit.player_index != NONE && !TEST_BIT(ctf_globals->helper_flags, _ctf_helper_suppress_flag_dropped_message_bit))
			{
				s_game_engine_event_data event_data;

				game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, assault() ? _game_engine_assault_event_bomb_dropped : _game_engine_ctf_event_flag_dropped, &event_data);
				game_engine_set_event_cause_player_and_team(unit->unit.player_index, &event_data);
				event_data.effect_team_index = flag_identifier_to_team_index(flag_identifier);
				game_engine_send_event(&event_data);
			}
		}
	}
}

long c_ctf_engine::get_time_left_in_ticks(long time_left, bool during_update, bool allow_overtime) const
{
	if (game_ticks_to_seconds((real)time_left) <= k_sudden_death_seconds)
	{
		if (during_update && allow_overtime && TEST_BIT(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_sudden_death_bit))
		{
			if (ctf_globals->timer_frozen)
			{
				ctf_globals->sudden_death_ticks = game_seconds_to_ticks_round(k_sudden_death_seconds);
			}
			else
			{
				ctf_globals->sudden_death_ticks--;
			}
		}
		else if (during_update)
		{
			ctf_globals->sudden_death_ticks = 0;
		}

		time_left = MAX(time_left, ctf_globals->sudden_death_ticks);
	}

	return time_left;
}

long c_ctf_engine::get_primary_team_index() const
{
	long team_index = NONE;

	if (TEST_BIT(global_scenario_get()->flags, _scenario_symmetrical_multiplayer_map_bit))
	{
		team_index = game_engine_next_active_team(NONE);
	}
	else
	{
		team_index = ctf_globals->defensive_team_index;
	}

	return team_index;
}

bool c_ctf_engine::static_spawn_zone_is_valid_for_player(long player_index, s_static_spawn_zone const *spawn_zone) const
{
	bool valid = true;

	/* an original bug: && binds before ||, so in both tests the "home" bit is looked at in capture the flag and in assault alike */
	if (TEST_BIT(spawn_zone->data.flags, _static_spawn_zone_disabled_if_flag_home_bit) || TEST_BIT(spawn_zone->data.flags, _static_spawn_zone_disabled_if_flag_away_bit) && !assault())
	{
		player_datum *player = player_get(player_index);
		long flag_identifier = side_switch_ctf() ? ctf_globals->defensive_team_index : player->configuration.team_index;
		s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get(flag_identifier);

		if (flag_tracker)
		{
			bool at_home = !TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit);

			if (TEST_BIT(spawn_zone->data.flags, _static_spawn_zone_disabled_if_flag_home_bit) && at_home ||
				TEST_BIT(spawn_zone->data.flags, _static_spawn_zone_disabled_if_flag_away_bit) && !at_home)
			{
				valid = false;
			}
		}
	}
	else if (TEST_BIT(spawn_zone->data.flags, _static_spawn_zone_disabled_if_bomb_home_bit) || TEST_BIT(spawn_zone->data.flags, _static_spawn_zone_disabled_if_bomb_away_bit) && assault())
	{
		player_datum *player = player_get(player_index);
		/* an original bug: with one bomb it belongs to the other team, so no tracker is found and the zone stays valid */
		long flag_identifier = side_switch_ctf() ? ctf_globals->defensive_team_index : player->configuration.team_index;
		s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get(flag_identifier);

		if (flag_tracker)
		{
			bool at_home = !TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit);

			if (TEST_BIT(spawn_zone->data.flags, _static_spawn_zone_disabled_if_bomb_home_bit) && at_home ||
				TEST_BIT(spawn_zone->data.flags, _static_spawn_zone_disabled_if_bomb_away_bit) && !at_home)
			{
				valid = false;
			}
		}
	}

	return valid;
}

long c_ctf_engine::parse_multiplayer_string_token(wchar_t const *token, long token_length, s_game_engine_event_data const *event, wchar_t *destination, long available_characters_to_write) const
{
	long characters_written = 0;

	return characters_written;
}

bool c_ctf_engine::allow_weapon_pickup(long player_index, long weapon_index) const
{
	bool can_pick_up = true;

	if (!game_engine_in_round())
	{
		can_pick_up = false;
	}

	if (can_pick_up && player_index != NONE && weapon_index != NONE)
	{
		player_datum *player = player_get(player_index);
		weapon_datum *weapon = weapon_get(weapon_index);
		long flag_identifier = weapon->weapon.multiplayer_weapon_identifier;

		if (weapon_get_multiplayer_type(weapon_index) == _weapon_multiplayer_type_ctf_flag && flag_identifier != NONE)
		{
			if (assault() && TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_planted_bit))
			{
				can_pick_up = false;
			}
			else if (flag_identifier == k_neutral_ctf_flag_identifier)
			{
			}
			else if (!assault() && flag_identifier == player->configuration.team_index || assault() && flag_identifier != player->configuration.team_index)
			{
				can_pick_up = false;
			}
		}
	}

	return can_pick_up;
}

void c_ctf_engine::player_nearby_multiplayer_weapon(long player_index, long weapon_index) const
{
	weapon_datum *weapon = weapon_get(weapon_index);
	player_datum *player = player_get(player_index);
	long flag_identifier = weapon->weapon.multiplayer_weapon_identifier;

	if (flag_identifier != NONE)
	{
		if (flag_identifier == k_neutral_ctf_flag_identifier)
		{
		}
		else if (!assault() && flag_identifier == player->configuration.team_index || assault() && flag_identifier != player->configuration.team_index)
		{
			if (TEST_BIT(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_flag_may_be_returned_bit))
			{
				if (!game_is_predicted() && !game_is_finished() && TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit))
				{
					long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

					if (assault())
					{
						game_results_statistic_increment(absolute_player_index, player->configuration.team_index, _game_results_statistic_ctf_bomb_returns, 1);
					}
					else
					{
						game_results_statistic_increment(absolute_player_index, player->configuration.team_index, _game_results_statistic_ctf_flag_returns, 1);
						game_results_medal_increment(absolute_player_index, _game_results_medal_ctf_flag_returned, 1);
					}

					s_game_engine_event_data event_data;

					game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, assault() ? _game_engine_assault_event_bomb_returned_by_player : _game_engine_ctf_event_flag_returned_by_player, &event_data);
					game_engine_set_event_cause_player_and_team(player_index, &event_data);
					event_data.effect_team_index = flag_identifier_to_team_index(flag_identifier);
					game_engine_send_event(&event_data);
					flag_reset(weapon_index, false);
				}
			}
			else if (TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit))
			{
				ctf_flag_failure(player_index, false);
			}
		}
	}
}

void c_ctf_engine::render(long player_index) const
{
	if (assault())
	{
		player_datum *player = player_get(player_index);
		bool draw_arming_zones = false;
		long team_designator;

		if (neutral_flag_ctf())
		{
			draw_arming_zones = true;
		}
		else if (player->configuration.team_index != NONE)
		{
			s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get(player->configuration.team_index);

			if (flag_tracker && flag_tracker->weapon_index != NONE)
			{
				draw_arming_zones = true;
			}
		}

		if (draw_arming_zones)
		{
			for (team_designator = 0; team_designator < k_ctf_flag_count; team_designator++)
			{
				short team_index = game_engine_team_designator_to_team_index(team_designator);

				if (team_index != NONE && team_index != player->configuration.team_index && game_engine_is_team_active(team_index))
				{
					real_point3d position;

					if (ctf_globals->return_netpoint_indices[team_designator] != NONE)
					{
						scenario_netpoint_get_position_and_facing(ctf_globals->return_netpoint_indices[team_designator], &position, NULL);
						draw_disc(team_designator, &position);
					}

					if (ctf_globals->alternate_return_netpoint_indices[team_designator] != NONE)
					{
						scenario_netpoint_get_position_and_facing(ctf_globals->alternate_return_netpoint_indices[team_designator], &position, NULL);
						draw_disc(NONE - team_designator, &position);
					}
				}
			}
		}
	}
}

void c_ctf_engine::render_nav_points(long user_index) const
{
	long team_index;
	long player_index = player_index_from_user_index(user_index);
	player_datum *player = player_get(player_index);
	bool render_our_goal_nav_points = false;
	bool render_opponent_goal_nav_points = false;
	bool render_defensive_team_goal_nav_points = false;

	if (assault())
	{
		if (player_has_flag(player_index) || player_is_helping_flag_carrier(player_index))
		{
			if (side_switch_ctf())
			{
				render_defensive_team_goal_nav_points = true;
			}
			else
			{
				render_opponent_goal_nav_points = true;
			}
		}
	}
	else if (player_has_flag(player_index) || player_is_helping_flag_carrier(player_index))
	{
		render_our_goal_nav_points = true;
	}

	if (neutral_flag_ctf())
	{
		s_multiplayer_weapon_tracker const *neutral_flag_tracker = game_engine_multiplayer_weapon_get(k_neutral_ctf_flag_identifier);

		if (neutral_flag_tracker)
		{
			bool flag_home = !TEST_BIT(ctf_globals->flag_weapon_flags[k_neutral_ctf_flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit);
			bool flag_carried = neutral_flag_tracker->owner_player_index != NONE;
			bool flag_dropped = !flag_home && !flag_carried;
			bool carried_by_teammate = false;
			bool bomb_arming = false;
			bool bomb_armed = false;
			bool draw_nav_point = false;
			real_rgb_color color = *global_real_rgb_grey;

			if (flag_carried && player_get(neutral_flag_tracker->owner_player_index)->configuration.team_index == player->configuration.team_index)
			{
				carried_by_teammate = true;
			}

			if (assault())
			{
				if (TEST_BIT(ctf_globals->flag_weapon_flags[k_neutral_ctf_flag_identifier], _ctf_engine_flag_bomb_armed_bit))
				{
					bomb_armed = true;
				}
				else if (ctf_globals->flag_arming_timer[k_neutral_ctf_flag_identifier] > 0)
				{
					bomb_arming = true;
				}
			}

			if (flag_carried && carried_by_teammate)
			{
			}
			else if (assault())
			{
				if (flag_home || flag_dropped)
				{
					draw_nav_point = current_game_variant()->game_engine_variant.ctf.waypoint_to_own_flag != _ctf_waypoint_to_own_flag_off;
				}
				else if (flag_carried && !carried_by_teammate)
				{
					switch (current_game_variant()->game_engine_variant.ctf.waypoint_to_own_flag)
					{
					case _ctf_waypoint_to_own_flag_when_dropped:
						draw_nav_point = true;
						break;
					case _ctf_waypoint_to_own_flag_when_away:
						draw_nav_point = bomb_armed;
						break;
					}
				}
			}
			else
			{
				if (flag_home || flag_dropped)
				{
					draw_nav_point = current_game_variant()->game_engine_variant.ctf.waypoint_to_own_flag != _ctf_waypoint_to_own_flag_off;
				}
				else if (flag_carried && !carried_by_teammate)
				{
					switch (current_game_variant()->game_engine_variant.ctf.waypoint_to_own_flag)
					{
					case _ctf_waypoint_to_own_flag_always:
						draw_nav_point = true;
						break;
					case _ctf_waypoint_to_own_flag_when_away:
						draw_nav_point = true;
						break;
					}
				}
			}

			if (draw_nav_point)
			{
				s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get(k_neutral_ctf_flag_identifier);
				s_waypoint_arrow_draw_data arrow_data;

				if (!flag_tracker)
				{
				}
				else if (flag_tracker->owner_player_index != NONE && player_get(flag_tracker->owner_player_index)->configuration.team_index == player->configuration.team_index)
				{
				}
				else if (ctf_engine_build_flag_nav_point(&arrow_data, flag_tracker->weapon_index, &color))
				{
					draw_waypoint_group(&arrow_data);
				}
			}
		}
	}

	for (team_index = 0; team_index < k_maximum_multiplayer_teams; team_index++)
	{
		if (game_engine_is_team_active(team_index))
		{
			s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get(team_index);

			if (team_index == player->configuration.team_index && render_our_goal_nav_points ||
				team_index != player->configuration.team_index && render_opponent_goal_nav_points ||
				team_index == ctf_globals->defensive_team_index && render_defensive_team_goal_nav_points)
			{
				long team_designator = game_engine_team_index_to_team_designator(team_index);

				if (team_designator != NONE)
				{
					for (long goal_index = 0; goal_index < 2; goal_index++)
					{
						long netpoint_index = goal_index == 0 ? ctf_globals->return_netpoint_indices[team_designator] : ctf_globals->alternate_return_netpoint_indices[team_designator];

						if (netpoint_index != NONE)
						{
							real_point3d position;
							s_waypoint_arrow_draw_data arrow_data;

							scenario_netpoint_get_position_and_facing(netpoint_index, &position, NULL);
							if (ctf_engine_build_goal_nav_point(&arrow_data, &position))
							{
								draw_waypoint_group(&arrow_data);
							}
						}
					}
				}
			}

			if (flag_tracker)
			{
				bool flag_home = !TEST_BIT(ctf_globals->flag_weapon_flags[team_index], _ctf_engine_flag_weapon_has_been_touched_bit);
				bool flag_carried = flag_tracker->owner_player_index != NONE;
				bool flag_dropped = !flag_home && !flag_carried;
				bool carried_by_teammate = false;
				bool bomb_arming = false;
				bool bomb_armed = false;
				bool draw_nav_point = false;
				real_rgb_color color;
				s_waypoint_arrow_draw_data arrow_data;

				game_engine_get_team_color(team_index, &color);
				if (flag_carried && player_get(flag_tracker->owner_player_index)->configuration.team_index == player->configuration.team_index)
				{
					carried_by_teammate = true;
				}

				if (assault())
				{
					if (TEST_BIT(ctf_globals->flag_weapon_flags[team_index], _ctf_engine_flag_bomb_armed_bit))
					{
						bomb_armed = true;
					}
					else if (ctf_globals->flag_arming_timer[team_index] > 0)
					{
						bomb_arming = true;
					}
				}

				if (flag_carried && carried_by_teammate)
				{
				}
				else if (assault())
				{
					if (team_index == player->configuration.team_index)
					{
						draw_nav_point = true;
					}
					else
					{
						switch (current_game_variant()->game_engine_variant.ctf.waypoint_to_own_flag)
						{
						case _ctf_waypoint_to_own_flag_when_dropped:
							draw_nav_point = true;
							break;
						case _ctf_waypoint_to_own_flag_always:
							if (flag_dropped)
							{
								draw_nav_point = true;
							}
							break;
						case _ctf_waypoint_to_own_flag_when_away:
							draw_nav_point = bomb_armed;
							break;
						}
					}
				}
				else
				{
					if (team_index == player->configuration.team_index)
					{
						switch (current_game_variant()->game_engine_variant.ctf.waypoint_to_own_flag)
						{
						case _ctf_waypoint_to_own_flag_when_dropped:
							draw_nav_point = flag_dropped;
							break;
						case _ctf_waypoint_to_own_flag_always:
							draw_nav_point = true;
							break;
						case _ctf_waypoint_to_own_flag_when_away:
							draw_nav_point = !flag_home;
							break;
						}
					}
					else
					{
						draw_nav_point = true;
					}
				}

				if (draw_nav_point && ctf_engine_build_flag_nav_point(&arrow_data, flag_tracker->weapon_index, &color))
				{
					draw_waypoint_group(&arrow_data);
				}
			}
		}
	}

	if (player_index != NONE)
	{
		player_datum *local_player = player_get(player_index);

		if (local_player->unit_index != NONE)
		{
			c_player_in_game_iterator iterator;

			iterator.begin();
			while (iterator.next())
			{
				player_datum *other_player = iterator.get_datum();
				s_waypoint_arrow_draw_data arrow_data;

				if (iterator.get_index() != player_index &&
					!game_engine_team_is_enemy(other_player->configuration.team_index, local_player->configuration.team_index) &&
					game_engine_build_player_nav_point(iterator.get_index(), &arrow_data))
				{
					long weapon_index = game_engine_get_carried_multiplayer_weapon_index(iterator.get_index(), _weapon_multiplayer_type_ctf_flag);

					if (weapon_index != NONE)
					{
						weapon_datum *weapon = weapon_get(weapon_index);
						long flag_identifier = weapon->weapon.multiplayer_weapon_identifier;

						if (flag_identifier != NONE)
						{
							real_rgb_color color = *default_hud_color(::render.user_index);

							if (flag_identifier == k_neutral_ctf_flag_identifier)
							{
								color = *global_real_rgb_grey;
							}
							else
							{
								game_engine_get_team_color(flag_identifier, &color);
							}
							ctf_engine_add_flag_nav_point(&arrow_data, weapon_index, &color);
						}
					}
					draw_waypoint_group(&arrow_data);
				}
			}
		}
	}
}

static bool player_is_helping_flag_carrier(long player_index)
{
	player_datum *player = player_get(player_index);
	bool helping_flag_carrier = false;

	if (player->unit_index != NONE)
	{
		long top_level_object = object_get_ultimate_parent(player->unit_index);

		if (top_level_object != player->unit_index)
		{
			c_player_with_unit_iterator player_iterator;

			player_iterator.begin();
			while (player_iterator.next())
			{
				if (player_iterator.get_index() != player_index &&
					player_iterator.get_datum()->configuration.team_index == player->configuration.team_index &&
					game_engine_get_carried_multiplayer_weapon_index(player_iterator.get_index(), _weapon_multiplayer_type_ctf_flag) != NONE &&
					player_iterator.get_datum()->unit_index != NONE &&
					object_get_ultimate_parent(player_iterator.get_datum()->unit_index) == top_level_object)
				{
					helping_flag_carrier = true;
				}
			}
		}
	}

	return helping_flag_carrier;
}

void c_ctf_engine::prepare_for_new_state(long new_state) const
{
	if (new_state == _game_engine_state_in_round)
	{
		long new_defensive_team_index = game_engine_next_active_team(ctf_globals->defensive_team_index);

		if (ctf_globals->defensive_team_index != NONE && new_defensive_team_index == NONE)
		{
			new_defensive_team_index = ctf_globals->defensive_team_index;
		}

		side_switch_ctf_switch_sides(new_defensive_team_index);
	}
}

bool c_ctf_engine::test_flag(long flag) const
{
	bool flag_value = false;

	switch (flag)
	{
	case _game_engine_spawn_point_obeys_teams_bit:
		flag_value = true;
		break;
	}

	return flag_value;
}

bool c_ctf_engine::test_trait(long player_index, long trait) const
{
	bool result = false;

	if (player_has_flag(player_index))
	{
		if (trait == _game_trait_extra_damage)
		{
			result = current_game_variant()->game_engine_variant.ctf.flag_hit_damage == _game_variant_hit_damage_massive;
		}

		if (trait == _game_trait_damage_resistant)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_carrier_damage_resistant_bit);
		}

		if (trait == _game_trait_invisible)
		{
			result = TEST_BIT(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_carrier_invisible_bit);
		}
	}
	else
	{
		result = c_game_engine::test_trait(player_index, trait);
	}

	return result;
}

bool c_ctf_engine::validate_team_designator_for_new_map(long team_designator) const
{
	match_assert(THIS_FILE, 1808, ctf_globals->netpoints_initialized);

	bool valid = ctf_globals->flag_spawn_netpoint_indices[team_designator] != NONE || ctf_globals->return_netpoint_indices[team_designator] != NONE;

	return valid;
}

long c_ctf_engine::get_player_state_index(long player_index, bool *state_is_overridable) const
{
	player_datum *player = player_get(player_index);
	long state_index = NONE;

	*state_is_overridable = true;
	if (player->configuration.team_index != NONE &&
		state_index == NONE &&
		game_engine_get_carried_multiplayer_weapon_index(player_index, _weapon_multiplayer_type_ctf_flag) != NONE)
	{
		state_index = assault() ? _game_engine_status_you_have_bomb : _game_engine_status_you_have_flag;
	}

	return state_index;
}

real ctf_bomb_get_arming_theta(long weapon_index)
{
	weapon_datum *weapon = weapon_get(weapon_index);
	long flag_identifier = weapon->weapon.multiplayer_weapon_identifier;
	real theta = 0.0f;
	real arming_time = (real)(current_game_variant()->game_engine_variant.ctf.bomb_arming_time == 0 ? 1 : current_game_variant()->game_engine_variant.ctf.bomb_arming_time);

	if (flag_identifier != NONE)
	{
		if (TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_armed_bit))
		{
			theta = 1.0f;
		}
		else
		{
			theta = game_ticks_to_seconds((real)MAX(ctf_globals->flag_arming_timer[flag_identifier], 0)) / arming_time;
		}
	}

	return theta;
}

static void create_all_flags(void)
{
	for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
	{
		if (flag_should_exist(flag_identifier))
		{
			create_flag(flag_identifier);
		}
	}
}

static void create_flag(long flag_identifier)
{
	match_assert(THIS_FILE, 1963, !game_is_predicted());
	match_assert(THIS_FILE, 1964, flag_identifier==k_neutral_ctf_flag_identifier || game_engine_is_team_valid(flag_identifier));

	ctf_globals->flag_arming_timer[flag_identifier] = NONE;
	simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_arming_timers_bit));
	ctf_globals->flag_reset_timer[flag_identifier] = NONE;
	ctf_globals->timeout_return_second_counter[flag_identifier] = 0;
	simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_reset_timers_bit));
	ctf_globals->flag_weapon_flags[flag_identifier] = 0;
	simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_weapon_flags_bit));

	long netpoint_index = get_flag_spawn_netpoint_index(flag_identifier);

	if (netpoint_index != NONE)
	{
		real_point3d flag_position;

		scenario_netpoint_get_position_and_facing(netpoint_index, &flag_position, NULL);

		long weapon_index = create_flag_at_position(&flag_position);

		if (weapon_index != NONE)
		{
			game_engine_multiplayer_weapon_register(weapon_index, flag_identifier);
		}
		else
		{
			error(_error_silent, "failed to create flag #%d, out of objects", flag_identifier);
		}
	}
	else
	{
		error(_error_silent, "failed to create flag #%d, no netpoint found", flag_identifier);
	}
}

static long get_flag_spawn_netpoint_index(long flag_identifier)
{
	long netpoint_index = NONE;

	if (flag_identifier == k_neutral_ctf_flag_identifier)
	{
		netpoint_index = ctf_globals->neutral_flag_spawn_netpoint_index;
	}
	else if (flag_identifier >= 0 && flag_identifier < k_maximum_multiplayer_teams)
	{
		long team_designator = game_engine_team_index_to_team_designator(flag_identifier);

		if (team_designator != NONE)
		{
			netpoint_index = ctf_globals->flag_spawn_netpoint_indices[team_designator];
		}
	}

	return netpoint_index;
}

static long create_flag_at_position(real_point3d const *position)
{
	object_placement_data placement_data;
	long definition_index = assault() ? game_engine_get_game_object_definition_index(_game_engine_game_object_bomb) : game_engine_get_game_object_definition_index(_game_engine_game_object_flag);
	long new_flag_index = NONE;

	match_assert(THIS_FILE, 1943, !game_is_predicted());

	object_placement_data_new(&placement_data, definition_index, NONE, NULL);
	placement_data.position = *position;
	new_flag_index = object_new(&placement_data);
	if (new_flag_index != NONE)
	{
		simulation_action_object_create(new_flag_index);
	}

	return new_flag_index;
}

static long assault_find_bomb_placed_post_team_index(long weapon_index)
{
	weapon_datum *bomb = weapon_get(weapon_index);
	long flag_identifier = bomb->weapon.multiplayer_weapon_identifier;
	long post_team_index = NONE;

	if (flag_identifier != NONE && TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_planted_bit))
	{
		real_point3d position;

		object_get_origin(weapon_index, &position);
		for (long team_index = 0; team_index < k_maximum_multiplayer_teams; team_index++)
		{
			if (game_engine_is_team_active(team_index))
			{
				real post_radius_squared = 0.09f;
				long team_designator = game_engine_team_index_to_team_designator(team_index);

				for (long post_index = 0; post_index < 2; post_index++)
				{
					long netpoint_index = NONE;

					if (team_designator != NONE)
					{
						netpoint_index = post_index ? ctf_globals->alternate_return_netpoint_indices[team_designator] : ctf_globals->return_netpoint_indices[team_designator];
						if (netpoint_index != NONE)
						{
							real_point3d netpoint_position;

							scenario_netpoint_get_position_and_facing(netpoint_index, &netpoint_position, NULL);
							if (distance_squared3d(&position, &netpoint_position) < post_radius_squared)
							{
								post_team_index = team_index;
								break;
							}
						}
					}
				}
			}
		}
	}

	return post_team_index;
}

static void flag_reset(long weapon_index, bool defused)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	match_assert(THIS_FILE, 2168, !game_is_predicted());

	if (assault() && !game_is_finished())
	{
		s_game_globals *game_globals = scenario_get_game_globals();
		s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
		s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2174, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
		s_multiplayer_constants *multiplayer_constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2175, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);
		long effect_definition_index = NONE;
		long damage_effect_definition_index = NONE;
		long flag_index = weapon->weapon.multiplayer_weapon_identifier;
		long effect_type;

		if (flag_index != NONE)
		{
			if (!defused && TEST_BIT(ctf_globals->flag_weapon_flags[flag_index], _ctf_engine_flag_bomb_planted_bit))
			{
				long post_team_index = assault_find_bomb_placed_post_team_index(weapon_index);
				long player_index = ctf_globals->player_that_placed_bomb[flag_index];

				if (post_team_index != NONE && player_index != NONE && datum_try_and_get(player_data, player_index))
				{
					player_score(player_index, post_team_index);
					ctf_globals->player_that_placed_bomb[weapon->weapon.multiplayer_weapon_identifier] = NONE;
					simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_player_that_placed_bombs_bit));
				}

				effect_definition_index = multiplayer_constants->bomb_explode_effect.index;
				damage_effect_definition_index = multiplayer_constants->bomb_explode_damage_effect.index;
				effect_type = _simulation_weapon_effect_type_bomb_explode;
			}
			else
			{
				effect_definition_index = multiplayer_constants->bomb_defuse_effect.index;
				effect_type = _simulation_weapon_effect_type_bomb_defuse;
			}

			if (effect_definition_index != NONE)
			{
				real_point3d origin;
				real_vector3d forward = *global_up3d;
				s_damage_owner damage_owner;
				s_effect_vector effect_vectors[5];

				object_get_origin(weapon_index, &origin);
				object_get_damage_owner(weapon_index, &damage_owner);

				effect_vectors[0].position = effect_vectors[1].position = effect_vectors[2].position = effect_vectors[3].position = effect_vectors[4].position = origin;
				effect_vectors[0].forward = *global_up3d;
				effect_vectors[1].forward = *global_down3d;
				effect_vectors[2].forward = *global_up3d;
				negate_vector3d(&forward, &effect_vectors[3].forward);
				effect_vectors[4].forward = forward;
				effect_vectors[0].name = _string_id_forward;
				effect_vectors[1].name = _string_id_gravity;
				effect_vectors[2].name = _string_id_up;
				effect_vectors[3].name = _string_id_backward;
				effect_vectors[4].name = _string_id_root;
				effect_new_unattached_from_markers_lite(effect_definition_index, &damage_owner, NUMBEROF(effect_vectors), effect_vectors, _effect_deterministic);
				simulation_action_weapon_effect(weapon_index, &origin, effect_type);
			}

			if (damage_effect_definition_index != NONE)
			{
				s_damage_data damage_data;
				real_point3d weapon_position;

				object_get_origin(weapon_index, &weapon_position);
				damage_data_new(&damage_data, damage_effect_definition_index);
				object_get_damage_owner(weapon_index, &damage_data.damage_owner);
				damage_data.scale = 1.0f;
				object_get_location(weapon_index, &damage_data.location);
				damage_data.origin = damage_data.epicenter = weapon_position;
				damage_data.direction = *global_up3d;
				damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_bomb_explosion, _damage_reporting_modifier_none);
				area_of_effect_cause_damage(&damage_data, NONE);
			}
		}
	}

	if (weapon->weapon.multiplayer_weapon_identifier != NONE)
	{
		long netpoint_index = get_flag_spawn_netpoint_index(weapon->weapon.multiplayer_weapon_identifier);

		ctf_globals->flag_reset_timer[weapon->weapon.multiplayer_weapon_identifier] = NONE;
		ctf_globals->timeout_return_second_counter[weapon->weapon.multiplayer_weapon_identifier] = game_seconds_integer_to_ticks(1);
		simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_reset_timers_bit));

		if (assault())
		{
			ctf_globals->flag_arming_timer[weapon->weapon.multiplayer_weapon_identifier] = NONE;
			simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_arming_timers_bit));
		}

		if (netpoint_index != NONE)
		{
			real_point3d position;

			SET_BIT(ctf_globals->flag_weapon_flags[weapon->weapon.multiplayer_weapon_identifier], _ctf_engine_flag_weapon_has_been_touched_bit, false);
			SET_BIT(ctf_globals->flag_weapon_flags[weapon->weapon.multiplayer_weapon_identifier], _ctf_engine_flag_bomb_planted_bit, false);
			SET_BIT(ctf_globals->flag_weapon_flags[weapon->weapon.multiplayer_weapon_identifier], _ctf_engine_flag_bomb_armed_bit, false);
			simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_weapon_flags_bit));

			SET_BIT(ctf_globals->helper_flags, _ctf_helper_suppress_flag_dropped_message_bit, true);
			scenario_netpoint_get_position_and_facing(netpoint_index, &position, NULL);
			game_engine_multiplayer_weapon_reset(weapon_index, &position);
			SET_BIT(ctf_globals->helper_flags, _ctf_helper_suppress_flag_dropped_message_bit, false);
		}
	}
}

static void bomb_place_on_enemy_post(long weapon_index, long player_index, long return_netpoint_index)
{
	player_datum *player = player_get(player_index);
	long bomb_identifier = weapon_get(weapon_index)->weapon.multiplayer_weapon_identifier;

	match_assert(THIS_FILE, 2331, !game_is_predicted());

	if (bomb_identifier != NONE)
	{
		long netpoint_index = return_netpoint_index;
		long post_team_index = team_index_from_return_netpoint_index(return_netpoint_index);

		if (assault())
		{
			long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

			game_results_statistic_increment(absolute_player_index, player->configuration.team_index, _game_results_statistic_ctf_bomb_plants, 1);
			game_results_medal_increment(absolute_player_index, _game_results_medal_ctf_bomb_planted, 1);
		}

		if (netpoint_index != NONE)
		{
			real_point3d position;
			s_game_engine_event_data event_data;

			scenario_netpoint_get_position_and_facing(netpoint_index, &position, NULL);
			SET_BIT(ctf_globals->helper_flags, _ctf_helper_suppress_flag_dropped_message_bit, true);
			game_engine_multiplayer_weapon_reset(weapon_index, &position);
			SET_BIT(ctf_globals->helper_flags, _ctf_helper_suppress_flag_dropped_message_bit, false);

			ctf_globals->player_that_placed_bomb[bomb_identifier] = player_index;
			simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_player_that_placed_bombs_bit));

			ctf_globals->flag_reset_timer[bomb_identifier] = current_game_variant()->game_engine_variant.ctf.bomb_fuse_time;
			if (ctf_globals->flag_reset_timer[bomb_identifier] == 0)
			{
				ctf_globals->flag_reset_timer[bomb_identifier] = 10;
			}
			ctf_globals->timeout_return_second_counter[bomb_identifier] = game_seconds_integer_to_ticks(1);
			simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_reset_timers_bit));

			SET_BIT(ctf_globals->flag_weapon_flags[bomb_identifier], _ctf_engine_flag_bomb_planted_bit, true);
			simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_weapon_flags_bit));

			game_engine_initialize_event(_game_engine_event_type_assault, _game_engine_assault_event_bomb_placed_on_enemy_post, &event_data);
			game_engine_set_event_cause_player_and_team(player_index, &event_data);
			event_data.effect_team_index = post_team_index;
			game_engine_send_event(&event_data);

			{
				s_damage_owner damage_owner;

				damage_owner.damage_owner_player_index = NONE;
				damage_owner.damage_owner_object_index = NONE;
				damage_owner.damage_owner_team_index = NONE;
				object_set_damage_owner(weapon_index, &damage_owner);
			}
		}
	}
}

static long team_index_from_return_netpoint_index(long netpoint_index)
{
	long team_designator;

	for (team_designator = 0; team_designator < k_ctf_flag_count; team_designator++)
	{
		if (ctf_globals->return_netpoint_indices[team_designator] == netpoint_index || ctf_globals->alternate_return_netpoint_indices[team_designator] == netpoint_index)
		{
			break;
		}
	}

	return team_designator < k_ctf_flag_count ? game_engine_team_designator_to_team_index(team_designator) : NONE;
}

static void player_score(long player_index, long scored_upon_team_index)
{
	match_assert(THIS_FILE, 2401, !game_is_predicted());
	match_assert(THIS_FILE, 2402, !game_is_finished());
	match_assert(THIS_FILE, 2403, NONE!=player_index);

	if (game_engine_adjust_player_score(player_index, 1))
	{
		game_engine_adjust_player_results_statistic(player_index, true, assault() ? _game_results_statistic_ctf_bomb_scores : _game_results_statistic_ctf_flag_scores, 1);
	}

	s_game_engine_event_data event_data;

	game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, assault() ? _game_engine_assault_event_bomb_captured : _game_engine_ctf_event_flag_captured, &event_data);
	game_engine_set_event_cause_player_and_team(player_index, &event_data);
	event_data.effect_team_index = scored_upon_team_index;
	game_engine_send_event(&event_data);
}

static long get_post_in_scoring_range(real_point3d *position, long team_index)
{
	long netpoint_index = NONE;
	long post_team_index;

	match_assert(THIS_FILE, 2434, !game_is_predicted());

	for (post_team_index = 0; post_team_index < k_maximum_multiplayer_teams; post_team_index++)
	{
		if (game_engine_is_team_active(post_team_index))
		{
			long team_designator = game_engine_team_index_to_team_designator(post_team_index);
			bool can_capture = false;

			if (team_designator != NONE)
			{
				for (long post_index = 0; post_index < 2; post_index++)
				{
					long post_netpoint_index = post_index == 0 ? ctf_globals->return_netpoint_indices[team_designator] : ctf_globals->alternate_return_netpoint_indices[team_designator];

					if (side_switch_ctf() && assault())
					{
						can_capture = post_team_index != team_index && post_team_index == ctf_globals->defensive_team_index;
					}
					else if (assault())
					{
						can_capture = post_team_index != team_index;
					}
					else
					{
						can_capture = post_team_index == team_index;
					}

					if (can_capture && post_netpoint_index != NONE)
					{
						real scoring_radius = 1.0f;
						real_point3d post_position;

						scenario_netpoint_get_position_and_facing(post_netpoint_index, &post_position, NULL);
						if (distance_squared3d(position, &post_position) < scoring_radius * scoring_radius)
						{
							netpoint_index = post_netpoint_index;
							break;
						}
					}
				}
			}
		}
	}

	return netpoint_index;
}

static void ctf_flag_failure(long player_index, bool trying_to_capture)
{
	real const k_failure_message_delay_seconds = 4.0f;
	long absolute_player_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(player_index);

	if (!game_is_predicted() &&
		absolute_player_index >= 0 &&
		absolute_player_index < k_maximum_players &&
		game_time_get() > ctf_globals->failure_event_times[absolute_player_index])
	{
		if (assault())
		{
			match_assert(THIS_FILE, 2502, !trying_to_capture);
		}

		s_game_engine_event_data event_data;

		game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, trying_to_capture ? _game_engine_ctf_event_flag_capture_faliure : (assault() ? _game_engine_assault_event_bomb_cannot_be_returned : _game_engine_ctf_event_flag_cannot_be_returned), &event_data);
		game_engine_set_event_cause_player_and_team(player_index, &event_data);
		game_engine_send_event(&event_data);

		ctf_globals->failure_event_times[absolute_player_index] = game_time_get() + game_seconds_to_ticks_round(k_failure_message_delay_seconds);
	}
}

static bool player_has_flag(long player_index)
{
	return game_engine_get_carried_multiplayer_weapon_index(player_index, _weapon_multiplayer_type_ctf_flag) != NONE;
}

static void update_timer_freezability(void)
{
	ctf_globals->timer_frozen = false;

	match_assert(THIS_FILE, 2548, !game_is_predicted());

	if (TEST_BIT(current_game_variant()->game_engine_variant.ctf.flags, _ctf_variant_sudden_death_bit))
	{
		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get(flag_identifier);

			if (flag_tracker)
			{
				bool carried = flag_tracker->owner_player_index != NONE;
				bool contested = TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_contested_bit);
				bool at_home = !TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit);
				bool bomb_planted = assault() && TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_bomb_planted_bit);

				if (carried || contested || bomb_planted || at_home && ctf_relevant_player_near_flag(flag_tracker->weapon_index, NULL))
				{
					ctf_globals->timer_frozen = true;
					break;
				}
			}
		}
	}
}

static void side_switch_ctf_generate_side_event(long audience_player_index)
{
	if (!game_is_predicted() && side_switch_ctf())
	{
		s_game_engine_event_data event_data;

		game_engine_initialize_event(assault() ? _game_engine_event_type_assault : _game_engine_event_type_ctf, assault() ? _game_engine_assault_event_bomb_new_defensive_team : _game_engine_ctf_event_flag_new_defensive_team, &event_data);
		event_data.cause_team_index = ctf_globals->defensive_team_index;
		event_data.audience_player_index = audience_player_index;
		game_engine_send_event(&event_data);
	}
}

static void side_switch_ctf_switch_sides(long new_defensive_team_index)
{
	if (!game_is_predicted())
	{
		game_engine_multiplayer_weapons_delete_all();
	}

	ctf_globals->defensive_team_index = new_defensive_team_index;
	simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_defensive_team_bit));

	if (!game_is_predicted())
	{
		game_engine_build_valid_team_mapping();
		side_switch_ctf_generate_side_event(NONE);
		create_all_flags();
	}

	ctf_globals->sudden_death_ticks = 0;
}

static long ctf_get_initial_defensive_team_index(void)
{
	return game_engine_next_active_team(NONE);
}

long c_ctf_engine::get_simulation_entity_type() const
{
	return _simulation_entity_type_ctf_engine_globals;
}

void c_ctf_engine::promote_to_simulation_authority() const
{
	ctf_verify_state();
}

void c_ctf_engine::build_simulation_baseline(long state_data_size, void *state_data) const
{
	s_ctf_engine_state_data *ctf_state_data = (s_ctf_engine_state_data *)state_data;

	match_assert(THIS_FILE, 2720, state_data_size==sizeof(struct s_ctf_engine_state_data));
	match_assert(THIS_FILE, 2721, state_data);

	csmemset(ctf_state_data, 0, sizeof(struct s_ctf_engine_state_data));
	build_global_baseline(&ctf_state_data->global_state);
	ctf_state_data->defensive_team_index = ctf_get_initial_defensive_team_index();
	ctf_state_data->flag_swap_timer = 0;
	csmemset(ctf_state_data->flag_reset_timers, NONE, sizeof(ctf_state_data->flag_reset_timers));
	csmemset(ctf_state_data->absolute_player_that_placed_bomb, NONE, sizeof(ctf_state_data->absolute_player_that_placed_bomb));
	ctf_state_data->unknown80 = false;
}

void c_ctf_engine::build_simulation_update(unsigned long *update_mask, long state_data_size, void *state_data) const
{
	s_ctf_engine_state_data *ctf_state_data = (s_ctf_engine_state_data *)state_data;
	unsigned long actual_update_mask = 0;
	unsigned long global_update_mask;

	match_assert(THIS_FILE, 2752, update_mask);
	match_assert(THIS_FILE, 2753, *update_mask!=0);
	match_assert(THIS_FILE, 2754, state_data_size==sizeof(struct s_ctf_engine_state_data));
	match_assert(THIS_FILE, 2755, state_data);

	if (global_update_mask = *update_mask & MASK(k_simulation_game_engine_update_flag_count))
	{
		build_global_update(global_update_mask, &actual_update_mask, &ctf_state_data->global_state);
	}

	if (TEST_BIT(*update_mask, _simulation_ctf_update_defensive_team_bit))
	{
		if (ctf_state_data->defensive_team_index != ctf_globals->defensive_team_index)
		{
			ctf_state_data->defensive_team_index = ctf_globals->defensive_team_index;
			SET_BIT(actual_update_mask, _simulation_ctf_update_defensive_team_bit, true);
		}
	}

	if (TEST_BIT(*update_mask, _simulation_ctf_update_flag_swap_timer_bit))
	{
	}

	if (TEST_BIT(*update_mask, _simulation_ctf_update_flag_reset_timers_bit))
	{
		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			if (ctf_state_data->flag_reset_timers[flag_identifier] != ctf_globals->flag_reset_timer[flag_identifier])
			{
				ctf_state_data->flag_reset_timers[flag_identifier] = ctf_globals->flag_reset_timer[flag_identifier];
				SET_BIT(actual_update_mask, _simulation_ctf_update_flag_reset_timers_bit, true);
			}
		}
	}

	if (TEST_BIT(*update_mask, _simulation_ctf_update_flag_arming_timers_bit))
	{
		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			if (ctf_state_data->flag_arming_timers[flag_identifier] != ctf_globals->flag_arming_timer[flag_identifier])
			{
				ctf_state_data->flag_arming_timers[flag_identifier] = ctf_globals->flag_arming_timer[flag_identifier];
				SET_BIT(actual_update_mask, _simulation_ctf_update_flag_arming_timers_bit, true);
			}
		}
	}

	if (TEST_BIT(*update_mask, _simulation_ctf_update_flag_weapon_flags_bit))
	{
		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			if (ctf_state_data->flag_weapon_flags[flag_identifier] != ctf_globals->flag_weapon_flags[flag_identifier])
			{
				ctf_state_data->flag_weapon_flags[flag_identifier] = ctf_globals->flag_weapon_flags[flag_identifier];
				SET_BIT(actual_update_mask, _simulation_ctf_update_flag_weapon_flags_bit, true);
			}
		}
	}

	if (TEST_BIT(*update_mask, _simulation_ctf_update_player_that_placed_bombs_bit))
	{
		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			long absolute_player_index = ctf_globals->player_that_placed_bomb[flag_identifier] == NONE ? NONE : DATUM_INDEX_TO_ABSOLUTE_INDEX(ctf_globals->player_that_placed_bomb[flag_identifier]);

			if (ctf_state_data->absolute_player_that_placed_bomb[flag_identifier] != absolute_player_index)
			{
				ctf_state_data->absolute_player_that_placed_bomb[flag_identifier] = absolute_player_index;
				SET_BIT(actual_update_mask, _simulation_ctf_update_player_that_placed_bombs_bit, true);
			}
		}
	}

	*update_mask = actual_update_mask;
}

bool c_ctf_engine::apply_simulation_update(unsigned long update_mask, long state_data_size, void const *state_data) const
{
	s_ctf_engine_state_data const *ctf_state_data = (s_ctf_engine_state_data const *)state_data;
	bool update_success = true;
	unsigned long global_update_mask;
	bool global_success;

	match_assert(THIS_FILE, 2868, update_mask!=0);
	match_assert(THIS_FILE, 2869, state_data_size==sizeof(struct s_ctf_engine_state_data));
	match_assert(THIS_FILE, 2870, state_data);

	if (global_update_mask = update_mask & MASK(k_simulation_game_engine_update_flag_count))
	{
		global_success = apply_global_update(global_update_mask, &ctf_state_data->global_state);
		update_success = update_success && global_success;
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_defensive_team_bit) && ctf_globals->defensive_team_index != ctf_state_data->defensive_team_index)
	{
		side_switch_ctf_switch_sides(ctf_state_data->defensive_team_index);
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_flag_swap_timer_bit))
	{
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_flag_reset_timers_bit))
	{
		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			ctf_globals->flag_reset_timer[flag_identifier] = ctf_state_data->flag_reset_timers[flag_identifier];
		}
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_flag_arming_timers_bit))
	{
		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			ctf_globals->flag_arming_timer[flag_identifier] = ctf_state_data->flag_arming_timers[flag_identifier];
		}
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_flag_weapon_flags_bit))
	{
		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			ctf_globals->flag_weapon_flags[flag_identifier] = ctf_state_data->flag_weapon_flags[flag_identifier];
		}
	}

	if (TEST_BIT(update_mask, _simulation_ctf_update_player_that_placed_bombs_bit))
	{
		for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
		{
			player_datum *player = (player_datum *)datum_try_and_get_absolute(player_data, ctf_state_data->absolute_player_that_placed_bomb[flag_identifier]);
			long player_index = NONE;

			if (player)
			{
				player_index = player_index_from_absolute_player_index(ctf_state_data->absolute_player_that_placed_bomb[flag_identifier]);
			}

			ctf_globals->player_that_placed_bomb[flag_identifier] = player_index;
		}
	}

	return update_success;
}

static void update_flag_color(long weapon_index)
{
	weapon_datum *flag_weapon = weapon_get(weapon_index);
	real_rgb_color team_color;

	if (flag_weapon->weapon.multiplayer_weapon_identifier != NONE)
	{
		game_engine_get_team_color(flag_weapon->weapon.multiplayer_weapon_identifier, &team_color);
		object_set_base_change_color_by_index(weapon_index, 0, &team_color);
	}
}

static bool flag_should_exist(long flag_identifier)
{
	bool should_exist = false;

	if (flag_identifier >= 0 && flag_identifier < k_maximum_multiplayer_teams)
	{
		if (!neutral_flag_ctf() && game_engine_is_team_active(flag_identifier))
		{
			if (side_switch_ctf())
			{
				if (assault())
				{
					should_exist = flag_identifier != ctf_globals->defensive_team_index;
				}
				else
				{
					should_exist = flag_identifier == ctf_globals->defensive_team_index;
				}
			}
			else
			{
				should_exist = true;
			}
		}
	}
	else if (flag_identifier == k_neutral_ctf_flag_identifier)
	{
		should_exist = neutral_flag_ctf();
	}

	return should_exist;
}

static long find_ctf_netpoint(long team_designator, bool spawn, long *alternate_netpoint_index)
{
	long const maximum_count = k_maximum_ctf_netpoints;
	long netpoint_indices[k_maximum_ctf_netpoints];
	long netpoint_type = spawn ? (assault() ? _netpoint_type_assault_bomb_spawn : _netpoint_type_ctf_flag_spawn) : (assault() ? _netpoint_type_assault_bomb_return : _netpoint_type_ctf_flag_return);
	long netpoint_count = find_netpoints(NULL, 0.0f, 0.0f, (short)netpoint_type, (short)team_designator, 0, maximum_count, netpoint_indices);
	long netpoint_index = NONE;

	for (long index = 0; index < netpoint_count; index++)
	{
		scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3021, global_scenario_get())->netgame_flags, netpoint_indices[index], scenario_netpoint);

		match_assert(THIS_FILE, 3023, netpoint);

		if ((TEST_BIT(netpoint->flags, _netpoint_multiple_flag_bit) && !side_switch_ctf() && !neutral_flag_ctf()) ||
			(TEST_BIT(netpoint->flags, _netpoint_single_flag_bit) && side_switch_ctf()) ||
			(TEST_BIT(netpoint->flags, _netpoint_neutral_flag_bit) && neutral_flag_ctf()))
		{
			if (netpoint_index == NONE)
			{
				netpoint_index = netpoint_indices[index];
			}
			else
			{
				if (alternate_netpoint_index)
				{
					*alternate_netpoint_index = netpoint_indices[index];
				}
				break;
			}
		}
	}

	return netpoint_index;
}

static void ctf_determine_arming_zone_data(long team_designator)
{
	for (long return_index = 0; return_index < 2; return_index++)
	{
		long return_netpoint_index = return_index == 0 ? ctf_globals->return_netpoint_indices[team_designator] : ctf_globals->alternate_return_netpoint_indices[team_designator];
		real_point3d return_position;

		if (return_netpoint_index != NONE)
		{
			long const maximum_count = k_maximum_ctf_netpoints;
			long netpoint_indices[k_maximum_ctf_netpoints];
			long netpoint_type = assault() ? _netpoint_type_assault_bomb_return : _netpoint_type_ctf_flag_return;
			long netpoint_count = find_netpoints(NULL, 0.0f, 0.0f, (short)netpoint_type, (short)team_designator, (short)(return_index + 1), maximum_count, netpoint_indices);

			scenario_netpoint_get_position_and_facing(return_netpoint_index, &return_position, NULL);

			if (return_index == 0)
			{
				ctf_globals->return_zones[team_designator].radius = 0.5f;
				ctf_globals->return_zones[team_designator].depth = 0.0f;
				ctf_globals->return_zones[team_designator].height = 0.0f;
			}
			else
			{
				ctf_globals->alternate_return_zones[team_designator].radius = 0.5f;
				ctf_globals->alternate_return_zones[team_designator].depth = 0.0f;
				ctf_globals->alternate_return_zones[team_designator].height = 0.0f;
			}

			for (long index = 0; index < netpoint_count; index++)
			{
				scenario_netpoint *netpoint = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3081, global_scenario_get())->netgame_flags, netpoint_indices[index], scenario_netpoint);

				if ((TEST_BIT(netpoint->flags, _netpoint_multiple_flag_bit) && !side_switch_ctf() && !neutral_flag_ctf()) ||
					(TEST_BIT(netpoint->flags, _netpoint_single_flag_bit) && side_switch_ctf()) ||
					(TEST_BIT(netpoint->flags, _netpoint_neutral_flag_bit) && neutral_flag_ctf()))
				{
					real_point3d zone_position;
					real distance;

					scenario_netpoint_get_position_and_facing(netpoint_indices[index], &zone_position, NULL);
					distance = distance2d((real_point2d *)&zone_position, (real_point2d *)&return_position);

					if (return_index == 0)
					{
						ctf_globals->return_zones[team_designator].radius = MAX(distance, ctf_globals->return_zones[team_designator].radius);
						ctf_globals->return_zones[team_designator].depth = MAX(ctf_globals->return_zones[team_designator].depth, return_position.z - zone_position.z);
						ctf_globals->return_zones[team_designator].height = MAX(ctf_globals->return_zones[team_designator].height, zone_position.z - return_position.z);
					}
					else
					{
						ctf_globals->alternate_return_zones[team_designator].radius = MAX(distance, ctf_globals->alternate_return_zones[team_designator].radius);
						ctf_globals->alternate_return_zones[team_designator].depth = MAX(ctf_globals->alternate_return_zones[team_designator].depth, return_position.z - zone_position.z);
						ctf_globals->alternate_return_zones[team_designator].height = MAX(ctf_globals->alternate_return_zones[team_designator].height, zone_position.z - return_position.z);
					}
				}
			}

			if (return_index == 0)
			{
				ctf_globals->return_zones[team_designator].depth += 0.1f;
				ctf_globals->return_zones[team_designator].height += 0.9f;
			}
			else
			{
				ctf_globals->alternate_return_zones[team_designator].depth += 0.1f;
				ctf_globals->alternate_return_zones[team_designator].height += 0.9f;
			}
		}
	}
}

static bool ctf_engine_build_goal_nav_point(s_waypoint_arrow_draw_data *arrow_data, real_point3d *position)
{
	arrow_data->force_full_alpha = true;
	arrow_data->draw_border = false;
	arrow_data->arrow_index = 1;
	arrow_data->position = *position;
	arrow_data->height_offset = 0.0f;
	arrow_data->distance_height_offset_cap = 0.1f;
	arrow_data->screen_y_offset = 0.0f;
	arrow_data->object_index = NONE;
	arrow_data->primary_color = *default_hud_color(render.user_index);
	arrow_data->secondary_color = *default_hud_color(render.user_index);
	arrow_data->alpha = 1.0f;
	arrow_data->theta = 1.0f;
	arrow_data->icon_count = 1;
	arrow_data->icons[0].primary_color = *default_hud_color(render.user_index);
	arrow_data->icons[0].secondary_color = *default_hud_color(render.user_index);
	arrow_data->icons[0].waypoint_index = _waypoint_icon_ctf_goal;
	arrow_data->icons[0].theta = 1.0f;
	arrow_data->icons[0].player_index = NONE;

	return true;
}

static bool ctf_engine_add_flag_nav_point(s_waypoint_arrow_draw_data *arrow_data, long weapon_index, real_rgb_color *color)
{
	weapon_datum *weapon = weapon_get(weapon_index);

	if (arrow_data->icon_count >= 0 && arrow_data->icon_count < k_maximum_waypoint_icons && weapon->weapon.multiplayer_weapon_identifier != NONE)
	{
		long flag_reset_time = current_game_variant()->game_engine_variant.ctf.flag_reset_time == 0 ? 1 : current_game_variant()->game_engine_variant.ctf.flag_reset_time;
		long bomb_fuse_time = current_game_variant()->game_engine_variant.ctf.bomb_fuse_time == 0 ? 5 : current_game_variant()->game_engine_variant.ctf.bomb_fuse_time;
		long time_left = NONE;

		arrow_data->icons[arrow_data->icon_count].primary_color = *color;
		arrow_data->icons[arrow_data->icon_count].secondary_color = *color;
		arrow_data->icons[arrow_data->icon_count].waypoint_index = assault() ? _waypoint_icon_assault_bomb : _waypoint_icon_ctf_flag;
		arrow_data->icons[arrow_data->icon_count].player_index = NONE;

		if (weapon->weapon.multiplayer_weapon_identifier >= 0 && weapon->weapon.multiplayer_weapon_identifier < k_ctf_flag_count)
		{
			time_left = ctf_globals->flag_reset_timer[weapon->weapon.multiplayer_weapon_identifier];
		}

		if (assault() && TEST_BIT(ctf_globals->flag_weapon_flags[weapon->weapon.multiplayer_weapon_identifier], _ctf_engine_flag_bomb_planted_bit))
		{
			arrow_data->icons[arrow_data->icon_count].theta = time_left == NONE ? 0.0f : (real)time_left / (real)bomb_fuse_time;
		}
		else
		{
			arrow_data->icons[arrow_data->icon_count].theta = time_left == NONE ? 0.0f : (real)time_left / (real)flag_reset_time;
		}

		arrow_data->force_full_alpha = true;
		arrow_data->icon_count++;
	}

	return true;
}

static bool ctf_engine_build_flag_nav_point(s_waypoint_arrow_draw_data *arrow_data, long weapon_index, real_rgb_color *color)
{
	arrow_data->force_full_alpha = true;
	arrow_data->draw_border = false;
	arrow_data->arrow_index = 1;
	item_get_position_even_if_in_inventory(weapon_index, &arrow_data->position);
	if (assault())
	{
		arrow_data->height_offset = 0.1f;
		arrow_data->distance_height_offset_cap = 0.1f;
	}
	else
	{
		arrow_data->height_offset = 0.8f;
		arrow_data->distance_height_offset_cap = 0.1f;
	}
	arrow_data->object_index = weapon_index;
	arrow_data->screen_y_offset = 0.0f;
	arrow_data->primary_color = *color;
	arrow_data->secondary_color = *color;
	arrow_data->alpha = 1.0f;
	arrow_data->theta = 1.0f;
	arrow_data->icon_count = 0;
	ctf_engine_add_flag_nav_point(arrow_data, weapon_index, color);

	return true;
}

static bool ctf_relevant_player_near_flag(long weapon_index, long *player_index)
{
	c_player_with_unit_iterator player_iterator;
	real_point3d flag_position;
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3258, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3259, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);
	bool player_found = false;

	match_assert(THIS_FILE, 3263, constants);

	real maximum_distance_squared = SQR(constants->flag_reset_stop_distance);
	long flag_identifier = weapon_get(weapon_index)->weapon.multiplayer_weapon_identifier;
	long flag_team = flag_identifier_to_team_index(flag_identifier);

	object_get_origin(weapon_index, &flag_position);
	if (flag_identifier != NONE)
	{
		player_iterator.begin();
		while (player_iterator.next())
		{
			long player_team_index = player_iterator.get_datum()->configuration.team_index;
			long unit_index = player_iterator.get_datum()->unit_index;
			real_point3d unit_position;

			if (!assault() && player_team_index != flag_team ||
				assault() && player_team_index == flag_team ||
				neutral_flag_ctf())
			{
				object_get_origin(unit_index, &unit_position);
				if (distance_squared3d(&unit_position, &flag_position) < maximum_distance_squared)
				{
					player_found = true;
					if (player_index)
					{
						*player_index = player_iterator.get_index();
					}
					break;
				}
			}
		}
	}

	return player_found;
}

void assault_transparent_render_proc(byte *data)
{
	render_submit_render_transparent(data, widgets_render_build_default, assault_opaque_render_proc);
}

static void assault_opaque_render_proc(long shader_index, short part_index, long level_of_detail, long layer_index, long pass_index, long zone_index, s_rendered_geometry const *geometry)
{
	long const ring_point_count = 32;
	real radius;
	real_point3d origin;
	real_point2d points[ring_point_count];
	long k;
	real perimeter;

	if (zone_index >= 0)
	{
		scenario_netpoint_get_position_and_facing(ctf_globals->return_netpoint_indices[zone_index], &origin, NULL);
		radius = ctf_globals->return_zones[zone_index].radius;
	}
	else
	{
		zone_index = -(zone_index + 1);
		scenario_netpoint_get_position_and_facing(ctf_globals->alternate_return_netpoint_indices[zone_index], &origin, NULL);
		radius = ctf_globals->alternate_return_zones[zone_index].radius;
	}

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
	game_engine_render_ring(shader_index, part_index, level_of_detail, layer_index, pass_index, zone_index, geometry, points, ring_point_count, &origin, radius, perimeter, global_real_rgb_white, k_assault_ring_alpha);
}

static void draw_disc(long zone_index, real_point3d const *center)
{
	s_game_globals *game_globals = scenario_get_game_globals();
	s_multiplayer_globals_definition *multiplayer_globals = (s_multiplayer_globals_definition *)tag_get(MULTIPLAYER_GLOBALS_DEFINITION_TAG, game_globals->multiplayer_globals.index);
	s_multiplayer_runtime_globals_definition *runtime_data = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3373, multiplayer_globals)->runtime, 0, s_multiplayer_runtime_globals_definition);
	s_multiplayer_constants *constants = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 3374, runtime_data)->multiplayer_constants, 0, s_multiplayer_constants);

	render_submit_shader_and_part_to_primitive(0, match_assert_return(THIS_FILE, 3375, constants)->hill_shader.index, NONE, 640.0f, widgets_render_build_default, assault_opaque_render_proc, assault_transparent_render_proc, NONE, zone_index, center, NULL);
}

static bool ctf_unit_can_arm_this_tick(long unit_index, long team_index)
{
	short unit_team_designator = game_engine_team_index_to_team_designator(team_index);
	bool can_arm = false;
	real_point3d position;
	long team_designator;

	match_assert(THIS_FILE, 3401, !game_is_predicted());

	object_get_origin(unit_index, &position);
	for (team_designator = 0; team_designator < k_ctf_flag_count; team_designator++)
	{
		short post_team_index = game_engine_team_designator_to_team_index(team_designator);

		if (team_designator != unit_team_designator && post_team_index != NONE && game_engine_is_team_active(post_team_index))
		{
			for (long return_index = 0; return_index < 2; return_index++)
			{
				long return_netpoint_index = return_index == 0 ? ctf_globals->return_netpoint_indices[team_designator] : ctf_globals->alternate_return_netpoint_indices[team_designator];

				if (return_netpoint_index != NONE)
				{
					s_return_zone_info *return_zone = return_index == 0 ? &ctf_globals->return_zones[team_designator] : &ctf_globals->alternate_return_zones[team_designator];
					real_point3d netpoint_position;

					scenario_netpoint_get_position_and_facing(return_netpoint_index, &netpoint_position, NULL);
					if (game_engine_point_within_disc(&position, &netpoint_position, return_zone->radius, return_zone->depth, return_zone->height))
					{
						can_arm = true;
						break;
					}
				}
			}
		}
	}

	return can_arm;
}

static bool ctf_verify_state(void)
{
	bool state_valid = true;

	state_valid = ensure_all_flags_exist();
	for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
	{
		s_multiplayer_weapon_tracker const *flag_tracker = game_engine_multiplayer_weapon_get((short)flag_identifier);

		if (flag_tracker && flag_tracker->weapon_index != NONE && !TEST_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit))
		{
			bool flag_away = false;

			if (flag_tracker->owner_unit_index != NONE)
			{
				flag_away = true;
			}
			else
			{
				long netpoint_index = get_flag_spawn_netpoint_index(flag_identifier);

				if (netpoint_index != NONE)
				{
					real const maximum_distance_squared = 0.2f * 0.2f;
					real_point3d flag_position;
					real_point3d home_position;

					object_get_origin(flag_tracker->weapon_index, &flag_position);
					scenario_netpoint_get_position_and_facing(netpoint_index, &home_position, NULL);
					if (distance_squared3d(&flag_position, &home_position) > maximum_distance_squared)
					{
						flag_away = true;
					}
				}
			}

			if (flag_away)
			{
				SET_BIT(ctf_globals->flag_weapon_flags[flag_identifier], _ctf_engine_flag_weapon_has_been_touched_bit, true);
				simulation_action_game_engine_globals_update(FLAG(_simulation_ctf_update_flag_weapon_flags_bit));
				state_valid = false;
			}
		}
	}

	return state_valid;
}

static bool ensure_all_flags_exist(void)
{
	long weapon_to_delete_count;
	bool all_flags_exist = true;
	long weapon_indices[k_ctf_flag_count];
	long weapons_to_delete[k_maximum_multiplayer_weapons];
	long tracker_index;
	long weapon_num;

	csmemset(weapon_indices, NONE, sizeof(weapon_indices));
	weapon_to_delete_count = 0;
	for (tracker_index = 0; tracker_index < game_engine_globals->multiplayer_weapon_count; tracker_index++)
	{
		long weapon_index = game_engine_globals->multiplayer_weapons[tracker_index].weapon_index;
		weapon_datum *weapon = weapon_get(weapon_index);
		bool delete_weapon = true;

		match_assert(THIS_FILE, 2045, TEST_FLAG(weapon->weapon.flags, _weapon_multiplayer_tracking_bit));

		if (flag_should_exist(weapon->weapon.multiplayer_weapon_identifier))
		{
			match_assert(THIS_FILE, 2049, weapon->weapon.multiplayer_weapon_identifier>=0 && weapon->weapon.multiplayer_weapon_identifier<k_ctf_flag_count);

			if (weapon_indices[weapon->weapon.multiplayer_weapon_identifier] == NONE)
			{
				weapon_indices[weapon->weapon.multiplayer_weapon_identifier] = weapon_index;
				delete_weapon = false;
			}
			else
			{
				error(_error_silent, "flag 0x%08X #%d is duplicate of 0x%08X, deleting", weapon_index, weapon->weapon.multiplayer_weapon_identifier, weapon_indices[weapon->weapon.multiplayer_weapon_identifier]);
				all_flags_exist = false;
			}
		}
		else
		{
			error(_error_silent, "flag 0x%08X #%d should not exist, deleting", weapon_index, weapon->weapon.multiplayer_weapon_identifier);
			all_flags_exist = false;
		}

		if (delete_weapon)
		{
			match_assert(THIS_FILE, 2075, weapon_to_delete_count<NUMBEROF(weapons_to_delete));
			weapons_to_delete[weapon_to_delete_count++] = weapon_index;
		}
	}

	for (weapon_num = 0; weapon_num < weapon_to_delete_count; weapon_num++)
	{
		game_engine_multiplayer_weapon_deregister(weapons_to_delete[weapon_num]);
		object_delete(weapons_to_delete[weapon_num]);
	}

	for (long flag_identifier = 0; flag_identifier < k_ctf_flag_count; flag_identifier++)
	{
		if (flag_should_exist(flag_identifier) && weapon_indices[flag_identifier] == NONE)
		{
			error(_error_silent, "flag #%d got deleted, recreating", flag_identifier);
			create_flag(flag_identifier);
			all_flags_exist = false;
		}
	}

	return all_flags_exist;
}
