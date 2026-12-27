/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "ai/actor_combat.h"
#include "ai/actor_dynamic_firing_position.h"
#include "ai/actor_firing_position.h"
#include "ai/actor_moving.h"
#include "ai/actor_perception.h"
#include "ai/actor_stimulus.h"
#include "ai/actor_structures.h"
#include "ai/actor_type_custom_behavior.h"
#include "ai/actor_types.h"
#include "ai/actors.h"
#include "ai/ai.h"
#include "ai/ai_dialogue.h"
#include "ai/ai_hint_definitions.h"
#include "ai/ai_player.h"
#include "ai/ai_reference_frame.h"
#include "ai/ai_scenario_definitions.h"
#include "ai/ai_script.h"
#include "ai/behavior.h"
#include "ai/behavior_misc.h"
#include "ai/behavior_structures.h"
#include "ai/character_definitions.h"
#include "ai/cl_engine.h"
#include "ai/clump.h"
#include "ai/event_handling.h"
#include "ai/firing_positions.h"
#include "ai/joint_behavior.h"
#include "ai/path.h"
#include "ai/pathfinding_utilities.h"
#include "ai/props.h"
#include "ai/sector.h"
#include "ai/sector_geometry.h"
#include "ai/squads.h"
#include "ai/styles.h"
#include "ai/swarms.h"
#include "ai/zone.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "ai/ai_debug.h"
#include "ai/ai_orders.h"
#include "data_mining/data_mining.h"
#include "game/campaign.h"
#include "game/cheats.h"
#include "game/game.h"
#include "game/game_allegiance.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/projectiles.h"
#include "items/weapons.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "physics/bsp3d.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/unit_dialogue.h"
#include "units/units.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "..\\ai\\behavior.cpp"
#define BEHAVIOR_AVOID_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_avoid.inl"
#define BEHAVIOR_CHARGE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_charge.inl"
#define BEHAVIOR_COVER_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_cover.inl"
#define BEHAVIOR_COWER_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_cower.inl"
#define BEHAVIOR_CURE_ISOLATION_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_cure_isolation.inl"
#define BEHAVIOR_DEPLOY_TURRET_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_deploy_turret.inl"
#define BEHAVIOR_DESTROY_COVER_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_destroy_cover.inl"
#define BEHAVIOR_EMERGE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_emerge.inl"
#define BEHAVIOR_ENGAGE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_engage.inl"
#define BEHAVIOR_FIGHT_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_fight.inl"
#define BEHAVIOR_FLEE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_flee.inl"
#define BEHAVIOR_FOLLOW_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_follow.inl"
#define BEHAVIOR_FORMATION_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_formation.inl"
#define BEHAVIOR_GRAPPLE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_grapple.inl"
#define BEHAVIOR_GUARD_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_guard.inl"
#define BEHAVIOR_INVESTIGATE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_investigate.inl"
#define BEHAVIOR_OBEY_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_obey.inl"
#define BEHAVIOR_PERCH_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_perch.inl"
#define BEHAVIOR_POSTCOMBAT_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_postcombat.inl"
#define BEHAVIOR_PRESEARCH_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_presearch.inl"
#define BEHAVIOR_PURSUIT_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_pursuit.inl"
#define BEHAVIOR_READY_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_ready.inl"
#define BEHAVIOR_RETREAT_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_retreat.inl"
#define BEHAVIOR_SEARCH_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_search.inl"
#define BEHAVIOR_SELF_PRESERVE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_self_preserve.inl"
#define BEHAVIOR_STALK_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_stalk.inl"
#define BEHAVIOR_STUNNED_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_stunned.inl"
#define BEHAVIOR_SUPPRESS_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_suppress.inl"
#define BEHAVIOR_SURPRISE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_surprise.inl"
#define BEHAVIOR_UNCOVER_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_uncover.inl"
#define BEHAVIOR_VEHICLE_BOARD_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_vehicle_board.inl"
#define BEHAVIOR_VEHICLE_CHARGE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_vehicle_charge.inl"
#define BEHAVIOR_VEHICLE_COVER_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_vehicle_cover.inl"
#define BEHAVIOR_VEHICLE_EXIT_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_vehicle_exit.inl"
#define BEHAVIOR_VEHICLE_FIGHT_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_vehicle_fight.inl"
#define BEHAVIOR_VEHICLE_FLIP_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_vehicle_flip.inl"
#define BEHAVIOR_VEHICLE_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_vehicle.inl"
#define BEHAVIOR_VEHICLE_PICKUP_INL "e:\\h2v\\main\\source\\ai\\behavior\\behavior_vehicle_pickup.inl"

enum
{
	k_behavior_condition_flag_count = 13,
	k_maximum_available_firing_positions = 512,
	k_maximum_dynamic_cover_objects = 20,
	k_maximum_vehicle_seat_sources = 64,
	k_max_child_entries = 50,
	k_max_precomputed_child_entries = 2200,
	k_max_behavior_log_entries = 40,
	k_behavior_log_string_length = 100
};

enum
{
	_object_mask_cover = FLAG(_object_type_biped) | FLAG(_object_type_vehicle) | FLAG(_object_type_scenery) | FLAG(_object_type_machine) | FLAG(_object_type_crate)
};

/* ---------- macros */

#define action_valid(index) ((index) >= 0 && (index) < NUMBER_OF_BEHAVIORS)
#define zone_area_ref_equals(ref1, ref2) (*(long *)&(ref1) == *(long *)&(ref2))
#define pathfinding_get_sector(pf, index) TAG_BLOCK_GET_ELEMENT(&match_assert_return(BEHAVIOR_CURE_ISOLATION_INL, 84, pf)->sectors, (index), struct sector)
/* the text of the assertion shows the sector expanded, so there was a macro around it; its name is ours */
#define sector_test_flag(sector, flag) TEST_BIT(match_assert_return(BEHAVIOR_CURE_ISOLATION_INL, 84, sector)->flags, flag)

#define IMPULSE_HEADER(header) ((header)->type == _behavior_type_impulse)
#define MUTEX_HEADER(header) ((header)->type == _behavior_type_mutex)
#define PRIMITIVE_HEADER(header) ((header)->type == _behavior_type_primitive)

#define behavior_allowed(header, behavior_index) \
	((header)->disallowed != g_action_selection_nonce && \
	 ((header)->condition_flags & global_condition_flags) == global_condition_flags && \
	 global_style_vector.test(behavior_index))

#define BEHAVIOR_TIMER_EXPIRED(actor, index, cooldown) \
	((index) >= 0 && (index) < NUMBER_OF_BEHAVIOR_CHECK_TIMERS && \
	((actor)->state.behavior_check_timer[index] == NONE || game_ticks_to_seconds((real)(game_time_get() - (actor)->state.behavior_check_timer[index])) > (cooldown)))
#define BEHAVIOR_TIMER_SET(actor, index) \
	if ((index) >= 0 && (index) < NUMBER_OF_BEHAVIOR_CHECK_TIMERS) \
	{ \
		(actor)->state.behavior_check_timer[index] = game_time_get(); \
	}

/* ---------- types */

struct precomputed_child_list
{
	short start_index;
	char count;
};

struct behavior_log_entry
{
	char message[k_behavior_log_string_length];
	long behavior_index;
};

struct seat_entry_info
{
	real_point3d entry_point;
	real_vector3d entry_facing;
	real score;
	bool within_range;
	bool correct_facing;
	bool could_fake;
};

struct dive_animation_possibility
{
	long animation_impulse;
	short animation_direction;
	real weight;
};

/* ---------- prototypes */

short construct_child_list_internal(child_entry **output_children, custom_child_list *custom_child_list, child_entry *default_children, short number_of_default_children);
short behavior_update_running_child(long actor_index, short layer, behavior_state *new_state_data, short *output_running_behavior_index);
void clear_stimulus_children(child_entry **children, short num_children);
child_entry **construct_child_list(long actor_index, short behavior_index, bool *has_stimulus, short *number_of_children_ref);
static bool attach_stimulus_children(short parent_index, child_entry **children, short count);
static void stimulus_attach_sibling(child_entry *base, child_entry *sibling, short type);
short behavior_decide_sequential(long actor_index, short layer, behavior_state *new_state_data);
static short behavior_decide_internal(long actor_index, child_entry **children, short start_index, short end_index, behavior_state *state_data, behavior_state *new_state_data, short running_child_behavior, bool has_stimulus, bool skip_start, short *out_desire, short *out_child_index);
void test_child_entry(long actor_index, child_entry *child, short *bindex, short *desire, behavior_state *state_data, behavior_state *new_state_data);
short behavior_decide_sequential_looping(long actor_index, short layer, behavior_state *new_state_data);
static void generate_style_vector(long actor_index, c_static_flags<k_behavior_names_count> *style_vector);
short behavior_find_layer(actor_datum *actor, short cur_layer, short child);
void verify_behavior_hierarchy(void);
#ifdef DEBUG
void behavior_log_enter(char *message, short index, bool is_error);
#else
#define behavior_log_enter(type, index, is_error) ((void)0)
#endif
#ifdef DEBUG
void behavior_log_display(void);
#else
#define behavior_log_display() ((void)0)
#endif
#ifdef DEBUG
void behavior_log_reset(void);
#else
#define behavior_log_reset() ((void)0)
#endif
static void assess_danger(long actor_index, real buffer_radius, bool *destination_inside_danger_zone_ref, bool *inside_danger_zone_ref, bool *moving_into_danger_ref);
static bool charge_get_melee_range_and_ticks(long unit_index, bool leaping, bool airborne, bool offhand, bool tackle, short *keyframe_tick_count, real *keyframe_range, short *end_tick_count, real *end_range);
static bool behavior_cover_find_cover_point(long actor_index, cover_state_data *cover_state);
static bool behavior_cover_find_dynamic_cover_points(long actor_index, real_point3d *threat_position, object_marker *out_markers, short *out_node_indices);
static bool behavior_cover_navigate_to_cover_point(long actor_index, firing_position_ref fp_ref, firing_position *fp, cover_state_data *cover_state, path_state *pstate, bool area_path_valid, long previous_owner, object_marker *markers);
static bool cover_point_exposed(long actor_index, cover_state_data *cover_state, prop_ref_datum *target);
short behavior_flee_get_desire(long actor_index);
static short behavior_wander_get_desire(long actor_index);
static bool actor_action_try_to_evade(long actor_index);
static bool flee_at_flee_position(long actor_index, flee_state_data *data);
static bool action_flee_current_position_exposed(long actor_index, flee_state_data *flee_data);
static void action_flee_find_flee_position(long actor_index, bool respect_direction, flee_state_data *flee_data);
static bool patrol_choose_next_area(long actor_index, patrol_state_data *data);
static short postcombat_decide(long actor_index, short layer, behavior_state *new_state_data);
void retreat_setup(behavior_state *data, long prop_index, short dialogue_type);
static bool unit_seat_disallowed(long actor_index, long vehicle_index, short seat_index, bool scripted);
bool cure_isolation_visible_enemy(long actor_index, path_state *ps);
bool cure_isolation_undirected(long actor_index, path_state *ps);
static bool emerge_wait_for_actor(long actor_index, long other_actor_index, real *distance_ref, short *ticks_ref);
static bool cover_friend_continue(long actor_index, long cover_friend_actor_index, short cover_friend_behavior_index);
bool unit_seat_allowed(long actor_index, long vehicle_index, short seat_index, bool scripted);
bool vehicle_evaluate_seat(long actor_index, long vehicle_index, short seat_index, bool allow_any_seat, bool scripted, bool airborne, seat_entry_info *out_info);
static bool vehicle_find_destination(long actor_index, long vehicle_index, real_point3d *entry_point, ai_point3d *destination_point, long *sector_reference, bool *modified_out, bool airborne);
static bool actor_can_grapple(long actor_index);
static bool fight_choose_fight_point(long actor_index, fight_state_data *state_data);
static bool fight_get_weapon_bounds(long actor_index, real *out_min, real *out_max);
static short fight_predict_visibility(long actor_index, real_point3d const *world_point, long pref_index, short estimation_type);
static bool actor_action_find_escape_from_danger(long actor_index, short *escape_direction_reference, real *escape_distance_reference, real_vector2d *alignment_vector_reference, bool *escape_is_ledge_reference);
static bool actor_action_try_to_dive(long actor_index, short escape_direction, real dive_distance, real_vector2d *alignment_vector, real maximum_ledge_height);
static bool vehicle_charge_range_valid(long actor_index, real *out_predicted_travel_distance, long pref_index);
static bool vehicle_charge_angle_valid(long actor_index, character_vehicle_properties *vehicle_properties, real predicted_travel_distance, long pref_index, bool currently_running);
static bool vehicle_cover_safe(long actor_index, long pref_index);
short behavior_vehicle_avoid_get_desire(long actor_index);
static bool vehicle_seats_available(long actor_index, long vehicle_index);
static bool vehicle_desirable(long actor_index, long vehicle_index, bool scripted_request, real attempt_start_distance, real attempt_continue_distance, bool already_attempting_entry);
static bool vehicle_turret_valid_angle(long actor_index, long vehicle_index, long prop_ref_index);
static bool behavior_vehicle_update_seat(long actor_index, vehicle_state_data *data, joint_state_datum *jdata, seat_entry_info *info, bool initial);
static bool friendly_vehicle(long actor_index, long vehicle_index);
static short vehicle_find_impromptu_seat(long actor_index, long vehicle_index, unit_seat_source *seats, short seat_count, bool must_leave_last_seat, long *out_vehicle_index, seat_entry_info *out_info);
static short vehicle_get_driver_seat(long vehicle_index, long *vehicle_index_ref);
static long vehicle_get_driver(long vehicle_index);
static bool vehicle_wants_to_move_at_all_costs(long actor_index);

void guard_setup(behavior_state *data, short guard_location_type, short firing_position_prefs, bool exit_on_arrival);

/* ---------- globals */

static real const k_postcombat_approach_distance = 1.5f;
static real const k_prop_awareness_high = 0.8f;
static short k_behavior_return_none = NONE;
static short k_behavior_return_continue = -2;
static short k_behavior_return_finished = -3;

static profile_section profile_section_ai_action_selection_child_list = { "ai_action_selection_child_list", NONE, true };
static profile_section profile_section_ai_action_selection_decision = { "ai_action_selection_decision", NONE, true };
static profile_section profile_section_ai_action_selection_performance = { "ai_action_selection_performance", NONE, true };
static profile_section profile_section_ai_general_action_selection = { "ai_general_action_selection", NONE, true };
static profile_section profile_section_ai_action_selection_deactivate_behavior = { "ai_action_selection_deactivate_behavior", NONE, true };
static profile_section profile_section_ai_action_selection_activate_behavior = { "ai_action_selection_activate_behavior", NONE, true };

behavior_log_entry behavior_log[k_max_behavior_log_entries];
short current_log_entry;
long global_condition_flags;
custom_child_entry global_stimulus_behavior_children[MAXIMUM_BEHAVIOR_STIMULI][NUMBER_OF_BEHAVIORS];
byte global_stimulus_behavior_num_children[NUMBER_OF_BEHAVIORS];
unsigned long global_stimulus_behavior_valid_flags[5];
child_entry *g_precomputed_child_entries[k_max_precomputed_child_entries];
precomputed_child_list g_precomputed_child_list_indices[NUMBER_OF_BEHAVIORS][k_actor_type_count];
c_static_flags<k_behavior_names_count> global_style_vector;

long g_action_selection_nonce = NONE;
long g_current_actions_nonce = NONE;

real k_max_linear_point_distance = 25.0f;

static real const k_vehicle_squad_adoption_distance = 3.0f;
static real const k_player_interested_time = 2.0f;

char const *behavior_names[k_behavior_names_count] =
{
	"------GENERAL------",
	"root",
	"null",
	"null_discrete",
	"obey",
	"guard",
	"follow behavior",
	"ready",
	"smash_obstacle",
	"destroy_obstacle",
	"perch",
	"cover_friend",
	"blind_panic",
	"------ENGAGE------",
	"engage",
	"fight",
	"melee_charge",
	"melee_leaping_charge",
	"surprise",
	"grenade_impulse",
	"anti_vehicle_grenade",
	"stalk",
	"berserk_wander_impulse",
	"------BERSERK------",
	"last_man_berserk",
	"stuck_with_grenade_berserk",
	"------PRESEARCH------",
	"presearch",
	"presearch uncover",
	"destroy_cover",
	"suppressing fire",
	"grenade_uncover",
	"leap_on_cover",
	"------SEARCH------",
	"search",
	"uncover",
	"investigate",
	"pursuit_sync",
	"pursuit",
	"postsearch",
	"coverme_investigate",
	"------SELF-DEFENSE------",
	"self_preservation",
	"cover",
	"cover peek",
	"avoid",
	"evasion_impulse",
	"dive_impulse",
	"danger cover impulse",
	"danger crouch impulse",
	"proximity_melee",
	"proximity_self_preservation",
	"unreachable_enemy_cover",
	"scary_target_cover",
	"group_emerge",
	"------RETREAT------",
	"retreat",
	"retreat_grenade",
	"flee",
	"cower",
	"low_shield_retreat",
	"scary_target_retreat",
	"leader_dead_retreat",
	"peer_dead_retreat",
	"danger_retreat",
	"proximity_retreat",
	"charge when cornered",
	"surprise_retreat",
	"overheated_weapon_retreat",
	"------AMBUSH------",
	"ambush",
	"coordinated_ambush",
	"proximity_ambush",
	"vulnerable_enemy_ambush",
	"nowhere_to_run_ambush",
	"------VEHICLE------",
	"vehicle",
	"enter_friendly_vehicle",
	"re-enter_flipped_vehicle",
	"vehicle_entry_engage_impulse",
	"vehicle_board",
	"vehicle_fight",
	"vehicle_charge",
	"vehicle_ram_behavior",
	"vehicle_cover",
	"damage_vehicle_cover",
	"exposed_rear_cover_impulse",
	"player_endagered_cover_impulse",
	"vehicle_avoid",
	"vehicle_pickup",
	"vehicle_player_pickup",
	"vehicle_exit_impulse",
	"danger_vehicle_exit_impulse",
	"vehicle_flip",
	"vehicle_turtle",
	"vehicle_engage_patrol_impulse",
	"vehicle_engage_wander_impulse",
	"------POSTCOMBAT------",
	"postcombat",
	"post_postcombat",
	"check_friend",
	"shoot_corpse",
	"postcombat_approach",
	"------ALERT------",
	"alert",
	"------IDLE------",
	"idle",
	"wander behavior",
	"flight_wander",
	"patrol",
	"fall_sleep",
	"------BUGGERS------",
	"bugger_ground_uncover",
	"------SWARMS------",
	"swarm_root",
	"swarm_attack",
	"support_attack",
	"infect",
	"scatter",
	"eject parasite",
	"flood_self_preservation",
	"juggernaut flurry",
	"------SENTINELS------",
	"enforcer weapon control",
	"grapple",
	"------SPECIAL------",
	"formation",
	"grunt scared by elite",
	"stunned",
	"cure_isolation",
	"deploy_turret",
	"", "", "", "", "", "", "", "", "", "",
	"", "", "", "", "", "", "", "", "", "",
	"", "", "", "", "", "", "", "", ""
};

char const *condition_flag_names[k_behavior_condition_flag_count] =
{
	"asleep",
	"idle",
	"alert",
	"active",
	"uninspected orphan",
	"definite orphan",
	"certain orphan",
	"visible enemy",
	"clear los enemy",
	"dangerous enemy",
	"no vehicle",
	"vehicle driver",
	"vehicle passenger"
};

/* ---------- code */

void behaviors_initialize(void)
{
	short entry_index = 0;

	match_vassert(THIS_FILE, 0x1bf, (k_behavior_names_count % 32) == 0, "The behavior_names array must align to 32 elements");

	for (short type_index = 0; type_index < k_actor_type_count; type_index++)
	{
		custom_child_list *custom_lists[NUMBER_OF_BEHAVIORS];
		csmemset(custom_lists, 0, sizeof(custom_lists));
		custom_behavior_list *actor_custom_list = &global_custom_behavior_list[type_index];

		for (short custom_index = 0; custom_index < actor_custom_list->num_entries; custom_index++)
		{
			custom_lists[actor_custom_list->list[custom_index].parent] = &actor_custom_list->list[custom_index];
		}

		for (short behavior_index = 0; behavior_index < NUMBER_OF_BEHAVIORS; behavior_index++)
		{
			Behavior_header *header = global_behavior_list[behavior_index];
			if (header != NULL && MUTEX_HEADER(header))
			{
				Mutex_group *mutex = (Mutex_group *)header;
				custom_child_list *custom_children = custom_lists[behavior_index];
				child_entry *temp_child_list[k_max_child_entries];
				short number_of_children = 0;

				number_of_children = construct_child_list_internal(temp_child_list, custom_children, mutex->children, mutex->num_children);
				match_vassert(THIS_FILE, 478, entry_index + number_of_children < k_max_precomputed_child_entries, "AI ERROR: Ran out of precomputed child entries. Tell NAIMAD!");

				g_precomputed_child_list_indices[behavior_index][type_index].start_index = entry_index;
				g_precomputed_child_list_indices[behavior_index][type_index].count = (char)number_of_children;
				if (number_of_children > 0)
				{
					csmemcpy(&g_precomputed_child_entries[entry_index], temp_child_list, number_of_children * sizeof(child_entry *));
					entry_index += number_of_children;
				}
			}
			else
			{
				g_precomputed_child_list_indices[behavior_index][type_index].start_index = NONE;
				g_precomputed_child_list_indices[behavior_index][type_index].count = 0;
			}
		}
	}
}

short construct_child_list_internal(
	child_entry **output_children,
	struct custom_child_list *custom_child_list,
	child_entry *default_children,
	short number_of_default_children)
{
	short number_of_children = 0;
	short custom_child_index = 0;
	short default_child_index = 0;
	short last_default_behavior_index = k_behavior_return_none;
	short number_of_custom_children = 0;

	if (custom_child_list != NULL)
	{
		number_of_custom_children = custom_child_list->num_children;
	}

	while (number_of_children < k_max_child_entries)
	{
		bool found = false;
		if (custom_child_index < number_of_custom_children)
		{
			match_assert(THIS_FILE, 522, custom_child_list);
			custom_child_entry *custom_child = &custom_child_list->children[custom_child_index];
			match_assert(THIS_FILE, 524, custom_child);
			switch (custom_child->type)
			{
			case _custom_entry_type_pre:
				found = true;
				break;
			case _custom_entry_type_after:
				if (last_default_behavior_index == custom_child->behavior_index)
				{
					found = true;
				}
				break;
			case _custom_entry_type_replace:
				if (default_children[default_child_index].behavior_index == custom_child->behavior_index)
				{
					default_child_index++;
					found = true;
				}
				break;
			case _custom_entry_type_post:
				if (default_child_index >= number_of_default_children)
				{
					found = true;
				}
				break;
			case _custom_entry_type_before:
				match_vassert(THIS_FILE, 550, false, "AI ERROR: _custom_entry_type_before not allowed in actor-type-specific behavior tree construction");
				break;
			}

			if (found)
			{
				output_children[number_of_children] = &custom_child->entry;
				custom_child_index++;
			}
		}

		if (!found && default_child_index < number_of_default_children)
		{
			output_children[number_of_children] = &default_children[default_child_index];
			last_default_behavior_index = default_children[default_child_index].behavior_index;
			default_child_index++;
			found = true;
		}

		if (found)
		{
			number_of_children++;
		}
		else
		{
			break;
		}
	}

	return number_of_children;
}

void mark_executing_behaviors(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	g_current_actions_nonce++;
	for (short c = 0; c <= actor->state.leaf_layer; c++)
	{
		if (action_valid(actor->state.behavior_states[c].behavior_index))
		{
			global_behavior_list[actor->state.behavior_states[c].behavior_index]->executing = g_current_actions_nonce;
		}
	}
}

short actor_executing_layer(long actor_index, short behavior_index)
{
	short result = NONE;
	actor_datum *actor = actor_get(actor_index);
	for (short c = 0; c <= actor->state.leaf_layer; c++)
	{
		if (actor->state.behavior_states[c].behavior_index == behavior_index)
		{
			result = c;
			break;
		}
	}
	return result;
}

bool actor_executing(long actor_index, short behavior_index)
{
	return actor_executing_layer(actor_index, behavior_index) != NONE;
}

short behavior_update_running_child(long actor_index, short layer, behavior_state *new_state_data, short *output_running_behavior_index)
{
	actor_datum *actor = actor_get(actor_index);
	behavior_state *state_data = &actor->state.behavior_states[layer];
	behavior_state *child_state_data = &actor->state.behavior_states[layer + 1];
	short result = k_behavior_return_none;
	short running_behavior_index = NONE;

	if (child_state_data->status == _behavior_status_executing &&
		action_valid(child_state_data->behavior_index) &&
		state_data->selected_child != NONE)
	{
		Behavior_header *current_header = global_behavior_list[actor->state.behavior_states[layer + 1].behavior_index];
		if (behavior_allowed(current_header, child_state_data->behavior_index))
		{
			Behavior *bchild = (Behavior *)current_header;
			if (bchild->next != NULL)
			{
				result = bchild->next(actor_index, child_state_data, new_state_data);
			}
			else
			{
				result = k_behavior_return_continue;
			}

			if (result == k_behavior_return_continue)
			{
				running_behavior_index = child_state_data->behavior_index;
			}
			else
			{
				child_state_data->status = _behavior_status_finished;
				if (action_valid(result))
				{
					Behavior_header *next_child = global_behavior_list[result];
					if (behavior_allowed(next_child, result))
					{
						running_behavior_index = result;
					}
					else
					{
						state_data->selected_child = NONE;
						result = k_behavior_return_none;
					}
				}
				else if (result == k_behavior_return_finished)
				{
					state_data->selected_child = NONE;
				}
				else
				{
					state_data->selected_child = NONE;
					result = k_behavior_return_none;
				}
			}
		}
		else
		{
			state_data->selected_child = NONE;
		}
	}
	else
	{
		state_data->selected_child = NONE;
	}

	*output_running_behavior_index = running_behavior_index;
	return result;
}

void clear_stimulus_children(child_entry **children, short num_children)
{
	for (short i = 0; i < num_children; i++)
	{
		children[i]->next = NULL;
	}
}

child_entry **construct_child_list(long actor_index, short behavior_index, bool *has_stimulus, short *number_of_children_ref)
{
	actor_datum *actor = actor_get(actor_index);
	child_entry **child_list = NULL;
	short number_of_children = 0;
	Behavior_header *behavior = global_behavior_list[behavior_index];

	profile_enter(profile_section_ai_action_selection_child_list);
	match_assert(THIS_FILE, 831, number_of_children_ref);

	child_list = &g_precomputed_child_entries[g_precomputed_child_list_indices[behavior_index][actor->meta.type].start_index];
	number_of_children = g_precomputed_child_list_indices[behavior_index][actor->meta.type].count;
	*has_stimulus = attach_stimulus_children(behavior->index, child_list, number_of_children);

	profile_exit(profile_section_ai_action_selection_child_list);
	*number_of_children_ref = number_of_children;
	return child_list;
}

static bool attach_stimulus_children(short parent_index, child_entry **children, short count)
{
	bool result = false;
	match_assert(THIS_FILE, 0x2f2, action_valid(parent_index));

	if (BIT_VECTOR_TEST_FLAG(global_stimulus_behavior_valid_flags, parent_index))
	{
		result = true;
		clear_stimulus_children(children, count);

		for (long i = 0; i < global_stimulus_behavior_num_children[parent_index]; i++)
		{
			custom_child_entry *custom_entry = &global_stimulus_behavior_children[i][parent_index];
			if (custom_entry->type == _custom_entry_type_pre)
			{
				stimulus_attach_sibling(children[0], &custom_entry->entry, _child_entry_pre);
			}
			else if (custom_entry->type == _custom_entry_type_post)
			{
				stimulus_attach_sibling(children[count - 1], &custom_entry->entry, _child_entry_post);
			}
			else
			{
				for (short j = 0; j < count; j++)
				{
					child_entry *child = children[j];
					if (child->behavior_index == custom_entry->behavior_index)
					{
						if (custom_entry->type == _custom_entry_type_before)
						{
							stimulus_attach_sibling(child, &custom_entry->entry, _child_entry_pre);
						}
						else if (custom_entry->type == _custom_entry_type_replace)
						{
							stimulus_attach_sibling(child, &custom_entry->entry, _child_entry_replace);
						}
						else if (custom_entry->type == _custom_entry_type_after)
						{
							stimulus_attach_sibling(child, &custom_entry->entry, _child_entry_post);
						}
						break;
					}
				}
			}
		}
	}

	return result;
}

static void stimulus_attach_sibling(child_entry *base, child_entry *sibling, short type)
{
	if (type == _child_entry_pre || base->next == NULL)
	{
		sibling->next = base->next;
		base->next = sibling;
	}
	else
	{
		child_entry *curr = base;
		while (curr != NULL)
		{
			if (curr->next == NULL || type <= curr->next->type)
			{
				sibling->next = curr->next;
				curr->next = sibling;
				break;
			}
			curr = curr->next;
		}
	}
	sibling->type = type;
}

short behavior_decide_sequential(long actor_index, short layer, behavior_state *new_state_data)
{
	short number_of_children = 0;
	bool has_stimuli;
	child_entry **child_list;
	short desire_result = 0;
	short child_index_result = NONE;
	actor_datum *actor = actor_get(actor_index);
	behavior_state *state_data = &actor->state.behavior_states[layer];
	short initial_child_index = state_data->selected_child;
	short running_child_behavior_index;
	short result = behavior_update_running_child(actor_index, layer, new_state_data, &running_child_behavior_index);

	if (result == k_behavior_return_finished)
	{
		result = k_behavior_return_none;
	}
	else if (result == k_behavior_return_none)
	{
		child_list = construct_child_list(actor_index, state_data->behavior_index, &has_stimuli, &number_of_children);
		if (initial_child_index < number_of_children - 1)
		{
			result = behavior_decide_internal(
				actor_index,
				child_list,
				(short)(initial_child_index == NONE ? 0 : initial_child_index),
				number_of_children,
				state_data,
				new_state_data,
				NONE,
				has_stimuli,
				initial_child_index != NONE,
				&desire_result,
				&child_index_result);
		}
		if (result != k_behavior_return_none)
		{
			state_data->selected_child = child_index_result;
		}
	}

	return result;
}

static short behavior_decide_internal(
	long actor_index,
	child_entry **children,
	short start_index,
	short end_index,
	behavior_state *state_data,
	behavior_state *new_state_data,
	short running_child_behavior,
	bool has_stimulus,
	bool skip_start,
	short *out_desire,
	short *out_child_index)
{
	short highest_desire = _desire_none;
	short highest_index = k_behavior_return_none;
	short child_index = NONE;

	for (short current_child_index = start_index; current_child_index < end_index; current_child_index++)
	{
		short temp_index;
		short desire;
		child_entry *stimulus = NULL;
		if (has_stimulus)
		{
			stimulus = children[current_child_index]->next;
			if (stimulus != NULL)
			{
				bool found_child = false;
				bool child_replaced = false;
				while (stimulus != NULL && stimulus->type < _child_entry_post)
				{
					if (skip_start && current_child_index == start_index)
					{
						// Skip leading stimuli when resuming after the initial child.
					}
					else
					{
						test_child_entry(actor_index, stimulus, &temp_index, &desire, state_data, new_state_data);
						if (desire > highest_desire)
						{
							highest_desire = desire;
							highest_index = temp_index;
							child_index = current_child_index;
							if (desire > _desire_possible)
							{
								found_child = true;
								break;
							}
						}
					}
					if (stimulus->type == _child_entry_replace)
					{
						child_replaced = true;
					}
					stimulus = stimulus->next;
				}
				if (found_child)
				{
					break;
				}
				if (child_replaced)
				{
					continue;
				}
			}
		}

		if (running_child_behavior == children[current_child_index]->behavior_index)
		{
			state_data->selected_child = current_child_index;
			break;
		}

		if (skip_start && current_child_index == start_index)
		{
			// Only the trailing stimuli remain to be tested for this child.
		}
		else if (running_child_behavior == NONE || children[current_child_index]->override)
		{
			test_child_entry(actor_index, children[current_child_index], &temp_index, &desire, state_data, new_state_data);
			if (desire > highest_desire)
			{
				highest_desire = desire;
				highest_index = temp_index;
				child_index = current_child_index;
				if (desire > _desire_possible)
				{
					break;
				}
			}
		}

		if (stimulus != NULL)
		{
			bool found_child = false;
			while (stimulus != NULL)
			{
				test_child_entry(actor_index, stimulus, &temp_index, &desire, state_data, new_state_data);
				if (desire > highest_desire)
				{
					highest_desire = desire;
					highest_index = temp_index;
					child_index = current_child_index;
					if (desire > _desire_possible)
					{
						found_child = true;
						break;
					}
				}
				stimulus = stimulus->next;
			}
			if (found_child)
			{
				break;
			}
		}
	}

	*out_desire = highest_desire;
	*out_child_index = child_index;
	return highest_index;
}

inline void test_child_entry(
	long actor_index,
	child_entry *child,
	short *bindex,
	short *desire,
	behavior_state *state_data,
	behavior_state *new_state_data)
{
	{
		static profile_section profile_section_ai_action_selection_test_child = { "ai_action_selection_test_child", NONE, true };

		profile_enter(profile_section_ai_action_selection_test_child);

		short temp_index = child->behavior_index;
		*bindex = NONE;
		*desire = _desire_none;

		if (action_valid(temp_index))
		{
			Behavior_header *header = global_behavior_list[temp_index];
			if (behavior_allowed(header, temp_index))
			{
				actor_datum *actor = actor_get(actor_index);
				if (child->timer_index == _child_entry_timer_none ||
					(child->timer_index == _child_entry_timer_once && state_data->activation_time == game_time_get()) ||
					BEHAVIOR_TIMER_EXPIRED(actor, child->timer_index, child->seconds))
				{
					if (IMPULSE_HEADER(header))
					{
						Behavior_impulse *impulse = (Behavior_impulse *)header;
						static profile_section profile_section_ai_action_selection_get_impulse = { "ai_action_selection_get_impulse", NONE, true };
						profile_enter(profile_section_ai_action_selection_get_impulse);
						short target_behavior_index = impulse->get_impulse(actor_index, new_state_data);
						profile_exit(profile_section_ai_action_selection_get_impulse);
						if (action_valid(target_behavior_index))
						{
							Behavior_header *target_header = global_behavior_list[target_behavior_index];
							if (behavior_allowed(target_header, target_behavior_index))
							{
#ifdef DEBUG
								actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
								csstrnzcat(actor_debug->actor_decisions, behavior_names[temp_index], sizeof(actor_debug->actor_decisions));
								csstrnzcat(actor_debug->actor_decisions, "->", sizeof(actor_debug->actor_decisions));
#endif
								*bindex = target_behavior_index;
								*desire = _desire_important;
							}
						}
					}
					else
					{
						Behavior *btemp = (Behavior *)header;
						*bindex = temp_index;
						{
							static profile_section profile_section_ai_action_selection_get_desire = { "ai_action_selection_get_desire", NONE, true };
							profile_enter(profile_section_ai_action_selection_get_desire);
							if (btemp->get_desire != NULL)
							{
								*desire = btemp->get_desire(actor_index);
							}
							else
							{
								*desire = _desire_none;
							}
							profile_exit(profile_section_ai_action_selection_get_desire);
						}
					}

					BEHAVIOR_TIMER_SET(actor, child->timer_index);
				}
			}
		}

		profile_exit(profile_section_ai_action_selection_test_child);
	}
}

short behavior_decide_sequential_looping(long actor_index, short layer, behavior_state *new_state_data)
{
	short number_of_children = 0;
	bool has_stimuli;
	child_entry **child_list;
	short desire_result = 0;
	short child_index_result = NONE;
	actor_datum *actor = actor_get(actor_index);
	behavior_state *state_data = &actor->state.behavior_states[layer];
	short initial_child_index = state_data->selected_child;
	short running_child_behavior_index;
	short result = behavior_update_running_child(actor_index, layer, new_state_data, &running_child_behavior_index);

	if (result == k_behavior_return_finished)
	{
		result = k_behavior_return_none;
	}
	else if (result == k_behavior_return_none)
	{
		child_list = construct_child_list(actor_index, state_data->behavior_index, &has_stimuli, &number_of_children);
		if (initial_child_index < number_of_children - 1)
		{
			result = behavior_decide_internal(
				actor_index,
				child_list,
				(short)(initial_child_index == NONE ? 0 : initial_child_index),
				number_of_children,
				state_data,
				new_state_data,
				NONE,
				has_stimuli,
				initial_child_index != NONE,
				&desire_result,
				&child_index_result);
		}
		if (result == k_behavior_return_none && initial_child_index > 0)
		{
			result = behavior_decide_internal(
				actor_index,
				child_list,
				0,
				initial_child_index,
				state_data,
				new_state_data,
				NONE,
				has_stimuli,
				false,
				&desire_result,
				&child_index_result);
		}
		if (result != k_behavior_return_none)
		{
			state_data->selected_child = child_index_result;
		}
	}

	return result;
}

short behavior_decide_prioritized(long actor_index, short layer, behavior_state *new_state_data)
{
	short number_of_children = 0;
	bool has_stimuli;
	child_entry **child_list;
	short desire_result;
	short child_index_result;
	short behavior_index_result;
	actor_datum *actor = actor_get(actor_index);
	behavior_state *state_data = &actor->state.behavior_states[layer];
	short running_child_behavior_index;
	short result = behavior_update_running_child(actor_index, layer, new_state_data, &running_child_behavior_index);

	if (result == k_behavior_return_finished)
	{
		result = k_behavior_return_none;
	}
	else
	{
		child_list = construct_child_list(actor_index, state_data->behavior_index, &has_stimuli, &number_of_children);
		behavior_index_result = behavior_decide_internal(
			actor_index,
			child_list,
			0,
			running_child_behavior_index == NONE ? number_of_children : state_data->selected_child,
			state_data,
			new_state_data,
			running_child_behavior_index,
			has_stimuli,
			false,
			&desire_result,
			&child_index_result);
		if ((result == k_behavior_return_none && desire_result > _desire_none) || desire_result > _desire_possible)
		{
			result = behavior_index_result;
			state_data->selected_child = child_index_result;
		}
	}

	return result;
}

long behavior_build_condition_flags(long actor_index)
{
	long result = 0;
	actor_datum *actor = actor_get(actor_index);
	short vstatus = _vehicle_none;

	if (actor->input.passenger)
	{
		vstatus = _vehicle_passenger;
	}
	else if (actor->input.driver)
	{
		vstatus = _vehicle_driver;
	}

	result = FLAG(actor->state.combat_status) | VEHICLE_CONDITION(vstatus);
	return result;
}

void action_selection(long actor_index)
{
	profile_enter(profile_section_ai_general_action_selection);

	actor_datum *actor = actor_get(actor_index);
	short layer = 0;
	bool finished = false;
	bool failed = false;
	behavior_state new_state;

	g_action_selection_nonce++;
	generate_style_vector(actor_index, &global_style_vector);
	global_condition_flags = behavior_build_condition_flags(actor_index);
	csmemset(global_stimulus_behavior_valid_flags, 0, sizeof(global_stimulus_behavior_valid_flags));

	for (short i = 0; i < MAXIMUM_BEHAVIOR_STIMULI; i++)
	{
		behavior_stimulus *stimulus = &actor->state.stimuli[i];
		if (stimulus->behavior_index != NONE)
		{
			match_assert(THIS_FILE, 1403, action_valid(stimulus->parent_index) && action_valid(stimulus->behavior_index));
			if (!BIT_VECTOR_TEST_FLAG(global_stimulus_behavior_valid_flags, stimulus->parent_index))
			{
				BIT_VECTOR_SET_FLAG(global_stimulus_behavior_valid_flags, stimulus->parent_index, true);
				global_stimulus_behavior_num_children[stimulus->parent_index] = 0;
			}
			custom_child_entry *custom_entry = &global_stimulus_behavior_children[global_stimulus_behavior_num_children[stimulus->parent_index]][stimulus->parent_index];
			custom_entry->type = stimulus->insertion_type;
			custom_entry->behavior_index = stimulus->target_behavior_index;
			custom_entry->entry.behavior_index = stimulus->behavior_index;
			custom_entry->entry.override = true;
			custom_entry->entry.timer_index = _child_entry_timer_none;
			custom_entry->entry.seconds = 0.0f;
			custom_entry->entry.next = NULL;
			global_stimulus_behavior_num_children[stimulus->parent_index]++;
		}
	}

	if (actor->state.disallow_retreating)
	{
		global_behavior_list[_retreat_behavior]->disallowed = g_action_selection_nonce;
	}

	behavior_log_reset();
#ifdef DEBUG
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
	actor_debug->action_selection_failed = false;
	actor_debug->actor_decisions[0] = '\0';
#endif

	do
	{
		if (layer < 0)
		{
#ifdef DEBUG
			if (ai_debug.render_action_selection_failure)
			{
				error(_error_silent, "ERROR: Action-selection FAILED ENTIRELY (tell naimad)\n");
				behavior_log_display();
			}
			actor_debug->action_selection_failed = true;
#endif
			failed = true;
			break;
		}

		match_assert(THIS_FILE, 1461, (layer >= 0) && (layer < MAX_BEHAVIOR_LAYERS));
		short behavior_index = actor->state.behavior_states[layer].behavior_index;
		behavior_log_enter("Executing layer", behavior_index, false);

		if (!action_valid(behavior_index))
		{
			if (!actor->meta.swarm)
			{
				behavior_index = _root_behavior;
			}
			else
			{
				behavior_index = _swarm_root_behavior;
			}
			behavior_log_enter("Reverting to root behavior", behavior_index, false);
			if (!behavior_change(actor_index, 0, behavior_index, NULL))
			{
				behavior_log_enter("Couldn't run root!", behavior_index, true);
				layer--;
				continue;
			}
		}

		Behavior_header *header = global_behavior_list[behavior_index];
		match_assert(THIS_FILE, 1488, !IMPULSE_HEADER(header));
		Behavior *behavior = (Behavior *)header;
		behavior_state *bstate = (layer < MAX_BEHAVIOR_LAYERS) ? &actor->state.behavior_states[layer] : NULL;

#ifdef DEBUG
		csstrnzcat(actor_debug->actor_decisions, behavior_names[behavior_index], sizeof(actor_debug->actor_decisions));
		csstrnzcat(actor_debug->actor_decisions, ".", sizeof(actor_debug->actor_decisions));
#endif

		if (!behavior_allowed(header, behavior_index))
		{
			behavior_log_enter("ERROR: Running a disallowed behavior", behavior_index, true);
			layer--;
			continue;
		}

		if (bstate->status == _behavior_status_finished)
		{
			behavior_log_enter("ERROR: Attempting to run a finished behavior", behavior_index, true);
			header->disallowed = g_action_selection_nonce;
			layer--;
			continue;
		}

		if (PRIMITIVE_HEADER(behavior))
		{
			profile_enter(profile_section_ai_action_selection_performance);
			Primitive_behavior *pbehavior = (Primitive_behavior *)behavior;
			bool success = (pbehavior->perform != NULL) ? pbehavior->perform(actor_index, bstate) : true;
			if (success)
			{
				finished = true;
			}
			else
			{
				pbehavior->disallowed = g_action_selection_nonce;
				behavior_log_enter("WARNING: Could not perform", behavior_index, true);
				bstate->status = _behavior_status_failed;
				layer--;
			}
			profile_exit(profile_section_ai_action_selection_performance);
		}
		else
		{
			match_assert(THIS_FILE, 1537, MUTEX_HEADER(header));
			Mutex_group *mutex = (Mutex_group *)behavior;
			csmemset(&new_state, 0, sizeof(new_state));

			profile_enter(profile_section_ai_action_selection_decision);
			short child = mutex->decide(actor_index, layer, &new_state);
			profile_exit(profile_section_ai_action_selection_decision);

			if (child == k_behavior_return_none)
			{
				behavior_log_enter("WARNING: Mutex group could not decide on a child", behavior_index, true);
				behavior->disallowed = g_action_selection_nonce;
				layer--;
			}
			else
			{
				Behavior_header *behavior_child;
				long child_index;
				if (child == k_behavior_return_continue)
				{
					behavior_log_enter("Continuing child", NONE, false);
					child_index = actor->state.behavior_states[layer + 1].behavior_index;
					behavior_child = global_behavior_list[child_index];
				}
				else
				{
					match_assert(THIS_FILE, 1573, action_valid(child));
					behavior_log_enter("Chose child", child, false);
					behavior_child = global_behavior_list[child];
					child_index = child;
				}

				if (!behavior_allowed(behavior_child, child_index))
				{
					behavior_log_enter(
						csnzprintf(temporary, sizeof(temporary), "ERROR: Mutex %s chose a disallowed child", behavior_names[behavior_index]),
						child,
						true);
					behavior->disallowed = g_action_selection_nonce;
					layer--;
				}
				else if (child == k_behavior_return_continue)
				{
					layer++;
				}
				else
				{
					bool success = false;
					match_assert(THIS_FILE, 1596, action_valid(child));
					short new_layer = behavior_find_layer(actor, layer, child);
					if (new_layer != NONE)
					{
						success = behavior_change(actor_index, new_layer, child, &new_state);
					}
					if (success)
					{
						behavior_log_enter("Successfully activated child", child, false);
						layer = new_layer;
					}
					else
					{
						behavior_child->disallowed = g_action_selection_nonce;
						behavior_log_enter("Could not activate child", child, true);
						behavior_state *failed_state = (new_layer < MAX_BEHAVIOR_LAYERS) ? &actor->state.behavior_states[new_layer] : NULL;
						failed_state->status = _behavior_status_failed;
					}
				}
			}
		}
	}
	while (!finished);

	if (!failed)
	{
		actor_stimulus_clear(actor_index);
		mark_executing_behaviors(actor_index);
	}

	profile_exit(profile_section_ai_general_action_selection);
}

static void generate_style_vector(long actor_index, c_static_flags<k_behavior_names_count> *style_vector)
{
	actor_datum *actor = actor_get(actor_index);
	bool found_script_style = false;
	bool found_character_style = false;

	if (actor->commands.first_command_script_index != NONE)
	{
		command_script_datum *cs = DATUM_GET(command_script_data, actor->commands.first_command_script_index, command_script_datum);
		if (cs->style_index_valid)
		{
			style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, cs->style_index);
			match_assert(THIS_FILE, 1322, style);
			*style_vector = style->behavior_flags;
			found_script_style = true;
		}
	}

	if (!found_script_style)
	{
		if (actor->meta.squad_index != NONE)
		{
			squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
			*style_vector = squad->style_bitvector;
		}
		else
		{
			*style_vector = style_all;
		}
	}

	if (actor->input.root_vehicle_index != NONE && !actor->input.boarding)
	{
		unit_datum *vehicle_unit = unit_get(actor->input.root_vehicle_index);
		character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle_unit->definition_index);
		if (vehicle_properties != NULL && vehicle_properties->style.index != NONE)
		{
			style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, vehicle_properties->style.index);
			style_vector->and_range(style_vector, &style->behavior_flags, NUMBER_OF_BEHAVIORS);
			found_character_style = true;
		}
	}

	if (!found_character_style)
	{
		struct character_definition *character_definition = character_definition_get(actor->meta.character_definition_index);
		match_assert(THIS_FILE, 1363, character_definition);
		if (character_definition->style_reference.index != NONE)
		{
			style_definition *style = (style_definition *)tag_get(STYLE_DEFINITION_TAG, character_definition->style_reference.index);
			style_vector->and_range(style_vector, &style->behavior_flags, NUMBER_OF_BEHAVIORS);
		}
	}
}

short behavior_find_layer(actor_datum *actor, short cur_layer, short child)
{
	short result = NONE;
	Behavior_header *header = global_behavior_list[child];
	Behavior *behavior = (Behavior *)header;

	match_assert(THIS_FILE, 1651, !IMPULSE_HEADER(header));

	if (behavior->parent != NONE)
	{
		short parent_layer = NONE;
		for (short temp = cur_layer; temp >= 0; temp--)
		{
			if (actor->state.behavior_states[temp].behavior_index == behavior->parent ||
				actor->state.behavior_states[temp].behavior_index == _obey_behavior)
			{
				parent_layer = temp;
				break;
			}
		}
		if (parent_layer == NONE)
		{
			parent_layer = 0;
		}
		if (parent_layer < MAX_BEHAVIOR_LAYERS - 1)
		{
			result = parent_layer + 1;
		}
	}
	else if (cur_layer < MAX_BEHAVIOR_LAYERS - 1)
	{
		result = cur_layer + 1;
	}

	return result;
}

bool behavior_change(long actor_index, short layer, short next, behavior_state *new_data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	Behavior_header *header = global_behavior_list[next];

	match_assert(THIS_FILE, 1694, !IMPULSE_HEADER(header));
	Behavior *behavior = (Behavior *)header;

	if (data_mine_tracking_event(_event_actor_behavior_change))
	{
		data_mine_insert_behavior(actor_index, next);
	}

	if (new_data != NULL)
	{
		new_data->behavior_index = next;
	}

	if (behavior->activate != NULL)
	{
		profile_enter(profile_section_ai_action_selection_activate_behavior);
		result = behavior->activate(actor_index, new_data);
		profile_exit(profile_section_ai_action_selection_activate_behavior);
	}
	else
	{
		result = true;
	}

	if (result)
	{
		for (short c = actor->state.leaf_layer; c >= layer; c--)
		{
			Behavior *temp = (Behavior *)global_behavior_list[actor->state.behavior_states[c].behavior_index];
			if (temp->deactivate != NULL)
			{
				profile_enter(profile_section_ai_action_selection_deactivate_behavior);
				temp->deactivate(actor_index, (c < MAX_BEHAVIOR_LAYERS) ? &actor->state.behavior_states[c] : NULL);
				profile_exit(profile_section_ai_action_selection_deactivate_behavior);
			}
			match_vassert(THIS_FILE, 1731, c >= 0 && c < _countof(actor->state.behavior_states), "c>=0 && c < _countof(actor->state.behavior_state)");
			actor->state.behavior_states[c].behavior_index = NONE;
			actor->state.behavior_states[c].status = _behavior_status_finished;
		}

		actor->state.leaf_layer = layer;
		behavior_state *new_state = (layer < MAX_BEHAVIOR_LAYERS) ? &actor->state.behavior_states[layer] : NULL;
		if (new_state != NULL)
		{
			if (new_data != NULL)
			{
				if (MUTEX_HEADER(header))
				{
					new_data->selected_child = NONE;
				}
				csmemcpy(new_state, new_data, sizeof(behavior_state));
			}
			else
			{
				new_state->behavior_index = next;
			}
			new_state->status = _behavior_status_executing;
			new_state->activation_time = game_time_get();
		}
	}

	return result;
}

bool behavior_stimulus_register(
	long actor_index,
	short behavior_index,
	short ticks,
	short desire,
	short parent_index,
	short target_behavior_index,
	short insertion_type)
{
	short slot = NONE;
	short lowest_priority = desire;
	bool result = false;
	actor_datum *actor = actor_get(actor_index);

	for (short i = 0; i < MAXIMUM_BEHAVIOR_STIMULI; i++)
	{
		behavior_stimulus *stimulus = &actor->state.stimuli[i];
		if (stimulus->behavior_index == NONE)
		{
			slot = i;
			break;
		}
		if (stimulus->desire < lowest_priority)
		{
			lowest_priority = stimulus->desire;
			slot = i;
		}
	}

	if (slot != NONE)
	{
		behavior_stimulus *stimulus = &actor->state.stimuli[slot];
		stimulus->behavior_index = behavior_index;
		stimulus->desire = desire;
		stimulus->ticks = ticks;
		stimulus->parent_index = parent_index;
		stimulus->target_behavior_index = target_behavior_index;
		stimulus->insertion_type = insertion_type;
		result = true;
	}

	return result;
}

void behavior_update(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short bindex = actor->state.behavior_states[actor->state.leaf_layer].behavior_index;

	match_assert(THIS_FILE, 1816, action_valid(bindex));
	Behavior_header *primitive_header = global_behavior_list[bindex];
	if (PRIMITIVE_HEADER(primitive_header))
	{
		Primitive_behavior *primitive = (Primitive_behavior *)primitive_header;
		if (primitive->update != NULL)
		{
			primitive->update(actor_index, &actor->state.behavior_states[actor->state.leaf_layer]);
		}
	}
}

void behavior_control(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short bindex = actor->state.behavior_states[actor->state.leaf_layer].behavior_index;

	match_assert(THIS_FILE, 1835, action_valid(bindex));
	Behavior_header *leaf_header = global_behavior_list[bindex];
	if (PRIMITIVE_HEADER(leaf_header))
	{
		Primitive_behavior *leaf = (Primitive_behavior *)leaf_header;
		if (leaf->control != NULL)
		{
			leaf->control(actor_index, &actor->state.behavior_states[actor->state.leaf_layer]);
		}
	}
}

Behavior_header::Behavior_header(short index, short type, long condition_flags)
{
	this->index = index;
	this->type = type;
	this->condition_flags = condition_flags;
	this->disallowed = -2;
}

Behavior_impulse::Behavior_impulse(short index, long condition_flags, short (*get_impulse)(long, behavior_state *)) :
	Behavior_header(index, _behavior_type_impulse, condition_flags)
{
	this->get_impulse = get_impulse;
}

Behavior::Behavior(
	short index,
	short type,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *),
	short parent) :
	Behavior_header(index, type, condition_flags)
{
	this->get_desire = get_desire;
	this->next = next;
	this->activate = activate;
	this->deactivate = deactivate;
	this->parent = parent;
	this->flush_prop = NULL;
	this->flush_object = NULL;
	this->flush_structure_indices = NULL;
	this->flush_firing_position_indices = NULL;
	this->behavior_debug = NULL;
	this->joint = false;
}

Behavior::Behavior(
	short index,
	short type,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *),
	short parent,
	void (*flush_actor)(long, behavior_state *, long),
	void (*flush_prop)(long, behavior_state *, long),
	void (*flush_object)(long, behavior_state *, long),
	void (*flush_structure_indices)(long, behavior_state *),
	void (*flush_firing_position_indices)(long, behavior_state *, bool),
	void (*behavior_debug)(long, behavior_state *)) :
	Behavior_header(index, type, condition_flags)
{
	this->get_desire = get_desire;
	this->next = next;
	this->activate = activate;
	this->deactivate = deactivate;
	this->parent = parent;
	this->flush_actor = flush_actor;
	this->flush_prop = flush_prop;
	this->flush_object = flush_object;
	this->flush_structure_indices = flush_structure_indices;
	this->flush_firing_position_indices = flush_firing_position_indices;
	this->behavior_debug = behavior_debug;
	this->joint = false;
}

Primitive_behavior::Primitive_behavior(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *),
	short parent,
	bool (*perform)(long, behavior_state *),
	void (*update)(long, behavior_state *),
	void (*control)(long, behavior_state *)) :
	Behavior(index, _behavior_type_primitive, condition_flags, get_desire, next, activate, deactivate, parent)
{
	this->perform = perform;
	this->update = update;
	this->control = control;
}

Primitive_behavior::Primitive_behavior(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *),
	short parent,
	bool (*perform)(long, behavior_state *),
	void (*update)(long, behavior_state *),
	void (*control)(long, behavior_state *),
	void (*flush_actor)(long, behavior_state *, long),
	void (*flush_prop)(long, behavior_state *, long),
	void (*flush_object)(long, behavior_state *, long),
	void (*flush_structure_indices)(long, behavior_state *),
	void (*flush_firing_position_indices)(long, behavior_state *, bool),
	void (*behavior_debug)(long, behavior_state *)) :
	Behavior(index, _behavior_type_primitive, condition_flags, get_desire, next, activate, deactivate, parent,
		flush_actor, flush_prop, flush_object, flush_structure_indices, flush_firing_position_indices, behavior_debug)
{
	this->perform = perform;
	this->update = update;
	this->control = control;
}

Mutex_group::Mutex_group(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *),
	short parent,
	short (*decide)(long, short, behavior_state *),
	short num_children,
	child_entry *children) :
	Behavior(index, _behavior_type_mutex, condition_flags, get_desire, next, activate, deactivate, parent)
{
	this->decide = decide;
	this->num_children = num_children;
	this->children = children;
}

Mutex_group::Mutex_group(
	short index,
	long condition_flags,
	short (*get_desire)(long),
	short (*next)(long, behavior_state *, behavior_state *),
	bool (*activate)(long, behavior_state *),
	void (*deactivate)(long, behavior_state *),
	short parent,
	short (*decide)(long, short, behavior_state *),
	short num_children,
	child_entry *children,
	void (*flush_actor)(long, behavior_state *, long),
	void (*flush_prop)(long, behavior_state *, long),
	void (*flush_object)(long, behavior_state *, long),
	void (*flush_structure_indices)(long, behavior_state *),
	void (*flush_firing_position_indices)(long, behavior_state *, bool),
	void (*behavior_debug)(long, behavior_state *)) :
	Behavior(index, _behavior_type_mutex, condition_flags, get_desire, next, activate, deactivate, parent,
		flush_actor, flush_prop, flush_object, flush_structure_indices, flush_firing_position_indices, behavior_debug)
{
	this->decide = decide;
	this->num_children = num_children;
	this->children = children;
}

void verify_behavior_hierarchy(void)
{
	for (short c = 0; c < NUMBER_OF_BEHAVIORS; c++)
	{
		Behavior_header *header = global_behavior_list[c];
		match_assert(THIS_FILE, 2052, header->index == c);
	}
}

#ifdef DEBUG
void behavior_log_enter(char *message, short index, bool is_error)
{
	if (current_log_entry >= k_max_behavior_log_entries)
	{
		match_vwarn(THIS_FILE, 2066, false, "AI WARNING: Ran out of behavior log space: this is almost certainly an action selection error");
	}
	csstrnzcpy(behavior_log[current_log_entry].message, message, k_behavior_log_string_length);
	behavior_log[current_log_entry].behavior_index = index;
	current_log_entry++;
}
#endif

#ifdef DEBUG
void behavior_log_display(void)
{
	for (long c = 0; c < current_log_entry; c++)
	{
		if (behavior_log[c].behavior_index != NONE)
		{
			error(_error_silent, "%s: %s", behavior_log[c].message, behavior_names[behavior_log[c].behavior_index]);
		}
		else
		{
			error(_error_silent, "%s: <none>", behavior_log[c].message);
		}
	}
}

void behavior_log_reset(void)
{
	current_log_entry = 0;
}
#endif

/* ---------- behavior_alert */

short behavior_alert_get_desire(long actor_index)
{
	short result = _desire_possible;
	return result;
}

short behavior_alert_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

bool behavior_alert_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.mode = _actor_mode_combat;
	return true;
}

/* ---------- behavior_ambush */

short behavior_ambush_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_none;
}

bool behavior_ambush_activate(long actor_index, behavior_state *data)
{
	return true;
}

void behavior_ambush_deactivate(long actor_index, behavior_state *data)
{
}

short behavior_ambush_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	short result = behavior_decide_prioritized(actor_index, layer, new_state_data);
	if (result == k_behavior_return_none)
	{
		result = _engage_behavior;
	}
	return result;
}

/* ---------- behavior_avoid */

short behavior_avoid_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;

	if (actor->danger_zone.danger_type == _actor_danger_zone_none ||
		prop_ref_get(actor->danger_zone.pref_index)->status < _prop_status_acknowledged ||
		actor->danger_zone.attached_to_us ||
		actor->danger_zone.current_distance_from_center > SQR(actor->danger_zone.bounding_sphere_radius + 3.0f) ||
		actor->state.berserk)
	{
	}
	else
	{
		result = _desire_possible;
		bool destination_inside_danger_zone;
		bool inside_danger_zone;
		bool moving_into_danger;
		assess_danger(actor_index, 0.0f, &destination_inside_danger_zone, &inside_danger_zone, &moving_into_danger);
		if ((destination_inside_danger_zone || (moving_into_danger && !inside_danger_zone)) && !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, true);
		}
		if (inside_danger_zone || moving_into_danger)
		{
			result = _desire_important;
		}
	}

	return result;
}

static void assess_danger(long actor_index, real buffer_radius, bool *destination_inside_danger_zone_ref, bool *inside_danger_zone_ref, bool *moving_into_danger_ref)
{
	real_point3d predicted_danger_position;
	real_vector3d danger_vector;
	real dist_sq;
	bool destination_inside_danger_zone = false;
	bool inside_danger_zone = false;
	bool moving_into_danger = false;
	bool ignore = false;
	actor_datum *actor = actor_get(actor_index);
	object_datum *object = object_get(actor->danger_zone.object_index);
	real speed = magnitude3d(&object->object.translational_velocity);

	if (speed > 0.1f)
	{
		real_vector3d actor_to_object;
		vector_from_points3d(&actor->input.position.body_position, &actor->danger_zone.position, &actor_to_object);
		normalize3d(&actor_to_object);
		if (dot_product3d(&actor_to_object, &object->object.translational_velocity) > 0.1f)
		{
			ignore = true;
		}
	}

	if (ignore)
	{
		destination_inside_danger_zone = false;
		inside_danger_zone = false;
		moving_into_danger = false;
	}
	else
	{
		point_from_line3d(&actor->danger_zone.position, &actor->danger_zone.velocity, 1.5f, &predicted_danger_position);
		vector_from_points3d(&actor->danger_zone.position, &predicted_danger_position, &danger_vector);
		dist_sq = point_to_line_distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.position, &danger_vector);
		inside_danger_zone = dist_sq < SQR(actor->danger_zone.danger_radius + buffer_radius);

		if (actor_path_has_path(actor_index) && (destination_inside_danger_zone_ref != NULL || moving_into_danger_ref != NULL))
		{
			real_point3d world_endpoint;
			ai_point_get_position(&actor->control.path.path.endpoint.point, &world_endpoint);
			real destination_dist_sq = point_to_line_distance_squared3d(&world_endpoint, &actor->danger_zone.position, &danger_vector);
			destination_inside_danger_zone = destination_dist_sq < SQR(actor->danger_zone.danger_radius);

			if (moving_into_danger_ref != NULL && actor->control.moving && !inside_danger_zone && !destination_inside_danger_zone)
			{
				real_vector3d predicted_motion;
				scale_vector3d(&actor->control.moving_towards_vector, 3.0f, &predicted_motion);
				real motion_dist_sq = vector_to_line_distance_squared3d(&actor->input.position.body_position, &predicted_motion, &actor->danger_zone.position, &danger_vector);
				moving_into_danger = motion_dist_sq < SQR(actor->danger_zone.danger_radius);
			}
		}
		else
		{
			destination_inside_danger_zone = inside_danger_zone;
			moving_into_danger = false;
		}
	}

	if (destination_inside_danger_zone_ref != NULL)
	{
		*destination_inside_danger_zone_ref = destination_inside_danger_zone;
	}
	if (inside_danger_zone_ref != NULL)
	{
		*inside_danger_zone_ref = inside_danger_zone;
	}
	if (moving_into_danger_ref != NULL)
	{
		*moving_into_danger_ref = moving_into_danger;
	}
}

short behavior_avoid_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_continue;
	if (actor->danger_zone.danger_type == _actor_danger_zone_none || actor->danger_zone.attached_to_us)
	{
		result = k_behavior_return_none;
	}
	return result;
}

bool behavior_avoid_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	match_assert(BEHAVIOR_AVOID_INL, 0x28a, !actor->meta.swarm);

	if (actor->meta.pathfinding_timeslice && actor->danger_zone.danger_type != _actor_danger_zone_none)
	{
		c_path_state pstate;
		firing_position_evaluation_context evaluation_context;
		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_avoid;
		evaluation_context.allow_rejected_positions = true;
		evaluation_context.allow_perch = true;
		long previous_owner;
		bool area_path_valid;
		firing_position_ref new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, pstate.m_path_state, &area_path_valid);
		new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, pstate.m_path_state, area_path_valid);
	}

	return true;
}

void behavior_avoid_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (target_get_prop_class(actor) >= _prop_class_visible_enemy)
	{
		actor->orders.combat.shoot_at_target = true;
		actor->orders.look.aim_type = _aim_type_facing_fixed;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
	else if (actor->danger_zone.danger_type > _actor_danger_zone_none)
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_danger;
	}
	else
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
}

/* ---------- behavior_avoid */

static short dive_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->danger_zone.danger_type == _actor_danger_zone_none ||
		prop_ref_get(actor->danger_zone.pref_index)->status < _prop_status_acknowledged ||
		actor->danger_zone.attached_to_us ||
		actor->danger_zone.current_distance_from_center > SQR(actor->danger_zone.bounding_sphere_radius + 3.0f) ||
		actor_move_animation_busy(actor_index) ||
		actor->meta.unit_index == NONE)
	{
	}
	else
	{
		real_vector3d danger_vector;
		vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);
		real distance_squared_to_danger = point_to_line_distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.position, &danger_vector);
		bool inside_danger_zone = distance_squared_to_danger < SQR(actor->danger_zone.danger_radius);
		assess_danger(actor_index, 0.0f, NULL, &inside_danger_zone, NULL);
		if (inside_danger_zone)
		{
			bool imminent = false;
			real seconds_to_intersection = fast_vector_intersection_with_sphere(&actor->danger_zone.position, &danger_vector, &actor->input.position.body_position, (actor->danger_zone.danger_radius));
			if (seconds_to_intersection < k_real_max)
			{
				seconds_to_intersection *= 1.5f;
			}
			switch (actor->danger_zone.danger_type)
			{
			case _actor_danger_zone_projectile:
				if (seconds_to_intersection <= 0.0f && actor->danger_zone.time_until_explosion != NONE && game_ticks_to_seconds((real)actor->danger_zone.time_until_explosion) < 0.66f)
				{
					imminent = true;
				}
				break;
			case _actor_danger_vehicle_explosion:
				if (seconds_to_intersection <= 0.0f && actor->danger_zone.time_until_explosion != NONE && game_ticks_to_seconds((real)actor->danger_zone.time_until_explosion) < 0.66f)
				{
					imminent = true;
				}
				break;
			case _actor_danger_zone_vehicle:
				if (seconds_to_intersection < 1.0f)
				{
					imminent = true;
				}
				break;
			case _actor_danger_zone_suicide:
				if (seconds_to_intersection <= 0.0f && actor->danger_zone.time_until_explosion != NONE && game_ticks_to_seconds((real)actor->danger_zone.time_until_explosion) < 1.0f)
				{
					imminent = true;
				}
				break;
			}
			short escape_direction;
			real dive_distance;
			real_vector2d alignment_vector;
			bool escape_is_ledge;
			bool can_escape = actor_action_find_escape_from_danger(actor_index, &escape_direction, &dive_distance, &alignment_vector, &escape_is_ledge);
			if (escape_direction != NONE && actor->danger_zone.allow_dive_evasion && actor->input.root_vehicle_index == NONE)
			{
				bool dive = false;
				switch (actor->danger_zone.danger_type)
				{
				case _actor_danger_zone_projectile:
				case _actor_danger_vehicle_explosion:
					if ((can_escape || escape_is_ledge) && seconds_to_intersection < 0.25f)
					{
						dive = true;
					}
					else if (imminent)
					{
						dive = true;
					}
					break;
				case _actor_danger_zone_vehicle:
					if (imminent)
					{
						dive = true;
					}
					break;
				case _actor_danger_zone_suicide:
					if ((can_escape || escape_is_ledge) && seconds_to_intersection <= 0.0f)
					{
						dive = true;
					}
					else if (imminent)
					{
						dive = true;
					}
					break;
				}
				if (dive && actor_action_try_to_dive(actor_index, escape_direction, dive_distance, &alignment_vector, 0.0f))
				{
					character_evasion_properties *evasion_properties = character_definition_evasion_multi_properties_get(actor_index);
					actor_say(_dialogue_dive, actor_index, NONE, NONE, NULL);
					if (evasion_properties != NULL && evasion_properties->dive_retreat_chance > 0.0f)
					{
						if (_real_random(get_random_seed_address(), "ai-dive-retreat", BEHAVIOR_AVOID_INL, 0x1d4) < evasion_properties->dive_retreat_chance)
						{
							result = _retreat_behavior;
						}
					}
				}
			}
		}
	}
	return result;
}

static bool actor_action_find_escape_from_danger(long actor_index, short *escape_direction_reference, real *escape_distance_reference, real_vector2d *alignment_vector_reference, bool *escape_is_ledge_reference)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(BEHAVIOR_AVOID_INL, 0x36, unit_definition);
	bool can_escape = false;
	bool escape_is_ledge = false;
	short escape_direction = NONE;
	real dive_distance = unit_definition->unit.dive_distance;
	real_vector2d alignment_vector;
	match_assert(BEHAVIOR_AVOID_INL, 0x3e, actor->danger_zone.danger_type > _actor_danger_zone_none);
	if (dive_distance > 0.0f)
	{
		real_vector3d danger_vector;
		real_point3d left_point;
		real_point3d right_point;
		real_vector3d left_vector;
		real_vector3d right_vector;
		real left_dist;
		real right_dist;
		bool can_move_left;
		bool can_escape_left;
		bool left_is_ledge;
		bool can_move_right;
		bool can_escape_right;
		bool right_is_ledge;
		path_collision_result collision_result;

		set_real_vector2d(&alignment_vector, -actor->danger_zone.velocity.i, -actor->danger_zone.velocity.j);
		if (normalize2d(&alignment_vector) < 1.0f)
		{
			vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&actor->danger_zone.position, &alignment_vector);
			if (normalize2d(&alignment_vector) == 0.0f)
			{
				alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
				if (normalize2d(&alignment_vector) == 0.0f)
				{
					alignment_vector = *global_forward2d;
				}
			}
		}
		real ledge_height = 0.0f;
		vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &danger_vector);
		set_real_vector3d(&left_vector, -alignment_vector.j, alignment_vector.i, 0.0f);
		set_real_vector3d(&right_vector, alignment_vector.j, -alignment_vector.i, 0.0f);
		point_from_line3d(&actor->input.position.body_position, &left_vector, dive_distance, &left_point);
		point_from_line3d(&actor->input.position.body_position, &right_vector, dive_distance, &right_point);
		can_move_left = actor_move_try_evasion_vector(actor_index, (real_vector2d *)&left_vector, dive_distance, ledge_height, &left_is_ledge, &collision_result);
		left_dist = point_to_line_distance3d(&left_point, &actor->danger_zone.position, &danger_vector);
		can_escape_left = can_move_left && left_dist > actor->danger_zone.danger_radius;
		can_move_right = actor_move_try_evasion_vector(actor_index, (real_vector2d *)&right_vector, dive_distance, ledge_height, &right_is_ledge, &collision_result);
		right_dist = point_to_line_distance3d(&right_point, &actor->danger_zone.position, &danger_vector);
		can_escape_right = can_move_right && right_dist > actor->danger_zone.danger_radius;
		if (can_move_left)
		{
			if (can_move_right)
			{
				real left_better_amount = left_dist - right_dist;
				if (left_is_ledge > right_is_ledge || can_escape_left > can_escape_right || left_better_amount > 0.3f)
				{
					escape_direction = _actor_evade_left;
					escape_is_ledge = left_is_ledge;
					can_escape = true;
				}
				else if (right_is_ledge > left_is_ledge || can_escape_right > can_escape_left || left_better_amount < -0.3f)
				{
					escape_direction = _actor_evade_right;
					escape_is_ledge = right_is_ledge;
					can_escape = true;
				}
				else
				{
					escape_direction = _actor_evade_random_side;
					escape_is_ledge = left_is_ledge;
					can_escape = can_escape_left;
				}
			}
			else
			{
				escape_direction = _actor_evade_left;
				escape_is_ledge = left_is_ledge;
				can_escape = can_escape_left;
			}
		}
		else if (can_move_right)
		{
			escape_direction = _actor_evade_right;
			escape_is_ledge = right_is_ledge;
			can_escape = can_escape_right;
		}
	}
	match_assert(BEHAVIOR_AVOID_INL, 0x99, escape_direction_reference && escape_distance_reference && alignment_vector_reference);
	*escape_direction_reference = escape_direction;
	*escape_distance_reference = dive_distance;
	*escape_is_ledge_reference = escape_is_ledge;
	if (dive_distance > 0.0f)
	{
		*alignment_vector_reference = alignment_vector;
	}
	return can_escape;
}

static dive_animation_possibility const k_dive_possibilities[] =
{
	{ _string_id_dive_left, _actor_evade_left, 1.5f },
	{ _string_id_evade_left, _actor_evade_left, 0.0f },
	{ _string_id_dive_right, _actor_evade_right, 1.5f },
	{ _string_id_evade_right, _actor_evade_right, 0.0f },
	{ _string_id_dive_front, _actor_evade_forward, 1.5f },
	{ _string_id_dive_back, _actor_evade_back, 1.5f },
	{ NONE, NONE, 0.0f }
};

static bool actor_action_try_to_dive(long actor_index, short escape_direction, real dive_distance, real_vector2d *alignment_vector, real maximum_ledge_height)
{
	actor_datum *actor = actor_get(actor_index);
#ifdef DEBUG
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
	bool result = false;
	bool dive_off_ledge = false;
#ifdef DEBUG
	actor_debug->dive_decision_time = game_time_get();
#endif
	path_collision_result collision_result;
	if (actor->input.root_vehicle_index != NONE ||
		!actor_move_try_evasion_direction(actor_index, alignment_vector, dive_distance, &escape_direction, maximum_ledge_height, &dive_off_ledge, &collision_result))
	{
#ifdef DEBUG
		actor_debug->dive_decision = _dive_cannot_move;
#endif
	}
	else
	{
		real animation_desire[4];
		real_vector2d evade_vector;
		switch (escape_direction)
		{
		case _actor_evade_left:
			set_real_vector2d(&evade_vector, -alignment_vector->j, alignment_vector->i);
			break;
		case _actor_evade_right:
			set_real_vector2d(&evade_vector, alignment_vector->j, -alignment_vector->i);
			break;
		case _actor_evade_forward:
			set_real_vector2d(&evade_vector, alignment_vector->i, alignment_vector->j);
			break;
		case _actor_evade_back:
			set_real_vector2d(&evade_vector, alignment_vector->i, alignment_vector->j);
			break;
		default:
			match_unreachable(BEHAVIOR_AVOID_INL, 0xd6);
			break;
		}

		real_vector2d left_animation_alignment;
		set_real_vector2d(&left_animation_alignment, -actor->input.facing_vector.j, actor->input.facing_vector.i);
		animation_desire[_actor_evade_forward] = dot_product2d((real_vector2d *)&actor->input.facing_vector, &evade_vector);
		animation_desire[_actor_evade_left] = dot_product2d(&left_animation_alignment, &evade_vector);
		animation_desire[_actor_evade_back] = -animation_desire[_actor_evade_forward];
		animation_desire[_actor_evade_right] = -animation_desire[_actor_evade_left];

		{
			long best_animation_impulse = NONE;
			short best_animation_direction = NONE;
			real best_animation_weight = -0.5f;
			dive_animation_possibility const *possibility;
			for (possibility = k_dive_possibilities; possibility->animation_impulse != NONE; possibility++)
			{
				match_assert(BEHAVIOR_AVOID_INL, 0xf0, (possibility->animation_direction >= 0) && (possibility->animation_direction < 4));
				if (animation_desire[possibility->animation_direction] + possibility->weight > best_animation_weight &&
					actor_impulse_available(actor_index, possibility->animation_impulse))
				{
					best_animation_impulse = possibility->animation_impulse;
					best_animation_direction = possibility->animation_direction;
					best_animation_weight = animation_desire[possibility->animation_direction] + possibility->weight;
				}
			}
			if (best_animation_impulse == NONE)
			{
#ifdef DEBUG
				actor_debug->dive_decision = _dive_no_animation;
#endif
			}
			else
			{
				real_vector2d animation_alignment_vector;
				switch (best_animation_direction)
				{
				case _actor_evade_left:
					set_real_vector2d(&animation_alignment_vector, evade_vector.j, -evade_vector.i);
					break;
				case _actor_evade_right:
					set_real_vector2d(&animation_alignment_vector, -evade_vector.j, evade_vector.i);
					break;
				case _actor_evade_forward:
					set_real_vector2d(&animation_alignment_vector, evade_vector.i, evade_vector.j);
					break;
				case _actor_evade_back:
					set_real_vector2d(&animation_alignment_vector, evade_vector.i, evade_vector.j);
					break;
				default:
					match_halt(BEHAVIOR_AVOID_INL, 0x11b);
					break;
				}
				result = actor_impulse_submit(actor_index, best_animation_impulse, &animation_alignment_vector);
				if (result)
				{
#ifdef DEBUG
					actor_debug->dive_decision = _dive_success;
#endif
				}
				else
				{
#ifdef DEBUG
					actor_debug->dive_decision = _dive_animation_failure;
#endif
				}
			}
		}
	}
	return result;
}

/* ---------- behavior_vehicle_avoid */

short behavior_vehicle_avoid_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);

	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_nondirectional_ground)
	{
		if (actor->danger_zone.danger_type == _actor_danger_zone_none ||
			prop_ref_get(actor->danger_zone.pref_index)->status < _prop_status_acknowledged ||
			actor->danger_zone.attached_to_us ||
			actor->danger_zone.current_distance_from_center > SQR(actor->danger_zone.bounding_sphere_radius + 3.0f) ||
			actor->state.berserk)
		{
		}
		else
		{
			result = _desire_possible;
			bool destination_inside_danger_zone;
			bool inside_danger_zone;
			bool moving_into_danger;
			assess_danger(actor_index, 0.5f, &destination_inside_danger_zone, &inside_danger_zone, &moving_into_danger);
			if ((destination_inside_danger_zone || (moving_into_danger && !inside_danger_zone)) && !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, true);
			}
			if (inside_danger_zone || moving_into_danger)
			{
				result = _desire_important;
			}
		}
	}

	return result;
}

bool behavior_vehicle_avoid_activate(long actor_index, behavior_state *data)
{
	data->avoid.ticks = 0;
	actor_say(_dialogue_avoid, actor_index, NONE, NONE, NULL);
	return true;
}

void behavior_vehicle_avoid_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (target_get_prop_class(actor) >= _prop_class_visible_enemy)
	{
		actor->orders.combat.shoot_at_target = true;
	}
	actor->orders.move.override_movement_direction = true;

	{
		real_point3d future_position;
		point_from_line3d(&actor->input.position.body_position, &actor->input.position.velocity, 0.5f, &future_position);
		real_vector3d zone_to_actor;
		vector_from_points3d(&actor->danger_zone.position, &future_position, &zone_to_actor);
		real_vector3d danger_vector = actor->danger_zone.velocity;
		real_vector3d danger_left;
		real_vector3d evasion_vector;

		if (normalize3d(&danger_vector) > 1.5f)
		{
			danger_left.i = -danger_vector.j;
			danger_left.j = danger_vector.i;
			danger_left.k = danger_vector.k;
			real left_distance = dot_product3d(&danger_left, &zone_to_actor);
			if (left_distance > 0.0f)
			{
				evasion_vector = danger_left;
			}
			else
			{
				scale_vector3d(&danger_left, -1.0f, &evasion_vector);
			}

			real_vector3d zone_to_actor_actual;
			vector_from_points3d(&actor->danger_zone.position, &actor->input.position.body_position, &zone_to_actor_actual);
			real left_distance_actual = dot_product3d(&zone_to_actor_actual, &danger_left);
			if (left_distance * left_distance_actual < 0.0f)
			{
				left_distance_actual *= -1.0f;
			}

			evasion_vector.k = 0.0f;
			if (normalize3d(&evasion_vector) == 0.0f)
			{
				evasion_vector = *global_forward3d;
			}

			real trace_distance = left_distance_actual + actor->danger_zone.danger_radius;
			if (trace_distance > 0.0f)
			{
				trace_distance = MAX(trace_distance, 1.5f);
			}
			else
			{
				trace_distance = MIN(trace_distance, -1.5f);
			}

			path_collision_result trace_result;
			if (!actor_move_try_evasion_vector(actor_index, (real_vector2d *)&evasion_vector, trace_distance, 0.0f, NULL, &trace_result))
			{
				scale_vector3d(&evasion_vector, -1.0f, &evasion_vector);
			}
		}
		else
		{
			evasion_vector = zone_to_actor;
			if (normalize3d(&evasion_vector) == 0.0f)
			{
				evasion_vector = *global_forward3d;
			}
		}

		scale_vector3d(&evasion_vector, 10.0f, &actor->orders.move.override_movement_direction_vector);
		actor->orders.look.aim_type = _aim_type_facing_fixed;
		actor->orders.look.aim_direction.type = _direction_specification_vector;
		actor->orders.look.aim_direction.vector = evasion_vector;
		if (dot_product3d(&evasion_vector, &actor->input.facing_vector) > 0.8f)
		{
			actor_unit_control_boost(actor_index, true);
		}
	}
}

/* ---------- behavior_vehicle_avoid, behavior_vehicle_charge and behavior_vehicle_cover */

static short behavior_vehicle_avoid_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	if (actor->danger_zone.danger_type == _actor_danger_zone_none)
	{
		result = k_behavior_return_none;
	}
	else
	{
		bool inside_danger_zone;
		bool moving_into_danger;
		assess_danger(actor_index, 0.5f, NULL, &inside_danger_zone, &moving_into_danger);
		if (inside_danger_zone || moving_into_danger)
		{
			data->avoid.ticks = 0;
		}
		else if (game_ticks_to_seconds((real)data->avoid.ticks) > 1.0f)
		{
			result = _vehicle_cover_behavior;
		}
		else
		{
			data->avoid.ticks++;
		}
	}
	return result;
}

static bool behavior_vehicle_avoid_perform(long actor_index, behavior_state *data)
{
	return true;
}

static short behavior_vehicle_ram_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (!actor->state.flying && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			prop_state *state = prop_state_get(pref);
			if (state->vehicle_index != NONE)
			{
				vehicle_datum *my_vehicle = vehicle_get(actor->input.root_vehicle_index);
				vehicle_definition *my_vehicle_definition = vehicle_definition_get(my_vehicle->definition_index);
				vehicle_datum *other_vehicle = vehicle_get(state->vehicle_index);
				vehicle_definition *other_vehicle_definition = vehicle_definition_get(other_vehicle->definition_index);
				match_assert(BEHAVIOR_VEHICLE_CHARGE_INL, 0x24, my_vehicle_definition);
				if (my_vehicle_definition->vehicle.vehicle_size >= other_vehicle_definition->vehicle.vehicle_size)
				{
					result = _desire_important;
				}
			}
			else
			{
				result = _desire_important;
			}
		}
	}
	return result;
}

static bool behavior_vehicle_ram_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (!actor->state.flying && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			prop_state *state = prop_state_get(pref);
			real_point3d predicted_point;
			point_from_line3d(&state->body_position, &state->velocity, 0.5f, &predicted_point);
			vector_from_points3d(&actor->input.position.body_position, &predicted_point, &data->vehicle_ram.direction);
			if (dot_product3d(&actor->input.facing_vector, &data->vehicle_ram.direction) < 0.0f)
			{
				vector_from_points3d(&actor->input.position.body_position, &state->body_position, &data->vehicle_ram.direction);
			}
			data->vehicle_ram.direction.k = 0.0f;
			if (normalize3d(&data->vehicle_ram.direction) > 0.0f)
			{
				vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
				character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
				short timeout = 0;
				if (vehicle_properties != NULL)
				{
					timeout = (short)game_seconds_to_ticks_round(vehicle_properties->ram_timeout);
				}
				if (timeout <= 0)
				{
					timeout = (short)game_seconds_to_ticks_round(2.5f);
				}
				data->vehicle_ram.ticks = timeout;
				data->vehicle_ram.paralysis_ticks = NONE;
				result = true;
			}
		}
	}
	return result;
}

static short behavior_vehicle_ram_next(long actor_index, behavior_state *state, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	vehicle_ram_data *data = &state->vehicle_ram;
	if (data->paralysis_ticks == NONE)
	{
		if (actor->target.target_prop_index == NONE || data->ticks <= 0)
		{
			vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
			character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
			if (vehicle_properties != NULL)
			{
				data->paralysis_ticks = (short)game_seconds_to_ticks_round(vehicle_properties->ram_paralysis_time);
			}
			else
			{
				data->paralysis_ticks = (short)game_seconds_integer_to_ticks(2);
			}
			if (data->paralysis_ticks == 0)
			{
				result = k_behavior_return_none;
			}
		}
	}
	else
	{
		data->paralysis_ticks--;
		if (data->paralysis_ticks <= 0)
		{
			result = k_behavior_return_none;
		}
	}
	return result;
}

static void behavior_vehicle_ram_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (data->vehicle_ram.paralysis_ticks == NONE)
	{
		actor->orders.move.override_movement_direction = true;
		scale_vector3d(&data->vehicle_ram.direction, 20.0f, &actor->orders.move.override_movement_direction_vector);
		data->vehicle_ram.ticks--;
		actor_unit_control_boost(actor_index, true);
		actor->orders.look.aim_type = _aim_type_facing_fixed;
		actor->orders.look.aim_direction.type = _direction_specification_movement;
	}
	else
	{
		actor_move_halt(actor_index);
		actor->orders.look.aim_type = _aim_type_facing_fixed;
		actor->orders.look.aim_direction.type = _direction_specification_vector;
		actor->orders.look.aim_direction.vector = actor->input.facing_vector;
	}
}

static short behavior_vehicle_charge_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
	if (vehicle_properties != NULL && actor->target.target_prop_index != NONE && !pref_unreachable(actor->target.target_prop_index))
	{
		prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
		prop_state *state = prop_state_get(target_prop);
		real predicted_travel_distance;
		if ((actor->state.flying || !state->flying) &&
			(vehicle_properties->charge_distance == 0.0f || target_prop->distance < vehicle_properties->charge_distance) &&
			target_prop->visibility >= _actor_perception_full)
		{
			if (vehicle_charge_range_valid(actor_index, &predicted_travel_distance, actor->target.target_prop_index) &&
				vehicle_charge_angle_valid(actor_index, vehicle_properties, predicted_travel_distance, actor->target.target_prop_index, false))
			{
				if (actor->emotions.last_vehicle_charge_time == NONE ||
					game_ticks_to_seconds((real)(game_time_get() - actor->emotions.last_vehicle_charge_time)) > vehicle_properties->ai_charge_repeat_time)
				{
					desire = _desire_very_important;
				}
			}
		}
	}
	return desire;
}

static bool vehicle_charge_angle_valid(long actor_index, character_vehicle_properties *vehicle_properties, real predicted_travel_distance, long pref_index, bool currently_running)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(pref_index);
	prop_view *view = prop_view_get(pref);
	if (view != NULL)
	{
		real predicted_distance = pref->distance - predicted_travel_distance;
		real distance_mod = currently_running ? 0.8f : 1.0f;
		real angle_mod = currently_running ? 0.8f : 1.0f;
		real distance_criterion = 15.0f;
		real angle_criterion = 0.5f;
		if (vehicle_properties->ai_charge_tight_angle_distance > 0.0f)
		{
			distance_criterion = vehicle_properties->ai_charge_tight_angle_distance;
		}
		if (vehicle_properties->ai_charge_tight_angle > 0.0f)
		{
			/* sets the distance and not the angle: a bug of the original */
			distance_criterion = vehicle_properties->ai_charge_tight_angle;
		}
		result = true;
		if (predicted_distance < distance_mod * distance_criterion && dot_product3d(&actor->input.facing_vector, &view->actor_to_prop) < angle_mod * angle_criterion)
		{
			result = false;
		}
	}
	return result;
}

static bool vehicle_charge_range_valid(long actor_index, real *out_predicted_travel_distance, long pref_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
	prop_ref_datum *pref = prop_ref_get(pref_index);
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);
	if (view != NULL)
	{
		match_assert(BEHAVIOR_VEHICLE_CHARGE_INL, 0x130, vehicle_properties);

		real look_ahead_time = 1.0f;
		real boundary_distance = vehicle->object.bounding_sphere_radius;
		if (state->vehicle_index != NONE)
		{
			unit_datum *target_unit = unit_get(state->vehicle_index);
			boundary_distance += target_unit->object.bounding_sphere_radius;
		}
		real target_speed = dot_product3d(&state->velocity, &view->actor_to_prop);
		real own_speed = dot_product3d(&vehicle->object.translational_velocity, &view->actor_to_prop);
		if (vehicle_properties->ai_charge_look_ahead_time > 0.0f)
		{
			look_ahead_time = vehicle_properties->ai_charge_look_ahead_time;
		}
		real predicted_travel_distance = (own_speed - target_speed) * look_ahead_time;
		real predicted_distance = pref->distance - boundary_distance - predicted_travel_distance;
		result = predicted_distance > 0.0f;
		if (out_predicted_travel_distance != NULL)
		{
			*out_predicted_travel_distance = predicted_travel_distance;
		}
	}
	return result;
}

static bool behavior_vehicle_charge_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
	if (weapon_properties != NULL && weapon_properties->special_fire_situation == _actor_special_fire_situation_strafing && actor->control.special_fire_deny_attempts > 0)
	{
		actor->control.special_fire_deny_attempts -= 1;
	}
	if (actor->target.target_prop_index != NONE)
	{
		result = true;
	}
	return result;
}

static void behavior_vehicle_charge_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->emotions.last_vehicle_charge_time = game_time_get();
}

static short behavior_vehicle_charge_next(long actor_index, behavior_state *data, behavior_state *new_state_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
	if (vehicle_properties != NULL && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && actor->input.root_vehicle_index != NONE &&
			(vehicle_properties->charge_abort_distance == 0.0f || pref->distance < vehicle_properties->charge_abort_distance) &&
			view->prop_class >= _prop_class_certain_orphan)
		{
			real predicted_travel_distance = 0.0f;
			bool range_valid = vehicle_charge_range_valid(actor_index, &predicted_travel_distance, actor->target.target_prop_index);
			if (pref->distance < 2.0f * vehicle_properties->ai_pathfinding_radius)
			{
				range_valid = false;
			}
			bool angle_valid = vehicle_charge_angle_valid(actor_index, vehicle_properties, predicted_travel_distance, actor->target.target_prop_index, true);
			if (angle_valid)
			{
				if (range_valid)
				{
					result = k_behavior_return_continue;
				}
				else
				{
					Behavior_header *ram_header = global_behavior_list[_vehicle_ram_behavior];
					bool allowed_to_ram = false;
					if (behavior_allowed(ram_header, _vehicle_ram_behavior) &&
						behavior_vehicle_ram_get_desire(actor_index) > _desire_none)
					{
						struct prop_state *prop_state = prop_state_get(pref);
						if (prop_state->vehicle_index != NONE || !prop_get(pref->prop_index)->player)
						{
							allowed_to_ram = true;
						}
						else
						{
							real chance = _real_random(get_random_seed_address(), "ai-ram-player-or-not", BEHAVIOR_VEHICLE_CHARGE_INL, 0x1dd);
							if (chance < game_difficulty_get_value(_game_difficulty_player_vehicle_ram_chance))
							{
								allowed_to_ram = true;
							}
						}
					}
					if (allowed_to_ram)
					{
						result = _vehicle_ram_behavior;
					}
					else
					{
						result = _vehicle_cover_behavior;
					}
				}
			}
		}
	}
	return result;
}

static short behavior_vehicle_cover_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		desire = _desire_important;
	}
	return desire;
}

static bool behavior_vehicle_cover_activate(long actor_index, behavior_state *data)
{
	vehicle_cover_data *vehicle_cover_data = &data->vehicle_cover;
	vehicle_cover_data->path_begun = false;
	vehicle_cover_data->safe_ticks = 0;
	return true;
}

static short behavior_vehicle_cover_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->input.root_vehicle_index != NONE)
	{
		vehicle_cover_data *vehicle_cover_data = &data->vehicle_cover;
		vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
		character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
		if (actor->target.target_prop_index != NONE && vehicle_properties != NULL)
		{
			result = k_behavior_return_continue;
			if (vehicle_cover_safe(actor_index, actor->target.target_prop_index))
			{
				vehicle_cover_data->safe_ticks++;
			}
			else
			{
				vehicle_cover_data->safe_ticks = 0;
			}
			if ((vehicle_cover_data->path_begun && actor_path_finished(actor_index)) ||
				game_ticks_to_seconds((real)vehicle_cover_data->safe_ticks) > vehicle_properties->ai_cover_time)
			{
				result = _engage_behavior;
			}
		}
	}
	return result;
}

static bool vehicle_cover_safe(long actor_index, long pref_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
	if (vehicle_properties != NULL)
	{
		prop_ref_datum *pref = prop_ref_get(pref_index);
		real min_distance = (vehicle_properties->ai_cover_min_distance > 0.0f) ? vehicle_properties->ai_cover_min_distance : 20.0f;
		result = (pref->distance > min_distance);
	}
	return result;
}

static bool behavior_vehicle_cover_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_cover_data *vehicle_cover_data = &data->vehicle_cover;
	bool result = true;
	if (actor->meta.pathfinding_timeslice && (!vehicle_cover_data->path_begun || !actor_path_executing(actor_index)))
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
		character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
		if (vehicle_properties != NULL)
		{
			c_path_state area_path_state;
			firing_position_evaluation_context evaluation_context;
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_vehicle_cover;
			evaluation_context.allow_outside_range = true;
			evaluation_context.directional_driving = true;
			evaluation_context.directional_weight = 15.0f;
			real min_distance = (vehicle_properties->ai_cover_min_distance > 0.0f) ? vehicle_properties->ai_cover_min_distance : 20.0f;
			evaluation_context.evaluation_data.panic.panic_minimum_distance = min_distance / 2.0f;
			evaluation_context.evaluation_data.panic.panic_minimum_target_distance = min_distance;
			evaluation_context.evaluation_data.panic.panic_ideal_target_distance = min_distance + 10.0f;
			bool area_path_valid;
			long previous_owner;
			firing_position chosen_firing_position;
			firing_position_ref new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, &chosen_firing_position, &previous_owner, area_path_state.m_path_state, &area_path_valid);
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, area_path_state.m_path_state, area_path_valid);
			if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				actor_relinquish_pathfinding_timeslice(actor_index);
				result = false;
			}
			else
			{
				if (!vehicle_cover_data->path_begun && actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying && actor->target.target_prop_index != NONE)
				{
					prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
					prop_state *state = prop_state_get(pref);
					real distance_to_destination;
					if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned && state->flying)
					{
						real_vector3d actor_to_destination;
						real_vector3d forward;
						real_vector3d left;
						real_vector3d actor_to_target;
						real_vector3d up;
						real target_dot;
						real forward_dot;
						real left_distance;

						object_get_orientation(actor->input.root_vehicle_index, &forward, &up);
						vector_from_points3d(&actor->input.position.body_position, &state->body_position, &actor_to_target);
						normalize3d(&actor_to_target);
						forward_dot = dot_product3d(&actor_to_target, &forward);
						if (forward_dot > 0.9f)
						{
							vector_from_points3d(&actor->input.position.body_position, &chosen_firing_position.world_position, &actor_to_destination);
							distance_to_destination = normalize3d(&actor_to_destination);
							target_dot = dot_product3d(&actor_to_destination, &forward);
							if (target_dot > 0.70710677f)
							{
								e_vehicle_trick_type trick = _vehicle_trick_type_none;
								cross_product3d(&up, &forward, &left);
								left_distance = dot_product3d(&left, &actor_to_destination) * distance_to_destination;
								if (left_distance > 1.0f)
								{
									trick = _vehicle_trick_type_left_barrel_roll;
								}
								else if (left_distance < -1.0f)
								{
									trick = _vehicle_trick_type_right_barrel_roll;
								}
								if (trick != _vehicle_trick_type_none)
								{
									vehicle_start_trick(actor->input.root_vehicle_index, trick);
								}
							}
						}
					}
				}
				vehicle_cover_data->path_begun = true;
			}
		}
		else
		{
			result = false;
		}
	}
	return result;
}

static void behavior_vehicle_cover_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_default;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->orders.combat.shoot_at_target = true;
	if (data->vehicle_cover.path_begun && actor->control.path.path.step_index < actor->control.path.path.step_count)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
		character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
		path_step *step = &actor->control.path.path.steps[actor->control.path.path.step_index];
		real distance_threshold = 4.0f;
		match_assert(BEHAVIOR_VEHICLE_COVER_INL, 227, vehicle_properties);
		if (vehicle_properties->ai_cover_min_boost_distance > 0.0f)
		{
			distance_threshold = vehicle_properties->ai_cover_min_boost_distance;
		}
		actor_find_pathfinding_location(actor_index);
		real_vector3d movement;
		ai_vector_from_points3d(&actor->input.pathfinding_point, &step->point, &movement);
		real distance = normalize3d(&movement);
		if (distance > distance_threshold && dot_product3d(&actor->input.facing_vector, &movement) > 0.9f)
		{
			actor_unit_control_boost(actor_index, true);
		}
	}
}

/* ---------- behavior_charge */

static real const k_chance_of_skipping_berserk_animation_when_stuck_with_a_grenade = 0.5f;

short berserk_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_berserk(actor_index, true);
	return k_behavior_return_none;
}

short last_man_berserk_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index != NONE)
	{
		clump_actor_iterator iterator;
		actor_datum *other_actor;
		bool found = false;
		clump_actor_iterator_new(&iterator, actor->meta.clump_index);
		while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (other_actor != actor && other_actor->meta.type == actor->meta.type)
			{
				found = true;
				break;
			}
		}
		if (!found)
		{
			actor_berserk(actor_index, true);
		}
	}
	return k_behavior_return_none;
}

short stuck_with_grenade_berserk_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->danger_zone.danger_type != _actor_danger_zone_none && actor->danger_zone.attached_to_us)
	{
		actor_berserk(actor_index, true);
		if (!actor->state.played_berserk_animation)
		{
			real chance = _real_random(get_random_seed_address(), "ai-skips-berserk-animation-when-stuck-with-grenade", BEHAVIOR_CHARGE_INL, 0x4f);
			if (chance < k_chance_of_skipping_berserk_animation_when_stuck_with_a_grenade)
			{
				actor->state.played_berserk_animation = true;
			}
		}
	}
	return k_behavior_return_none;
}

static real leaping_range = 0.5f;

short charge_children_next(long actor_index, behavior_state *state, behavior_state *new_state_data)
{
	short result = k_behavior_return_continue;
	if (action_valid(state->charge.next_charge))
	{
		Behavior_header *header = global_behavior_list[state->charge.next_charge];
		if (behavior_allowed(header, state->charge.next_charge))
		{
			result = state->charge.next_charge;
		}
	}
	if (result == k_behavior_return_continue)
	{
		charge_state_data *data = &state->charge;
		if (global_behavior_list[state->behavior_index]->disallowed == g_action_selection_nonce)
		{
			result = k_behavior_return_none;
		}
		else if (data->launched_melee_attack)
		{
			result = k_behavior_return_none;
		}
	}
	return result;
}

void charge_movement_helper(long actor_index, real radius, bool *moving, bool *unreachable)
{
	actor_datum *actor = actor_get(actor_index);
	if (!actor->meta.swarm && actor->meta.pathfinding_timeslice)
	{
		*unreachable = false;
		if (*moving)
		{
			actor_path_clear(actor_index);
			bool success = actor_move_to_prop(actor_index, actor->target.target_prop_index, radius, true);
			if (!success)
			{
				*unreachable = true;
				*moving = false;
				actor_move_halt(actor_index);
				actor_relinquish_pathfinding_timeslice(actor_index);
			}
		}
	}
}

void charge_mark_unreachable_helper(long actor_index, real range, bool failed)
{
	if (actor_has_ranged_weapon(actor_index))
	{
		actor_datum *actor = actor_get(actor_index);
		if (!actor->meta.swarm && actor->meta.pathfinding_timeslice && target_get_prop_class(actor) >= _prop_class_visible_enemy)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			bool unreachable = false;
			if (pref->distance > range && (failed || !actor_path_has_path(actor_index) || actor->control.path.path.endpoint.target_radius > range))
			{
				unreachable = true;
			}
			actor_perception_unreachable(actor_index, actor->target.target_prop_index, unreachable);
		}
	}
}

short behavior_melee_charge_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
	short desire = _desire_none;
	match_assert(BEHAVIOR_CHARGE_INL, 0xc9, !actor->meta.swarm);

	if (charge_properties != NULL &&
		actor->target.target_prop_index != NONE &&
		!pref_unreachable(actor->target.target_prop_index) &&
		!unit_is_busy(actor->meta.unit_index))
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (!unit->object.inhibited_flags.test(_object_melee_attack_inhibited_bit) ||
			(!unit->object.inhibited_flags.test(_object_ranged_attack_inhibited_bit) && TEST_BIT(charge_properties->flags, _character_charge_offhand_melee_bit)))
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(pref);
			prop_view *view = prop_view_get(pref);

			if ((actor->state.flying || !state->flying) && pref->visibility >= _actor_perception_partial)
			{
				if (actor->state.berserk)
				{
					desire = _desire_important;
				}
				else if (!actor_has_ranged_weapon(actor_index))
				{
					desire = _desire_very_important;
				}
				else if (view != NULL &&
					pref->distance < charge_properties->melee_attack_range &&
					dot_product3d(&view->actor_to_prop, &actor->input.facing_vector) < -0.4f &&
					!actor->input.in_midair &&
					unit_animation_test_seat_and_state(actor->meta.unit_index, _string_id_current, _string_id_melee_back))
				{
					desire = _desire_very_important;
				}
				else if (state->vehicle_index == NONE &&
					pref->distance <= charge_properties->melee_consider_range &&
					BEHAVIOR_TIMER_EXPIRED(actor, _charge_execute_timer, game_difficulty_get_value(_game_difficulty_melee_delay_scale) * charge_properties->melee_attack_delay_timer))
				{
					real chance_of_charging_right_now = ai_chance_this_tick(charge_properties->melee_chance);
					if (_real_random(get_random_seed_address(), "ai-melee-charge", BEHAVIOR_CHARGE_INL, 0xf4) < chance_of_charging_right_now)
					{
						desire = _desire_important;
					}
				}
			}
		}
	}

	return desire;
}

bool behavior_melee_charge_perform(long actor_index, behavior_state *data)
{
	bool result;
	actor_datum *actor = actor_get(actor_index);
	character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);

#ifdef DEBUG
	if (actor->meta.swarm || actor->target.target_prop_index == NONE)
	{
		error(_error_silent, "ERROR: Can't be performing a melee as a swarm!");
		return false;
	}
#endif

	if (charge_properties == NULL ||
		data->charge.finished_melee_attack ||
		data->charge.aborted_melee_attack ||
		data->charge.unable_to_advance)
	{
		result = false;
	}
	else
	{
		prop_ref_datum *target_prop = NULL;
		charge_state_data *charge_data = &data->charge;
		if (actor->target.target_prop_index != NONE)
		{
			real abort_melee_range = k_real_max;
			real current_time = (real)game_time_get();
			target_prop = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(target_prop);
			prop_view *view = prop_view_get(target_prop);
			match_assert(BEHAVIOR_CHARGE_INL, 0x12a, view);
			match_assert(BEHAVIOR_CHARGE_INL, 0x12b, !actor->meta.swarm);

			if (!charge_data->launched_melee_attack)
			{
				if (!actor->state.berserk && !actor_has_ranged_weapon(actor_index))
				{
					abort_melee_range = charge_properties->melee_abort_range;
				}
				if (actor->state.berserk || !actor_has_ranged_weapon(actor_index))
				{
					charge_data->aborted_melee_attack = false;
					charge_data->advancing = true;
				}
				else if (target_prop->distance > abort_melee_range && actor_has_ranged_weapon(actor_index))
				{
					charge_data->aborted_melee_attack = true;
				}
				else if (current_time >= (real)(charge_data->charge_start_time + game_seconds_to_ticks_round(charge_properties->melee_attack_timer)))
				{
					charge_data->aborted_melee_attack = true;
				}
				else
				{
					charge_data->advancing = true;
				}
			}
		}
		else
		{
			charge_data->advancing = false;
			charge_data->aborted_melee_attack = true;
		}

		if (charge_data->launched_melee_attack)
		{
			charge_data->finished_melee_attack = !unit_is_busy(actor->meta.unit_index);
		}
		else if (target_prop != NULL)
		{
			prop_state *state = prop_state_get(target_prop);
			prop_view *view = prop_view_get(target_prop);
			bool initiate_attack = false;
			match_assert(BEHAVIOR_CHARGE_INL, 0x164, !actor->meta.swarm);

			real_vector3d alignment_vector;
			if (unit_is_busy(actor->meta.unit_index))
			{
				initiate_attack = false;
			}
			else if (dot_product3d(&view->actor_to_prop, &actor->input.facing_vector) < -0.4f &&
				target_prop->distance < charge_properties->melee_attack_range &&
				!actor->input.in_midair &&
				unit_animation_test_seat_and_state(actor->meta.unit_index, _string_id_current, _string_id_melee_back) &&
				!charge_data->offhand_melee)
			{
				initiate_attack = true;
				charge_data->melee_direction = _unit_melee_direction_back;
				scale_vector3d(&view->actor_to_prop, -1.0f, &alignment_vector);
			}
			else if (target_prop->distance < 0.8f)
			{
				alignment_vector = view->actor_to_prop;
				charge_data->melee_direction = charge_data->offhand_melee ? _unit_melee_direction_offhand : _unit_melee_direction_front;
				initiate_attack = true;
			}
			else
			{
				real lead_amount = 0.0f;
				real target_distance;

				{
					real velocity_magnitude = magnitude3d(&state->velocity);
					if (velocity_magnitude > 0.0f)
					{
						lead_amount = dot_product3d(&state->velocity, &view->actor_to_prop) / velocity_magnitude;
						lead_amount = 0.5f * lead_amount + 0.5f;
					}
					real_point3d estimated_target_position;
					point_from_line3d(&state->body_position, &state->velocity, (game_ticks_to_seconds((real)charge_data->melee_ticks_until_dangerous) * lead_amount), &estimated_target_position);
					vector_from_points3d(&actor->input.position.body_position, &estimated_target_position, &alignment_vector);
					if (dot_product3d(&view->actor_to_prop, &alignment_vector) < 0.0f)
					{
						target_distance = 0.0f;
						alignment_vector = view->actor_to_prop;
					}
					else
					{
						target_distance = normalize3d(&alignment_vector);
						if (target_distance == 0.0f)
						{
							alignment_vector = view->actor_to_prop;
						}
					}
				}

				if (target_distance < charge_data->attack_range)
				{
					charge_data->melee_direction = charge_data->offhand_melee ? _unit_melee_direction_offhand : _unit_melee_direction_front;
					initiate_attack = true;
				}
				else if (charge_data->tackle_attack_range > 0.0f && !charge_data->offhand_melee)
				{
					real tackle_target_distance = 0.0f;
					real_point3d estimated_tackle_target_position;
					point_from_line3d(&state->body_position, &state->velocity, (game_ticks_to_seconds((real)charge_data->melee_tackle_ticks_until_dangerous) * lead_amount), &estimated_tackle_target_position);
					real_vector3d tackle_alignment_vector;
					vector_from_points3d(&actor->input.position.body_position, &estimated_tackle_target_position, &tackle_alignment_vector);
					tackle_target_distance = normalize3d(&tackle_alignment_vector);
					if (tackle_target_distance < charge_data->tackle_attack_range)
					{
						charge_data->melee_direction = _unit_melee_direction_tackle;
						alignment_vector = tackle_alignment_vector;
						initiate_attack = true;
					}
				}
			}

			if (initiate_attack && !charge_data->melee_suicide &&
				(charge_data->melee_direction == _unit_melee_direction_front ||
				 charge_data->melee_direction == _unit_melee_direction_offhand ||
				 charge_data->melee_direction == _unit_melee_direction_tackle))
			{
				real_vector2d target_alignment_vector = *(real_vector2d const *)&alignment_vector;
				if (normalize2d(&target_alignment_vector) > 0.0f)
				{
					real minimum_dot = 0.8660254f;
					real deviation_angle = dot_product2d(&target_alignment_vector, (real_vector2d const *)&actor->input.facing_vector);
					if (deviation_angle < minimum_dot)
					{
						initiate_attack = false;
					}
				}
			}

			if (initiate_attack)
			{
				unit_action_request request;
				csmemset(&request, 0, sizeof(request));
				request.type = _unit_action_melee_ai;
				request.melee_ai.melee_direction = charge_data->melee_direction;
				request.melee_ai.alignment_vector = *(real_vector2d const *)&alignment_vector;
				request.melee_ai.align_facing = true;
				if (normalize2d(&request.melee_ai.alignment_vector) == 0.0f)
				{
					request.melee_ai.alignment_vector = *(real_vector2d const *)&actor->input.facing_vector;
					if (normalize2d(&request.melee_ai.alignment_vector) == 0.0f)
					{
						request.melee_ai.alignment_vector = *global_forward2d;
					}
				}
				if (unit_action_submit(actor->meta.unit_index, &request))
				{
					unit_scream(actor->meta.unit_index, _vocalization_roar_melee, NONE, NULL);
					charge_data->launched_melee_attack = true;
				}
			}
		}

		if (charge_data->launched_melee_attack)
		{
			charge_data->unable_to_advance = false;
			actor_move_halt(actor_index);
		}
		else
		{
			charge_movement_helper(actor_index, charge_properties->melee_attack_range, &charge_data->advancing, &charge_data->unable_to_advance);
		}
		if (!charge_data->launched_melee_attack)
		{
			charge_mark_unreachable_helper(actor_index, charge_properties->melee_attack_range, charge_data->unable_to_advance);
		}

		result = !charge_data->aborted_melee_attack && !charge_data->finished_melee_attack && !charge_data->unable_to_advance;
	}
	return result;
}

void behavior_melee_charge_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing_fixed;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	if (actor_path_executing(actor_index))
	{
		actor->orders.move.move_face_exactly = true;
	}
	actor->emotions.crouch_timer = 0;
}

bool melee_activate_helper(long actor_index, behavior_state *data, bool leaping)
{
	actor_datum *actor = actor_get(actor_index);
	character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
	charge_state_data *charge_data = &data->charge;
	unit_datum *unit = unit_get(actor->meta.unit_index);
	bool result = false;

	if (!unit->object.inhibited_flags.test(_object_melee_attack_inhibited_bit) ||
		(!unit->object.inhibited_flags.test(_object_ranged_attack_inhibited_bit) && TEST_BIT(match_assert_return(BEHAVIOR_CHARGE_INL, 0x268, charge_properties)->flags, _character_charge_offhand_melee_bit)))
	{
		short melee_start_tick = 0;
		short melee_end_tick = 0;
		real melee_start_range = 0.0f;
		real melee_end_range = 0.0f;

		csmemset(charge_data, 0, sizeof(*charge_data));
		charge_data->charge_start_time = game_time_get();
		charge_data->next_charge = NONE;
		charge_data->offhand_melee = unit->object.inhibited_flags.test(_object_melee_attack_inhibited_bit);
		charge_data->melee_tackle_ticks_until_dangerous = 0;
		charge_data->tackle_attack_range = 0.0f;

		if (charge_properties != NULL)
		{
			charge_data->attack_range = charge_properties->melee_attack_range;
			if (charge_get_melee_range_and_ticks(actor->meta.unit_index, leaping, false, charge_data->offhand_melee, false, &melee_start_tick, &melee_start_range, &melee_end_tick, &melee_end_range))
			{
				if (melee_start_tick == NONE)
				{
					error(_error_silent, "actor melee animation has no damage keyframe");
					if (leaping)
					{
						melee_start_tick = 0;
						melee_start_range = 0.0f;
					}
					else
					{
						melee_start_tick = melee_end_tick / 2;
						melee_start_range = melee_end_range / 2.0f;
					}
				}
				charge_data->melee_ticks_until_dangerous = melee_start_tick;
			}
			else
			{
				charge_data->melee_ticks_until_dangerous = 0;
			}

			charge_data->melee_direction = _unit_melee_direction_front;
			if (actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
				actor_say(_dialogue_charging, actor_index, pref->object_index, NONE, NULL);
			}

			if (!leaping)
			{
				character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
				real extra_range = 0.0f;
				if (movement_properties != NULL)
				{
					extra_range = movement_properties->pathfinding_radius + 0.2f;
				}
				charge_data->attack_range = MAX(charge_data->attack_range, melee_start_range + extra_range);

				{
					real tackle_start_range = 0.0f;
					real tackle_end_range = 0.0f;
					short tackle_start_tick = 0;
					short tackle_end_tick = 0;
					if (charge_get_melee_range_and_ticks(actor->meta.unit_index, leaping, false, charge_data->offhand_melee, true, &tackle_start_tick, &tackle_start_range, &tackle_end_tick, &tackle_end_range))
					{
						/* an original bug: this must test and set the tackle variables; a tackle animation without a keyframe keeps NONE as its ticks */
						if (melee_start_tick == NONE)
						{
							melee_start_range = melee_end_range / 2.0f;
							melee_start_tick = melee_end_tick / 2;
						}
						charge_data->melee_tackle_ticks_until_dangerous = tackle_start_tick;
						charge_data->tackle_attack_range = tackle_end_range;
					}
				}
			}

			result = true;
		}
	}

	return result;
}

static bool charge_get_melee_range_and_ticks(long unit_index, bool leaping, bool airborne, bool offhand, bool tackle, short *keyframe_tick_count, real *keyframe_range, short *end_tick_count, real *end_range)
{
	bool result = false;
	string_id melee_state_name = _string_id_invalid;
	match_assert(BEHAVIOR_CHARGE_INL, 0x233, !leaping || !offhand);

	if (leaping)
	{
		melee_state_name = _string_id_leap_melee;
	}
	else if (offhand)
	{
		if (!airborne)
		{
			melee_state_name = _string_id_melee_off_hand;
		}
	}
	else if (tackle)
	{
		if (!airborne)
		{
			melee_state_name = _string_id_melee_tackle;
		}
	}
	else
	{
		melee_state_name = airborne ? _string_id_melee_airborne : _string_id_melee;
	}

	if (melee_state_name != _string_id_invalid)
	{
		result = unit_animation_range_and_ticks_by_seat_and_state(unit_index, _string_id_current, melee_state_name, keyframe_tick_count, keyframe_range, end_tick_count, end_range);
	}
	return result;
}

bool behavior_melee_charge_activate(long actor_index, behavior_state *state_data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (!actor->input.in_midair)
	{
		result = melee_activate_helper(actor_index, state_data, false);
		if (result)
		{
			character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
			if (charge_properties != NULL && TEST_BIT(charge_properties->flags, _character_charge_berserk_when_charge_bit))
			{
				actor_berserk(actor_index, true);
			}
		}
	}
	return result;
}

void behavior_melee_charge_deactivate(long actor_index, behavior_state *state_data)
{
	actor_datum *actor = actor_get(actor_index);
	BEHAVIOR_TIMER_SET(actor, _charge_execute_timer);
}

short behavior_melee_leaping_charge_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
	short desire = _desire_none;
	match_assert(BEHAVIOR_CHARGE_INL, 0x317, !actor->meta.swarm);

	if (!unit->object.inhibited_flags.test(_object_melee_attack_inhibited_bit) &&
		charge_properties != NULL &&
		actor->target.target_prop_index != NONE &&
		charge_properties->melee_leap_chance >= 0.0f &&
		!actor->state.flying &&
		BEHAVIOR_TIMER_EXPIRED(actor, _leap_charge_execute_timer, charge_properties->melee_leap_delay_timer))
	{
		if (!unit_is_busy(actor->meta.unit_index))
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(pref);
			if (pref->visibility >= _actor_perception_partial &&
				(state->flying || pref->distance > charge_properties->melee_leap_range_lower_bound) &&
				pref->distance < charge_properties->melee_leap_range_upper_bound)
			{
				if (state->flying && !actor_has_ranged_weapon(actor_index))
				{
					desire = _desire_very_important;
				}
				else
				{
					real chance_of_leaping_right_now = ai_chance_this_tick(charge_properties->melee_leap_chance);
					if (_real_random(get_random_seed_address(), "ai-melee-leap", BEHAVIOR_CHARGE_INL, 0x331) < chance_of_leaping_right_now)
					{
						desire = _desire_important;
					}
				}
			}
		}
	}

	return desire;
}

bool behavior_melee_leaping_charge_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	if (data->charge.finished_melee_attack ||
		data->charge.aborted_melee_attack ||
		data->charge.unable_to_advance)
	{
		result = false;
	}
	else
	{
		actor_datum *actor = actor_get(actor_index);
		character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
		prop_ref_datum *target_prop = NULL;
		charge_state_data *charge_data = &data->charge;

		if (charge_properties == NULL)
		{
			result = false;
		}
		else if (actor->target.target_prop_index != NONE)
		{
			target_prop = prop_ref_get(actor->target.target_prop_index);
			real abort_melee_range = k_real_max;
			bool can_change_action = true;
			match_assert(BEHAVIOR_CHARGE_INL, 0x35e, !actor->meta.swarm);

			if (charge_data->launched_melee_attack || charge_data->launched_leap || charge_data->leap_pending)
			{
				can_change_action = false;
			}
			else if (actor->state.berserk || !actor_has_ranged_weapon(actor_index))
			{
				abort_melee_range = charge_properties->melee_abort_range;
			}

			if (can_change_action && target_prop->distance > abort_melee_range && actor_has_ranged_weapon(actor_index))
			{
				charge_data->aborted_melee_attack = true;
			}
			else
			{
				charge_data->advancing = true;
				if (can_change_action)
				{
					prop_state *state = prop_state_get(target_prop);
					if (!state->flying && target_prop->distance < charge_properties->melee_leap_range_lower_bound)
					{
						charge_data->next_charge = _melee_charge_behavior;
						charge_data->aborted_melee_attack = true;
					}
				}
			}
		}
		else
		{
			charge_data->advancing = false;
		}

		if (charge_data->launched_melee_attack)
		{
			charge_data->finished_melee_attack = actor->meta.unit_index == NONE || !unit_is_busy(actor->meta.unit_index);
		}
		else if (charge_data->leap_pending)
		{
			// Wait for the leap to start.
		}
		else
		{
			prop_state *state = prop_state_get(target_prop);
			prop_view *view = prop_view_get(target_prop);
			bool initiate_attack = false;
			match_assert(BEHAVIOR_CHARGE_INL, 0x39c, !actor->meta.swarm);
			match_assert(BEHAVIOR_CHARGE_INL, 0x39e, target_prop);

			real_vector3d vector_to_target;
			if (target_prop->distance < 0.8f)
			{
				match_assert(BEHAVIOR_CHARGE_INL, 0x3a2, view);
				vector_to_target = view->actor_to_prop;
				initiate_attack = true;
			}
			else
			{
				real target_distance;
				unit_datum *unit = unit_get(actor->meta.unit_index);
				{
					real lead_amount = 0.0f;
					real velocity_magnitude = magnitude3d(&state->velocity);
					if (velocity_magnitude > 0.0f)
					{
						lead_amount = dot_product3d(&state->velocity, &view->actor_to_prop) / velocity_magnitude;
						lead_amount = 0.5f * lead_amount + 0.5f;
					}
					real_point3d estimated_target_position;
					point_from_line3d(&state->body_position, &state->velocity, (game_ticks_to_seconds((real)charge_data->melee_ticks_until_dangerous) * lead_amount), &estimated_target_position);
					vector_from_points3d(&actor->input.position.body_position, &estimated_target_position, &vector_to_target);
					if (dot_product3d(&view->actor_to_prop, &vector_to_target) < 0.0f)
					{
						target_distance = 0.0f;
						vector_to_target = view->actor_to_prop;
					}
					else
					{
						target_distance = normalize3d(&vector_to_target);
						if (target_distance == 0.0f)
						{
							vector_to_target = view->actor_to_prop;
						}
					}
				}

				if (!charge_data->launched_leap)
				{
					if (target_distance < charge_properties->melee_leap_range_lower_bound && !pref_unreachable(actor->target.target_prop_index) && !state->flying)
					{
						charge_data->aborted_melee_attack = true;
					}
					else if (target_distance < charge_properties->melee_leap_range_upper_bound)
					{
						real_vector2d target_alignment_vector = *(real_vector2d const *)&vector_to_target;
						if (normalize2d(&target_alignment_vector) == 0.0f)
						{
							target_alignment_vector = *(real_vector2d const *)&actor->input.facing_vector;
							if (normalize2d(&target_alignment_vector) == 0.0f)
							{
								target_alignment_vector = *global_forward2d;
							}
						}

						{
							bool has_trajectory = false;
							real leap_velocity = charge_properties->melee_leap_ideal_velocity;
							real_point3d target_point = state->body_position;
							target_point.z += 0.4f;
							real_vector3d aim_vector;
							real horizontal_velocity;
							real vertical_velocity;
							{
								real min_velocity;
								has_trajectory = projectile_aim_ballistic(leap_velocity, 1.0f, &actor->input.position.body_position, &state->body_position, &min_velocity, NULL, NULL, false, &aim_vector, NULL, NULL, NULL, &vertical_velocity, &horizontal_velocity);
								if (!has_trajectory)
								{
									real max_velocity = charge_properties->melee_leap_max_velocity;
									if (min_velocity < max_velocity)
									{
										leap_velocity = min_velocity + 0.03f;
										has_trajectory = projectile_aim_ballistic(leap_velocity, 1.0f, &actor->input.position.body_position, &state->body_position, NULL, NULL, NULL, false, &aim_vector, NULL, NULL, NULL, &vertical_velocity, &horizontal_velocity);
									}
								}
							}
							if (has_trajectory)
							{
								if (normalize2d((real_vector2d *)&aim_vector) == 0.0f)
								{
									aim_vector = actor->input.facing_vector;
									if (normalize2d((real_vector2d *)&aim_vector) == 0.0f)
									{
										aim_vector = *global_forward3d;
									}
								}
								charge_data->leap_pending = true;
								charge_data->leap_alignment_vector = *(real_vector2d const *)&aim_vector;
								charge_data->leap_horizontal_velocity = horizontal_velocity;
								charge_data->leap_vertical_velocity = vertical_velocity;
							}
						}
					}
				}
				else if (charge_data->melee_suicide)
				{
					if (target_distance < charge_data->attack_range)
					{
						initiate_attack = true;
					}
					else if (target_distance < 0.0f)
					{
						real_vector3d target_relative_velocity;
						subtract_vectors3d(&state->velocity, &unit->object.translational_velocity, &target_relative_velocity);
						real relative_velocity_away = dot_product3d(&target_relative_velocity, &vector_to_target);
						if (relative_velocity_away > 0.7f)
						{
							initiate_attack = true;
						}
					}
				}
				else
				{
					if (charge_data->launched_leap)
					{
						real closing_velocity = dot_product3d(&vector_to_target, &unit->object.translational_velocity);
						target_distance = target_distance - game_ticks_to_seconds((real)charge_data->melee_ticks_until_dangerous) * closing_velocity;
					}
					if (target_distance < leaping_range)
					{
						initiate_attack = true;
					}
				}
			}

			if (charge_data->leap_pending || (initiate_attack && !charge_data->melee_suicide))
			{
				real_vector2d target_alignment_vector = *(real_vector2d const *)&vector_to_target;
				if (normalize2d(&target_alignment_vector) > 0.0f)
				{
					real required_cosine = charge_data->launched_leap ? 0.0f : 0.95f;
					real facing_alignment = dot_product2d(&target_alignment_vector, (real_vector2d const *)&actor->input.facing_vector);
					if (facing_alignment < required_cosine)
					{
						initiate_attack = false;
						charge_data->leap_pending = false;
					}
				}
			}

			if (initiate_attack)
			{
				unit_action_request request;
				csmemset(&request, 0, sizeof(request));
				request.type = _unit_action_melee_ai;
				request.melee_ai.melee_direction = _unit_melee_direction_front;
				request.melee_ai.alignment_vector = *(real_vector2d const *)&vector_to_target;
				request.melee_ai.align_facing = true;
				if (normalize2d(&request.melee_ai.alignment_vector) == 0.0f)
				{
					request.melee_ai.alignment_vector = *(real_vector2d const *)&actor->input.facing_vector;
					if (normalize2d(&request.melee_ai.alignment_vector) == 0.0f)
					{
						request.melee_ai.alignment_vector = *global_forward2d;
					}
				}
				if (unit_action_submit(actor->meta.unit_index, &request))
				{
					unit_scream(actor->meta.unit_index, _vocalization_roar_meleeleap, NONE, NULL);
					charge_data->launched_melee_attack = true;
				}
			}
		}

		{
			long current_time = game_time_get();
			if (charge_data->launched_melee_attack)
			{
				// The attack finishes when the unit is no longer busy.
			}
			else if (charge_data->leap_pending)
			{
				// The leap timer starts at launch.
			}
			else if (charge_data->launched_leap)
			{
				if (game_ticks_to_seconds((real)charge_data->leap_airborne_timer) > 0.5f)
				{
					charge_data->aborted_melee_attack = true;
				}
			}
			else if (current_time >= charge_data->charge_start_time + game_seconds_to_ticks_round(charge_properties->melee_attack_timer))
			{
				charge_data->aborted_melee_attack = true;
			}
		}

		if (charge_data->launched_melee_attack || charge_data->launched_leap || charge_data->leap_pending)
		{
			actor_move_halt(actor_index);
		}
		else
		{
			charge_movement_helper(actor_index, charge_properties->melee_leap_range_lower_bound, &charge_data->advancing, &charge_data->unable_to_advance);
		}
		if (!charge_data->launched_leap && !charge_data->leap_pending && !charge_data->launched_melee_attack)
		{
			charge_mark_unreachable_helper(actor_index, charge_data->attack_range, charge_data->unable_to_advance);
		}

		result = charge_data->aborted_melee_attack || charge_data->finished_melee_attack || charge_data->unable_to_advance;
	}
	return result;
}

void behavior_melee_leaping_charge_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	charge_state_data *data = &state->charge;
	if (data->launched_leap && !data->launched_melee_attack && !actor->input.in_midair)
	{
		data->leap_airborne_timer += 1;
	}
}

void behavior_melee_leaping_charge_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	charge_state_data *charge_data = &state->charge;
	behavior_melee_charge_control(actor_index, state);
	if (charge_data->leap_pending)
	{
		actor->orders.move.jump = true;
		actor->orders.move.jump_leap = true;
		actor->orders.move.jump_targeted = true;
		actor->orders.move.jump_alignment_vector = charge_data->leap_alignment_vector;
		actor->orders.move.jump_target_horizontal_vel = charge_data->leap_horizontal_velocity;
		actor->orders.move.jump_target_vertical_vel = charge_data->leap_vertical_velocity;
		charge_data->launched_leap = true;
		charge_data->leap_pending = false;
		charge_data->leap_airborne_timer = 0;
	}
}

bool behavior_melee_leaping_charge_activate(long actor_index, behavior_state *state_data)
{
	return melee_activate_helper(actor_index, state_data, true);
}

void behavior_melee_leaping_charge_deactivate(long actor_index, behavior_state *state_data)
{
	actor_datum *actor = actor_get(actor_index);
	BEHAVIOR_TIMER_SET(actor, _leap_charge_execute_timer);
}

bool behavior_vehicle_ram_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	struct vehicle_ram_data *vehicle_ram_data = &data->vehicle_ram;
	if (!actor->state.flying)
	{
		actor_find_pathfinding_location(actor_index);
		if (actor->input.pathfinding_sector_index != NONE)
		{
			real const k_ram_ray_distance = 3.5f;
			real ram_ray_wall_distance = actor_destination_tolerance(actor_index);
			pathfinding_data *pf_data = global_pathfinding_data_get();
			real_vector3d local_vector;
			ai_reference_frame_inverse_transform_vector(actor->input.pathfinding_point.reference_frame, &actor->input.facing_vector, &local_vector);
			path_collision_result collision_result;
			pathfinding_test_ray2d(pf_data, &actor->input.pathfinding_point.point, actor->input.pathfinding_sector_index, NONE, &local_vector, k_ram_ray_distance, &collision_result);
			if (collision_result.collision && collision_result.link_index != UNSIGNED_SHORT_MAX)
			{
				bool stop = false;
				sector_link *link = TAG_BLOCK_GET_ELEMENT(&match_assert_return(BEHAVIOR_VEHICLE_CHARGE_INL, 0xb5, pf_data)->sector_links, collision_result.link_index, sector_link);
				if (TEST_BIT(link->flags, _sector_link_ledge))
				{
					stop = true;
				}
				else if (TEST_BIT(link->flags, _sector_link_wall_base) && collision_result.t < ram_ray_wall_distance)
				{
					stop = true;
				}
				if (stop)
				{
					vehicle_ram_data->ticks = 0;
				}
			}
		}
	}
	return true;
}

bool behavior_vehicle_charge_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = true;
	if (actor->target.target_prop_index != NONE)
	{
		if (actor->meta.pathfinding_timeslice)
		{
			if (!actor_move_to_prop(actor_index, actor->target.target_prop_index, 0.0f, true))
			{
				actor_move_halt(actor_index);
				actor_relinquish_pathfinding_timeslice(actor_index);
				result = false;
			}
		}
	}
	else
	{
		result = false;
	}
	return result;
}

void behavior_vehicle_charge_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing_fixed;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->orders.move.move_face_exactly = true;
	actor->orders.combat.shoot_at_target = true;

	long weapon_index = actor_get_weapon(actor_index);
	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
		if (weapon_properties != NULL)
		{
			actor->orders.combat.shoot_at_target = !TEST_BIT(weapon_properties->flags, _character_weapon_burst_inhibits_movement_bit);
		}
	}
}

/* ---------- behavior_cover */

static real const k_dynamic_cover_search_radius = 4.0f;

bool behavior_cover_peek_activate(long actor_index, behavior_state *state)
{
	cover_state_data *cover_data = &state->cover;
	real peek_time = _real_random_range(get_random_seed_address(), "cover-peek", BEHAVIOR_COVER_INL, 0x19, 2.0f, 4.0f);
	cover_data->cover_ticks = (short)game_seconds_to_ticks_round(peek_time);
	cover_data->peeking = false;
	return true;
}

short behavior_cover_peek_next(long actor_index, behavior_state *state, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	cover_state_data *data = &state->cover;

	c_enum<e_unit_posture, short, 0, k_unit_posture_count> unit_posture = unit_action_get_current_posture(actor->meta.unit_index);
	if (unit_posture == _unit_posture_none)
	{
		result = _cover_behavior;
	}
	else if (actor->input.recent_body_damage + actor->input.recent_shield_damage > 0.0f)
	{
		real next_time = (real)_random_range(get_random_seed_address(), "cover-next", BEHAVIOR_COVER_INL, 0x31, 2, 5);
		state->cover.cover_ticks += game_seconds_to_ticks_round(next_time);
		state->cover.finished = false;
		state->cover.disallow_position_selection_ticks = (short)game_seconds_to_ticks_round(0.5f);
		if (actor->target.target_prop_index != NONE)
		{
			actor_perception_forget_recent_damage(actor_index);
		}
		if (unit_action_submit(actor->meta.unit_index, _unit_action_wall_lean))
		{
			global_behavior_list[_cover_peek_behavior]->disallowed = g_action_selection_nonce;
			csmemcpy(new_data, state, sizeof(behavior_state));
			state->cover.peeking = true;
			result = _cover_behavior;
		}
		else
		{
			result = k_behavior_return_none;
		}
	}
	else if (data->cover_ticks == 0)
	{
		unit_action_submit(actor->meta.unit_index, _unit_action_posture_exit);
		global_behavior_list[_cover_behavior]->disallowed = g_action_selection_nonce;
		result = k_behavior_return_none;
	}

	return result;
}

void behavior_cover_peek_deactivate(long actor_index, behavior_state *data)
{
	if (!data->cover.peeking)
	{
		actor_datum *actor = actor_get(actor_index);
		unit_action_submit(actor->meta.unit_index, _unit_action_posture_exit);
		if (!actor->meta.squad_limbo && actor->firing_positions.dynamic_firing_set_index != NONE)
		{
			actor_dynamic_firing_set_support_object(actor_index, NONE);
		}
	}
}

bool behavior_cover_peek_perform(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	switch (unit_action_get_current_posture(actor->meta.unit_index))
	{
	case _unit_posture_wall_lean_open:
		result = true;
		break;

	case _unit_posture_wall_lean:
		result = unit_action_submit(actor->meta.unit_index, _unit_action_wall_lean_open);
		break;
	}
	return result;
}

void behavior_cover_peek_update(long actor_index, behavior_state *state)
{
	cover_state_data *data = &state->cover;
	if (data->cover_ticks > 0)
	{
		data->cover_ticks--;
	}
}

void behavior_cover_peek_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing_fixed;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	if (unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_wall_lean_open)
	{
		actor->orders.combat.shoot_at_target = true;
	}
}

short behavior_cover_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && !actor->meta.swarm)
	{
		desire = _desire_important;
	}
	return desire;
}

bool behavior_cover_activate(long actor_index, behavior_state *state)
{
	cover_state_data *data = &state->cover;

	if (!data->initialized)
	{
		character_cover_properties *defense_properties = character_definition_cover_multi_properties_get(actor_index);
		match_assert(BEHAVIOR_COVER_INL, 0xbc, defense_properties);

		real cover_time = _real_random_range(get_random_seed_address(), "cover-activate", BEHAVIOR_COVER_INL, 0xbe, defense_properties->hide_time_lower_bound, defense_properties->hide_time_upper_bound);
		real vocalization_time = _real_random_range(get_random_seed_address(), "cover-vocalization", BEHAVIOR_COVER_INL, 0xbf, 1.0f, 3.0f);
		data->find_new_firing_position = true;
		data->finished = false;
		data->at_cover_point = false;
		data->attach_to_cover = false;
		data->posture_submitted = false;
		data->initialized = true;
		data->disallow_position_selection_ticks = 0;
		data->reloaded_weapon = false;
		data->vocalization_ticks = (short)game_seconds_to_ticks_round(vocalization_time);
		data->alignment_valid = false;
		actor_path_clear(actor_index);
		if (cover_time < 0.0f)
		{
			data->never_finish = true;
		}
		else
		{
			data->cover_ticks = (short)game_seconds_to_ticks_round(cover_time);
			data->never_finish = false;
		}
	}
	state->cover.peeking = false;
	return true;
}

short behavior_cover_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	if (data->cover.finished)
	{
		global_behavior_list[_cover_behavior]->disallowed = g_action_selection_nonce;
		if (!actor_invited(actor_index, _emerge_behavior) &&
			data->cover.at_cover_point &&
			data->cover.attach_to_cover &&
			behavior_allowed(global_behavior_list[_cover_peek_behavior], _cover_peek_behavior))
		{
			csmemcpy(new_data, data, sizeof(behavior_state));
			data->cover.peeking = true;
			result = _cover_peek_behavior;
		}
		else
		{
			data->cover.peeking = false;
			result = k_behavior_return_none;
		}
	}
	return result;
}

bool behavior_cover_perform(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	cover_state_data *data = &state->cover;
	bool result = true;

	if (actor->meta.swarm)
	{
		return false;
	}
	if (data->finished)
	{
		result = false;
	}
	else
	{
		prop_ref_datum *target = NULL;
		if (actor->target.target_prop_index != NONE)
		{
			target = prop_ref_get(actor->target.target_prop_index);
		}

		if (data->disallow_position_selection_ticks > 0 || (!data->find_new_firing_position && actor_path_finished(actor_index) && !data->at_cover_point))
		{
			actor_perception_forget_recent_damage(actor_index);
		}

		if (fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
		{
			data->find_new_firing_position = true;
			data->at_cover_point = false;
		}
		else if (data->at_cover_point && target != NULL && data->disallow_position_selection_ticks == 0 && !unit_is_busy(actor->meta.unit_index) && cover_point_exposed(actor_index, data, target))
		{
			data->find_new_firing_position = true;
			data->at_cover_point = false;
		}

		if (!data->find_new_firing_position)
		{
			bool path_finished = actor_path_finished(actor_index);
			if (path_finished && !data->at_cover_point)
			{
				if (data->attach_to_cover && (!data->posture_submitted || unit_is_busy(actor->meta.unit_index)))
				{
					// Wait until the unit is in cover.
				}
				else
				{
					if (target != NULL)
					{
						actor_say(_dialogue_curse, actor_index, target->object_index, NONE, NULL);
					}
					if (!data->reloaded_weapon)
					{
						unit_action_submit(actor->meta.unit_index, _unit_action_primary_weapon_primary_reload);
						data->reloaded_weapon = true;
					}
					data->at_cover_point = true;
				}
			}
			else if (!path_finished)
			{
				data->at_cover_point = false;
			}
		}

		if (actor->meta.pathfinding_timeslice)
		{
			if (data->find_new_firing_position)
			{
				result = behavior_cover_find_cover_point(actor_index, data);
			}
			else if (actor_path_executing(actor_index) && !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				firing_position_evaluation_context context;
				csmemset(&context, 0, sizeof(context));
				context.evaluation_mode = _firing_point_evaluation_mode_cover;
				context.attractor_enable = true;
				context.attractor_weight = 10.0f;
				context.attractor_radius = 3.0f;
				context.allow_outside_range = true;
				context.allow_perch = true;
				if (!actor_firing_position_force_evaluation(actor_index, actor->firing_positions.current_position_index, &context))
				{
					data->find_new_firing_position = true;
				}
			}
		}
	}

	return result;
}

static bool behavior_cover_find_cover_point(long actor_index, cover_state_data *cover_state)
{
	firing_position_ref new_firing_position_index;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	prop_state *prop_state = prop_state_get(pref);
	bool result = false;
	bool dynamic_cover_points = false;

	match_assert(BEHAVIOR_COVER_INL, 0x20d, actor->target.target_prop_index != NONE);

	cover_state->at_cover_point = false;
	cover_state->attach_to_cover = false;
	{
		c_enum<e_unit_posture, short, 0, k_unit_posture_count> posture = unit_action_get_current_posture(actor->meta.unit_index);
		if (posture != _unit_posture_wall_lean_open)
		{
			if (posture == _unit_posture_wall_lean)
			{
				unit_action_submit(actor->meta.unit_index, _unit_action_posture_exit);
			}
			if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
			}
		}
	}

	object_marker markers[k_maximum_dynamic_firing_positions];
	short cover_node_indices[k_maximum_dynamic_firing_positions];
	if (!actor->meta.squad_limbo)
	{
		dynamic_cover_points = behavior_cover_find_dynamic_cover_points(actor_index, &prop_state->body_position, markers, cover_node_indices);
	}

	firing_position_evaluation_context evaluation_context;
	csmemset(&evaluation_context, 0, sizeof(evaluation_context));
	evaluation_context.evaluation_mode = _firing_point_evaluation_mode_cover;
	evaluation_context.attractor_enable = true;
	evaluation_context.attractor_weight = 10.0f;
	evaluation_context.attractor_radius = 3.0f;
	evaluation_context.allow_outside_range = true;
	evaluation_context.allow_perch = true;
	evaluation_context.corner_markers = dynamic_cover_points ? markers : NULL;

	c_path_state area_path_state;
	firing_position runtime_firing_position;
	long previous_owner;
	bool area_path_valid;
	new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, &runtime_firing_position, &previous_owner, area_path_state.m_path_state, &area_path_valid);
	if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
	{
		result = false;
		actor_relinquish_pathfinding_timeslice(actor_index);
	}
	else
	{
		result = behavior_cover_navigate_to_cover_point(actor_index, new_firing_position_index, &runtime_firing_position, cover_state, area_path_state.m_path_state, area_path_valid, previous_owner, dynamic_cover_points ? markers : NULL);
	}
	return result;
}

static bool behavior_cover_find_dynamic_cover_points(long actor_index, real_point3d *threat_position, object_marker *out_markers, short *out_node_indices)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		location unit_location = object_get(actor->meta.unit_index)->object.location;
		real_point3d unit_origin;
		object_get_origin(actor->meta.unit_index, &unit_origin);
		long object_indices[k_maximum_dynamic_cover_objects];
		short object_count = objects_in_sphere(FLAG(_object_class_collideable), _object_mask_cover, &unit_location, &unit_origin, k_dynamic_cover_search_radius, object_indices, k_maximum_dynamic_cover_objects);
		if (object_count > 0)
		{
			long best_object_index = NONE;
			real best_dist_sq = k_real_max;
			for (short index = 0; index < object_count; index++)
			{
				long object_index = object_indices[index];
				if (object_index != actor->meta.unit_index)
				{
					object_datum *object = object_get(object_index);
					object_definition *obj_def = object_definition_get(object->definition_index);
					if (obj_def->object.ai_properties.count > 0)
					{
						object_ai_properties *ai_properties = TAG_BLOCK_GET_ELEMENT(&obj_def->object.ai_properties, 0, object_ai_properties);
						if (TEST_BIT(ai_properties->flags, _object_ai_properties_dynamic_cover_bit) && support_object_accessible(actor_index, object_index, false, false))
						{
							real dist_sq = distance_squared3d(&unit->object.bounding_sphere_center, &object->object.bounding_sphere_center);
							if (dist_sq < best_dist_sq)
							{
								best_dist_sq = dist_sq;
								best_object_index = object_index;
							}
						}
					}
				}
			}

			if (best_object_index != NONE)
			{
				short marker_count = object_get_dynamic_cover_points(best_object_index, out_markers, out_node_indices, k_maximum_dynamic_firing_positions);
				if (marker_count > 0)
				{
					pathfinding_data *pathfinding = global_pathfinding_data_get();
					if (pathfinding != NULL)
					{
						long firing_set_index = NONE;
						dynamic_firing_set_datum *firing_set = NULL;
						for (short m = 0; m < marker_count; m++)
						{
							object_marker *marker = &out_markers[m];
							real_vector3d marker_to_threat;
							vector_from_points3d(&marker->matrix.position, threat_position, &marker_to_threat);
							if (ai_hint_marker_valid(marker) && dot_product3d(&marker->matrix.up, &marker_to_threat) < 0.0f)
							{
								if (firing_set_index == NONE)
								{
									firing_set_index = dynamic_firing_set_find(best_object_index, _dynamic_set_cover_markers);
									if (firing_set_index == NONE)
									{
										firing_set_index = dynamic_firing_set_new_cover_markers(best_object_index);
										if (firing_set_index == NONE)
										{
											break;
										}
									}
									if (firing_set_index != NONE)
									{
										actor_dynamic_firing_set_support_object(actor_index, best_object_index);
										dynamic_firing_set_attach(actor_index, firing_set_index);
										firing_set = DATUM_GET(dynamic_firing_set_data, firing_set_index, dynamic_firing_set_datum);
										result = true;
									}
								}
								if (firing_set_index != NONE)
								{
									match_assert(BEHAVIOR_COVER_INL, 0x165, firing_set);
									if (!firing_set->initialized.test(m))
									{
										ai_point3d ai_point;
										long sector_index;
										if (dynamic_firing_position_find_test_point(actor_index, firing_set_index, m, out_node_indices[m], marker, NULL, &ai_point, &sector_index) &&
											!sector_index_null(sector_index))
										{
											dynamic_firing_point_initialize(firing_set_index, m, out_node_indices[m], &ai_point, sector_index, &marker->matrix.up);
										}
									}
								}
							}
						}
					}
				}
			}
		}
	}
	if (!result)
	{
		actor_dynamic_firing_set_support_object(actor_index, NONE);
	}
	return result;
}

static bool behavior_cover_navigate_to_cover_point(
	long actor_index,
	firing_position_ref fp_ref,
	firing_position *runtime_firing_position,
	cover_state_data *cover_state,
	path_state *pstate,
	bool area_path_valid,
	long previous_owner,
	object_marker *markers)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	bool entry_point_valid = false;
	cover_state->alignment_valid = false;
	firing_position_definition *firing_position = firing_position_ref_get_definition(fp_ref);

	match_assert(BEHAVIOR_COVER_INL, 0x1aa, runtime_firing_position);
	if (runtime_firing_position->cornering_type != _action_corner_none &&
		!sector_index_null(match_assert_return(BEHAVIOR_COVER_INL, 0x1ac, firing_position)->sector_index))
	{
		result = actor_move_to_cover_point(actor_index, fp_ref, runtime_firing_position, markers, false, &cover_state->cover_point, &cover_state->alignment, &cover_state->cornering_type, &entry_point_valid);
		if (result)
		{
			cover_state->attach_to_cover = true;
			cover_state->posture_submitted = false;
			cover_state->alignment_valid = true;
			cover_state->find_new_firing_position = false;
		}
	}

	if (!result && !entry_point_valid)
	{
		fp_ref = actor_change_firing_position(actor_index, fp_ref, previous_owner, pstate, area_path_valid);
		cover_state->find_new_firing_position = false;
		if (fp_ref_equals(fp_ref, FP_REF_NONE))
		{
			actor_relinquish_pathfinding_timeslice(actor_index);
			result = false;
		}
		else
		{
			result = true;
			cover_state->attach_to_cover = false;
			if (actor->control.path.path.step_count > 0)
			{
				ai_point3d *last_point = NULL;
				ai_point3d *previous = NULL;
				actor_find_pathfinding_location(actor_index);
				last_point = &actor->control.path.path.steps[actor->control.path.path.step_count - 1].point;
				if (actor->control.path.path.step_count > 1)
				{
					previous = &actor->control.path.path.steps[actor->control.path.path.step_count - 2].point;
				}
				else
				{
					previous = &actor->input.pathfinding_point;
				}
				if (last_point != NULL && previous != NULL)
				{
					ai_vector_from_points3d(last_point, previous, &cover_state->alignment);
					cover_state->alignment.k = 0.0f;
					cover_state->alignment_valid = normalize3d(&cover_state->alignment) > 0.0f;
				}
			}
		}
	}

	return result;
}

static bool cover_point_exposed(long actor_index, cover_state_data *cover_state, prop_ref_datum *target)
{
	actor_datum *actor = actor_get(actor_index);
	bool exposed = false;
	match_assert(BEHAVIOR_COVER_INL, 0x265, cover_state->at_cover_point);

	if (actor->situation.highest_prop_class >= _prop_class_damaging_enemy)
	{
		exposed = true;
	}
	else if (unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_perch)
	{
		if (target->distance < 2.0f)
		{
			exposed = true;
		}
	}
	else if (target->visibility >= _actor_perception_partial)
	{
		exposed = true;
	}

	return exposed;
}

void behavior_cover_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	cover_state_data *data = &state->cover;

	if (actor->target.target_prop_index == NONE)
	{
		data->finished = true;
		return;
	}

	prop_ref_datum *target_prop_ref = prop_ref_get(actor->target.target_prop_index);
	if (data->disallow_position_selection_ticks > 0)
	{
		data->disallow_position_selection_ticks--;
	}

	if (data->at_cover_point)
	{
		real vocalization_time = _real_random_range(get_random_seed_address(), "cover-vocalization", BEHAVIOR_COVER_INL, 0x315, 1.0f, 3.0f);
		if (data->never_finish)
		{
			data->finished = false;
		}
		else
		{
			data->cover_ticks--;
			if (pref_unreachable(actor->target.target_prop_index))
			{
				data->finished = false;
			}
			else
			{
				character_cover_properties *defense_properties = character_definition_cover_multi_properties_get(actor_index);
				data->finished = actor->state.berserk || (actor->input.shield_vitality >= match_assert_return(BEHAVIOR_COVER_INL, 0x32c, defense_properties)->shield_fraction_emerge_attack && data->cover_ticks <= 0);
			}
		}
		data->vocalization_ticks = (short)game_seconds_to_ticks_round(vocalization_time);
	}
	else if (data->vocalization_ticks > 0)
	{
		data->vocalization_ticks--;
		if (data->vocalization_ticks == 0)
		{
			actor_say(_dialogue_cover, actor_index, target_prop_ref->object_index, NONE, NULL);
		}
	}
}

void behavior_cover_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	cover_state_data *data = &state->cover;

	if (actor_path_finished(actor_index))
	{
		if (data->attach_to_cover)
		{
			if (data->alignment_valid && dot_product3d(&actor->input.facing_vector, &data->alignment) > 0.95f)
			{
				c_enum<e_unit_posture, short, 0, k_unit_posture_count> posture = unit_action_get_current_posture(actor->meta.unit_index);
				if (posture == _unit_posture_none || posture == _unit_posture_wall_lean_open)
				{
					unit_action_request request;
					request.type = _unit_action_wall_lean;
					ai_point_get_position(&data->cover_point, &request.wall_lean.point);
					request.wall_lean.alignment = data->alignment;
					request.wall_lean.corner_type = data->cornering_type;
					if (unit_action_submit(actor->meta.unit_index, &request))
					{
						data->disallow_position_selection_ticks = (short)game_seconds_to_ticks_round(0.5f);
						data->posture_submitted = true;
					}
					else
					{
						data->attach_to_cover = false;
					}
				}
			}
		}
		else
		{
			actor->orders.move.stationary_crouch = true;
		}
	}

	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		actor->orders.combat.raise_weapon = true;
		if (view != NULL)
		{
			if (actor_path_finished(actor_index) && data->alignment_valid && data->attach_to_cover)
			{
				actor->orders.look.aim_type = _aim_type_facing;
				actor->orders.look.aim_direction.type = _direction_specification_vector;
				actor->orders.look.aim_direction.vector = data->alignment;
				actor->orders.move.move_face_exactly = true;
			}
			else if (pref->visibility >= _actor_perception_partial || game_ticks_to_seconds((real)(game_time_get() - view->last_visible_time)) < 1.0f)
			{
				actor->orders.combat.shoot_at_target = true;
				actor->orders.look.aim_type = _aim_type_facing_fixed;
				actor->orders.look.aim_direction.type = _direction_specification_target;
			}
			else if (!view->orphan_inspected && view->orphan_los <= 0)
			{
				actor->orders.look.aim_type = _aim_type_facing;
				actor->orders.look.aim_direction.type = _direction_specification_target;
			}
			else if (actor_path_finished(actor_index) && data->alignment_valid)
			{
				actor->orders.look.aim_type = _aim_type_facing;
				actor->orders.look.aim_direction.type = _direction_specification_vector;
				actor->orders.look.aim_direction.vector = data->alignment;
			}
			else
			{
				actor->orders.look.aim_type = _aim_type_default;
				actor->orders.look.aim_direction.type = _direction_specification_target;
			}
		}
		else
		{
			actor->orders.look.aim_type = _aim_type_default;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
		if (actor->state.flying)
		{
			actor->orders.move.smart_boost = true;
		}
	}
}

void behavior_cover_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	BEHAVIOR_TIMER_SET(actor, _cover_check_timer);
	c_enum<e_unit_posture, short, 0, k_unit_posture_count> posture = unit_action_get_current_posture(actor->meta.unit_index);
	if (!data->cover.peeking)
	{
		if (posture == _unit_posture_wall_lean || posture == _unit_posture_wall_lean_open)
		{
			unit_action_submit(actor->meta.unit_index, _unit_action_posture_exit);
		}
		if (!actor->meta.squad_limbo && actor->firing_positions.dynamic_firing_set_index != NONE)
		{
			actor_dynamic_firing_set_support_object(actor_index, NONE);
		}
	}
}

void cover_flush_structure_indices(long actor_index, behavior_state *state)
{
	if (state->cover.attach_to_cover)
	{
		state->cover.attach_to_cover = false;
	}
}

/* ---------- behavior_coordinated_ambush */

short impulse_proximity_ambush_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->visibility >= _actor_perception_full)
		{
			character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
			if (retreat_properties != NULL && pref->distance <= retreat_properties->proximity_ambush_threshold)
			{
				result = _ambush_behavior;
			}
		}
	}
	return result;
}

short impulse_vulnerable_enemy_ambush_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
		if (retreat_properties != NULL)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_view *view = prop_view_get(pref);
			if (view != NULL && pref->visibility > _actor_perception_none && view->awareness_of_me < retreat_properties->awareness_ambush_threshold)
			{
				result = _ambush_behavior;
			}
		}
	}
	return result;
}

short behavior_coordinated_ambush_get_desire(long actor_index)
{
	return _desire_important;
}

short behavior_coordinated_ambush_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	long jindex = data->joint.jindex;
	joint_state_datum *jdata = joint_state_get(jindex);

	if (data->joint.initiator)
	{
		if (jdata->status == _joint_status_started)
		{
			if (jdata->num_members < 2)
			{
				result = k_behavior_return_none;
			}
			else
			{
				jdata->coordinated_ambush.launch_attack = true;
				result = _ambush_behavior;
			}
		}
	}
	else if (jdata->coordinated_ambush.launch_attack)
	{
		result = _ambush_behavior;
	}
	else if (jdata->coordinated_ambush.finished)
	{
		result = k_behavior_return_none;
	}

	return result;
}

long behavior_coordinated_ambush_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	long jindex = NONE;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _coordinated_ambush_behavior, &iterator);
	invitation_data *invitation;
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		if (joint_accept(actor_index, iterator.invitation_index, data))
		{
			jindex = invitation->jindex;
			break;
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, data);
	}
	if (!result && jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

void joint_deactivate(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	if (data->joint.initiator)
	{
		jdata->coordinated_ambush.finished = true;
	}
}

short behavior_coordinated_ambush_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *info)
{
	short result = 0;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other;
		while ((other = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other && invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
			{
				result++;
			}
		}
	}
	return result;
}

/* ---------- behavior_cower */

short behavior_cower_get_desire(long actor_index)
{
	return _desire_important;
}

short behavior_cower_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result;
	if (actor->target.retreat_target_prop_index == NONE)
	{
		result = k_behavior_return_none;
	}
	else if (data->cower.timeout_ticks <= 0)
	{
		global_behavior_list[_cower_behavior]->disallowed = g_action_selection_nonce;
		result = _ambush_behavior;
	}
	else
	{
		result = k_behavior_return_continue;
	}
	return result;
}

bool behavior_cower_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
	if (retreat_properties != NULL)
	{
		real forced_time = _real_random_range(get_random_seed_address(), "ai-cower-forced-timer", BEHAVIOR_COWER_INL, 0x10d, retreat_properties->min_forced_cower_time, retreat_properties->max_forced_cower_time);
		real timeout_time = _real_random_range(get_random_seed_address(), "ai-cower-timeout", BEHAVIOR_COWER_INL, 0x10e, retreat_properties->min_timeout_cower_time, retreat_properties->max_timeout_cower_time);
		data->cower.forced_ticks = (short)game_seconds_to_ticks_round(forced_time);
		data->cower.timeout_ticks = (short)game_seconds_to_ticks_round(timeout_time);
		data->cower.vocalization_ticks = 0;
		data->cower.has_approach_point = false;
	}
	else
	{
		result = false;
	}
	return result;
}

short behavior_cower_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	struct cower_data *cower_data = &actor->state.behavior_states[layer].cower;
	short result = k_behavior_return_none;
	actor->orders.move.stationary_crouch = true;

	if (cower_data->forced_ticks > 0)
	{
		cower_data->forced_ticks--;
	}
	if (cower_data->timeout_ticks > 0)
	{
		cower_data->timeout_ticks--;
	}

	if (actor->meta.pathfinding_timeslice && actor->target.retreat_target_prop_index != NONE)
	{
		character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
		match_assert(BEHAVIOR_COWER_INL, 0x130, movement_properties);
		prop_ref_datum *retreat_prop = prop_ref_get(actor->target.retreat_target_prop_index);
		prop_state *pstate = prop_state_get(retreat_prop);
		cower_data->has_approach_point = false;
		if (retreat_prop->status >= _prop_status_acknowledged)
		{
			prop_find_pathfinding_location(actor->target.retreat_target_prop_index);
		}
		special_movement special_movement;
		actor_special_movement_new(actor_index, &special_movement);
		path_input input;
		bool dummy_straight_line;
		path_input_new(&input, movement_properties->pathfinding_radius, false,
			pstate->vehicle_index == NONE ? retreat_prop->object_index : pstate->vehicle_index, 0.0f);
		path_input_set_start(&input, &pstate->pathfinding_point, pstate->pathfinding_sector_index);
		path_input_set_target_object(&input, actor->meta.unit_index);
		c_path_state state;
		path_state_new(&input, state.m_path_state, NULL, NULL, &special_movement);
		actor_find_pathfinding_location(actor_index);
		path_state_destination(state.m_path_state, &actor->input.pathfinding_point, actor->input.pathfinding_sector_index, 0.0f);
		if (path_state_find(state.m_path_state))
		{
			cower_data->has_approach_point = path_state_approach_point(state.m_path_state, &actor->input.pathfinding_point, actor->input.pathfinding_sector_index, &dummy_straight_line, &cower_data->approach_point);
		}
	}

	if (cower_data->has_approach_point)
	{
		real_point3d world_approach_point;
		ai_point_get_position(&cower_data->approach_point, &world_approach_point);
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_point;
		actor->orders.look.aim_direction.point = world_approach_point;
	}

	if (behavior_flee_get_desire(actor_index) >= _desire_important &&
		behavior_allowed(global_behavior_list[_flee_behavior], _flee_behavior))
	{
		result = _flee_behavior;
	}
	else if (cower_data->forced_ticks == 0)
	{
		result = behavior_decide_prioritized(actor_index, layer, new_state_data);
	}

	if (result == k_behavior_return_none)
	{
		if (!unit_is_speaking(actor->meta.unit_index))
		{
			if (cower_data->vocalization_ticks > 0)
			{
				cower_data->vocalization_ticks--;
			}
			else
			{
				unit_scream(actor->meta.unit_index, _vocalization_scream_cower, NONE, NULL);
				cower_data->vocalization_ticks = (short)game_seconds_to_ticks_round(_real_random_range(get_random_seed_address(), "cower-vocalization", BEHAVIOR_COWER_INL, 0x188, 2.0f, 3.0f));
			}
		}
		result = _null_behavior;
	}

	return result;
}

void behavior_cower_flush_structure_indices(long actor_index, behavior_state *data)
{
	data->cower.has_approach_point = false;
}

/* ---------- behavior_engage */

short berserk_wander_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_none;
	if (actor->state.berserk && behavior_wander_get_desire(actor_index) > _desire_none)
	{
		result = _wander_behavior;
	}
	return result;
}

short danger_crouch_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_engage_properties *engage_properties = character_definition_engage_multi_properties_get(actor_index);
	if (engage_properties != NULL)
	{
		real danger = actor->emotions.perceived_danger;
		bool crouch;
		if (!actor->control.crouching && danger > engage_properties->crouch_danger_threshold)
		{
			crouch = true;
		}
		else if (actor->control.crouching && danger < engage_properties->stand_danger_threshold)
		{
			crouch = false;
		}
		else
		{
			crouch = actor->control.crouching;
		}
		actor->orders.move.stationary_crouch = crouch;
		actor->orders.move.moving_crouch = crouch;
		if (crouch)
		{
			character_movement_properties *move_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
			match_assert(BEHAVIOR_ENGAGE_INL, 0x41, move_properties);
			if (!TEST_BIT(move_properties->flags, _character_movement_allow_movement_danger_crouching_bit))
			{
				actor->orders.move.scripted_disallow_movement = true;
			}
		}
	}
	return result;
}

short impulse_grenade_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && !actor->state.berserk)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_state *state = prop_state_get(pref);
		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned && state->vehicle_index == NONE && !unit_is_busy(actor->meta.unit_index))
		{
			character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
			if (ai_globals->grenades_enabled && grenade_properties != NULL && grenade_properties->trajectory_type != NONE)
			{
				long current_time = game_time_get();
				real throw_grenade_delay = game_difficulty_get_value(_game_difficulty_grenade_timer_scale) * grenade_properties->throw_grenade_delay;
				if (actor->control.grenade_last_throw_time == NONE ||
					ice_cream_flavor_available(_ice_cream_flavor_catch) ||
					game_ticks_to_seconds((real)(current_time - actor->control.grenade_last_throw_time)) >= throw_grenade_delay)
				{
					real grenade_chance = ai_chance_this_tick(game_difficulty_get_value(_game_difficulty_grenade_chance_scale) * grenade_properties->throw_grenade_chance);
					if (ice_cream_flavor_available(_ice_cream_flavor_catch))
					{
						grenade_chance = 0.5f;
					}
					if (_real_random(get_random_seed_address(), "ai-grenade-chance", BEHAVIOR_ENGAGE_INL, 0xc6) < grenade_chance &&
						clump_request_grenade_throw(actor_index, actor->meta.clump_index))
					{
						prop_find_pathfinding_location(actor->target.target_prop_index);
						prop_state *updated_state = prop_state_get(pref);
						behavior_plan_grenade_throw(actor_index, &updated_state->pathfinding_point, actor->target.target_prop_index, true);
					}
				}
			}
		}
	}
	return k_behavior_return_none;
}

short impulse_evasion_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_evasion_properties *defense_properties = character_definition_evasion_multi_properties_get(actor_index);
	if (defense_properties != NULL)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		real threshold = defense_properties->evasion_danger_threshold_attacking;
		if (actor->target.target_prop_index != NONE &&
			pref->visibility >= _actor_perception_partial &&
			!actor->emotions.moving_into_player_line_of_fire &&
			!actor->emotions.crouch_blocking_player_line_of_fire &&
			((threshold > 0.0f && actor->emotions.perceived_danger > threshold) || pref->distance < defense_properties->evasion_proximity_threshold) &&
			IN_RANGE_INCLUSIVE(_evasion_check_timer, 0, NUMBER_OF_BEHAVIOR_CHECK_TIMERS - 1) &&
			(actor->state.behavior_check_timer[_evasion_check_timer] == NONE ||
				game_ticks_to_seconds((real)(game_time_get() - actor->state.behavior_check_timer[_evasion_check_timer])) > defense_properties->evasion_delay_timer))
		{
			real random_number = _real_random(get_random_seed_address(), "ai-evasion-chance", BEHAVIOR_ENGAGE_INL, 0x151);
			real chance_to_evade_this_tick = ai_chance_this_tick(defense_properties->evasion_chance);
			if (random_number < chance_to_evade_this_tick && actor_action_try_to_evade(actor_index))
			{
				actor->emotions.perceived_danger = 0.0f;
				if (IN_RANGE_INCLUSIVE(_evasion_check_timer, 0, NUMBER_OF_BEHAVIOR_CHECK_TIMERS - 1))
				{
					actor->state.behavior_check_timer[_evasion_check_timer] = game_time_get();
				}
				actor->firing_positions.moved_away_from_firing_position = true;
				actor_say(_dialogue_evade, actor_index, NONE, NONE, NULL);
			}
		}
	}
	return result;
}

static bool actor_action_try_to_evade(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool evaded = false;
	if (actor->input.root_vehicle_index == NONE &&
		!actor_move_animation_busy(actor_index) &&
		actor->target.target_prop_index != NONE &&
		!actor->input.in_midair &&
		actor->meta.unit_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && unit_definition->unit.evade_distance > 0.0f)
		{
			character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
			match_assert(BEHAVIOR_ENGAGE_INL, 0xfc, general_properties);
			real facing_dot_product;
			if (TEST_BIT(general_properties->flags, _character_general_flying_bit))
			{
				facing_dot_product = dot_product3d(&view->actor_to_prop, &actor->input.facing_vector);
			}
			else
			{
				real_vector2d target_direction = *(real_vector2d *)&view->actor_to_prop;
				if (normalize2d(&target_direction) > 0.0f)
				{
					facing_dot_product = dot_product2d(&target_direction, (real_vector2d *)&actor->input.facing_vector);
				}
				else
				{
					facing_dot_product = 1.0f;
				}
			}

			if (facing_dot_product > 0.4f)
			{
				short evade_direction = _actor_evade_random_side;
				real_vector2d alignment_vector = *(real_vector2d *)&view->actor_to_prop;
				if (normalize2d(&alignment_vector) == 0.0f)
				{
					alignment_vector = *(real_vector2d *)&actor->input.facing_vector;
				}
				bool evasion_is_ledge;
				path_collision_result collision_result;
				bool evasion_success = actor_move_try_evasion_direction(actor_index, &alignment_vector, unit_definition->unit.evade_distance, &evade_direction, 0.0f, &evasion_is_ledge, &collision_result);
				if (evasion_success)
				{
					long impulse_id;
					if (evade_direction == _actor_evade_right)
					{
						impulse_id = _string_id_evade_right;
					}
					else
					{
						match_assert(BEHAVIOR_ENGAGE_INL, 0x12b, evade_direction == _actor_evade_left);
						impulse_id = _string_id_evade_left;
					}
					if (actor_impulse_available(actor_index, impulse_id))
					{
						evaded = actor_impulse_submit(actor_index, impulse_id, &alignment_vector);
					}
				}
			}
		}
	}
	return evaded;
}

short behavior_engage_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->type == _prop_type_enemy)
		{
			result = _desire_important;
		}
	}
	return result;
}

short behavior_engage_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	if (behavior_engage_get_desire(actor_index) > _desire_none)
	{
		return k_behavior_return_continue;
	}
	return k_behavior_return_none;
}

bool behavior_engage_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.mode = _actor_mode_combat;
	actor_clear_discarded_firing_positions(actor_index, false);
	data->engage.crouch_latched = false;
	return true;
}

/* ---------- behavior_engage and behavior_fight */

static short impulse_anti_vehicle_grenade_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE &&
		!unit_is_busy(actor->meta.unit_index) &&
		ai_globals->grenades_enabled)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_state *state = prop_state_get(pref);
		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned && state->vehicle_index != NONE)
		{
			character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
			if (grenade_properties != NULL && grenade_properties->trajectory_type != NONE)
			{
				real throw_grenade_delay = game_difficulty_get_value(_game_difficulty_grenade_timer_scale) * grenade_properties->throw_grenade_delay;
				if (actor->control.grenade_last_throw_time == NONE ||
					ice_cream_flavor_available(_ice_cream_flavor_catch) ||
					game_ticks_to_seconds((real)(game_time_get() - actor->control.grenade_last_throw_time)) >= throw_grenade_delay)
				{
					real chance_to_anti_vehicle_grenade_this_tick = ai_chance_this_tick(grenade_properties->anti_vehicle_grenade_chance) * game_difficulty_get_value(_game_difficulty_grenade_chance_scale);
					if (ice_cream_flavor_available(_ice_cream_flavor_catch))
					{
						chance_to_anti_vehicle_grenade_this_tick = 1.0f;
					}
					if (_real_random(get_random_seed_address(), "ai-vehicle-grenade", BEHAVIOR_ENGAGE_INL, 0x7a) < chance_to_anti_vehicle_grenade_this_tick &&
						clump_request_grenade_throw(actor_index, actor->meta.clump_index))
					{
						prop_find_pathfinding_location(actor->target.target_prop_index);
						real_vector3d local_velocity;
						ai_reference_frame_inverse_transform_vector(state->pathfinding_point.reference_frame, &state->velocity, &local_velocity);
						ai_point3d predicted_position = state->pathfinding_point;
						point_from_line3d(&predicted_position.point, &local_velocity, 1.5f, &predicted_position.point);
						if (behavior_plan_grenade_throw(actor_index, &predicted_position, actor->target.target_prop_index, false))
						{
							actor_say(_dialogue_throwing_grenade, actor_index, pref->object_index, NONE, NULL);
						}
					}
				}
			}
		}
	}
	return k_behavior_return_none;
}

static short behavior_engage_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_none;
	result = behavior_decide_prioritized(actor_index, layer, new_state_data);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (result != k_behavior_return_none && pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			actor->memory.ticks_since_enemy_engaged = 0;
		}
	}
	{
		long weapon_index = actor_get_weapon(actor_index);
		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
			if (weapon_properties != NULL && TEST_BIT(weapon_properties->flags, _character_weapon_crouch_to_shoot_bit))
			{
				actor->orders.move.stationary_crouch = true;
			}
		}
	}
	{
		engage_state_data *engage_data = &actor->state.behavior_states[layer].engage;
		if (actor->control.moving ||
			actor->meta.clump_index == NONE ||
			actor->state.flying ||
			actor->input.root_vehicle_index != NONE ||
			actor->target.target_prop_index == NONE)
		{
			engage_data->crouch_latched = false;
		}
		else if (actor->meta.pathfinding_timeslice)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(pref);
			real min_distance;
			if (engage_data->crouch_latched)
			{
				min_distance = 2.0f;
			}
			else
			{
				min_distance = 2.5f;
			}
			real_vector3d prop_vector;
			vector_from_points3d(&actor->input.position.body_position, &state->body_position, &prop_vector);
			real distance = normalize3d(&prop_vector);
			if (distance > min_distance)
			{
				clump_actor_iterator iterator;
				real max_forward = -50.0f;
				bool found_others = false;
				clump_actor_iterator_new(&iterator, actor->meta.clump_index);
				actor_datum *other;
				while ((other = clump_actor_iterator_next(&iterator)) != NULL)
				{
					if (other != actor &&
						other->input.root_vehicle_index == NONE &&
						actor_executing(iterator.index, _engage_behavior) &&
						distance_squared3d(&actor->input.position.body_position, &other->input.position.body_position) < 9.0f)
					{
						found_others = true;
						real_vector3d actor_to_other;
						vector_from_points3d(&actor->input.position.body_position, &other->input.position.body_position, &actor_to_other);
						real temp_forward = dot_product3d(&actor_to_other, &prop_vector);
						if (temp_forward > max_forward)
						{
							max_forward = temp_forward;
						}
					}
				}
				if (found_others)
				{
					if (engage_data->crouch_latched)
					{
						if (max_forward >= 2.0f)
						{
							engage_data->crouch_latched = true;
						}
					}
					else if (max_forward <= -0.25f)
					{
						engage_data->crouch_latched = true;
					}
				}
			}
			else
			{
				engage_data->crouch_latched = false;
			}
		}
		actor->orders.move.stationary_crouch |= engage_data->crouch_latched;
		actor->orders.move.stationary_crouch |= actor->emotions.crouch_blocking_player_line_of_fire;
	}
	return result;
}

static short behavior_fight_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor_has_ranged_weapon(actor_index) && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned && pref->visibility >= _actor_perception_partial)
		{
			result = _desire_important;
		}
	}
	return result;
}

static bool behavior_fight_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	real vocalization_time = _real_random_range(get_random_seed_address(), "ai-fight-vocalize", BEHAVIOR_FIGHT_INL, 0x2d, 3.0f, 10.0f);
	data->fight.stop_timer = (short)game_seconds_to_ticks_round(0.2f);
	data->fight.vocalization_ticks = (short)game_seconds_to_ticks_round(vocalization_time);
	data->fight.maneuver = false;
	data->fight.moving_to_visible = false;
	data->fight.cornering_type = _action_corner_none;
	data->fight.attach_to_cover = false;
	data->fight.attempted_cover_attach = false;
	data->fight.ignore_lower_bound = false;
	data->fight.disallow_crouch = !actor->control.crouching;
	return true;
}

static short behavior_fight_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		result = k_behavior_return_continue;
		if (data->fight.maneuver)
		{
			guard_setup(next_data, _actor_guard_location_firing_position, FLAG(_firing_position_partial_bit), true);
			result = _guard_behavior;
		}
		else if (pref->visibility < _actor_perception_full)
		{
			if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) &&
				actor_path_executing(actor_index) &&
				!data->fight.moving_to_visible)
			{
				// Keep moving to the firing position.
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	return result;
}

static bool behavior_fight_perform(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	fight_state_data *data = &state->fight;
	bool result = true;
	match_assert(BEHAVIOR_FIGHT_INL, 0x189, !actor->meta.swarm);
	if (actor->meta.pathfinding_timeslice && !actor->input.passenger)
	{
		bool need_new_firing_position = false;
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		character_engage_properties *engage_properties = character_definition_engage_multi_properties_get(actor_index);
		if (engage_properties != NULL &&
			(TEST_BIT(engage_properties->flags, _character_engage_fight_constant_movement_bit) ||
				(actor->state.flying && TEST_BIT(engage_properties->flags, _character_engage_flight_fight_constant_movement_bit) && actor->control.path.destination_orders.destination_type != _destination_firing_position)) &&
			(!actor_path_executing(actor_index) || actor_path_distance_remaining(actor_index) < 1.0f))
		{
			need_new_firing_position = true;
			if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
			}
		}
		if (data->moving_to_visible)
		{
			need_new_firing_position = true;
		}
		if (!need_new_firing_position && actor->state.flying)
		{
			character_general_properties *general_properties = character_definition_general_properties_get(actor->meta.character_definition_index);
			if (general_properties != NULL && !TEST_BIT(general_properties->flags, _character_general_flying_bit) && !actor_path_executing(actor_index))
			{
				need_new_firing_position = true;
			}
		}
		if (!need_new_firing_position)
		{
			real min_range;
			real max_range;
			if (fight_get_weapon_bounds(actor_index, &min_range, &max_range))
			{
				prop_state *pstate = prop_state_get(pref);
				real destination_distance = 0.0f;
				bool has_destination = false;
				min_range *= 0.66f;
				if (actor_path_executing(actor_index))
				{
					destination_distance = ai_distance3d(&actor->control.path.destination.point, &pstate->body_position);
					has_destination = true;
				}
				if (pref->distance > max_range)
				{
					if (has_destination && destination_distance < max_range && destination_distance > min_range)
					{
						// The destination is within weapon range.
					}
					else
					{
						need_new_firing_position = true;
					}
				}
				else if (!data->ignore_lower_bound && pref->distance < min_range)
				{
					if (has_destination)
					{
						if (destination_distance < max_range && destination_distance > min_range)
						{
							need_new_firing_position = false;
						}
						else
						{
							need_new_firing_position = true;
						}
					}
					else
					{
						prop_view *view = prop_view_get(pref);
						if (view != NULL)
						{
							if (view->advancing)
							{
								need_new_firing_position = true;
							}
							else
							{
								need_new_firing_position = false;
							}
						}
						else
						{
							need_new_firing_position = true;
						}
					}
				}
			}
		}
		if (!need_new_firing_position)
		{
			need_new_firing_position = actor_firing_blocked(actor_index);
			if (!need_new_firing_position)
			{
				actor_find_pathfinding_location(actor_index);
				prop_find_pathfinding_location(actor->target.target_prop_index);
				prop_state *pstate = prop_state_get(pref);
				need_new_firing_position = (actor->input.pathfinding_point.reference_frame != pstate->pathfinding_point.reference_frame);
			}
		}
		if (!actor->state.arrived && pref->visibility < _actor_perception_full)
		{
			actor_path_clear(actor_index);
		}
		if (need_new_firing_position)
		{
			result = fight_choose_fight_point(actor_index, data);
		}
		else if (actor_path_executing(actor_index))
		{
			real_point3d world_destination_point;
			ai_point_get_position(&actor->control.path.destination.point, &world_destination_point);
			short line_of_sight = fight_predict_visibility(actor_index, &world_destination_point, actor->target.target_prop_index, _unit_estimate_head_standing);
			if (line_of_sight > _ai_line_of_sight_clear)
			{
				data->moving_to_visible = true;
			}
		}
		else if (!actor_path_executing(actor_index) && pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned && !actor->state.flying && !actor->control.moving)
		{
			character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
			short estimation_mode = _unit_estimate_none;
			if (weapon_properties != NULL && TEST_BIT(weapon_properties->flags, _character_weapon_crouch_to_shoot_bit))
			{
				estimation_mode = _unit_estimate_head_crouching;
			}
			short line_of_sight = fight_predict_visibility(actor_index, &actor->input.position.body_position, actor->target.target_prop_index, estimation_mode);
			if (line_of_sight > _ai_line_of_sight_clear)
			{
				data->disallow_crouch = true;
			}
			else
			{
				data->disallow_crouch = false;
			}
		}
	}
	return result;
}

static bool fight_choose_fight_point(long actor_index, fight_state_data *state_data)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	prop_state *prop_state = prop_state_get(pref);
	firing_position_ref previous_firing_position_index = actor->firing_positions.current_position_index;
	character_engage_properties *engage_properties = character_definition_engage_multi_properties_get(actor_index);
	bool result = true;
	bool have_cover_markers = false;
	state_data->moving_to_visible = false;
	state_data->attach_to_cover = false;
	state_data->attempted_cover_attach = false;
	state_data->cornering_type = _action_corner_none;
	state_data->ignore_lower_bound = false;
	object_marker markers[k_maximum_dynamic_firing_positions];
	short cover_marker_node_indices[k_maximum_dynamic_firing_positions];
	if (!actor->meta.squad_limbo && actor->state.arrived)
	{
		have_cover_markers = behavior_cover_find_dynamic_cover_points(actor_index, &prop_state->body_position, markers, cover_marker_node_indices);
	}
	firing_position_evaluation_context evaluation_context;
	csmemset(&evaluation_context, 0, sizeof(evaluation_context));
	evaluation_context.flag_prefs = FLAG(_firing_position_partial_bit);
	evaluation_context.flag_prefs_valid = true;
	evaluation_context.evaluation_mode = _firing_point_evaluation_mode_fight;
	evaluation_context.allow_perch = engage_properties != NULL && TEST_BIT(engage_properties->flags, _character_engage_perch_bit);
	evaluation_context.corner_markers = have_cover_markers ? markers : NULL;
	c_path_state path_state;
	bool area_path_valid;
	long previous_owner;
	firing_position new_firing_position;
	new_firing_position.cornering_type = _action_corner_none;
	firing_position_ref new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, &new_firing_position, &previous_owner, path_state.m_path_state, &area_path_valid);
	if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
	{
		if (!actor->state.arrived)
		{
			state_data->firing_position_timer = 0;
			state_data->maneuver = true;
		}
		else
		{
			result = false;
			actor_relinquish_pathfinding_timeslice(actor_index);
		}
	}
	else
	{
		bool corner_entry_point_found = false;
		bool moved_to_corner = false;
		firing_position_definition *fp_def = firing_position_ref_get_definition(new_firing_position_index);
		match_vassert(BEHAVIOR_FIGHT_INL, 0xb5, !actor->meta.swarm, "new_firing_position.cornering_type is undefined");
		if (new_firing_position.cornering_type != _action_corner_none && !sector_index_null(fp_def->sector_index))
		{
			moved_to_corner = actor_move_to_cover_point(
				actor_index,
				new_firing_position_index,
				&new_firing_position,
				have_cover_markers ? markers : NULL,
				true,
				&state_data->cover_point,
				&state_data->cover_alignment,
				&state_data->cornering_type,
				&corner_entry_point_found);
			if (moved_to_corner)
			{
				state_data->attach_to_cover = true;
				state_data->attempted_cover_attach = false;
			}
			else if (corner_entry_point_found)
			{
				new_firing_position_index = FP_REF_NONE;
			}
		}
		if (!corner_entry_point_found && !moved_to_corner)
		{
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, path_state.m_path_state, area_path_valid);
		}
		if (!fp_ref_equals(new_firing_position_index, previous_firing_position_index))
		{
			real change_firing_position_time = _real_random_range(get_random_seed_address(), "ai-fight-change-fp", BEHAVIOR_FIGHT_INL, 0xde, 5.0f, 5.0f);
			state_data->firing_position_timer = (short)game_seconds_to_ticks_round(change_firing_position_time);
		}
		if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE))
		{
			state_data->stop_timer = 0;
			actor->control.path.destination_orders.keep_moving = true;
			real min_range;
			real max_range;
			if (fight_get_weapon_bounds(actor_index, &min_range, &max_range))
			{
				real distance = ai_distance3d(&fp_def->position, &prop_state->body_position);
				if (distance < min_range)
				{
					state_data->ignore_lower_bound = true;
				}
			}
		}
		{
			long weapon_index = actor_get_weapon(actor_index);
			if (weapon_index != NONE)
			{
				bool unreachable = true;
				weapon_datum *weapon = weapon_get(weapon_index);
				character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
				if (weapon_properties != NULL)
				{
					if (pref->distance < weapon_properties->maximum_firing_range)
					{
						unreachable = false;
					}
					else if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE))
					{
						::prop_state *target_state = prop_state_get(pref);
						if (distance_squared3d(&new_firing_position.world_position, &target_state->body_position) < SQR(weapon_properties->maximum_firing_range))
						{
							unreachable = false;
						}
					}
					actor_perception_unreachable(actor_index, actor->target.target_prop_index, unreachable);
				}
			}
		}
	}
	return result;
}

static bool fight_get_weapon_bounds(long actor_index, real *out_min, real *out_max)
{
	character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
	bool result = false;
	if (weapon_properties != NULL)
	{
		style_definition *style = actor_get_style(actor_index);
		*out_max = weapon_properties->normal_combat_range_upper_bound;
		*out_min = weapon_properties->normal_combat_range_lower_bound;
		if (style != NULL)
		{
			short attitude = style_get_weapon_attitude(style);
			switch (attitude)
			{
			case _style_attitude_timid:
				*out_max = weapon_properties->timid_combat_range_upper_bound;
				*out_min = weapon_properties->timid_combat_range_lower_bound;
				break;
			case _style_attitude_aggressive:
				*out_max = weapon_properties->aggressive_combat_range_upper_bound;
				*out_min = weapon_properties->aggressive_combat_range_lower_bound;
				break;
			}
		}
		result = true;
	}
	return result;
}

static short fight_predict_visibility(long actor_index, real_point3d const *world_point, long pref_index, short estimation_type)
{
	object_datum *prop_object;
	actor_position_data target_data;
	long destination_cluster_index;
	long ignore_object_index;
	real_point3d world_destination_point;
	short line_of_sight;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(pref_index);
	prop_state *prop_state = prop_state_get(pref);
	prop_object = object_get(pref->object_index);
	long destination_leaf_index = NONE;
	destination_cluster_index = NONE;
	real_point3d origin = *world_point;
	actor_perception_find_target_data(pref->object_index, &target_data);
	if (object_get_type(pref->object_index) == _object_type_biped && prop_object->object.parent_object_index != NONE)
	{
		ignore_object_index = object_get_root_object(prop_object->object.parent_object_index);
	}
	else
	{
		ignore_object_index = object_get_root_object(pref->object_index);
	}
	if (estimation_type == _unit_estimate_none)
	{
		world_destination_point = origin;
		world_destination_point.z += 0.05f;
	}
	else
	{
		actor_estimate_position(actor->meta.unit_index, estimation_type, &origin, NULL, NULL, &world_destination_point);
	}
	destination_leaf_index = bsp3d_test_point(global_bsp3d_get(), 0, &world_destination_point);
	if (destination_leaf_index != NONE)
	{
		destination_cluster_index = TAG_BLOCK_GET_ELEMENT(&match_assert_return(BEHAVIOR_FIGHT_INL, 0x16c, global_structure_bsp_get())->leaves, destination_leaf_index, structure_leaf)->cluster_index;
	}
	line_of_sight = ai_test_line_of_sight(
		&world_destination_point,
		(short)destination_cluster_index,
		&prop_state->head_position,
		prop_state->body_location.cluster_index,
		_ai_line_of_sight_normal,
		false,
		ignore_object_index,
		actor->input.root_vehicle_index != NONE,
		true,
		NULL);
	return line_of_sight;
}

static void behavior_fight_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	fight_state_data *data = &state->fight;
	if (data->stop_timer > 0)
	{
		data->stop_timer--;
		if (data->stop_timer == 0 && actor->state.arrived && !actor->state.flying)
		{
			actor_path_clear(actor_index);
		}
	}
	data->vocalization_ticks--;
	if (data->vocalization_ticks <= 0)
	{
		if (actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_datum *prop = prop_get(pref->prop_index);
			long now = game_time_get();
			if (game_ticks_to_seconds((real)(now - prop->last_fight_vocalize_time)) > 10.0f)
			{
				actor_say(_dialogue_strike, actor_index, pref->object_index, NONE, NULL);
				prop->last_fight_vocalize_time = now;
			}
		}
		real timer = _real_random_range(get_random_seed_address(), "ai-fight-vocalize", BEHAVIOR_FIGHT_INL, 0x273, 3.0f, 10.0f);
		data->vocalization_ticks = (short)game_seconds_to_ticks_round(timer);
	}
	if (data->attach_to_cover &&
		!data->attempted_cover_attach &&
		data->cornering_type != _action_corner_none &&
		actor_path_finished(actor_index) &&
		unit_action_get_current_posture(actor->meta.unit_index) != _unit_posture_wall_lean_open)
	{
		actor_moving_attempt_wall_open_attach(actor_index, (short)data->cornering_type, &data->cover_point, &data->cover_alignment, true);
		data->attempted_cover_attach = true;
	}
}

static void behavior_fight_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_target;
		actor->orders.combat.raise_weapon = true;
		if (pref->visibility >= _actor_perception_partial)
		{
			actor->orders.combat.shoot_at_target = true;
			actor->orders.look.aim_type = _aim_type_facing_fixed;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
		else
		{
			if (!actor_path_executing(actor_index) || actor_path_distance_remaining(actor_index) < 2.0f)
			{
				actor->orders.look.aim_type = _aim_type_facing_fixed;
				actor->orders.look.aim_direction.type = _direction_specification_target;
			}
			if (actor->state.flying)
			{
				actor->orders.move.smart_boost = true;
			}
		}
		if (actor->control.moving)
		{
			data->fight.disallow_crouch = false;
		}
		if (data->fight.disallow_crouch)
		{
			actor->orders.move.stationary_crouch = false;
		}
	}
}

/* ---------- behavior_flee */

static real const k_follow_range_default = 16.0f;
static real const k_follow_range_vehicle = 100.0f;
static real const k_investigate_distance = 2.0f;

short behavior_flee_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short desire = _desire_none;
	if (actor->target.retreat_target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.retreat_target_prop_index);
		if (allow_orphanhood(pref) && pref->visibility > _actor_perception_none)
		{
			desire = _desire_important;
		}
	}
	return desire;
}

bool behavior_flee_setup(flee_state_data *flee_data, long actor_index, long flee_from_actor_index, long ticks)
{
	flee_data->initialized = true;
	flee_data->flee_actor_index = flee_from_actor_index;
	flee_data->forced_flee_ticks = (short)ticks;
	return true;
}

bool behavior_flee_activate(long actor_index, behavior_state *state)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	flee_state_data *flee_data = &state->flee;
	actor->firing_positions.search_areas_available = false;

	if (actor->target.retreat_target_prop_index != NONE || flee_data->flee_actor_index != NONE)
	{
		result = true;
		flee_data->flee_firing_position_index = FP_REF_NONE;
		if (!flee_data->initialized)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.retreat_target_prop_index);
			prop_datum *cprop = prop_get(pref->prop_index);
			flee_data->flee_actor_index = cprop->actor_index;
			flee_data->forced_flee_ticks = 0;
			flee_data->initialized = true;
		}
		flee_data->vocalization_ticks = 0;
		flee_data->flee_from_last_visible_location = false;
		actor_say(_dialogue_flee, actor_index, NONE, NONE, NULL);
	}
	return result;
}

void behavior_flee_deactivate(long actor_index, behavior_state *data)
{
}

bool behavior_flee_perform(long actor_index, behavior_state *state)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	flee_state_data *state_data = &state->flee;

	if (state_data->flee_actor_index == NONE && actor->target.retreat_target_prop_index == NONE)
	{
		result = false;
	}
	else
	{
		if (fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE))
		{
			state_data->find_new_flee_position = true;
		}
		else if (fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
		{
			state_data->flee_firing_position_index = FP_REF_NONE;
			state_data->find_new_flee_position = true;
		}
		else if (flee_at_flee_position(actor_index, state_data))
		{
			match_assert(BEHAVIOR_FLEE_INL, 124, !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE));
			if (state_data->forced_flee_ticks != 0)
			{
				state_data->find_new_flee_position = true;
			}
			else if (behavior_flee_get_desire(actor_index) > _desire_none)
			{
				state_data->find_new_flee_position = true;
			}
			else
			{
				state_data->flee_firing_position_index = actor->firing_positions.current_position_index;
				state_data->flee_firing_position_found_randomly = actor->firing_positions.current_position_found_outside_range;
				state_data->done_fleeing = true;
				state_data->find_new_flee_position = false;
			}
		}

		if (actor->meta.pathfinding_timeslice && !state_data->done_fleeing)
		{
			if (!fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE) &&
				state_data->forced_flee_ticks == 0 &&
				action_flee_current_position_exposed(actor_index, state_data))
			{
				state_data->flee_firing_position_index = FP_REF_NONE;
				state_data->find_new_flee_position = true;
			}
			if (state_data->find_new_flee_position)
			{
				action_flee_find_flee_position(actor_index, true, state_data);
				if (fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE))
				{
					state_data->unable_to_flee = true;
				}
			}
		}

		match_assert(BEHAVIOR_FLEE_INL, 175, (!actor->meta.pathfinding_timeslice && state_data->find_new_flee_position) || !fp_ref_equals(state_data->flee_firing_position_index, FP_REF_NONE) || state_data->unable_to_flee || state_data->done_fleeing);
	}

	return result && !state_data->unable_to_flee;
}

void behavior_flee_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	flee_state_data *data = &state->flee;
	data->flee_ticks++;
	if (data->forced_flee_ticks > 0)
	{
		data->forced_flee_ticks -= 1;
	}
	if (!unit_is_speaking(actor->meta.unit_index))
	{
		if (data->vocalization_ticks > 0)
		{
			data->vocalization_ticks--;
		}
		else
		{
			unit_scream(actor->meta.unit_index, _vocalization_scream_flee, NONE, NULL);
			data->vocalization_ticks = (short)game_seconds_to_ticks_round(_real_random_range(get_random_seed_address(), "flee-vocalization", BEHAVIOR_FLEE_INL, 0xcb, 0.5f, 1.5f));
		}
	}
}

void behavior_flee_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	flee_state_data *flee_data = &state->flee;
	actor->orders.look.aim_type = _aim_type_facing_fixed;
	actor->orders.look.aim_direction.type = _direction_specification_movement;
	actor->orders.combat.abort_burst = true;
	actor->orders.move.panicked = true;
	actor->orders.move.stationary_crouch = true;
	actor->orders.move.dive_into_cover = true;
	actor->orders.move.zig_zag = true;

	if (fp_ref_equals(flee_data->flee_firing_position_index, FP_REF_NONE))
	{
		actor_move_halt(actor_index);
	}
	else if (actor->meta.pathfinding_timeslice)
	{
		bool moving = actor_move_to_firing_position(actor_index, flee_data->flee_firing_position_index, NULL, false);
		if (moving)
		{
			actor_set_current_firing_position(actor_index, flee_data->flee_firing_position_index);
			actor->firing_positions.current_position_found_outside_range = flee_data->flee_firing_position_found_randomly;
		}
		else if (actor->control.path.path.error_info.error_stage > 4 || game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
		{
			if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
				actor_move_halt(actor_index);
				actor_set_current_firing_position(actor_index, FP_REF_NONE);
			}
			flee_data->flee_firing_position_index = FP_REF_NONE;
			flee_data->find_new_flee_position = true;
		}
	}
}

short behavior_flee_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	if (data->flee.unable_to_flee || data->flee.done_fleeing)
	{
		global_behavior_list[_flee_behavior]->disallowed = g_action_selection_nonce;
		result = k_behavior_return_none;
	}
	return result;
}

static bool flee_at_flee_position(long actor_index, flee_state_data *data)
{
	actor_datum *actor = actor_get(actor_index);
	bool at_position = false;
	match_assert(BEHAVIOR_FLEE_INL, 292, !actor->meta.swarm);

	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		struct firing_position_definition *firing_position_definition = firing_position_ref_get_definition(actor->firing_positions.current_position_index);
		if (firing_position_definition != NULL)
		{
			if (actor_path_finished(actor_index) &&
				(actor->control.path.destination_orders.destination_type == _destination_firing_position || actor->control.path.destination_orders.destination_type == _destination_perch || actor->control.path.destination_orders.destination_type == _destination_airborne_firing_position) &&
				fp_ref_equals(actor->control.path.destination_orders.firing_position.firing_position_index, actor->firing_positions.current_position_index))
			{
				at_position = true;
			}
			else
			{
				real destination_tolerance = actor_destination_tolerance(actor_index);
				real_point3d world_position;
				ai_point_get_position(&firing_position_definition->position, &world_position);
				if (distance_squared3d(&actor->input.position.body_position, &world_position) < SQR(destination_tolerance))
				{
					if (actor->target.retreat_target_prop_index != NONE)
					{
						bool still_exposed = false;
						prop_view *view = prop_view_get(actor->target.retreat_target_prop_index);
						if (view != NULL)
						{
							still_exposed = (view->line_of_sight == _ai_line_of_sight_clear || view->line_of_sight == _ai_line_of_sight_occluded);
						}
						at_position = !still_exposed;
					}
					else
					{
						at_position = true;
					}
				}
			}
		}
	}
	return at_position;
}

static bool action_flee_current_position_exposed(long actor_index, flee_state_data *flee_data)
{
	actor_datum *actor = actor_get(actor_index);
	bool exposed = false;
	match_assert(BEHAVIOR_FLEE_INL, 350, !actor->meta.swarm);

	if (actor->target.retreat_target_prop_index != NONE && !fp_ref_equals(flee_data->flee_firing_position_index, FP_REF_NONE))
	{
		firing_position_definition *firing_position = firing_position_ref_get_definition(flee_data->flee_firing_position_index);
		if (firing_position != NULL)
		{
			prop_ref_datum *flee_prop = prop_ref_get(actor->target.retreat_target_prop_index);
			prop_state *state = prop_state_get(flee_prop);
			short cluster_index = NONE;
			long ignore_object_index = NONE;
			real_point3d world_position;
			ai_point_get_position(&firing_position->position, &world_position);
			if (firing_position->position.reference_frame == NONE)
			{
				cluster_index = firing_position->cluster_index;
			}
			else
			{
				ai_scenario_find_cluster_index(global_structure_bsp_get(), &world_position);
			}
			real_point3d actor_head_position_at_firing_position;
			actor_estimate_position(actor->meta.unit_index, _unit_estimate_head_crouching, &world_position, NULL, NULL, &actor_head_position_at_firing_position);
			{
				object_datum *flee_object = object_get(flee_prop->object_index);
				if (flee_object->object.object_identifier.get_type() == _object_type_biped && flee_object->object.parent_object_index != NONE)
				{
					ignore_object_index = object_get_root_object(flee_object->object.parent_object_index);
				}
				else
				{
					ignore_object_index = object_get_root_object(flee_prop->object_index);
				}
			}
			/* an original bug: cluster_index is not used, so for a point on a moving object the test starts in the wrong cluster */
			short line_of_sight = ai_test_line_of_sight(&actor_head_position_at_firing_position, firing_position->cluster_index, &state->head_position, state->body_location.cluster_index, _ai_line_of_sight_expand_source, false, ignore_object_index, actor->input.root_vehicle_index != NONE, false, NULL);
			if (flee_prop->status >= _prop_status_acknowledged)
			{
				exposed = (line_of_sight == _ai_line_of_sight_clear);
			}
		}
	}
	return exposed;
}

static void action_flee_find_flee_position(long actor_index, bool respect_direction, flee_state_data *flee_data)
{
	actor_datum *actor = actor_get(actor_index);
	match_assert(BEHAVIOR_FLEE_INL, 428, !actor->meta.swarm);

	firing_position_evaluation_context evaluation_context;
	firing_position new_firing_position;
	bool path_state_valid;
	long previous_owner;
	csmemset(&evaluation_context, 0, sizeof(evaluation_context));
	evaluation_context.evaluation_mode = _firing_point_evaluation_mode_panic;
	evaluation_context.attractor_enable = true;
	evaluation_context.attractor_weight = 10.0f;
	evaluation_context.attractor_radius = 3.0f;
	evaluation_context.evaluation_data.panic.panic_minimum_distance = 4.0f;
	evaluation_context.evaluation_data.panic.panic_minimum_target_distance = 4.0f;
	evaluation_context.evaluation_data.panic.panic_ideal_target_distance = 7.0f;

	if (actor->target.retreat_target_prop_index != NONE)
	{
		evaluation_context.find_path_direction_from_actor = flee_data->flee_from_last_visible_location;
	}
	else if (flee_data->flee_actor_index != NONE)
	{
		actor_find_pathfinding_location(flee_data->flee_actor_index);
		actor_datum *other = actor_get(flee_data->flee_actor_index);
		unit_datum *other_unit = unit_get(other->meta.unit_index);
		evaluation_context.specific_target_enable = true;
		evaluation_context.specific_target_point = other->input.position.body_position;
		evaluation_context.specific_target_sector_index = other->input.pathfinding_sector_index;
		evaluation_context.specific_target_pathfinding_point = other->input.pathfinding_point;
		evaluation_context.specific_target_cluster_index = other_unit->object.location.cluster_index;
	}

	if (flee_data->forced_flee_ticks > 0)
	{
		evaluation_context.allow_rejected_positions = true;
		evaluation_context.allow_outside_range = true;
	}

	c_path_state path_state;
	flee_data->flee_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, &new_firing_position, &previous_owner, path_state.m_path_state, &path_state_valid);
	flee_data->flee_firing_position_index = actor_change_firing_position(actor_index, flee_data->flee_firing_position_index, previous_owner, path_state.m_path_state, path_state_valid, false);
	flee_data->flee_firing_position_found_randomly = (!fp_ref_equals(flee_data->flee_firing_position_index, FP_REF_NONE) && !path_state_valid);
	flee_data->find_new_flee_position = false;
}

/* ---------- behavior_follow */

void actor_get_desired_follow_range(long actor_index, long follow_unit_index, real *desired_distance_sq, real *max_distance_sq)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *follow_unit = unit_get(follow_unit_index);
	real distance_sq;
	if (follow_unit->unit.parent_seat_index != NONE)
	{
		distance_sq = k_follow_range_vehicle;
	}
	else if (actor->input.root_vehicle_index != NONE)
	{
		distance_sq = k_follow_range_vehicle;
	}
	else
	{
		distance_sq = k_follow_range_default;
	}
	if (desired_distance_sq != NULL)
	{
		*desired_distance_sq = distance_sq;
	}
	if (max_distance_sq != NULL)
	{
		*max_distance_sq = 2.25f * distance_sq;
	}
}

short behavior_follow_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.squad_index != NONE)
	{
		squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
		orders_definition *orders = squad_get_orders(squad);
		if (orders != NULL &&
			(TEST_BIT(orders->flags, _order_follow_player) || (TEST_BIT(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE)) &&
			squad->follow_target_unit_index != NONE)
		{
			unit_datum *unit = unit_get(squad->follow_target_unit_index);
			if (!game_team_is_enemy(actor->meta.team_index, unit->unit.team_index))
			{
				bool need_to_follow = true;
				real follow_distance_sq;
				actor_get_desired_follow_range(actor_index, squad->follow_target_unit_index, NULL, &follow_distance_sq);
				real_point3d follow_point;
				object_get_origin(squad->follow_target_unit_index, &follow_point);
				real distance_sq = distance_squared3d(&follow_point, &actor->input.position.body_position);
				if (need_to_follow)
				{
					need_to_follow = distance_sq > follow_distance_sq;
				}
				if (need_to_follow && !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) && actor->control.moving)
				{
					firing_position_definition *firing_position = firing_position_ref_get_definition(actor->firing_positions.current_position_index);
					match_assert(BEHAVIOR_FOLLOW_INL, 0x61, firing_position);
					real fp_distance_sq = ai_distance_squared3d(&firing_position->position, &actor->input.position.body_position);
					need_to_follow = (fp_distance_sq > follow_distance_sq);
				}
				if (need_to_follow)
				{
					firing_position fp_array[k_maximum_available_firing_positions];
					short num_firing_positions = actor_get_available_firing_positions(actor_index, fp_array, k_maximum_available_firing_positions, NULL);
					for (short fp_index = 0; fp_index < num_firing_positions; fp_index++)
					{
						real distance_sq_to_fp = distance_squared3d(&follow_point, &fp_array[fp_index].world_position);
						if (distance_sq_to_fp < follow_distance_sq)
						{
							result = _desire_important;
							break;
						}
					}
				}
			}
		}
	}
	return result;
}

bool behavior_follow_activate(long actor_index, behavior_state *data)
{
	actor_path_clear(actor_index);
	return true;
}

short behavior_follow_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (!actor_path_finished(actor_index) && actor->meta.squad_index != NONE)
	{
		squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
		orders_definition *orders = squad_get_orders(squad);
		if (orders != NULL &&
			(TEST_BIT(orders->flags, _order_follow_player) || (TEST_BIT(orders->flags, _order_follow_squad) && orders->follow_squad_index != NONE)) &&
			squad->follow_target_unit_index != NONE)
		{
			result = k_behavior_return_continue;
		}
	}
	return result;
}

bool behavior_follow_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = true;
	if (actor->meta.pathfinding_timeslice && actor->meta.squad_index != NONE)
	{
		firing_position_evaluation_context evaluation_context;
		firing_position_ref new_firing_position_index;
		result = false;
		squad_datum *squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(actor->meta.squad_index), squad_datum);
		long previous_owner;
		if (squad->follow_target_unit_index != NONE)
		{
			unit_datum *unit = unit_get(squad->follow_target_unit_index);
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_pursue;
			evaluation_context.specific_target_enable = true;
			object_get_origin(squad->follow_target_unit_index, &evaluation_context.specific_target_point);
			evaluation_context.specific_target_sector_index = NONE;
			evaluation_context.specific_target_cluster_index = (short)unit->object.location.cluster_index;
			evaluation_context.evaluation_data.pursue.friendly_pursuit = true;
			evaluation_context.allow_perch = true;
			evaluation_context.target_has_hint_vector = true;
			evaluation_context.target_hint_vector = unit->object.translational_velocity;
			normalize3d(&evaluation_context.target_hint_vector);

			if (unit->unit.actor_index != NONE)
			{
				actor_datum *follow_actor = actor_get(unit->unit.actor_index);
				actor_find_pathfinding_location(unit->unit.actor_index);
				evaluation_context.specific_target_sector_index = follow_actor->input.pathfinding_sector_index;
				evaluation_context.specific_target_pathfinding_point = follow_actor->input.pathfinding_point;
			}
			else
			{
				object_get_pathfinding_location(squad->follow_target_unit_index, &evaluation_context.specific_target_sector_index, &evaluation_context.specific_target_pathfinding_point);
			}

			c_path_state path_state;
			bool area_path_valid;
			new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, path_state.m_path_state, &area_path_valid);
			if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, path_state.m_path_state, area_path_valid);
				result = !fp_ref_equals(new_firing_position_index, FP_REF_NONE);
			}
		}
	}
	return true;
}

void behavior_follow_update(long actor_index, behavior_state *state)
{
}

void behavior_follow_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying)
	{
		return;
	}
	if (actor->state.combat_status >= _actor_combat_status_visible)
	{
		actor->orders.combat.shoot_at_target = true;
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
	else
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
}

/* ---------- behavior_formation */

static bool formation_get_position(
	long lead_actor_index,
	short formation_type,
	short position_index,
	real_point2d const *anchor,
	real_vector2d const *facing,
	real_vector2d const *left_vector,
	real_point2d *position)
{
	bool result = true;
	match_assert(BEHAVIOR_FORMATION_INL, 0x96, position);
	switch (formation_type)
	{
	case _formation_type_1x_column:
		point_from_line2d(anchor, facing, position_index * 0.45f, position);
		break;
	case _formation_type_wedge:
		{
			short row_index = (position_index + 1) / 2;
			point_from_line2d(anchor, facing, row_index * -0.225f, position);
			point_from_line2d(position, left_vector, (real)((row_index * 0.45f * 2.0f) * (position_index % 2 - 0.5)), position);
		}
		break;
	}
	return result;
}

static behavior_state *formation_member_get_state(joint_state_datum *jdata, short member_index)
{
	behavior_state *result = NULL;
	if (member_index >= 0 && member_index < jdata->num_members)
	{
		long actor_index = jdata->participants[member_index].actor_index;
		if (actor_index != NONE && jdata->participants[member_index].status == _joint_actor_accepted)
		{
			actor_datum *actor = actor_get(actor_index);
			if (actor->state.leaf_layer >= 0 && actor->state.leaf_layer < MAX_BEHAVIOR_LAYERS)
			{
				result = &actor->state.behavior_states[actor->state.leaf_layer];
				match_assert(BEHAVIOR_FORMATION_INL, 0xef, result->behavior_index == _formation_behavior);
			}
		}
	}
	return result;
}

static short formation_member_get_position_index(short member_index, joint_state_datum *jdata)
{
	short result = NONE;
	behavior_state *bstate = formation_member_get_state(jdata, member_index);
	if (bstate != NULL)
	{
		result = bstate->joint.formation.position_index;
	}
	return result;
}

static short formation_get_member_in_position(joint_state_datum *jdata, short position_index)
{
	short result = NONE;
	for (short c = 0; c < MAX_JOINT_PARTICIPANTS; c++)
	{
		behavior_state *state = formation_member_get_state(jdata, c);
		if (state != NULL && state->joint.formation.position_index == position_index)
		{
			result = c;
			break;
		}
	}
	return result;
}

static void formation_get_facing(joint_state_datum *jdata, real_vector2d *facing)
{
	if (valid_point_ref(jdata->formation.point_ref) && valid_point_ref(jdata->formation.point_ref_destination))
	{
		cs_point *point1 = cs_point_get(jdata->formation.point_ref);
		cs_point *point2 = cs_point_get(jdata->formation.point_ref_destination);
		vector_from_points2d((real_point2d *)&point1->position, (real_point2d *)&point2->position, facing);
		if (normalize2d(facing) == 0.0f)
		{
			*facing = *global_forward2d;
		}
	}
	else
	{
		match_assert(BEHAVIOR_FORMATION_INL, 0xd2, jdata->participants[0].actor_index != NONE);
		long lead_actor_index = jdata->participants[0].actor_index;
		actor_datum *lead_actor = actor_get(lead_actor_index);
		*facing = *(real_vector2d *)&lead_actor->input.facing_vector;
		if (normalize2d(facing) == 0.0f)
		{
			*facing = *global_forward2d;
		}
	}
}

static short formation_find_position(
	long actor_index,
	behavior_state *state,
	joint_state_datum *jdata,
	real_point2d *anchor,
	real_vector2d *facing,
	real_vector2d *left_vector,
	real_point2d *position)
{
	short result = NONE;
	actor_datum *actor = actor_get(actor_index);
	if (state->joint.initiator)
	{
		result = 0;
	}
	else
	{
		real_point2d points[MAX_JOINT_PARTICIPANTS];
		real distances[MAX_JOINT_PARTICIPANTS];
		real best_distance = k_real_max;
		short best_index = NONE;
		for (short position_index = 1; position_index < jdata->num_members; position_index++)
		{
			if (formation_get_position(actor_index, jdata->formation.formation_type, position_index, anchor, facing, left_vector, &points[position_index]))
			{
				distances[position_index] = distance2d(&points[position_index], (real_point2d *)&actor->input.position.body_position);
				if (distances[position_index] < best_distance)
				{
					best_index = position_index;
					best_distance = distances[position_index];
				}
			}
			else
			{
				distances[position_index] = k_real_max;
			}
		}
		bool found = false;
		while (!found && best_index != NONE)
		{
			short current_owner = formation_get_member_in_position(jdata, best_index);
			if (current_owner != NONE)
			{
				long owner_actor_index = jdata->participants[current_owner].actor_index;
				actor_datum *owner = actor_get(owner_actor_index);
				if (distance2d(&points[best_index], (real_point2d *)&owner->input.position.body_position) + 0.1f > distances[best_index])
				{
					match_assert(BEHAVIOR_FORMATION_INL, 0x15d, (owner->state.leaf_layer >= 0) && (owner->state.leaf_layer < MAX_BEHAVIOR_LAYERS));
					behavior_state *former_owner_state = &owner->state.behavior_states[owner->state.leaf_layer];
					match_assert(BEHAVIOR_FORMATION_INL, 0x15f, former_owner_state->behavior_index == _formation_behavior);
					former_owner_state->joint.formation.position_index = NONE;
					found = true;
				}
			}
			else
			{
				found = true;
			}
			if (!found)
			{
				distances[best_index] = k_real_max;
				best_index = NONE;
				best_distance = k_real_max;
				for (short position_index = 1; position_index < jdata->num_members; position_index++)
				{
					if (distances[position_index] < best_distance)
					{
						best_index = position_index;
						best_distance = distances[position_index];
					}
				}
			}
		}
		if (best_index >= 0 && best_index < MAX_JOINT_PARTICIPANTS && position != NULL)
		{
			*position = points[best_index];
		}
		state->joint.formation.position_index = best_index;
		result = best_index;
	}
	return result;
}

bool formation_can_fire_on_target(
	long actor_index,
	short position_index,
	short formation_type,
	real_vector2d *facing,
	real_vector2d *left)
{
	bool result = false;
	switch (formation_type)
	{
	case _formation_type_1x_column:
	case _formation_type_2x_column:
	case _formation_type_3x_column:
	case _formation_type_4x_column:
	case _formation_type_wall:
		result = true;
		break;
	case _formation_type_wedge:
		if (position_index == 0)
		{
			result = true;
		}
		else
		{
			actor_datum *actor = actor_get(actor_index);
			match_assert(BEHAVIOR_FORMATION_INL, 0x2d6, actor->target.target_prop_index != NONE);
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_state *state = prop_state_get(pref);
			real_vector2d target_vector;
			vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&state->body_position, &target_vector);
			if (normalize2d(&target_vector) != 0.0f)
			{
				real dot = dot_product2d(facing, &target_vector);
				if ((position_index % 2) == 0)
				{
					if (dot_product2d(&target_vector, left) > 0.0f)
					{
						result = dot >= 0.9f;
					}
					else
					{
						result = true;
					}
				}
				else
				{
					if (dot_product2d(&target_vector, left) < 0.0f)
					{
						result = dot >= 0.9f;
					}
					else
					{
						result = true;
					}
				}
			}
		}
		break;
	}
	return result;
}

void behavior_formation_setup(
	long actor_index,
	short type,
	long ai_index,
	long point_ref,
	long point_ref_destination,
	formation_data *formation)
{
	formation->type = type;
	formation->valid = true;
	formation->ai_index = ai_index;
	formation->point_ref = point_ref;
	formation->point_ref_destination = point_ref_destination;
}

short behavior_formation_get_desire(long actor_index)
{
	long desire = _desire_none;
	joint_invitation_iterator invitation_iterator;
	joint_invitation_iterator_new(actor_index, _formation_behavior, &invitation_iterator);
	if (joint_invitation_iterator_next(&invitation_iterator) != NULL)
	{
		desire = _desire_important;
	}
	return desire;
}

short behavior_formation_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if (jdata->participants[0].actor_index == NONE)
	{
		result = k_behavior_return_none;
	}
	return result;
}

long behavior_formation_activate(long actor_index, behavior_state *data)
{
	long jindex = NONE;
	bool result = false;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _formation_behavior, &iterator);
	invitation_data *invitation;
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		if (joint_accept(actor_index, iterator.invitation_index, data))
		{
			jindex = invitation->jindex;
			data->joint.formation.position_index = NONE;
			result = true;
			break;
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, data);
		if (jindex != NONE)
		{
			joint_state_datum *jdata = joint_state_get(jindex);
			data->joint.formation.position_index = 0;
			if (data->joint.formation.valid)
			{
				jdata->formation.formation_type = data->joint.formation.type;
				jdata->formation.point_ref = data->joint.formation.point_ref;
				jdata->formation.point_ref_destination = data->joint.formation.point_ref_destination;
			}
			else
			{
				data->joint.formation.ai_index = NONE;
				jdata->formation.formation_type = _formation_type_wedge;
				jdata->formation.point_ref = NONE;
			}
			jdata->formation.started = false;
			result = true;
		}
	}
	if (!result && jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

bool behavior_formation_perform(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	bool success = true;
	actor_datum *actor = actor_get(actor_index);
	if (jdata->participants[0].actor_index == NONE)
	{
		success = false;
	}
	else if (jdata->status == _joint_status_started)
	{
		if (jdata->formation.started)
		{
			if (data->joint.initiator && actor->meta.pathfinding_timeslice)
			{
				if (valid_point_ref(jdata->formation.point_ref_destination))
				{
					cs_point *destination_point = cs_point_get(jdata->formation.point_ref_destination);
					if (actor_move_to_point(actor_index, &destination_point->position, destination_point->sector_index, NONE, false))
					{
					}
					else
					{
						success = false;
					}
				}
				else
				{
					if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) && actor_path_finished(actor_index))
					{
						actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
					}
					firing_position_evaluation_context evaluation_context;
					csmemset(&evaluation_context, 0, sizeof(evaluation_context));
					evaluation_context.evaluation_mode = _firing_point_evaluation_mode_guard;
					evaluation_context.allow_outside_range = true;
					evaluation_context.directional_driving = true;
					evaluation_context.maximum_search_range = 50.0f;
					c_path_state area_path_state;
					long previous_owner;
					bool area_path_valid;
					firing_position_ref new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, area_path_state.m_path_state, &area_path_valid);
					new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, area_path_state.m_path_state, area_path_valid);
					if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
					{
						success = false;
					}
				}
			}
		}
		else
		{
			bool valid_start;
			actor_datum *lead_actor;
			real_vector2d left_vector;
			real_point3d world_anchor;
			ai_point3d anchor;
			long lead_actor_index;
			real_vector2d facing;
			long anchor_sector = NONE;
			valid_start = false;

			lead_actor_index = jdata->participants[0].actor_index;
			lead_actor = actor_get(lead_actor_index);

			if (jdata->formation.point_ref != NONE &&
				valid_point_ref(jdata->formation.point_ref) &&
				valid_point_ref(jdata->formation.point_ref_destination))
			{
				cs_point *point = cs_point_get(jdata->formation.point_ref);
				cs_point *destination = cs_point_get(jdata->formation.point_ref_destination);
				real_vector3d facing3d;
				anchor = point->position;
				ai_vector_from_points3d(&point->position, &destination->position, &facing3d);
				facing.i = facing3d.i;
				facing.j = facing3d.j;
				if (normalize2d(&facing) == 0.0f)
				{
					facing = *global_forward2d;
				}
				anchor_sector = point->sector_index;
				valid_start = true;
			}
			else
			{
				actor_find_pathfinding_location(jdata->participants[0].actor_index);
				anchor = lead_actor->input.pathfinding_point;
				facing.i = lead_actor->input.facing_vector.i;
				facing.j = lead_actor->input.facing_vector.j;
				if (normalize2d(&facing) == 0.0f)
				{
					facing = *global_forward2d;
				}
				anchor_sector = NONE;
			}

			ai_point_get_position(&anchor, &world_anchor);
			left_vector.i = -facing.j;
			left_vector.j = facing.i;
			if (data->joint.initiator)
			{
				match_assert(BEHAVIOR_FORMATION_INL, 0x210, actor_index == lead_actor_index);
				bool ready = true;
				if (valid_start)
				{
					real dist = distance_squared2d((real_point2d *)&world_anchor, (real_point2d *)&lead_actor->input.position.body_position);
					if (dist > 0.2f)
					{
						ready = false;
					}
					else
					{
						real dot = dot_product2d(&facing, (real_vector2d *)&lead_actor->input.facing_vector);
						if (1.0 - dot > 0.05f)
						{
							ready = false;
						}
					}
					if (!ready && actor->meta.pathfinding_timeslice)
					{
						match_assert(BEHAVIOR_FORMATION_INL, 0x22d, anchor_sector != NONE);
						if (actor_move_to_point(actor_index, &anchor, anchor_sector, NONE, false))
						{
						}
						else
						{
							success = false;
						}
					}
				}
				if (ready)
				{
					for (short member_index = 0; member_index < MAX_JOINT_PARTICIPANTS; member_index++)
					{
						if (jdata->participants[member_index].status == _joint_actor_accepted)
						{
							match_assert(BEHAVIOR_FORMATION_INL, 0x241, jdata->participants[member_index].actor_index != NONE);
							if (jdata->participants[member_index].actor_index != actor_index)
							{
								short position_index = formation_member_get_position_index(member_index, jdata);
								if (position_index != NONE)
								{
									long other_actor_index = jdata->participants[member_index].actor_index;
									actor_datum *other_actor = actor_get(other_actor_index);
									real_point2d position;
									if (formation_get_position(
										actor_index,
										jdata->formation.formation_type,
										position_index,
										(real_point2d *)&world_anchor,
										&facing,
										&left_vector,
										&position))
									{
										real dist = distance_squared2d(&position, (real_point2d *)&other_actor->input.position.body_position);
										if (dist > 0.2f)
										{
											ready = false;
											break;
										}

										real dot = dot_product2d(&facing, (real_vector2d *)&other_actor->input.facing_vector);
										if (1.0 - dot > 0.05f)
										{
											ready = false;
											break;
										}
									}
								}
								else
								{
									ready = false;
									break;
								}
							}
						}
					}
				}
				jdata->formation.started = ready;
			}
			else if (actor->meta.pathfinding_timeslice)
			{
				bool position_valid = false;
				real_point3d position;
				ai_point3d ai_position;
				if (data->joint.formation.position_index == NONE)
				{
					if (formation_find_position(
						actor_index,
						data,
						jdata,
						(real_point2d *)&world_anchor,
						&facing,
						&left_vector,
						(real_point2d *)&position) != NONE)
					{
						position_valid = true;
					}
				}
				else
				{
					position_valid = formation_get_position(
						actor_index,
						jdata->formation.formation_type,
						data->joint.formation.position_index,
						(real_point2d *)&world_anchor,
						&facing,
						&left_vector,
						(real_point2d *)&position);
				}
				if (!position_valid)
				{
					success = false;
				}
				else
				{
					position.z = actor->input.position.body_position.z;
					long sector_ref = sector_index_from_point(global_pathfinding_data_get(), &position, &ai_position);
					if (sector_ref != NONE && actor_move_to_point(actor_index, &ai_position, sector_ref, NONE, false))
					{
					}
					else
					{
						success = false;
					}
				}
			}
		}
	}
	return success;
}

void behavior_formation_control(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	if (jdata->participants[0].actor_index == NONE)
	{
		return;
	}
	actor_datum *lead_actor = actor_get(jdata->participants[0].actor_index);
	real_point2d *anchor = (real_point2d *)&lead_actor->input.position.body_position;
	real_vector2d facing;
	facing.i = lead_actor->input.facing_vector.i;
	facing.j = lead_actor->input.facing_vector.j;
	normalize2d(&facing);
	real_vector2d left_vector;
	left_vector.i = -facing.j;
	left_vector.j = facing.i;
	if (jdata->formation.started)
	{
		if (!data->joint.initiator)
		{
			if (actor->control.path.path.valid)
			{
				actor_move_halt(actor_index);
			}
			if (lead_actor->control.moving)
			{
				real_point3d position;
				if (formation_get_position(
					actor_index,
					jdata->formation.formation_type,
					data->joint.formation.position_index,
					anchor,
					&facing,
					&left_vector,
					(real_point2d *)&position))
				{
					real_vector2d target_vector;
					vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&position, &target_vector);
					real distance = normalize2d(&target_vector);
					real dot = dot_product2d(&target_vector, (real_vector2d *)&lead_actor->input.facing_vector);
					if (dot < 0.5f)
					{
						actor_move_halt(actor_index);
					}
					else
					{
						actor->orders.move.override_movement_direction = true;
						set_real_vector3d(&actor->orders.move.override_movement_direction_vector, target_vector.i, target_vector.j, 0.0f);
					}
				}
			}
		}
		if (actor->state.combat_status >= _actor_combat_status_visible)
		{
			if (data->joint.formation.position_index != NONE)
			{
				actor->orders.combat.shoot_at_target = formation_can_fire_on_target(
					actor_index,
					data->joint.formation.position_index,
					jdata->formation.formation_type,
					&facing,
					&left_vector);
			}
			else
			{
				actor->orders.combat.shoot_at_target = false;
			}
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
		actor->orders.move.moving_crouch = true;
		actor->orders.move.stationary_crouch = true;
	}
	else
	{
		actor->control.path.destination_orders.destination_tolerance = 0.2f;
		if (actor_path_finished(actor_index))
		{
			real_vector3d facing3d;
			formation_get_facing(jdata, (real_vector2d *)&facing3d);
			facing3d.k = 0.0f;
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_vector;
			actor->orders.look.aim_direction.vector = facing3d;
			actor->orders.move.move_face_exactly = true;
		}
		else if (actor->state.combat_status >= _actor_combat_status_visible)
		{
			actor->orders.combat.shoot_at_target = false;
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
	}
}

short behavior_formation_select_actors(
	long actor_index,
	long jindex,
	behavior_state *data,
	ai_information_data *info)
{
	short actor_count = 0;
	actor_datum *actor = actor_get(actor_index);
	if (data->joint.formation.ai_index != NONE)
	{
		ai_index_actor_iterator iterator;
		ai_index_actor_iterator_new(data->joint.formation.ai_index, &iterator);
		actor_datum *other_actor;
		while ((other_actor = ai_index_actor_iterator_next(&iterator)) != NULL)
		{
			if (other_actor != actor && actor->meta.type == other_actor->meta.type)
			{
				if (invite_actor(actor_index, iterator.actor_index, jindex, _desire_important, 1.0f))
				{
					actor_count++;
				}
			}
		}
	}
	else if (actor->meta.squad_index != NONE)
	{
		squad_actor_iterator iterator;
		squad_actor_iterator_new(&iterator, actor->meta.squad_index);
		actor_datum *other_actor;
		while ((other_actor = squad_actor_iterator_next(&iterator)) != NULL)
		{
			if (other_actor != actor && actor->meta.type == other_actor->meta.type)
			{
				if (invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
				{
					actor_count++;
				}
			}
		}
	}
	return actor_count;
}

/* ---------- behavior_guard */

static real const k_patrol_min_score = -FLT_MAX;

void guard_setup(behavior_state *data, short guard_location_type, short firing_position_prefs, bool exit_on_arrival)
{
	data->guard.guard_location_type = guard_location_type;
	data->guard.firing_position_prefs = firing_position_prefs;
	data->guard.pre_initialized = true;
	data->guard.exit_on_arrival = exit_on_arrival;
	if (exit_on_arrival)
	{
		data->guard.find_new_guard_position = true;
	}
}

short behavior_guard_get_desire(long actor_index)
{
	return _desire_possible;
}

bool behavior_guard_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *state_data = &data->guard;
	match_assert(BEHAVIOR_GUARD_INL, 0x24, state_data);
	if (!state_data->pre_initialized)
	{
		state_data->guard_location_type = _actor_guard_location_firing_position;
	}
	state_data->cached_guard_position = actor->firing_positions.current_position_index;
	actor->firing_positions.search_areas_available = false;
	actor_path_clear(actor_index);
	return true;
}

short behavior_guard_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	if (data->guard.exit_on_arrival && actor_path_finished(actor_index))
	{
		result = k_behavior_return_none;
	}
	return result;
}

bool behavior_guard_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	guard_state_data *state_data = &data->guard;

	if (actor->meta.swarm)
	{
		state_data->guard_location_type = _actor_guard_location_current;
	}
	else if (!actor->input.passenger)
	{
		bool goal_points_only = (actor->situation.highest_prop_class <= _prop_class_disregarded_orphan);
		if (!state_data->find_new_guard_position && state_data->guard_location_type == _actor_guard_location_firing_position)
		{
			if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
			{
				state_data->find_new_guard_position = !firing_position_valid(actor_index, actor->firing_positions.current_position_index, goal_points_only);
			}
			else
			{
				state_data->find_new_guard_position = true;
			}
		}

		if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying && !actor_path_executing(actor_index))
		{
			state_data->find_new_guard_position = true;
		}

		if (!state_data->find_new_guard_position && !actor_path_executing(actor_index) && state_data->guard_location_type == _actor_guard_location_firing_position &&
			!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
		{
			firing_position_definition *definition = firing_position_ref_get_definition(actor->firing_positions.current_position_index);
			if (definition != NULL)
			{
				real dist_sq = ai_distance_squared3d(&definition->position, &actor->input.position.body_position);
				if (dist_sq > 2.0f * actor_destination_tolerance(actor_index))
				{
					state_data->find_new_guard_position = true;
				}
			}
		}

		if (actor->meta.pathfinding_timeslice && (state_data->find_new_guard_position || !actor->state.arrived))
		{
			long previous_owner = NONE;
			if (!state_data->pre_initialized)
			{
				if (actor->state.combat_status >= _actor_combat_status_alert)
				{
					state_data->firing_position_prefs = FLAG(_firing_position_partial_bit);
				}
				else
				{
					state_data->firing_position_prefs = 0xFF;
				}
			}
			firing_position_evaluation_context evaluation_context;
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_guard;
			evaluation_context.allow_outside_range = true;
			evaluation_context.flag_prefs = state_data->firing_position_prefs;
			evaluation_context.flag_prefs_valid = true;
			evaluation_context.goal_points_only = goal_points_only;
			evaluation_context.allow_perch = true;

			c_path_state area_path_state;
			bool area_path_valid = false;
			firing_position_ref new_firing_position_index;
			if (state_data->find_new_guard_position)
			{
				new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, area_path_state.m_path_state, &area_path_valid);
				if (!area_path_valid)
				{
					if (!fp_ref_equals(state_data->cached_guard_position, FP_REF_NONE) &&
						firing_position_valid(actor_index, state_data->cached_guard_position, goal_points_only) &&
						!actor_firing_position_discarded(actor_index, state_data->cached_guard_position))
					{
						new_firing_position_index = state_data->cached_guard_position;
					}
					else
					{
						state_data->cached_guard_position = new_firing_position_index;
					}
				}
			}
			else
			{
				new_firing_position_index = actor->firing_positions.current_position_index;
			}

			firing_position_ref selected_firing_position_ref = new_firing_position_index;
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, area_path_state.m_path_state, area_path_valid);
			if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				state_data->find_new_guard_position = false;
			}
			else if (actor->control.path.path.error_info.error_stage >= k_path_error_max_error_stage && fp_ref_equals(selected_firing_position_ref, state_data->cached_guard_position))
			{
				state_data->cached_guard_position = FP_REF_NONE;
			}
		}
	}

	return true;
}

void behavior_guard_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->state.combat_status > _actor_combat_status_idle && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
			actor->orders.combat.shoot_at_target = true;
		}
		else
		{
			prop_view *view = prop_view_get(pref);
			if (view != NULL)
			{
				if (view->prop_class >= _prop_class_certain_orphan)
				{
					actor->orders.look.aim_type = _aim_type_default;
					actor->orders.look.aim_direction.type = _direction_specification_target;
				}
				else if (view->abandoned_search && view->abandoned_search_restricted)
				{
					actor->orders.look.aim_type = _aim_type_default;
					actor->orders.look.aim_direction.type = _direction_specification_target;
				}
			}
			actor->orders.move.allow_poses = true;
			actor->orders.combat.lower_weapon = true;
		}
	}
	else
	{
		actor->orders.move.allow_poses = true;
		actor->orders.combat.lower_weapon = true;
	}
}

void behavior_guard_flush_firing_position_indices(long actor_index, behavior_state *data, bool dynamic_only)
{
	if (!dynamic_only || FIRING_POSITION_REF_DYNAMIC(data->guard.cached_guard_position))
	{
		data->guard.cached_guard_position = FP_REF_NONE;
	}
}

/* ---------- behavior_idle */

short sleep_impulse_get_impulse(long actor_index, behavior_state *state)
{
	return k_behavior_return_none;
}

short behavior_idle_get_desire(long actor_index)
{
	return _desire_possible;
}

short behavior_idle_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

bool behavior_idle_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.mode = _actor_mode_alert;
	return true;
}

/* ---------- behavior_investigate */

short behavior_investigate_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short desire = _desire_none;
	if (actor->meta.swarm)
	{
		return _desire_none;
	}
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && pref->status >= _prop_status_orphan)
		{
			desire = _desire_important;
		}
	}
	return desire;
}

bool behavior_investigate_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	real investigation_time;
	actor_datum *actor = actor_get(actor_index);
	uncover_state_data *state_data = &data->uncover;
	bool nearby = false;
	prop_ref_datum *target_prop = prop_ref_get(actor->target.target_prop_index);
	prop_state *state = prop_state_get(target_prop);
	prop_view *view = prop_view_get(target_prop);
	if (view == NULL)
	{
		result = false;
		goto done;
	}

	if (view->pursuit_location.type == _pursuit_location_target)
	{
		investigation_time = 3.0f;
		if (state->pathfinding_sector_index != NONE)
		{
			nearby = actor_nearby_firing_positions(actor_index, &state->pathfinding_point, state->pathfinding_sector_index, (actor->input.root_vehicle_index == NONE) ? 3.0f : 6.0f, 0.0f);
		}
		if (!nearby)
		{
			actor_prop_abandon_search(actor_index, actor->target.target_prop_index, _pursuit_failure_restricted);
		}
	}
	else
	{
		character_search_properties *search_properties = character_definition_search_multi_properties_get(actor_index);
		if (search_properties != NULL)
		{
			investigation_time = _real_random_range(get_random_seed_address(), "ai-search-time", BEHAVIOR_INVESTIGATE_INL, 0x5e, search_properties->search_time_lower_bound, search_properties->search_time_upper_bound);
		}
		else
		{
			investigation_time = 8.0f;
		}
		nearby = actor_nearby_firing_positions(actor_index, &view->pursuit_location.position, view->pursuit_location.sector_index, (actor->input.root_vehicle_index == NONE) ? 2.0f : 5.0f, 0.0f);
	}
	if (!nearby)
	{
		result = false;
	}
	else
	{
		state_data->search_ticks = (short)game_seconds_to_ticks_round(investigation_time);
		state_data->search_desired_time = state_data->search_ticks;
		state_data->failure_ticks = 0;
		state_data->finished = false;
		state_data->started = false;
		if (clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, target_prop->prop_index))
		{
			if (view->pursuit_location.type == _pursuit_location_target)
			{
				prop_datum *prop = prop_get(target_prop->prop_index);
				if (!prop->vocalized_investigate)
				{
					prop->vocalized_investigate = actor_say(_dialogue_investigate_start, actor_index, target_prop->object_index, NONE, NULL);
				}
			}
			else
			{
				actor_say(_dialogue_investigate_pursuit_start, actor_index, target_prop->object_index, NONE, NULL);
			}
		}
		actor_path_clear(actor_index);
	}

done:
	return result;
}

short behavior_investigate_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_continue;
	if (data->uncover.finished)
	{
		if (actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_view *view = prop_view_get(pref);
			if (view != NULL && clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
			{
				if (view->pursuit_location.type == _pursuit_location_target)
				{
					actor_say(_dialogue_investigate_failed, actor_index, pref->object_index, NONE, NULL);
				}
				else
				{
					actor_say(_dialogue_pursuit_failed, actor_index, pref->object_index, NONE, NULL);
				}
			}
		}
		result = k_behavior_return_none;
	}
	else if (actor->target.target_prop_index == NONE)
	{
		result = k_behavior_return_none;
	}
	else
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view == NULL)
		{
			result = k_behavior_return_none;
		}
	}
	return result;
}

bool action_investigate_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	uncover_state_data *state_data = &data->uncover;
	prop_ref_datum *pref = NULL;
	prop_view *view = NULL;
	bool result = true;
	match_assert(BEHAVIOR_INVESTIGATE_INL, 0xca, !actor->meta.swarm);
	match_assert(BEHAVIOR_INVESTIGATE_INL, 0xcb, !state_data->finished);
	match_assert(BEHAVIOR_INVESTIGATE_INL, 0xcc, actor->target.target_prop_index != NONE);
	pref = prop_ref_get(actor->target.target_prop_index);
	view = prop_view_get(pref);
	match_assert(BEHAVIOR_INVESTIGATE_INL, 0xd0, view);
	if (actor_path_finished(actor_index))
	{
		state_data->finished = true;
	}
	else if (actor->meta.pathfinding_timeslice)
	{
		bool pathfinding_success = false;
		ai_point3d target_point;
		state_data->finished = false;
		if (view->pursuit_location.type == _pursuit_location_position)
		{
			real dist_sq = ai_distance_squared3d(&view->pursuit_location.position, &actor->input.position.body_position);
			if (dist_sq > k_investigate_distance * k_investigate_distance)
			{
				state_data->finished = false;
			}
			else if (actor_path_finished(actor_index))
			{
				state_data->finished = true;
			}
			else
			{
				real_point3d world_pursuit_position;
				ai_point_get_position(&view->pursuit_location.position, &world_pursuit_position);
				real_point3d calculated_head_position;
				actor_estimate_position(actor->meta.unit_index, _unit_estimate_head_standing, &world_pursuit_position, NULL, NULL, &calculated_head_position);
				short cluster_index;
				if (view->pursuit_location.position.reference_frame == NONE)
				{
					cluster_index = view->pursuit_location.cluster_index;
				}
				else
				{
					cluster_index = ai_scenario_find_cluster_index(global_structure_bsp_get(), &world_pursuit_position);
				}
				short line_of_sight = ai_test_line_of_sight(
					&actor->input.position.head_position,
					actor->input.position.body_location.cluster_index,
					&calculated_head_position,
					cluster_index,
					_ai_line_of_sight_normal,
					false,
					NONE,
					actor->input.root_vehicle_index != NONE,
					true,
					NULL);
				state_data->finished = line_of_sight == _ai_line_of_sight_clear;
			}
		}

		if (state_data->finished)
		{
			actor_move_halt(actor_index);
			pathfinding_success = true;
		}
		else if (view->pursuit_location.type == _pursuit_location_target)
		{
			bool found_point = false;
			real orphan_mag = magnitude3d(&view->orphan_hint_vector);
			prop_state *state = prop_state_get(pref);
			if (orphan_mag > 0.0f)
			{
				path_collision_result collision_result;
				long target_sector = NONE;
				pathfinding_test_ray2d(
					global_pathfinding_data_get(),
					&state->pathfinding_point.point,
					state->pathfinding_sector_index,
					NONE,
					&view->orphan_hint_vector,
					1.8f,
					&collision_result);
				if (!collision_result.collision || collision_result.t > 0.3f)
				{
					collision_result.t = MIN(collision_result.t, 1.5f);
					point_from_line3d(&state->pathfinding_point.point, &view->orphan_hint_vector, collision_result.t - 0.3f, &target_point.point);
					target_point.reference_frame = state->pathfinding_point.reference_frame;
					target_sector = collision_result.sector_index;
					pathfinding_success = actor_move_to_point(actor_index, &target_point, target_sector, NONE, false);
					found_point = true;
				}
			}
			if (!found_point)
			{
				pathfinding_success = actor_move_to_prop(actor_index, actor->target.target_prop_index, 0.7f, false);
				target_point = state->pathfinding_point;
			}
			actor->control.path.destination_orders.destination_tolerance = 0.7f;
		}
		else if (view->pursuit_location.type == _pursuit_location_position)
		{
			actor_set_current_firing_position(actor_index, FP_REF_NONE);
			pathfinding_success = actor_move_to_point(actor_index, &view->pursuit_location.position, view->pursuit_location.sector_index, NONE, false);
			target_point = view->pursuit_location.position;
		}
		else
		{
			actor_move_halt(actor_index);
			pathfinding_success = true;
		}

		if (!pathfinding_success)
		{
			real_point3d world_target_point;
			ai_point_get_position(&target_point, &world_target_point);
			if (distance_squared3d(&world_target_point, &actor->input.position.body_position) < 1.0f)
			{
				actor_move_halt(actor_index);
				state_data->finished = true;
			}
			else if (actor->state.flying ||
				actor->control.path.path.error_info.error_stage >= (actor->input.root_vehicle_index == NONE ? k_path_error_max_error_stage : 3))
			{
				if (view->pursuit_location.type == _pursuit_location_target)
				{
					actor_prop_abandon_search(actor_index, actor->target.target_prop_index, _pursuit_failure_restricted);
				}
				state_data->finished = true;
			}
		}
	}
	return result;
}

void action_investigate_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	uncover_state_data *state_data = &data->uncover;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		actor->orders.combat.raise_weapon = true;
		if (actor->control.moving)
		{
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_movement;
		}
		else
		{
			long minimum_look_ticks = game_seconds_to_ticks_round(3.0f);
			long look_ticks = MAX(state_data->search_desired_time / 3, minimum_look_ticks);
			if (state_data->search_desired_time - state_data->search_ticks < look_ticks && view != NULL)
			{
				if (view->pursuit_location.type == _pursuit_location_target)
				{
					actor->orders.look.aim_type = _aim_type_facing;
					actor->orders.look.aim_direction.type = _direction_specification_target;
				}
				else
				{
					real_point3d world_pursuit_point;
					ai_point_get_position(&view->pursuit_location.position, &world_pursuit_point);
					match_assert(BEHAVIOR_INVESTIGATE_INL, 0x191, view->pursuit_location.type == _pursuit_location_position);
					actor->orders.look.aim_type = _aim_type_facing;
					actor->orders.look.aim_direction.type = _direction_specification_point;
					actor->orders.look.aim_direction.point = world_pursuit_point;
				}
			}
		}

		if (view != NULL && view->pursuit_location.type == _pursuit_location_target)
		{
			actor->orders.combat.shoot_at_target = target_get_prop_class(actor) >= _prop_class_certain_orphan;
		}
		{
			character_search_properties *search_properties = character_definition_search_multi_properties_get(actor_index);
			if (search_properties != NULL)
			{
				if (TEST_BIT(search_properties->flags, _character_search_crouch_on_investigate_bit))
				{
					actor->orders.move.moving_crouch = true;
					actor->orders.move.stationary_crouch = true;
				}
				else if (TEST_BIT(search_properties->flags, _character_search_walk_on_pursuit_bit) && view != NULL && actor->state.combat_status <= _actor_combat_status_active)
				{
					actor->orders.move.walk = true;
				}
			}
		}
	}
}

/* ---------- behavior_null */

short behavior_null_get_desire(long actor_index)
{
	return _desire_possible;
}

short behavior_null_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

short behavior_null_discrete_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_none;
}

/* ---------- behavior_obey */

short behavior_obey_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->commands.active_list != NONE)
	{
		result = _desire_important;
	}
	return result;
}

bool behavior_obey_activate(long actor_index, behavior_state *data)
{
	data->obey.child_running = false;
	data->obey.finished = false;
	return true;
}

void behavior_obey_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (!data->obey.finished && actor->commands.active_list != NONE)
	{
		cs_actor_interrupt_command_script(actor_index, actor->commands.active_list);
	}
}

short behavior_obey_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_continue;
	if (actor->commands.active_list == NONE)
	{
		data->obey.finished = true;
		result = k_behavior_return_none;
	}
	return result;
}

short behavior_obey_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	short result = _null_behavior;
	actor_datum *actor = actor_get(actor_index);

	if (actor == NULL)
	{
		return result;
	}

	behavior_state *bstate = (layer < MAX_BEHAVIOR_LAYERS) ? &actor->state.behavior_states[layer] : NULL;
	if (bstate == NULL)
	{
		return result;
	}

	if (bstate->obey.child_running)
	{
		behavior_state *child_data = (layer + 1 < MAX_BEHAVIOR_LAYERS) ? &actor->state.behavior_states[layer + 1] : NULL;
		match_assert(BEHAVIOR_OBEY_INL, 0x5b, child_data);
		short bindex = child_data->behavior_index;
		if (action_valid(bindex))
		{
			Behavior_header *child_header = global_behavior_list[bindex];
			if (behavior_allowed(child_header, bindex) && child_data->status == _behavior_status_executing)
			{
				Behavior *bchild = (Behavior *)child_header;
				short next = bchild->next(actor_index, child_data, new_state_data);
				if (next != k_behavior_return_continue)
				{
					bstate->obey.child_running = false;
				}
				else
				{
					result = k_behavior_return_continue;
				}
			}
			else
			{
				bstate->obey.child_running = false;
			}
		}
		else
		{
			bstate->obey.child_running = false;
		}
	}

	if (!bstate->obey.child_running)
	{
		short cs_status = cs_actor_execute_command_script(actor_index, actor->commands.active_list, &result, new_state_data);
		if (cs_status == _cs_finished || cs_status == _cs_failed)
		{
			bstate->obey.finished = true;
			result = _null_behavior;
		}
		else if (result != _null_behavior)
		{
			bstate->obey.child_running = true;
		}
	}

	if (result != 0 && actor->meta.swarm_index != NONE)
	{
		actor->orders.swarm.action = _swarm_action_obey;
		actor->orders.swarm.target_index = NONE;
		actor->orders.swarm.target_type = _swarm_target_none;
	}

	return result;
}

/* ---------- behavior_patrol */

short behavior_patrol_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	short count = 0;
	squad_area_iterator iterator;
	squad_area_iterator_new(&iterator, (short)actor->meta.squad_index, FLAG(_zone_set_default) | FLAG(_zone_set_goal), actor->input.root_vehicle_index != NONE);
	while (squad_area_iterator_next(&iterator) != NONE)
	{
		count++;
		if (count >= 2)
		{
			result = _desire_possible;
			break;
		}
	}
	return result;
}

bool behavior_patrol_activate(long actor_index, behavior_state *data)
{
	data->patrol.visited_areas = 0;
	bool result = patrol_choose_next_area(actor_index, &data->patrol);
	return result;
}

static bool patrol_choose_next_area(long actor_index, patrol_state_data *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	short current_flag_index = NONE;
	short bit_index = 0;
	short best_area_index = NONE;
	short best_zone_index = NONE;
	short best_index = NONE;
	real best_score = k_patrol_min_score;

	squad_area_iterator iterator;
	squad_area_iterator_new(&iterator, (short)actor->meta.squad_index, FLAG(_zone_set_default) | FLAG(_zone_set_goal), actor->input.root_vehicle_index != NONE);
	short area_index;
	while ((area_index = squad_area_iterator_next(&iterator)) != NONE)
	{
		if (bit_index >= 32)
		{
			break;
		}

		if (!TEST_BIT(data->visited_areas, bit_index))
		{
			zone_definition *zone = zone_definition_get(iterator.zone_index);
			area_definition *area = TAG_BLOCK_GET_ELEMENT(&zone->areas, area_index, area_definition);
			real score = 0.0f;
			real_vector3d vector_to_area;
			ai_vector_from_points3d(&actor->input.position.body_position, &area->mean_point, &vector_to_area);
			real distance = normalize3d(&vector_to_area);
			score = dot_product3d(&vector_to_area, &actor->input.facing_vector);
			score -= distance / 10.0;
			if (score > best_score)
			{
				best_index = bit_index;
				best_area_index = iterator.area_index;
				best_zone_index = iterator.zone_index;
				best_score = score;
			}
		}
		else if (area_index == data->area_index && iterator.zone_index == data->zone_index)
		{
			current_flag_index = bit_index;
		}
		bit_index++;
	}

	if (bit_index < 2)
	{
		result = false;
	}
	else if (best_index != NONE)
	{
		data->zone_index = best_zone_index;
		data->area_index = best_area_index;
		SET_BIT(data->visited_areas, best_index, true);
	}
	else
	{
		data->visited_areas = FLAG(current_flag_index);
		actor_clear_discarded_firing_positions(actor_index, false);
		patrol_choose_next_area(actor_index, data);
	}

	return result;
}

bool behavior_patrol_perform(long actor_index, behavior_state *state)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.pathfinding_timeslice)
	{
		if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) &&
			(actor_path_finished(actor_index) || actor_path_distance_remaining(actor_index) < 0.6f))
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
			result = patrol_choose_next_area(actor_index, &state->patrol);
		}
		if (result)
		{
			c_path_state area_path_state;
			firing_position_evaluation_context evaluation_context;
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_guard;
			evaluation_context.directional_driving = true;
			evaluation_context.guard_area_valid = true;
			evaluation_context.guard_zone_index = state->patrol.zone_index;
			evaluation_context.guard_area_index = state->patrol.area_index;
			evaluation_context.maximum_search_range = 50.0f;
			evaluation_context.allow_outside_range = true;
			evaluation_context.allow_perch = true;
			evaluation_context.goal_points_only = (actor->situation.highest_prop_class <= _prop_class_disregarded_orphan);

			bool area_path_valid;
			long previous_owner;
			firing_position_ref new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, area_path_state.m_path_state, &area_path_valid);
			if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				actor_relinquish_pathfinding_timeslice(actor_index);
				result = false;
			}
			else
			{
				firing_position_ref orig_fp = new_firing_position_index;
				new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, area_path_state.m_path_state, area_path_valid);
				if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
				{
					if (actor->control.path.path.error_info.error_stage > 4 ||
						(actor->input.root_vehicle_index != NONE && actor->control.path.path.error_info.error_stage > 2))
					{
						actor_discard_firing_position(actor_index, orig_fp, false);
					}
				}
			}
		}
	}
	return result;
}

void behavior_patrol_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	actor->control.path.destination_orders.keep_moving = true;
	actor->orders.move.allow_poses = true;
	if (actor->input.root_vehicle_index != NONE)
	{
		actor->control.path.destination_orders.scripted_speed = 0.6f;
	}
}

short behavior_patrol_next(long actor_index, behavior_state *state, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

/* ---------- behavior_postcombat */

static real const k_postcombat_timeout = 15.0f;
static real const k_postcombat_phase1_min = 10.0f;
static real const k_postcombat_phase1_max = 15.0f;
static real const k_check_body_distance = 3.5f;

short post_combat_behavior_next(long actor_index, behavior_state *state, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	postcombat_state_data *data = &state->postcombat;
	if (state->postcombat.look_prop_index == NONE)
	{
		result = k_behavior_return_none;
	}
	else if ((data->path_begun && actor_path_finished(actor_index)) || data->arrived)
	{
		data->wait_ticks--;
		if (data->wait_ticks <= 0)
		{
			result = k_behavior_return_none;
		}
	}
	else
	{
		data->timeout--;
		if (data->timeout <= 0)
		{
			result = k_behavior_return_none;
		}
	}
	return result;
}

bool postcombat_behavior_perform(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	postcombat_state_data *data = &state->postcombat;
	bool result = true;

	if (actor->meta.pathfinding_timeslice && !data->path_begun)
	{
		if (data->sector_index != NONE)
		{
			result = actor_move_to_point(actor_index, &data->point, data->sector_index, NONE, false);
		}
		else
		{
			result = false;
		}
		if (result)
		{
			actor->control.path.destination_orders.destination_tolerance = 1.0f;
			data->path_begun = true;
		}
	}
	return result;
}

short behavior_shoot_corpse_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	match_assert(BEHAVIOR_POSTCOMBAT_INL, 0x5d, !actor->meta.swarm);

	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->type == _prop_type_enemy_body)
		{
			object_datum *object = object_get(pref->object_index);
			if (!object->object.ai_flags.test(_object_ai_investigated_bit))
			{
				result = _desire_important;
			}
		}
	}
	return result;
}

bool behavior_shoot_corpse_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	postcombat_state_data *state_data = &data->postcombat;
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	prop_state *state = prop_state_get(pref);
	object_datum *object = object_get(pref->object_index);
	object->object.ai_flags.set(_object_ai_investigated_bit, true);

	match_assert(BEHAVIOR_POSTCOMBAT_INL, 0x7c, state_data);
	csmemset(state_data, 0, sizeof(postcombat_state_data));
	state_data->timeout = (short)game_seconds_to_ticks_round(k_postcombat_timeout);
	state_data->wait_ticks = (short)game_seconds_to_ticks_round(4.0f);
	state_data->look_prop_index = actor->target.target_prop_index;
	state_data->radius = 1.5f;
	prop_find_pathfinding_location(actor->target.target_prop_index);
	match_assert(BEHAVIOR_POSTCOMBAT_INL, 0x88, state->last_update_time != NONE);
	state_data->guard_location_type = _actor_guard_location_point;
	state_data->point = state->pathfinding_point;
	state_data->sector_index = state->pathfinding_sector_index;
	state_data->post_combat_vocalized = false;
	state_data->path_begun = false;
	return true;
}

short behavior_shoot_corpse_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = post_combat_behavior_next(actor_index, data, new_data);
	if (result == k_behavior_return_continue)
	{
		actor_datum *actor = actor_get(actor_index);
		if (actor->target.target_prop_index != data->postcombat.look_prop_index &&
			data->postcombat.look_prop_index != NONE)
		{
			actor_perception_set_target(actor_index, data->postcombat.look_prop_index);
		}
	}
	return result;
}

void behavior_shoot_corpse_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	postcombat_state_data *data = &state->postcombat;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = PROP_REF_TRY_AND_GET(actor->target.target_prop_index);
		real distance_sq = ai_distance_squared3d(&data->point, &actor->input.position.body_position);
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
		actor->orders.look.look_type = _look_type_default;
		actor->orders.look.look_direction.type = _direction_specification_target;
		actor->orders.look.idle_look_type = NONE;
		if (distance_sq < 2.25f)
		{
			actor->orders.combat.shoot_at_target = true;
			actor->orders.combat.raise_weapon = true;
			if (!data->post_combat_vocalized && pref != NULL)
			{
				actor_say(_dialogue_shoot_corpse, actor_index, pref->object_index, NONE, NULL);
				data->post_combat_vocalized = true;
			}
		}
	}
}

short behavior_check_friend_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *pref;
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (pref->type == _prop_type_friend_body && pref->distance < k_check_body_distance)
		{
			prop_state *state = prop_state_get(pref);
			if (state->last_update_time != NONE)
			{
				object_datum *object = object_get(pref->object_index);
				if (!object->object.ai_flags.test(_object_ai_investigated_bit))
				{
					result = _desire_important;
					break;
				}
			}
		}
	}
	return result;
}

bool behavior_check_friend_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	postcombat_state_data *state_data = &data->postcombat;
	actor_prop_ref_iterator iterator;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	long chosen_prop_index = NONE;
	prop_ref_datum *pref;
	while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		prop_state *state = prop_state_get(pref);
		if (pref->type == _prop_type_friend_body && pref->distance < k_check_body_distance && state->last_update_time != NONE)
		{
			object_datum *object = object_get(pref->object_index);
			if (!object->object.ai_flags.test(_object_ai_investigated_bit))
			{
				chosen_prop_index = iterator.index;
				break;
			}
		}
	}
	if (chosen_prop_index != NONE)
	{
		pref = prop_ref_get(chosen_prop_index);
		prop_state *state = prop_state_get(pref);
		object_datum *object = object_get(pref->object_index);
		object->object.ai_flags.set(_object_ai_investigated_bit, true);
		match_assert(BEHAVIOR_POSTCOMBAT_INL, 0x126, state_data);
		csmemset(state_data, 0, sizeof(postcombat_state_data));
		state_data->timeout = (short)game_seconds_to_ticks_round(k_postcombat_timeout);
		state_data->wait_ticks = (short)game_seconds_to_ticks_round(4.0f);
		state_data->look_prop_index = chosen_prop_index;
		state_data->radius = 1.0f;
		prop_find_pathfinding_location(chosen_prop_index);
		state_data->guard_location_type = _actor_guard_location_point;
		state_data->point = state->pathfinding_point;
		state_data->sector_index = state->pathfinding_sector_index;
		state_data->post_combat_vocalized = false;
		state_data->path_begun = false;
		actor_say(_dialogue_inspect_body_start, actor_index, pref->object_index, NONE, NULL);
		result = true;
	}
	return result;
}

void behavior_check_friend_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	postcombat_state_data *state_data = &state->postcombat;
	real dist_sq = ai_distance_squared3d(&state_data->point, &actor->input.position.body_position);
	if (dist_sq < SQR(state_data->radius))
	{
		actor_move_halt(actor_index);
	}
	if (state_data->look_prop_index != NONE)
	{
		prop_ref_datum *dead_prop = prop_ref_get(state_data->look_prop_index);
		if (dist_sq < 4.0f)
		{
			if (!state_data->post_combat_vocalized)
			{
				actor_say(_dialogue_postcombat_inspect_body, actor_index, dead_prop->object_index, NONE, NULL);
				state_data->post_combat_vocalized = true;
			}
			state_data->arrived = true;
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_prop;
			actor->orders.look.aim_direction.prop_index = state_data->look_prop_index;
			actor->orders.look.look_type = _look_type_default;
			actor->orders.look.look_direction.type = _direction_specification_prop;
			actor->orders.look.look_direction.prop_index = state_data->look_prop_index;
			actor->orders.look.idle_look_type = NONE;
			actor->orders.combat.shoot_at_target = false;
			actor->orders.move.stationary_crouch = true;
			actor->orders.move.moving_crouch = false;
		}
		else
		{
			actor->orders.look.aim_type = _aim_type_default;
			actor->orders.look.aim_direction.type = _direction_specification_target;
			actor->orders.combat.shoot_at_target = false;
		}
	}
}

bool behavior_postcombat_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	postcombat_state_data *state_data = &data->postcombat;
	real timeout_seconds = _real_random_range(get_random_seed_address(), "postcombat-timeout", BEHAVIOR_POSTCOMBAT_INL, 0x27b, k_postcombat_phase1_min, k_postcombat_phase1_max);
	actor_say(_dialogue_postcombat_start, actor_index, NONE, NONE, NULL);
	state_data->wait_ticks = 0;
	state_data->post_combat_vocalized = false;
	state_data->look_prop_index = actor->target.target_prop_index;
	state_data->finished = false;
	state_data->timeout = (short)game_seconds_to_ticks_round(timeout_seconds);
	actor->memory.postcombat_flags = 0;
	return true;
}

short behavior_postcombat_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	if (data->postcombat.finished)
	{
		result = _postpostcombat_behavior;
	}
	return result;
}

short behavior_postcombat_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index != NONE && actor->state.arrived)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		if (clump->behavior_state == _clump_state_postcombat)
		{
			result = _desire_important;
		}
	}
	return result;
}

short behavior_postcombat_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	behavior_state *data = &actor->state.behavior_states[layer];
	postcombat_state_data *postcombat_data = &data->postcombat;
	short result = k_behavior_return_none;

	postcombat_data->wait_ticks++;
	postcombat_data->timeout--;
	result = postcombat_decide(actor_index, layer, new_state_data);

	if (postcombat_data->timeout <= 0)
	{
		postcombat_data->timeout = 0;
		if (data->selected_child != NONE)
		{
			behavior_state *child_state = &actor->state.behavior_states[layer + 1];
			if (child_state->behavior_index == _guard_behavior)
			{
				postcombat_data->finished = true;
			}
		}
	}

	if (postcombat_data->wait_ticks >= game_seconds_integer_to_ticks(8) && !postcombat_data->post_combat_vocalized && actor->meta.clump_index != NONE)
	{
		short postcombat_result = clump_calculate_postombat_result(actor->meta.clump_index);
		short dialogue_type;
		switch (postcombat_result)
		{
		case _clump_postcombat_neutral:
			dialogue_type = _dialogue_postcombat_neutral;
			break;
		case _clump_postcombat_won:
			dialogue_type = _dialogue_postcombat_win;
			break;
		case _clump_postcombat_lost:
			dialogue_type = _dialogue_postcombat_lose;
			break;
		}
		actor_say(dialogue_type, actor_index, NONE, NONE, NULL);
		postcombat_data->post_combat_vocalized = true;
	}

	return result;
}

static short postcombat_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	behavior_state *my_state = &actor->state.behavior_states[layer];
	short result = k_behavior_return_none;
	result = behavior_decide_prioritized(actor_index, layer, new_state_data);

	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		if (clump->behavior_state != _clump_state_postcombat)
		{
			if (my_state->selected_child != NONE)
			{
				behavior_state *child_state = &actor->state.behavior_states[layer + 1];
				if (child_state->behavior_index == _guard_behavior)
				{
					result = k_behavior_return_none;
				}
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	return result;
}

void postcombat_flush_structure_indices(long actor_index, behavior_state *data)
{
	data->postcombat.sector_index = NONE;
}

bool behavior_postpostcombat_activate(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	postcombat_state_data *state_data = &state->postcombat;
	state_data->wait_ticks = 0;
	state_data->post_combat_vocalized = false;
	state_data->look_prop_index = actor->target.target_prop_index;
	state_data->finished = false;
	return true;
}

short behavior_index_by_name(char *name)
{
	short result = NONE;
	for (short c = 0; c < NUMBER_OF_BEHAVIORS; c++)
	{
		if (csstricmp(behavior_names[c], name) == 0)
		{
			result = c;
			break;
		}
	}
	return result;
}

/* ---------- behavior_presearch */

short presearch_uncover_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_presearch_properties *presearch_properties = character_definition_presearch_multi_properties_get(actor_index);
	if (presearch_properties != NULL && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			result = _uncover_behavior;
		}
	}
	return result;
}

short impulse_grenade_uncover_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE &&
		!unit_is_busy(actor->meta.unit_index) &&
		ai_globals->grenades_enabled)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && view->line_of_sight == _ai_line_of_sight_to_cover && view->last_visible_time >= 0)
		{
			character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
			if (grenade_properties != NULL && grenade_properties->trajectory_type != NONE)
			{
				if (actor->control.grenade_last_throw_time == NONE ||
					game_ticks_to_seconds((real)(game_time_get() - actor->control.grenade_last_throw_time)) >= grenade_properties->throw_grenade_delay)
				{
					if (_real_random(get_random_seed_address(), "ai-grenade-uncover", BEHAVIOR_PRESEARCH_INL, 0x46) < grenade_properties->grenade_uncover_chance &&
						clump_request_grenade_throw(actor_index, actor->meta.clump_index))
					{
#ifdef DEBUG
						actor_debug_info *debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
						ai_point_get_position(&view->last_visible_position, &debug->last_grenade_attempt);
						debug->grenade_attempt_valid = true;
#endif
						if (behavior_plan_grenade_throw(actor_index, &view->last_visible_position, NONE, false))
						{
							actor_say(_dialogue_grenade_uncover, actor_index, pref->object_index, NONE, NULL);
						}
					}
				}
			}
		}
	}
	return k_behavior_return_none;
}

short behavior_presearch_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->state.berserk || actor->state.suppress_combat)
	{
		result = _desire_none;
	}
	else if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && !view->tried_to_presearch)
		{
			character_presearch_properties *presearch_properties = character_definition_presearch_multi_properties_get(actor_index);
			if (presearch_properties != NULL)
			{
				bool success = false;
				if (view->prop_class == _prop_class_certain_orphan)
				{
					success = true;
				}
				else
				{
					joint_invitation_iterator iterator;
					joint_invitation_iterator_new(actor_index, _presearch_behavior, &iterator);
					invitation_data *invitation;
					while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
					{
						joint_state_datum *jstate = joint_state_get(invitation->jindex);
						if (jstate->presearch.pref_index != NONE)
						{
							prop_ref_datum *joint_ref = prop_ref_get(jstate->presearch.pref_index);
							if (joint_ref->object_index == pref->object_index)
							{
								success = true;
								break;
							}
						}
					}
				}
				if (success)
				{
					result = _desire_important;
				}
			}
		}
	}
	return result;
}

long behavior_presearch_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	long jindex = NONE;
	actor_datum *actor = actor_get(actor_index);
	character_presearch_properties *presearch_properties = character_definition_presearch_multi_properties_get(actor_index);
	if (actor->target.target_prop_index != NONE && presearch_properties != NULL)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		joint_invitation_iterator iterator;
		joint_invitation_iterator_new(actor_index, _presearch_behavior, &iterator);
		invitation_data *invitation;
		while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
		{
			joint_state_datum *jstate = joint_state_get(invitation->jindex);
			if (jstate->presearch.pref_index != NONE)
			{
				prop_ref_datum *joint_pref = prop_ref_get(jstate->presearch.pref_index);
				if (joint_pref->object_index == pref->object_index &&
					joint_accept(actor_index, iterator.invitation_index, data))
				{
					jindex = invitation->jindex;
					break;
				}
			}
		}

		if (jindex == NONE)
		{
			jindex = joint_new(actor_index, data);
		}
		if (jindex != NONE)
		{
			joint_state_datum *jstate = joint_state_get(jindex);
			if (data->joint.initiator)
			{
				real min_time = _real_random_range(get_random_seed_address(), "presearch-min-time", BEHAVIOR_PRESEARCH_INL, 0xd2, presearch_properties->min_presearch_time_min, presearch_properties->min_presearch_time_max);
				real max_time = _real_random_range(get_random_seed_address(), "presearch-max-time", BEHAVIOR_PRESEARCH_INL, 0xd3, presearch_properties->max_presearch_time_min, presearch_properties->max_presearch_time_max);
				data->joint.presearch.start_time = (real)game_time_get();
				data->joint.presearch.min_presearch_time = (short)game_seconds_to_ticks_round(min_time);
				data->joint.presearch.max_presearch_time = (short)game_seconds_to_ticks_round(max_time);
				jstate->presearch.start_time = (long)data->joint.presearch.start_time;
				jstate->presearch.min_presearch_time = data->joint.presearch.min_presearch_time;
				jstate->presearch.max_presearch_time = data->joint.presearch.max_presearch_time;
				jstate->presearch.pref_index = actor->target.target_prop_index;
				jstate->presearch.vocalized_end = false;
			}
			else
			{
				data->joint.presearch.start_time = (real)jstate->presearch.start_time;
				data->joint.presearch.min_presearch_time = jstate->presearch.min_presearch_time;
				data->joint.presearch.max_presearch_time = jstate->presearch.max_presearch_time;

				prop_state *state = prop_state_get(pref);
				prop_view *view = prop_view_get(pref);
				prop_state *joint_pref_state = NULL;
				bool updated = false;
				if (jstate->presearch.pref_index != NONE)
				{
					prop_ref_datum *joint_pref = prop_ref_get(jstate->presearch.pref_index);
					joint_pref_state = prop_state_get(joint_pref);
					if (joint_pref_state->last_update_time > state->last_update_time)
					{
						prop_perceive(actor_index, pref->object_index, NONE, actor->target.target_prop_index, joint_pref->actor_index, jstate->presearch.pref_index);
						if (view != NULL)
						{
							prop_view *joint_view = prop_view_get(joint_pref);
							if (joint_view != NULL)
							{
								view->last_visible_position = joint_view->last_visible_position;
							}
						}
						updated = true;
					}
				}
				if (!updated && (joint_pref_state == NULL || joint_pref_state->last_update_time < state->last_update_time))
				{
					for (short member_index = 0; member_index < MAX_JOINT_PARTICIPANTS; member_index++)
					{
						long member_actor_index = jstate->participants[member_index].actor_index;
						if (member_actor_index != NONE && jstate->participants[member_index].status == _joint_actor_accepted)
						{
							long member_pref_index = prop_ref_get_by_object_index(member_actor_index, pref->object_index, false);
							if (member_pref_index != NONE)
							{
								prop_perceive(member_actor_index, pref->object_index, NONE, member_pref_index, actor_index, actor->target.target_prop_index);
								if (view != NULL && view->last_visible_time != NONE)
								{
									prop_view *member_view = prop_view_get(member_pref_index);
									if (member_view != NULL)
									{
										member_view->last_visible_position = view->last_visible_position;
									}
								}
							}
						}
					}
					jstate->presearch.pref_index = actor->target.target_prop_index;
				}
			}

			real vocalization_time = _real_random_range(get_random_seed_address(), "ai-presearch-timer", BEHAVIOR_PRESEARCH_INL, 0x129, 2.0f, 4.0f);
			data->joint.presearch.vocalization_ticks = (short)game_seconds_to_ticks_round(vocalization_time);
			data->joint.presearch.cached_target_prop_index = actor->target.target_prop_index;
			result = true;
		}
	}

	if (result)
	{
		match_assert(BEHAVIOR_PRESEARCH_INL, 0x132, jindex != NONE);
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

short behavior_presearch_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	real delta_time = (real)game_time_get() - data->joint.presearch.start_time;
	actor_datum *actor = actor_get(actor_index);
	character_presearch_properties *presearch_properties = character_definition_presearch_multi_properties_get(actor_index);
	if (actor->target.target_prop_index != NONE && presearch_properties != NULL)
	{
		if (delta_time > (real)data->joint.presearch.max_presearch_time)
		{
			result = k_behavior_return_none;
		}
		else if (delta_time > (real)data->joint.presearch.min_presearch_time)
		{
			if (actor->target.target_prop_index != NONE)
			{
				prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
				prop_state *state = prop_state_get(pref);
				real_point3d position;
				object_get_origin(pref->object_index, &position);
				real distance = distance3d(&state->body_position, &position);
				if (distance > presearch_properties->min_certainty_radius)
				{
					result = k_behavior_return_none;
				}
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	else
	{
		result = k_behavior_return_none;
	}

	if (result == k_behavior_return_continue && data->joint.presearch.vocalization_ticks > 0 && actor->target.target_prop_index != NONE)
	{
		data->joint.presearch.vocalization_ticks--;
		if (data->joint.presearch.vocalization_ticks == 0)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
			{
				actor_say(_dialogue_presearch, actor_index, pref->object_index, NONE, NULL);
			}
		}
	}
	return result;
}

void behavior_presearch_deactivate(long actor_index, behavior_state *data, joint_state_datum *jstate)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			view->tried_to_presearch = true;
			if (pref->visibility >= _actor_perception_full)
			{
			}
			else if (!jstate->presearch.vocalized_end)
			{
				if (clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
				{
					actor_say(_dialogue_presearch_failed, actor_index, pref->object_index, NONE, NULL);
					jstate->presearch.vocalized_end = true;
				}
			}
		}
	}
	if (jstate->presearch.pref_index != NONE)
	{
		prop_ref_datum *joint_pref = prop_ref_get(jstate->presearch.pref_index);
		if (joint_pref->actor_index == actor_index)
		{
			jstate->presearch.pref_index = NONE;
		}
	}
}

short behavior_presearch_select_actors(long actor_index, long jindex, behavior_state *state, ai_information_data *info)
{
	actor_datum *actor = actor_get(actor_index);
	short invite_count = 0;
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other;
		while ((other = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other && invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
			{
				invite_count++;
			}
		}
	}
	return invite_count;
}

void behavior_presearch_flush_prop(long actor_index, behavior_state *data, long pref_index)
{
	if (data->joint.presearch.cached_target_prop_index == pref_index)
	{
		data->joint.presearch.cached_target_prop_index = NONE;
	}
	if (data->joint.jindex != NONE)
	{
		joint_state_datum *jstate = joint_state_get(data->joint.jindex);
		if (jstate->presearch.pref_index == pref_index)
		{
			jstate->presearch.pref_index = NONE;
		}
	}
}

/* ---------- behavior_retreat */

short overheated_weapon_retreat_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (TEST_BIT(actor->control.weapon_flags, _actor_weapon_overheated_bit))
	{
		result = _retreat_behavior;
	}
	return result;
}

short surprise_retreat_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_none;
	if (actor->stimuli.surprise_level > 0 && actor->stimuli.surprise_prop_index != NONE)
	{
		retreat_setup(new_data, actor->stimuli.surprise_prop_index, NONE);
		result = _retreat_behavior;
	}
	return result;
}

short impulse_scary_target_retreat_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
			if (retreat_properties != NULL &&
				retreat_properties->scary_target_threshold > 0.0f &&
				view->scariness >= retreat_properties->scary_target_threshold &&
				view->awareness_of_me >= k_prop_awareness_high &&
				behavior_allowed(global_behavior_list[_retreat_behavior], _retreat_behavior))
			{
				retreat_setup(new_data, actor->target.target_prop_index, _dialogue_retreat_from_scary_target);
				result = _retreat_behavior;
			}
		}
	}
	return result;
}

short impulse_danger_retreat_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
	if (actor->target.target_prop_index != NONE &&
		retreat_properties != NULL &&
		actor->emotions.perceived_danger >= retreat_properties->danger_threshold &&
		behavior_allowed(global_behavior_list[_retreat_behavior], _retreat_behavior))
	{
		retreat_setup(new_data, actor->target.target_prop_index, _dialogue_retreat);
		result = _retreat_behavior;
	}
	return result;
}

short impulse_low_shield_retreat_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
	if (retreat_properties != NULL && actor->input.shield_vitality <= retreat_properties->shield_threshold)
	{
		retreat_setup(new_data, actor->target.target_prop_index, _dialogue_retreat_from_low_shield);
		result = _retreat_behavior;
	}
	return result;
}

short impulse_proximity_retreat_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
	if (retreat_properties != NULL && actor->target.target_prop_index != NONE && !actor->state.suppress_combat)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned && pref->distance < retreat_properties->proximity_threshold)
		{
			retreat_setup(new_data, actor->target.target_prop_index, _dialogue_retreat_from_proximity);
			result = _retreat_behavior;
		}
	}
	return result;
}

short leader_dead_retreat_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = _retreat_behavior;
	actor_datum *actor = actor_get(actor_index);
	actor_type_definition *actor_type = actor_type_definition_get(actor->meta.type);
	clump_actor_iterator iterator;
	clump_actor_iterator_new(&iterator, actor->meta.clump_index);
	actor_datum *clump_actor;
	while ((clump_actor = clump_actor_iterator_next(&iterator)) != NULL)
	{
		if (clump_actor->meta.type == actor_type->leader_type)
		{
			result = k_behavior_return_none;
			break;
		}
	}
	if (result != k_behavior_return_none)
	{
		bool success = false;
		character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
		if (retreat_properties != NULL)
		{
			if (_real_random(get_random_seed_address(), "ai-leader-dead-retreat", BEHAVIOR_RETREAT_INL, 0xf6) < retreat_properties->leader_dead_retreat_chance)
			{
				success = true;
			}
		}
		else
		{
			success = true;
		}
		if (success)
		{
			retreat_setup(new_data, actor->target.target_prop_index, _dialogue_retreat_from_dead_leader);
		}
		else
		{
			result = k_behavior_return_none;
		}
	}
	return result;
}

short peer_dead_retreat_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = _retreat_behavior;
	actor_datum *actor = actor_get(actor_index);
	if (result != k_behavior_return_none)
	{
		real chance = 1.0f;
		character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
		if (retreat_properties != NULL)
		{
			if (game_time_get() - actor->memory.recent_dead_peer_time < game_seconds_integer_to_ticks(2))
			{
				chance = retreat_properties->two_peers_dead_retreat_chance;
			}
			else
			{
				chance = retreat_properties->peer_dead_retreat_chance;
			}
		}
		if (_real_random(get_random_seed_address(), "ai-peer-dead-retreat", BEHAVIOR_RETREAT_INL, 0x130) < chance)
		{
		}
		else
		{
			result = k_behavior_return_none;
		}
	}
	actor->memory.recent_dead_peer_time = game_time_get();
	return result;
}

short impulse_nowhere_to_run_ambush_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	if (behavior_flee_get_desire(actor_index) >= _desire_important &&
		global_behavior_list[_flee_behavior]->disallowed == g_action_selection_nonce)
	{
		actor_datum *actor = actor_get(actor_index);
		actor->state.disallow_retreating = true;
		result = _ambush_behavior;
	}
	return result;
}

short retreat_grenade_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.retreat_target_prop_index != NONE)
	{
		character_grenade_properties *grenade_properties = actor_grenade_properties_get(actor_index);
		prop_ref_datum *pref = prop_ref_get(actor->target.retreat_target_prop_index);
		if (ai_globals->grenades_enabled &&
			grenade_properties != NULL &&
			grenade_properties->trajectory_type != NONE &&
			pref->visibility >= _actor_perception_partial &&
			pref->distance > grenade_properties->grenade_range_lower_bound &&
			actor->control.grenade_request_ticks <= 0)
		{
			long now = game_time_get();
			if (actor->control.grenade_last_throw_time == NONE ||
				game_ticks_to_seconds((real)(now - actor->control.grenade_last_throw_time)) >= grenade_properties->throw_grenade_delay)
			{
				character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
				match_assert(BEHAVIOR_RETREAT_INL, 0x17d, retreat_properties);
				if (_real_random(get_random_seed_address(), "ai-grenade-retreat", BEHAVIOR_RETREAT_INL, 0x180) < retreat_properties->retreat_throw_grenade_chance &&
					clump_request_grenade_throw(actor_index, actor->meta.clump_index))
				{
					prop_state *state = prop_state_get(pref);
					real_vector3d actor_to_prop;
					vector_from_points3d(&actor->input.position.body_position, &state->body_position, &actor_to_prop);
					real distance = normalize3d(&actor_to_prop);
					if (distance > 0.0f)
					{
						if (distance > 2.0f * grenade_properties->grenade_range_lower_bound)
						{
							distance = distance / 2.0f;
						}
						else
						{
							distance = grenade_properties->grenade_range_lower_bound;
						}
						ai_point3d target_point;
						point_from_line3d(&actor->input.position.body_position, &actor_to_prop, distance, &target_point.point);
						target_point.reference_frame = NONE;
						behavior_plan_grenade_throw(actor_index, &target_point, NONE, false);
					}
				}
			}
		}
	}
	return k_behavior_return_none;
}

void retreat_setup(behavior_state *data, long prop_index, short dialogue_type)
{
	data->retreat.retreat_prop_index = prop_index;
	data->retreat.dialogue_type = dialogue_type;
	data->retreat.initialized = true;
}

short behavior_retreat_get_desire(long actor_index)
{
	return _desire_none;
}

short behavior_retreat_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.retreat_target_prop_index == NONE)
	{
		if (data->retreat.retreat_prop_index != NONE)
		{
			actor->target.retreat_target_prop_index = data->retreat.retreat_prop_index;
		}
		else
		{
			result = k_behavior_return_none;
		}
	}
	return result;
}

bool behavior_retreat_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	short dialogue_type = NONE;
	if (data->retreat.initialized)
	{
		actor->target.retreat_target_prop_index = data->retreat.retreat_prop_index;
		dialogue_type = data->retreat.dialogue_type;
	}
	else
	{
		actor->target.retreat_target_prop_index = actor->target.target_prop_index;
		data->retreat.retreat_prop_index = actor->target.target_prop_index;
	}
	if (dialogue_type == NONE)
	{
		dialogue_type = _dialogue_retreat;
	}
	if (actor->target.retreat_target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.retreat_target_prop_index);
		actor_say(dialogue_type, actor_index, pref->object_index, NONE, NULL);
	}
	return true;
}

void behavior_retreat_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->target.retreat_target_prop_index = NONE;
}

short behavior_retreat_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.mode = _actor_mode_retreat;
	return behavior_decide_prioritized(actor_index, layer, new_state_data);
}

void retreat_flush_prop(long actor_index, behavior_state *data, long pref_index)
{
	if (data->retreat.retreat_prop_index == pref_index)
	{
		data->retreat.retreat_prop_index = NONE;
	}
}

/* ---------- behavior_root */

short behavior_root_get_desire(long actor_index)
{
	return _desire_possible;
}

short behavior_root_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

/* ---------- behavior_search */

short coverme_investigate_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && actor->meta.clump_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && view->pursuit_location.type == _pursuit_location_target)
		{
			real best_grade = 0.0f;
			long best_actor_index = NONE;
			clump_actor_iterator iterator;
			clump_actor_iterator_new(&iterator, actor->meta.clump_index);
			actor_datum *other_actor;
			while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
			{
				if (other_actor != actor && other_actor->target.target_prop_index != NONE)
				{
					prop_ref_datum *other_target = prop_ref_get(other_actor->target.target_prop_index);
					if (other_target->prop_index == pref->prop_index &&
						(actor_executing(iterator.index, _search_behavior) ||
						actor_executing(iterator.index, _presearch_behavior)))
					{
						prop_view *other_view = prop_view_get(other_target);
						if (other_view != NULL && other_view->pursuit_location.type == _pursuit_location_target)
						{
							real distance = distance3d(&actor->input.position.body_position, &other_actor->input.position.body_position);
							if (distance < 4.0f)
							{
								if (actor_executing(iterator.index, _coverfriend_behavior))
								{
									best_actor_index = NONE;
									break;
								}
								real grade = 1.0f / (1.0f + distance);
								if (grade > best_grade)
								{
									best_grade = grade;
									best_actor_index = iterator.index;
								}
							}
						}
					}
				}
			}

			if (best_actor_index != NONE)
			{
				actor_datum *best_actor = actor_get(best_actor_index);
				best_actor->stimuli.cover_friend_actor_index = actor_index;
				best_actor->stimuli.cover_friend_behavior_index = _investigate_behavior;
				best_actor->stimuli.cover_friend_dialogue_type = _dialogue_cover_friend;
				behavior_stimulus_register(best_actor_index, _coverfriend_behavior, (short)game_seconds_integer_to_ticks(1), _desire_important, _search_behavior, _uncover_behavior, _custom_entry_type_after);
			}
		}
	}
	return k_behavior_return_none;
}

short behavior_search_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && pref->status >= _prop_status_orphan && !view->abandoned_search)
		{
			result = _desire_important;
		}
	}
	return result;
}

short behavior_search_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_orphan)
		{
			prop_view *view = prop_view_get(pref);
			if (view == NULL)
			{
				// Without a view there is nothing to search for.
			}
			else
			{
				if (!view->abandoned_search)
				{
					if (data->search.search_desired_time + data->search.start_time < game_time_get())
					{
						actor_prop_abandon_search(actor_index, actor->target.target_prop_index, _pursuit_failure_time);
					}
					else
					{
						if (data->search.vocalization_ticks != NONE &&
							data->search.vocalization_ticks + data->search.start_time == game_time_get() &&
							clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
						{
							actor_say(_dialogue_search, actor_index, pref->object_index, NONE, NULL);
						}
						result = k_behavior_return_continue;
					}
				}
				if (view->abandoned_search &&
					behavior_allowed(global_behavior_list[_postsearch_behavior], _postsearch_behavior))
				{
					result = _postsearch_behavior;
				}
			}
		}
	}
	return result;
}

bool behavior_search_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	real search_seconds = 8.0f;
	character_search_properties *search_properties = character_definition_search_multi_properties_get(actor_index);
	if (search_properties != NULL)
	{
		search_seconds = _real_random_range(get_random_seed_address(), "ai-search-time", BEHAVIOR_SEARCH_INL, 0xc5, search_properties->search_time_lower_bound, search_properties->search_time_upper_bound);
	}
	data->search.search_desired_time = (short)game_seconds_to_ticks_round(search_seconds);
	data->search.start_time = game_time_get();
	data->search.finished = false;
	data->search.cached_target_prop = NONE;
	actor->state.searching = true;
	actor->state.group_searching = behavior_allowed(global_behavior_list[_pursuit_sync_behavior], _pursuit_sync_behavior);
	data->search.vocalization_ticks = NONE;
	actor->state.disallow_retreating = false;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && view->last_visible_time >= 0)
		{
			real delay = _real_random_range(get_random_seed_address(), "ai-search-vocalize", BEHAVIOR_SEARCH_INL, 0xda, 0.0f, 2.0f) + 2.0f;
			data->search.vocalization_ticks = (short)game_seconds_to_ticks_round(delay);
			clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index);
		}
	}
	return result;
}

void behavior_search_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.searching = false;
	actor->state.group_searching = false;
}

short behavior_search_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	behavior_state *my_state = &actor->state.behavior_states[layer];
	search_state_data *data = &my_state->search;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && !view->abandoned_search)
		{
			result = k_behavior_return_continue;
			if (data->cached_target_prop != actor->target.target_prop_index)
			{
				data->cached_target_prop = actor->target.target_prop_index;
				my_state->selected_child = NONE;
			}
			if (view->initiate_search)
			{
				view->initiate_search = false;
				my_state->selected_child = NONE;
			}
			result = behavior_decide_sequential_looping(actor_index, layer, new_state_data);
			if (result == k_behavior_return_none)
			{
				actor_prop_abandon_search(actor_index, actor->target.target_prop_index, _pursuit_failure_none);
			}
		}
	}
	return result;
}

bool behavior_postsearch_activate(long actor_index, behavior_state *data)
{
	actor_path_clear(actor_index);
	return true;
}

short behavior_postsearch_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	if (behavior_search_get_desire(actor_index) > _desire_none)
	{
		result = _search_behavior;
	}
	else if (actor_path_finished(actor_index))
	{
		result = k_behavior_return_none;
	}
	return result;
}

bool action_postsearch_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (!actor_path_has_path(actor_index) && actor->meta.pathfinding_timeslice)
	{
		c_path_state area_path_state;
		firing_position_evaluation_context evaluation_context;
		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_postsearch;
		evaluation_context.allow_outside_range = true;
		evaluation_context.flag_prefs = FLAG(_firing_position_open_bit);
		evaluation_context.flag_prefs_valid = true;
		bool area_path_valid;
		firing_position_ref new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, NULL, area_path_state.m_path_state, &area_path_valid);
		if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE))
		{
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, NONE, area_path_state.m_path_state, area_path_valid);
		}
	}
	return true;
}

void behavior_postsearch_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.move.allow_poses = true;
}

/* ---------- behavior_pursuit */

bool pursuit_discard_area(long prop_index)
{
	prop_datum *prop = prop_get(prop_index);
	if (!zone_area_ref_equals(prop->pursuit_area, ZONE_AREA_REF_NONE))
	{
		prop->discarded_pursuit_areas[prop->current_pursuit_index] = prop->pursuit_area;
		prop->pursuit_area.zone_index = NONE;
		prop->pursuit_area.area_index = NONE;
		prop->current_pursuit_index = (char)((prop->current_pursuit_index + 1) % k_maximum_discarded_pursuit_areas);
		prop->num_discarded_areas = (char)(MIN(prop->num_discarded_areas + 1, k_maximum_discarded_pursuit_areas));
	}
	return true;
}

void pursuit_clear_areas(long prop_index)
{
	prop_datum *prop = prop_get(prop_index);
	prop->current_pursuit_index = 0;
	prop->num_discarded_areas = 0;
}

bool pursuit_area_discarded(long prop_index, short zone_index, short area_index)
{
	bool result = false;
	prop_datum *prop = prop_get(prop_index);
	zone_area_ref ref;
	ref.zone_index = zone_index;
	ref.area_index = area_index;
	for (short discarded_area_index = 0; discarded_area_index < prop->num_discarded_areas; discarded_area_index++)
	{
		if (zone_area_ref_equals(ref, prop->discarded_pursuit_areas[discarded_area_index]))
		{
			result = true;
			break;
		}
	}
	return result;
}

bool pursuit_set_area(long prop_index, short zone_index, short area_index)
{
	bool result = false;
	if (!pursuit_area_discarded(prop_index, zone_index, area_index))
	{
		prop_datum *prop = prop_get(prop_index);
		prop->pursuit_area.zone_index = zone_index;
		prop->pursuit_area.area_index = area_index;
		result = true;
	}
	return result;
}

short behavior_pursuit_sync_get_desire(long actor_index)
{
	return _desire_important;
}

long behavior_pursuit_sync_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	long jindex = NONE;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			joint_state_datum *jdata;
			joint_invitation_iterator iterator;
			joint_invitation_iterator_new(actor_index, _pursuit_sync_behavior, &iterator);
			invitation_data *invitation;
			while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
			{
				bool accepted = false;
				if (jindex == NONE)
				{
					joint_state_datum *jdata = joint_state_get(invitation->jindex);
					if (jdata->pursuit_sync.object_index == pref->object_index &&
						joint_accept(actor_index, iterator.invitation_index, data))
					{
						jindex = invitation->jindex;
						accepted = true;
					}
				}
				if (!accepted)
				{
					joint_decline(actor_index, iterator.invitation_index);
				}
			}

			if (jindex == NONE)
			{
				jindex = joint_new(actor_index, data);
			}
			if (jindex == NONE)
			{
				// No joint pursuit available.
			}
			else
			{
				jdata = joint_state_get(jindex);
				result = true;
				if (data->joint.initiator)
				{
					jdata->pursuit_sync.finished = false;
					jdata->pursuit_sync.vocalized = false;
					jdata->pursuit_sync.ticks = 0;
					jdata->pursuit_sync.object_index = pref->object_index;
					jdata->pursuit_sync.position_time = -1.0f;
					jdata->pursuit_sync.orphan_time = -1.0f;
				}
				else if (clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
				{
					actor_say(_dialogue_pursuit_sync_join, actor_index, pref->object_index, NONE, NULL);
				}

				if (jdata->pursuit_sync.position_time == -1.0f || (real)view->last_perceived_time > jdata->pursuit_sync.position_time)
				{
					jdata->pursuit_sync.position_time = (real)view->last_perceived_time;
					jdata->pursuit_sync.pursuit_location = view->pursuit_location;
				}
				if (magnitude_squared3d(&view->orphan_hint_vector) > 0.0f &&
					(jdata->pursuit_sync.orphan_time == -1.0f || (real)view->last_perceived_time > jdata->pursuit_sync.orphan_time))
				{
					jdata->pursuit_sync.orphan_time = (real)view->last_perceived_time;
					jdata->pursuit_sync.orphan_vector = view->orphan_hint_vector;
				}
			}
		}
	}

	if (result)
	{
		real wait_time = _real_random_range(get_random_seed_address(), "ai-pursuit-sync-time", BEHAVIOR_PURSUIT_INL, 0xae, 0.0f, 3.0f);
		match_assert(BEHAVIOR_PURSUIT_INL, 0xb0, jindex != NONE);
		data->joint.pursuit_sync.wait_ticks = (short)game_seconds_to_ticks_round(wait_time);
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

short behavior_pursuit_sync_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	long jindex = data->joint.jindex;
	joint_state_datum *jdata = joint_state_get(jindex);
	bool finished = false;
	if (jdata->pursuit_sync.object_index == NONE)
	{
		finished = true;
	}
	else if (jdata->pursuit_sync.finished)
	{
		data->joint.pursuit_sync.wait_ticks--;
		if (data->joint.pursuit_sync.wait_ticks <= 0)
		{
			finished = true;
		}
	}
	else if (jdata->pursuit_sync.last_completion_test_time < game_time_get())
	{
		finished = true;
		jdata->pursuit_sync.last_completion_test_time = game_time_get();
		match_assert(BEHAVIOR_PURSUIT_INL, 0xdd, pref->object_index == jdata->pursuit_sync.object_index);
		for (short member_index = 0; member_index < MAX_JOINT_PARTICIPANTS; member_index++)
		{
			participant_entry *entry = &jdata->participants[member_index];
			if (entry->actor_index != NONE && entry->status == _joint_actor_undecided)
			{
				actor_datum *other = actor_try_and_get(entry->actor_index);
				/* an original bug: this must be other->meta.active; the pursuit also waits for actors that are not active */
				if (other != NULL && other->state.group_searching && actor->meta.active)
				{
					finished = false;
					break;
				}
			}
		}
		if (finished)
		{
			prop_view *view = prop_view_get(pref);
			if (view != NULL && view->pursuit_location.type == _pursuit_location_target &&
				clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
			{
				prop_datum *prop = prop_get(pref->prop_index);
				if (!prop->vocalized_pursuit)
				{
					prop->vocalized_pursuit = actor_say(_dialogue_pursuit_sync_quorum, actor_index, jdata->pursuit_sync.object_index, NONE, NULL);
				}
			}
		}
		else if (jdata->pursuit_sync.ticks > game_seconds_integer_to_ticks(10))
		{
			finished = true;
		}
		else
		{
			jdata->pursuit_sync.ticks++;
			if (jdata->status == _joint_status_started && !jdata->pursuit_sync.vocalized &&
				clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
			{
				if (actor_say(_dialogue_pursuit_sync_start, actor_index, jdata->pursuit_sync.object_index, NONE, NULL))
				{
					jdata->pursuit_sync.vocalized = true;
				}
			}
		}
	}

	if (finished)
	{
		result = k_behavior_return_none;
		jdata->pursuit_sync.finished = true;
		if (actor->target.target_prop_index != NONE)
		{
			prop_view *view = prop_view_get(pref);
			if (view != NULL)
			{
				if (jdata->pursuit_sync.position_time != -1.0f)
				{
					view->pursuit_location = jdata->pursuit_sync.pursuit_location;
				}
				if (jdata->pursuit_sync.orphan_time != -1.0f)
				{
					view->orphan_hint_vector = jdata->pursuit_sync.orphan_vector;
				}
			}
		}
	}
	return result;
}

short behavior_pursuit_sync_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *info)
{
	short result = 0;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index != NONE && actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, actor->meta.clump_index);
		actor_datum *other;
		while ((other = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (other != actor && other->state.group_searching)
			{
				short layer = actor_executing_layer(iterator.index, _search_behavior);
				if (layer != NONE)
				{
					behavior_state *other_state = &other->state.behavior_states[layer];
					if (other_state->search.cached_target_prop != NONE)
					{
						prop_ref_datum *other_pref = PROP_REF_TRY_AND_GET(other_state->search.cached_target_prop);
						if (other_pref != NULL && target->object_index == other_pref->object_index)
						{
							if (invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
							{
								result++;
							}
						}
					}
				}
			}
		}
	}
	return result;
}

void behavior_pursuit_sync_control(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.combat.lower_weapon = true;
}

void behavior_pursuit_sync_flush_object(long actor_index, behavior_state *data, long deleted_object_index)
{
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if (jdata->pursuit_sync.object_index == deleted_object_index)
	{
		jdata->pursuit_sync.object_index = NONE;
	}
}

void behavior_pursuit_sync_flush_structure_indices(long actor_index, behavior_state *data)
{
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if (jdata->pursuit_sync.pursuit_location.type == _pursuit_location_position)
	{
		jdata->pursuit_sync.object_index = NONE;
	}
}

short behavior_pursuit_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		result = _desire_important;
	}
	return result;
}

bool behavior_pursuit_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	bool discard_area = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (discard_area)
		{
			pursuit_discard_area(pref->prop_index);
		}
		if (view != NULL && view->pursuit_location.type == _pursuit_location_target &&
			clump_prop_search_allow_vocalization(actor_index, actor->meta.clump_index, pref->prop_index))
		{
			actor_say(_dialogue_pursuit_start, actor_index, pref->object_index, NONE, NULL);
		}
	}
	else
	{
		result = false;
	}
	return result;
}

bool find_pursuit_position(long actor_index, long prop_ref_index, uncover_state_data *state_data, uncover_state_data *new_state_data)
{
	firing_position_evaluation_context evaluation_context;
	firing_position new_firing_position;
	long previous_owner;
	firing_position_ref current_pursuit_position = FP_REF_NONE;
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(prop_ref_index);
	prop_view *view = prop_view_get(pref);
	if (view != NULL)
	{
		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_pursue;
		evaluation_context.evaluation_data.pursue.orphan_prop_index = actor->target.target_prop_index;
		evaluation_context.evaluation_data.pursue.orphan_prop_valid = true;
		evaluation_context.evaluation_data.pursue.last_perceived_time = view->last_perceived_time;
		evaluation_context.evaluation_data.pursue.tenacious = false;
		if (magnitude_squared3d(&view->orphan_hint_vector) > 0.0f)
		{
			evaluation_context.target_has_hint_vector = true;
			evaluation_context.target_hint_vector = view->orphan_hint_vector;
			evaluation_context.find_path_direction_from_target = true;
			evaluation_context.find_direction_from_target = true;
			if (view->pursuit_location.type == _pursuit_location_position)
			{
				ai_point_get_position(&view->pursuit_location.position, &evaluation_context.specific_target_point);
				short cluster_index;
				if (view->pursuit_location.position.reference_frame == NONE)
				{
					cluster_index = view->pursuit_location.cluster_index;
				}
				else
				{
					cluster_index = ai_scenario_find_cluster_index(global_structure_bsp_get(), &evaluation_context.specific_target_point);
				}
				evaluation_context.specific_target_enable = true;
				evaluation_context.specific_target_pathfinding_point = view->pursuit_location.position;
				evaluation_context.specific_target_sector_index = view->pursuit_location.sector_index;
				evaluation_context.specific_target_cluster_index = cluster_index;
			}
		}

		evaluation_context.maximum_search_range = 20.0f;
		c_path_state path_state;
		bool path_state_valid;
		current_pursuit_position = actor_select_firing_position(actor_index, &evaluation_context, &new_firing_position, &previous_owner, path_state.m_path_state, &path_state_valid);
		if (!fp_ref_equals(current_pursuit_position, FP_REF_NONE) && !FIRING_POSITION_REF_DYNAMIC(current_pursuit_position))
		{
			view->pursuit_location.type = _pursuit_location_position;
			view->pursuit_location.position = new_firing_position.definition->position;
			view->pursuit_location.cluster_index = new_firing_position.definition->cluster_index;
			view->pursuit_location.sector_index = new_firing_position.definition->sector_index;
			pursuit_set_area(pref->prop_index, current_pursuit_position.source_index, firing_position_get_area(current_pursuit_position));
			result = true;
		}
		else
		{
			actor_prop_abandon_search(actor_index, prop_ref_index, _pursuit_failure_space);
			view->abandoned_search_restricted = true;
			result = false;
		}
	}
	return result;
}

short behavior_pursuit_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_none;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_orphan)
		{
			prop_view *view = prop_view_get(pref);
			if (view != NULL)
			{
				if (!actor->meta.pathfinding_timeslice)
				{
					result = k_behavior_return_continue;
				}
				else
				{
					find_pursuit_position(actor_index, actor->target.target_prop_index, &data->uncover, &new_data->uncover);
					actor_relinquish_pathfinding_timeslice(actor_index);
				}
			}
		}
	}
	return result;
}

void behavior_pursuit_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			if (view->pursuit_location.type == _pursuit_location_target)
			{
				actor->orders.look.aim_type = _aim_type_facing;
				actor->orders.look.aim_direction.type = _direction_specification_target;
			}
			else
			{
				real_point3d world_point;
				ai_point_get_position(&view->pursuit_location.position, &world_point);
				match_assert(BEHAVIOR_PURSUIT_INL, 624, view->pursuit_location.type == _pursuit_location_position);
				actor->orders.look.aim_type = _aim_type_facing;
				actor->orders.look.aim_direction.type = _direction_specification_point;
				actor->orders.look.aim_direction.point = world_point;
			}
		}
	}
	else
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_vector;
		actor->orders.look.aim_direction.vector = actor->input.facing_vector;
	}
}

/* ---------- behavior_self_preservation */

static real const k_player_vitality_hud_beeps = 0.25f;

short behavior_self_preserve_time_left(long actor_index)
{
	short result = SHORT_MAX;
	short layer_index = NONE;
	short self_preserve_layer_index = NONE;
	self_preserve_layer_index = actor_executing_layer(actor_index, _self_preservation_behavior);
	if (self_preserve_layer_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);
		self_preservation_state_data *self_state = &actor->state.behavior_states[self_preserve_layer_index].self_preservation;
		if (self_state->finished)
		{
			result = 0;
		}
		else
		{
			layer_index = actor_executing_layer(actor_index, _cover_behavior);
			if (layer_index == NONE)
			{
				layer_index = actor_executing_layer(actor_index, _cover_peek_behavior);
			}
			if (layer_index != NONE)
			{
				cover_state_data *cover_state = &actor->state.behavior_states[layer_index].cover;
				if (cover_state->initialized)
				{
					result = cover_state->cover_ticks;
				}
			}
		}
	}
	return result;
}

short scary_target_self_preservation_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && !actor->state.berserk)
	{
		prop_view *view = prop_view_get(actor->target.target_prop_index);
		if (view != NULL && view->awareness_of_me >= k_prop_awareness_high)
		{
			character_cover_properties *cover_properties = character_definition_cover_multi_properties_get(actor_index);
			if (cover_properties != NULL && cover_properties->scary_target_threshold > 0.0f && view->scariness >= cover_properties->scary_target_threshold)
			{
				result = _self_preservation_behavior;
			}
		}
	}
	return result;
}

short unreachable_enemy_self_preservation_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		character_cover_properties *cover_properties = character_definition_cover_multi_properties_get(actor_index);
		if (cover_properties != NULL &&
			pref_unreachable(actor->target.target_prop_index) &&
			actor->emotions.perceived_danger >= cover_properties->unreachable_enemy_cover_danger)
		{
			result = _self_preservation_behavior;
		}
	}
	return result;
}

short proximity_melee_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		character_cover_properties *cover_properties = character_definition_cover_multi_properties_get(actor_index);
		character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
		real attack_delay = 0.0f;
		if (charge_properties != NULL)
		{
			attack_delay = game_difficulty_get_value(_game_difficulty_melee_delay_scale) * charge_properties->melee_attack_delay_timer;
		}
		if (cover_properties != NULL)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (pref->visibility >= _actor_perception_full &&
				pref->distance < cover_properties->proximity_melee_distance &&
				prop_state_get(pref)->vehicle_index == NONE &&
				VALID_INDEX(_charge_execute_timer, NUMBER_OF_BEHAVIOR_CHECK_TIMERS) &&
				(actor->state.behavior_check_timer[_charge_execute_timer] == NONE ||
					game_ticks_to_seconds((real)(game_time_get() - actor->state.behavior_check_timer[_charge_execute_timer])) > attack_delay))
			{
				result = _melee_charge_behavior;
			}
		}
	}
	return result;
}

short proximity_self_preserve_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && !actor->state.suppress_combat && !actor->state.berserk)
	{
		character_cover_properties *cover_properties = character_definition_cover_multi_properties_get(actor_index);
		if (cover_properties != NULL)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned && pref->distance < cover_properties->proximity_self_preserve)
			{
				result = _self_preservation_behavior;
			}
		}
	}
	return result;
}

short damage_vehicle_cover_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
	if (vehicle_properties != NULL &&
		vehicle_properties->ai_cover_damage_threshold > 0.0f &&
		vehicle->object.recent_body_damage > vehicle_properties->ai_cover_damage_threshold)
	{
		result = _self_preservation_behavior;
	}
	return result;
}

short danger_cover_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && !actor->state.berserk)
	{
		character_cover_properties *defense_properties = character_definition_cover_multi_properties_get(actor_index);
		match_assert(BEHAVIOR_SELF_PRESERVE_INL, 0xe8, defense_properties);
		if (VALID_INDEX(_cover_check_timer, NUMBER_OF_BEHAVIOR_CHECK_TIMERS) &&
			(actor->state.behavior_check_timer[_cover_check_timer] == NONE ||
				game_ticks_to_seconds((real)(game_time_get() - actor->state.behavior_check_timer[_cover_check_timer])) > defense_properties->cover_check_delay) &&
			actor->emotions.perceived_danger >= defense_properties->cover_danger_threshold &&
			actor->input.body_vitality <= defense_properties->cover_vitality_threshold &&
			actor->input.shield_vitality <= defense_properties->shield_fraction_hide)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (pref->distance < defense_properties->disallow_cover_distance_from_visible_enemy && pref->visibility >= _actor_perception_partial)
			{
				// Stay exposed while the target is close and visible.
			}
			else
			{
				Behavior_header *header = global_behavior_list[_self_preservation_behavior];
				if (behavior_allowed(header, _self_preservation_behavior))
				{
					real t;
					if (actor->emotions.perceived_danger > defense_properties->cover_danger_upper_threshold)
					{
						t = 1.0f;
					}
					else
					{
						real delta_danger = defense_properties->cover_danger_upper_threshold - defense_properties->cover_danger_threshold;
						if (delta_danger <= 0.0f)
						{
							t = 0.0f;
						}
						else
						{
							t = (actor->emotions.perceived_danger - defense_properties->cover_danger_threshold) / delta_danger;
						}
					}
					real chance_of_covering_in_1_second = (defense_properties->cover_chance_upper_bound - defense_properties->cover_chance_lower_bound) * t;
					chance_of_covering_in_1_second += defense_properties->cover_chance_lower_bound;
					real chance_of_covering_right_now = ai_chance_this_tick(chance_of_covering_in_1_second);
					if (_real_random(get_random_seed_address(), "ai-cover-chance", BEHAVIOR_SELF_PRESERVE_INL, 0x112) < chance_of_covering_right_now)
					{
						if (VALID_INDEX(_cover_check_timer, NUMBER_OF_BEHAVIOR_CHECK_TIMERS))
						{
							actor->state.behavior_check_timer[_cover_check_timer] = game_time_get();
						}
						result = _self_preservation_behavior;
					}
				}
			}
		}
	}
	return result;
}

short player_endangered_cover_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	bool cover = false;
	if (!game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
	{
		c_multi_unit_passenger_iterator passenger_iterator;
		passenger_iterator.begin(actor->input.root_vehicle_index);
		while (passenger_iterator.next())
		{
			unit_datum *passenger_unit = unit_get(passenger_iterator.m_passenger_unit_index);
			if (passenger_unit->unit.player_index != NONE && passenger_unit->object.shield_vitality < k_player_vitality_hud_beeps)
			{
				cover = true;
				break;
			}
		}
	}
	if (cover)
	{
		result = _self_preservation_behavior;
	}
	return result;
}

short exposed_rear_cover_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && !unit_is_busy(actor->meta.unit_index))
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && pref->distance < 20.0f && view->prop_class >= _prop_class_dangerous_enemy &&
			dot_product3d(&view->actor_to_prop, &actor->input.facing_vector) < -0.1f)
		{
			result = _self_preservation_behavior;
		}
	}
	return result;
}

short behavior_self_preservation_get_desire(long actor_index)
{
	return _desire_none;
}

short behavior_self_preservation_next(long actor_index, behavior_state *state, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	self_preservation_state_data *state_data = &state->self_preservation;
	if (actor->target.target_prop_index != NONE)
	{
		if (actor->state.berserk)
		{
			result = k_behavior_return_none;
		}
		else if (state_data->finished)
		{
			if (behavior_allowed(global_behavior_list[_emerge_behavior], _emerge_behavior))
			{
				result = _emerge_behavior;
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
		else
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (pref->type == _prop_type_enemy)
			{
				result = k_behavior_return_continue;
			}
		}
	}
	return result;
}

bool behavior_self_preservation_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (!actor->state.berserk)
	{
		actor->state.searching = false;
		actor->state.mode = _actor_mode_combat;
		data->self_preservation.started = true;
		actor_clear_discarded_firing_positions(actor_index, false);
		result = true;
	}
	return result;
}

short behavior_self_preservation_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result;
	if (actor->state.berserk)
	{
		result = k_behavior_return_none;
	}
	else
	{
		result = behavior_decide_prioritized(actor_index, layer, new_state_data);
		if (result == k_behavior_return_none)
		{
			self_preservation_state_data *self_state = &actor->state.behavior_states[layer].self_preservation;
			self_state->finished = true;
			result = _null_behavior;
		}
	}
	return result;
}

/* ---------- behavior_stunned */

short behavior_stunned_get_desire(long actor_index)
{
	long result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->stimuli.stunned)
	{
		result = _desire_important;
	}
	return result;
}

bool behavior_stunned_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->stimuli.stunned)
	{
		character_vitality_properties *vitality_properties = character_definition_vitality_properties_get(actor->meta.character_definition_index);
		match_assert(BEHAVIOR_STUNNED_INL, 0x2b, vitality_properties);
		if (vitality_properties->ai_stun_time_max > 0.0f)
		{
			real stun_range = vitality_properties->ai_stun_time_max - vitality_properties->ai_stun_time_min;
			real stun_time = _real_random_range(get_random_seed_address(), "ai-stun-timer", BEHAVIOR_STUNNED_INL, 0x30, 0.0f, stun_range) * actor->stimuli.stun_level + vitality_properties->ai_stun_time_min;
			data->stunned.ticks = (short)game_seconds_to_ticks_round(stun_time);
			data->stunned.direction = actor->stimuli.stunned_vector;
			result = true;
		}
	}
	return result;
}

void behavior_stunned_update(long actor_index, behavior_state *state)
{
	state->stunned.ticks--;
}

void behavior_stunned_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.move.override_movement_type = _string_id_stunned;
	if (dot_product3d(&data->stunned.direction, &actor->input.facing_vector) > 0.1)
	{
		actor->orders.move.override_movement_direction = true;
		actor->orders.move.override_movement_direction_vector = data->stunned.direction;
	}
	actor->orders.combat.shoot_at_target = false;
	actor->orders.look.aim_type = _aim_type_default;
	actor->orders.look.aim_direction.type = _direction_specification_movement;
}

short behavior_stunned_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	long result = k_behavior_return_continue;
	if (data->stunned.ticks <= 0)
	{
		result = k_behavior_return_none;
	}
	return result;
}

/* ---------- behavior_suppress */

short behavior_suppress_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && view->line_of_sight == _ai_line_of_sight_to_cover)
		{
			prop_state *state = prop_state_get(pref);
			if (ai_distance3d(&state->pathfinding_point, &view->last_visible_position) < 3.0f)
			{
				result = _desire_possible;
			}
		}
	}
	return result;
}

bool behavior_suppress_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	character_presearch_properties *presearch_properties = character_definition_presearch_multi_properties_get(actor_index);
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);
	if (view != NULL && view->last_visible_time != NONE && presearch_properties != NULL)
	{
		real vocalization_time = _real_random_range(get_random_seed_address(), "ai-suppress-vocalize", BEHAVIOR_SUPPRESS_INL, 0x38, 0.0f, 2.0f) + presearch_properties->min_presearch_time_max;
		real fire_time = _real_random_range(get_random_seed_address(), "suppressing-fire-time", BEHAVIOR_SUPPRESS_INL, 0x39, presearch_properties->suppressing_fire_time_min, presearch_properties->suppressing_fire_time_max);
		data->suppressing.target_point = view->last_visible_position;
		data->suppressing.target_point.point.z += (state->head_position.z - state->body_position.z);
		actor_path_clear(actor_index);
		data->suppressing.vocalization_ticks = (short)game_seconds_to_ticks_round(vocalization_time);
		data->suppressing.start_time = game_time_get();
		data->suppressing.min_presearch_time = (short)game_seconds_to_ticks_round(fire_time);
		result = true;
	}
	return result;
}

short behavior_suppress_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	character_presearch_properties *presearch_properties = character_definition_presearch_multi_properties_get(actor_index);
	if (presearch_properties != NULL && actor->target.target_prop_index != NONE)
	{
		long time = game_time_get();
		result = k_behavior_return_continue;
		if (time - data->suppressing.start_time > data->suppressing.min_presearch_time)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			prop_view *view = prop_view_get(pref);
			if (view != NULL)
			{
				real_point3d position;
				object_get_origin(pref->object_index, &position);
				real distance = ai_distance3d(&view->last_visible_position, &position);
				if (distance > presearch_properties->min_certainty_radius)
				{
					result = k_behavior_return_none;
				}
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	return result;
}

void behavior_suppress_update(long actor_index, behavior_state *state)
{
	suppressing_data *data = &state->suppressing;
	if (data->vocalization_ticks > 0)
	{
		data->vocalization_ticks--;
		if (data->vocalization_ticks == 0)
		{
			actor_say(_dialogue_suppressing_fire, actor_index, NONE, NONE, NULL);
		}
	}
}

void behavior_suppress_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	long weapon_index = actor_get_weapon(actor_index);
	real_point3d world_point;
	ai_point_get_position(&data->suppressing.target_point, &world_point);
	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_point;
	actor->orders.look.aim_direction.point = world_point;
	actor->orders.look.look_type = _look_type_default;
	actor->orders.look.look_direction.type = _direction_specification_point;
	actor->orders.look.look_direction.point = world_point;
	actor->orders.look.idle_look_type = NONE;
	actor->orders.combat.shoot_at_target = true;
	actor->orders.combat.disregard_visibility = true;
	actor->orders.combat.use_manual_target_point = true;
	actor->orders.combat.target_point = data->suppressing.target_point;
	if (weapon_index != NONE)
	{
		weapon_datum *weapon = weapon_get(weapon_index);
		character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
		if (weapon_properties != NULL)
		{
			short difficulty = game_difficulty_level_get();
			character_accuracy_parameters *accuracy_params;
			switch (difficulty)
			{
			case _campaign_difficulty_level_impossible:
				accuracy_params = &weapon_properties->legendary_accuracy;
				break;
			case _campaign_difficulty_level_hard:
				accuracy_params = &weapon_properties->heroic_accuracy;
				break;
			default:
				accuracy_params = &weapon_properties->normal_accuracy;
				break;
			}
			actor->control.accuracy = accuracy_params->ending_accuracy;
		}
	}
}

/* ---------- behavior_surprise */

short behavior_surprise_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = NULL;
	prop_ref_datum *target_pref = NULL;
	if (actor->target.target_prop_index != NONE)
	{
		target_pref = prop_ref_get(actor->target.target_prop_index);
	}
	if (actor_invited(actor_index, _surprise_behavior))
	{
		joint_invitation_iterator iterator;
		joint_invitation_iterator_new(actor_index, _surprise_behavior, &iterator);
		invitation_data *invitation;
		while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
		{
			joint_state_datum *jstate = joint_state_get(actor->state.invitation[iterator.invitation_index].jindex);
			if (target_pref != NULL && jstate->surprise.target_object_index == target_pref->object_index)
			{
				pref = target_pref;
				result = jstate->participants[actor->state.invitation[iterator.invitation_index].slot].joint_priority;
				break;
			}
			if (actor->state.combat_status < _actor_combat_status_uninspected)
			{
				long pref_index = prop_ref_get_by_object_index(actor_index, jstate->surprise.target_object_index, false);
				if (pref_index != NONE)
				{
					pref = prop_ref_get(pref_index);
					result = jstate->participants[actor->state.invitation[iterator.invitation_index].slot].joint_priority;
					break;
				}
			}
			if (result == _desire_none)
			{
				joint_decline(actor_index, iterator.invitation_index);
			}
		}
	}
	else if (actor->meta.clump_index != NONE && target_pref != NULL)
	{
		pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->visibility >= _actor_perception_full)
		{
			result = _desire_important;
		}
		else
		{
			result = _desire_none;
		}
	}

	if (result > _desire_none)
	{
		match_assert(BEHAVIOR_SURPRISE_INL, 0x51, pref);
		prop_state *state = prop_state_get(pref);
		prop_view *view = prop_view_get(pref);
		real_vector3d velocity;
		object_get_velocities(pref->object_index, &velocity, NULL);
		if (pref->distance > 1.6f &&
			magnitude3d(&velocity) < 1.0f &&
			match_assert_return(BEHAVIOR_SURPRISE_INL, 0x5a, view)->awareness_of_me < 0.31 &&
			pref->distance <= 15.0f &&
			!state->flying &&
			!pref_unreachable(actor->target.target_prop_index))
		{
		}
		else
		{
			result = _desire_none;
		}
	}
	else
	{
		result = _desire_none;
	}
	return result;
}

long behavior_surprise_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	long jindex = NONE;
	actor_datum *actor = actor_get(actor_index);
	joint_state_datum *jdata;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _surprise_behavior, &iterator);
	invitation_data *invitation;
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		if (joint_accept(actor_index, iterator.invitation_index, data))
		{
			jindex = invitation->jindex;
			break;
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, data);
	}
	if (jindex == NONE)
	{
		// No joint was available.
	}
	else
	{
		jdata = joint_state_get(jindex);
		if (data->joint.initiator)
		{
			prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
			jdata->surprise.target_object_index = target->object_index;
			data->joint.surprise.pref_index = actor->target.target_prop_index;
			result = true;
		}
		else
		{
			long pref_index = prop_ref_get_by_object_index(actor_index, jdata->surprise.target_object_index, false);
			if (pref_index != NONE)
			{
				data->joint.surprise.pref_index = pref_index;
				result = true;
				if (pref_index != actor->target.target_prop_index)
				{
					actor_perception_set_target(actor_index, pref_index);
				}
			}
		}
	}

	if (result)
	{
		match_assert(BEHAVIOR_SURPRISE_INL, 0xaa, jindex != NONE);
		data->joint.surprise.timer = game_seconds_to_ticks_round(10.0f);
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

short behavior_surprise_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	if (data->joint.surprise.timer > 0)
	{
		actor_datum *actor = actor_get(actor_index);
		if (actor->target.target_prop_index == data->joint.surprise.pref_index)
		{
			prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
			if (target->distance < 0.8f)
			{
				result = _melee_charge_behavior;
			}
			else
			{
				prop_view *view = prop_view_get(target);
				real_vector3d velocity;
				object_get_velocities(target->object_index, &velocity, NULL);
				if (view != NULL &&
					magnitude3d(&velocity) < 1.0f &&
					view->awareness_of_me < 0.31 &&
					target->distance <= 15.0f)
				{
					result = k_behavior_return_continue;
				}
			}
		}
	}
	return result;
}

bool behavior_surprise_perform(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != data->joint.surprise.pref_index)
	{
		result = false;
	}
	else if (actor->meta.pathfinding_timeslice)
	{
		if (data->joint.initiator)
		{
			result = actor_move_to_prop(actor_index, actor->target.target_prop_index, 0.3f, false);
		}
		else
		{
			result = actor_move_to_prop(actor_index, actor->target.target_prop_index, 3.5f, false);
		}
		if (!result)
		{
			actor_perception_unreachable(actor_index, actor->target.target_prop_index, true);
			actor_relinquish_pathfinding_timeslice(actor_index);
		}
	}
	return result;
}

void behavior_surprise_update(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
	state->joint.surprise.timer--;
}

void behavior_surprise_control(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing_fixed;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->orders.move.stationary_crouch = true;
	actor->orders.move.moving_crouch = true;
}

short behavior_surprise_select_actors(long actor_index, long jindex, behavior_state *state, ai_information_data *info)
{
	short invite_count = 0;
	actor_datum *actor = actor_get(actor_index);
	info->pref_index = state->joint.surprise.pref_index;
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other_actor;
		while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other_actor && invite_actor(actor_index, iterator.index, jindex, _desire_important, 1.0f))
			{
				invite_count++;
			}
		}
	}
	return invite_count;
}

void behavior_surprise_flush_object(long actor_index, behavior_state *data, long deleted_object_index)
{
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if (jdata->surprise.target_object_index == deleted_object_index)
	{
		jdata->surprise.target_object_index = NONE;
	}
}

/* ---------- behavior_uncover */

short behavior_uncover_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short desire = _desire_none;
	if (actor->target.target_prop_index != NONE && !actor->state.suppress_combat)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL && pref->status >= _prop_status_orphan &&
			(view->pursuit_location.type == _pursuit_location_position || !pref_inspected_orphan(pref)))
		{
			desire = _desire_important;
		}
	}
	return desire;
}

bool behavior_uncover_activate(long actor_index, behavior_state *state)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->visibility < _actor_perception_full)
		{
			uncover_state_data *data = &state->uncover;
			data->finished = false;
			data->started = false;
			data->line_of_sight_ticks = 0;
			result = true;
		}
	}
	return result;
}

void behavior_uncover_deactivate(long actor_index, behavior_state *data)
{
}

bool action_uncover_perform(long actor_index, behavior_state *state)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	uncover_state_data *state_data = &state->uncover;
	match_assert(BEHAVIOR_UNCOVER_INL, 0x51, !actor->meta.swarm);
	if (actor->target.target_prop_index == NONE)
	{
		result = false;
	}
	else if (actor->meta.pathfinding_timeslice)
	{
		firing_position runtime_firing_position;
		firing_position_ref new_firing_position_index;
		long previous_owner;
		real current_distance_to_target = 0.0f;
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		character_engage_properties *engage_properties = character_definition_engage_multi_properties_get(actor_index);
		bool dynamic_cover_points_found = false;
		object_marker markers[k_maximum_dynamic_firing_positions];
		short cover_node_indices[k_maximum_dynamic_firing_positions];
		state_data->attach_to_cover = false;
		state_data->attempted_cover_attach = false;
		state_data->cornering_type = _action_corner_none;
		if (!actor->meta.squad_limbo && actor->state.arrived)
		{
			prop_state *pstate = prop_state_get(pref);
			dynamic_cover_points_found = behavior_cover_find_dynamic_cover_points(actor_index, &pstate->body_position, markers, cover_node_indices);
		}

		firing_position_evaluation_context evaluation_context;
		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_uncover;
		if (view != NULL && view->pursuit_location.type == _pursuit_location_position)
		{
			ai_point_get_position(&view->pursuit_location.position, &evaluation_context.specific_target_point);
			short cluster_index;
			if (view->pursuit_location.position.reference_frame == NONE)
			{
				cluster_index = view->pursuit_location.cluster_index;
			}
			else
			{
				cluster_index = ai_scenario_find_cluster_index(global_structure_bsp_get(), &evaluation_context.specific_target_point);
			}
			evaluation_context.specific_target_enable = true;
			evaluation_context.specific_target_pathfinding_point = view->pursuit_location.position;
			evaluation_context.specific_target_sector_index = view->pursuit_location.sector_index;
			evaluation_context.specific_target_cluster_index = cluster_index;
			current_distance_to_target = ai_distance3d(&view->pursuit_location.position, &actor->input.position.body_position);
		}
		else
		{
			evaluation_context.find_path_direction_from_actor = false;
			current_distance_to_target = pref->distance;
		}

		character_search_properties *search_properties = character_definition_search_multi_properties_get(actor_index);
		if (search_properties != NULL)
		{
			evaluation_context.target_distance_min = (long)MIN(search_properties->uncover_distance_min, current_distance_to_target);
			evaluation_context.target_distance_max = (long)search_properties->uncover_distance_max;
		}
		else
		{
			evaluation_context.target_distance_min = 0;
			evaluation_context.target_distance_max = 100;
		}

		evaluation_context.attractor_enable = true;
		evaluation_context.attractor_weight = 2.0f;
		evaluation_context.attractor_radius = (real)evaluation_context.target_distance_min;
		evaluation_context.attractor_no_avoid = true;
		evaluation_context.allow_perch = engage_properties != NULL && TEST_BIT(engage_properties->flags, _character_engage_perch_bit);
		evaluation_context.corner_markers = dynamic_cover_points_found ? markers : NULL;
		if (state_data->uncover_distance_bounds != 0.0f)
		{
			evaluation_context.maximum_search_range = state_data->uncover_distance_bounds;
		}
		if (actor->control.path.path.valid && !actor_path_finished(actor_index) && !fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
		{
			evaluation_context.former_position_valid = true;
			evaluation_context.former_position_index = actor->firing_positions.current_position_index;
		}

		c_path_state path_state;
		bool area_path_valid;
		new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, &runtime_firing_position, &previous_owner, path_state.m_path_state, &area_path_valid);
		if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE) && runtime_firing_position.line_of_sight <= _ai_line_of_sight_occluded)
		{
			firing_position_definition *fp_def = firing_position_ref_get_definition(new_firing_position_index);
			bool moved_to_cover = false;
			bool move_failed = false;
			if (runtime_firing_position.cornering_type != _action_corner_none && !sector_index_null(fp_def->sector_index))
			{
				moved_to_cover = actor_move_to_cover_point(
					actor_index,
					new_firing_position_index,
					&runtime_firing_position,
					dynamic_cover_points_found ? markers : NULL,
					true,
					&state_data->cover_point,
					&state_data->cover_alignment,
					&state_data->cornering_type,
					&move_failed);
				if (moved_to_cover)
				{
					state_data->attach_to_cover = true;
					state_data->attempted_cover_attach = false;
				}
				else if (move_failed)
				{
					new_firing_position_index = FP_REF_NONE;
				}
			}
			if (!move_failed && !moved_to_cover)
			{
				new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, path_state.m_path_state, area_path_valid);
			}
			if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				state->uncover.started = true;
				actor->control.path.destination_orders.keep_moving = true;
			}
			else
			{
				state->uncover.finished = true;
				global_behavior_list[_uncover_behavior]->disallowed = g_action_selection_nonce;
			}
		}
		else
		{
			state->uncover.finished = true;
			global_behavior_list[_uncover_behavior]->disallowed = g_action_selection_nonce;
		}
	}
	return result;
}

void action_uncover_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	uncover_state_data *data = &state->uncover;
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			if (!data->finished)
			{
				data->finished = data->started && actor_path_finished(actor_index);
				if (data->finished && data->attach_to_cover && data->cornering_type != _action_corner_none && !data->attempted_cover_attach)
				{
					actor_moving_attempt_wall_open_attach(actor_index, (short)data->cornering_type, &data->cover_point, &data->cover_alignment, true);
					data->attempted_cover_attach = true;
					data->finished = false;
				}
				if (!data->finished && view->pursuit_location.type == _pursuit_location_target && pref_inspected_orphan(pref))
				{
					actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
					data->finished = true;
				}
			}
		}
		else
		{
			data->finished = true;
		}
	}
	else
	{
		data->finished = true;
	}
}

void action_uncover_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		uncover_state_data *data = &state->uncover;
		match_assert(BEHAVIOR_UNCOVER_INL, 0x162, view);
		actor->orders.combat.raise_weapon = true;
		if (view->line_of_sight != _ai_line_of_sight_from_cover)
		{
			data->line_of_sight_ticks = (short)game_seconds_integer_to_ticks(1);
		}
		else if (data->line_of_sight_ticks > 0)
		{
			data->line_of_sight_ticks--;
		}

		if (!actor_path_executing(actor_index) || actor_path_distance_remaining(actor_index) < 2.0f || data->line_of_sight_ticks > 0)
		{
			if (view->pursuit_location.type == _pursuit_location_target)
			{
				actor->orders.look.aim_type = _aim_type_facing_fixed;
				actor->orders.look.aim_direction.type = _direction_specification_target;
			}
			else if (view->pursuit_location.type == _pursuit_location_position)
			{
				real_point3d world_point;
				ai_point_get_position(&view->pursuit_location.position, &world_point);
				actor->orders.look.aim_type = _aim_type_facing_fixed;
				actor->orders.look.aim_direction.type = _direction_specification_point;
				actor->orders.look.aim_direction.point = world_point;
			}
		}
		else
		{
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_movement;
		}

		if (actor->state.flying)
		{
			actor->orders.move.smart_boost = true;
		}
		{
			character_search_properties *search_properties = character_definition_search_multi_properties_get(actor_index);
			if (search_properties != NULL && TEST_BIT(search_properties->flags, _character_search_walk_on_pursuit_bit) && view != NULL && actor->state.combat_status <= _actor_combat_status_active)
			{
				actor->orders.move.walk = true;
			}
		}
	}
}

short behavior_uncover_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	if (data->uncover.finished)
	{
		result = k_behavior_return_none;
	}
	return result;
}

/* ---------- behavior_vehicle */

long vehicle_get_ultimate_parent(long vehicle_index)
{
	long result_vehicle_index = NONE;
	while (vehicle_index != NONE)
	{
		object_datum *object = object_get(vehicle_index);
		if (object->object.object_identifier.get_type() == _object_type_vehicle)
		{
			result_vehicle_index = vehicle_index;
			vehicle_index = object->object.parent_object_index;
		}
		else
		{
			break;
		}
	}
	return result_vehicle_index;
}

bool unit_seat_allowed(long actor_index, long vehicle_index, short seat_index, bool scripted)
{
	bool allowed = false;
	if (!unit_seat_filled(vehicle_index, seat_index) && !unit_seat_disallowed(actor_index, vehicle_index, seat_index, scripted))
	{
		actor_datum *actor = actor_get(actor_index);
		if (actor->meta.unit_index != NONE && unit_has_animation_to_enter_seat(actor->meta.unit_index, vehicle_index, seat_index))
		{
			allowed = true;
		}
	}
	return allowed;
}

static bool unit_seat_disallowed(long actor_index, long vehicle_index, short seat_index, bool scripted)
{
	bool seat_disallowed = false;
	actor_datum *actor = actor_get(actor_index);
	if (object_get_type(vehicle_index) == _object_type_vehicle)
	{
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		if (seat_index >= 0 && seat_index < 32)
		{
			seat_disallowed = TEST_BIT(vehicle->vehicle.disallowed_seats, seat_index) ||
				(!scripted && TEST_BIT(vehicle->vehicle.reserved_seats, seat_index));
		}
	}
	if (!seat_disallowed && !game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
	{
		for (short i = 0; i < NUMBER_OF_AI_PLAYERS; i++)
		{
			ai_player_state *ai_player = &g_ai_players[i];
			if (ai_player->player_index != NONE &&
				ai_player->recent_vehicle_index == vehicle_index &&
				ai_player->recent_seat_index == seat_index &&
				ai_player->recent_vehicle_ticks > 0)
			{
				seat_disallowed = true;
				break;
			}
		}
	}
	if (!seat_disallowed &&
		actor->memory.recent_vehicle_disallow_ticks > 0 &&
		actor->memory.recent_vehicle_index == vehicle_index &&
		actor->memory.recent_seat_index == seat_index)
	{
		seat_disallowed = true;
	}
	return seat_disallowed;
}

long vehicle_player_occupant(long vehicle_index, long *player_unit_index)
{
	long player_index = NONE;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	if (player_unit_index != NULL)
	{
		*player_unit_index = NONE;
	}
	long child_object_index = vehicle->object.first_child_object_index;
	while (child_object_index != NONE)
	{
		object_datum *object = object_get(child_object_index);
		if (object->object.object_identifier.get_type() == _object_type_biped)
		{
			unit_datum *unit = (unit_datum *)object;
			if (unit->unit.player_index != NONE)
			{
				player_index = unit->unit.player_index;
				if (player_unit_index != NULL)
				{
					*player_unit_index = child_object_index;
				}
				break;
			}
		}
		child_object_index = object->object.next_object_index;
	}
	return player_index;
}

short vehicle_engage_patrol_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	if (vehicle_wants_to_move_at_all_costs(actor_index) && behavior_patrol_get_desire(actor_index) > _desire_none)
	{
		result = _patrol_behavior;
	}
	return result;
}

static bool vehicle_wants_to_move_at_all_costs(long actor_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->state.combat_status >= _actor_combat_status_active)
	{
		result = true;
	}
	else
	{
		c_multi_unit_passenger_iterator passenger_iterator;
		passenger_iterator.begin(actor->input.root_vehicle_index);
		while (passenger_iterator.next())
		{
			unit_datum *passenger_unit = unit_get(passenger_iterator.m_passenger_unit_index);
			if (passenger_unit->unit.player_index != NONE)
			{
				result = true;
				break;
			}
		}
	}
	return result;
}

short vehicle_engage_wander_get_impulse(long actor_index, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	if (vehicle_wants_to_move_at_all_costs(actor_index) && behavior_wander_get_desire(actor_index) > _desire_none)
	{
		result = _wander_behavior;
	}
	return result;
}

short vehicle_turtle_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
	bool crouch = actor->control.crouching;
	if (vehicle_properties != NULL && actor->target.target_prop_index != NONE)
	{
		if (actor->control.crouching)
		{
			if (game_ticks_to_seconds((real)(game_time_get() - actor->memory.vehicle_turtling_time)) < vehicle_properties->turtling_min_time)
			{
				crouch = true;
			}
			else if (game_ticks_to_seconds((real)(game_time_get() - actor->memory.vehicle_turtling_time)) > vehicle_properties->turtling_timeout)
			{
				crouch = false;
			}
			else
			{
				character_weapon_properties *weapon_properties = actor_weapon_properties_get(actor_index);
				if (weapon_properties != NULL)
				{
					prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
					if (pref->distance > weapon_properties->minimum_firing_range)
					{
						crouch = false;
					}
				}
			}
		}
		else if (vehicle->object.recent_body_damage > vehicle_properties->turtling_recent_damage_threshold)
		{
			crouch = true;
			actor->memory.vehicle_turtling_time = game_time_get();
		}
	}
	else
	{
		crouch = false;
	}
	actor->orders.move.moving_crouch = crouch;
	actor->orders.move.stationary_crouch = crouch;
	return k_behavior_return_none;
}

short vehicle_entry_get_impulse(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_none;
	if (!actor->state.disallow_vehicle_use && !actor->state.berserk && actor->commands.first_command_script_index == NONE)
	{
		long best_vehicle = NONE;
		real minimum_range = k_real_max;
		real maximum_range = k_real_max;
		real best_vehicle_distance_sq = k_real_max;
		c_data_iterator<player_datum> player_iterator;
		player_iterator.begin(player_data);
		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();
			if (player->unit_index != NONE)
			{
				unit_datum *player_unit = unit_get(player->unit_index);
				if (player_unit->unit.parent_seat_index != NONE && !game_team_is_enemy(player_unit->unit.team_index, actor->meta.team_index))
				{
					long vehicle_index = vehicle_get_ultimate_parent(player_unit->object.parent_object_index);
					vehicle_datum *vehicle = vehicle_try_and_get(vehicle_index);
					if (vehicle != NULL && vehicle_seats_available(actor_index, vehicle_index))
					{
						real squad_factor = (vehicle->vehicle.squad_index == actor->meta.squad_index) ? 2.0f : 1.0f;
						if (vehicle_desirable(actor_index, vehicle_index, false, squad_factor * 10.0f, squad_factor * 12.0f, false))
						{
							real_point3d vehicle_position;
							object_get_origin(vehicle_index, &vehicle_position);
							best_vehicle = vehicle_index;
							/* an original bug: the distance is never compared, so the last vehicle is taken and not the closest */
							best_vehicle_distance_sq = distance_squared3d(&actor->input.position.body_position, &vehicle_position);
							minimum_range = 10.0f;
							maximum_range = 12.0f;
						}
					}
				}
			}
		}
		if (best_vehicle != NONE)
		{
			bool already_entering = false;
			long prop_ref_index = prop_ref_get_by_object_index(actor_index, best_vehicle, true);
			if (prop_ref_index != NONE)
			{
				if (prop_ref_get(prop_ref_index)->status < _prop_status_acknowledged)
				{
					prop_acknowledge(actor_index, prop_ref_index, 3);
				}
			}
			short layer = actor_executing_layer(actor_index, _vehicle_behavior);
			if (layer != NONE)
			{
				behavior_state *bstate = &actor->state.behavior_states[layer];
				if (vehicle_get_ultimate_parent(bstate->joint.vehicle.vehicle_index) == best_vehicle)
				{
					already_entering = true;
				}
			}
			if (!already_entering)
			{
				behavior_vehicle_setup_impromptu(best_vehicle, minimum_range, maximum_range, &state->joint.vehicle);
				result = _vehicle_behavior;
			}
		}
	}
	return result;
}

static bool vehicle_seats_available(long actor_index, long vehicle_index)
{
	bool available = false;
	actor_datum *actor = actor_get(actor_index);
	unit_seat_source seat_list[k_maximum_vehicle_seat_sources];
	short num_seats = 0;
	long previous_vehicle_index = NONE;
	num_seats = unit_get_all_seats(vehicle_index, seat_list, k_maximum_vehicle_seat_sources);
	for (short i = 0; i < num_seats; i++)
	{
		unit_seat const *seat = seat_list[i].seat;
		if (seat_list[i].unit_index != previous_vehicle_index)
		{
			vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(seat_list[i].unit_index, _object_mask_unit);
			if (vehicle->object.object_identifier.get_type() == _object_type_vehicle && vehicle->vehicle.reserved_seats != 0)
			{
				available = false;
				break;
			}
			previous_vehicle_index = seat_list[i].unit_index;
		}
		if (!seat->flags.test(_unit_seat_boarding_bit))
		{
			long occupant = unit_seat_get_occupant(seat_list[i].unit_index, seat_list[i].seat_index);
			if (occupant != NONE)
			{
				unit_datum *occupant_unit = unit_get(occupant);
				if (occupant_unit->unit.team_index != actor->meta.team_index && game_team_is_enemy(occupant_unit->unit.team_index, actor->meta.team_index))
				{
					available = false;
					break;
				}
			}
			else if (!unit_seat_disallowed(actor_index, seat_list[i].unit_index, seat_list[i].seat_index, false) &&
				unit_has_animation_to_enter_seat(actor->meta.unit_index, seat_list[i].unit_index, seat_list[i].seat_index))
			{
				available = true;
			}
		}
	}
	return available;
}

short vehicle_reentry_get_impulse(long actor_index, behavior_state *state)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	if (!actor->state.disallow_vehicle_use &&
		!actor->state.berserk &&
		actor->commands.first_command_script_index == NONE &&
		actor->memory.recent_vehicle_index != NONE &&
		actor->memory.recent_vehicle_flipped &&
		!vehicle_is_flipped(actor->memory.recent_vehicle_index))
	{
		vehicle_datum *vehicle = vehicle_get(actor->memory.recent_vehicle_index);
		if (vehicle->vehicle.on_ground_ticks > 0 &&
			vehicle_desirable(actor_index, actor->memory.recent_vehicle_index, false, 20.0f, 24.0f, false))
		{
			long prop_ref_index = prop_ref_get_by_object_index(actor_index, actor->memory.recent_vehicle_index, true);
			if (prop_ref_index != NONE)
			{
				if (prop_ref_get(prop_ref_index)->status < _prop_status_acknowledged)
				{
					prop_acknowledge(actor_index, prop_ref_index, 3);
				}
			}
			behavior_vehicle_setup_impromptu(actor->memory.recent_vehicle_index, 20.0f, 24.0f, &state->joint.vehicle);
			result = _vehicle_behavior;
		}
	}
	return result;
}

short vehicle_entry_engage_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_none;
	static profile_section profile_section_ai_behavior_vehicle_entry = { "ai_behavior_vehicle_entry", NONE, true };
	if (!actor->state.disallow_vehicle_use &&
		!actor->state.berserk &&
		actor->meta.pathfinding_timeslice &&
		actor->commands.first_command_script_index == NONE &&
		actor_pathfinding_available(actor_index) &&
		actor->target.target_prop_index != NONE)
	{
		long best_vehicle = NONE;
		real best_vehicle_distance = 10.0f;
		real minimum_range;
		real maximum_range;
		actor_prop_ref_iterator iterator;
		prop_ref_datum *pref;
		prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
		character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
		profile_enter(profile_section_ai_behavior_vehicle_entry);
		actor_prop_ref_iterator_new(&iterator, actor_index);
		actor_find_pathfinding_location(actor_index);
		if (movement_properties != NULL && actor->input.pathfinding_sector_index != NONE && actor->input.pathfinding_location_valid)
		{
			c_path_state path_state;
			bool path_built = false;
			while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL)
			{
				if (pref->type == _prop_type_vehicle && pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
				{
					vehicle_datum *vehicle = vehicle_get(pref->object_index);
					struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
					if (!vehicle->object.damage_flags.test(_object_dead_bit) &&
						!vehicle_definition->vehicle.flags.test(_vehicle_noncombat_bit) &&
						vehicle->vehicle.squad_index != NONE &&
						vehicle_seats_available(actor_index, pref->object_index) &&
						(vehicle_definition->vehicle.type != _vehicle_type_turret || vehicle_turret_valid_angle(actor_index, pref->object_index, actor->target.target_prop_index)))
					{
						real squad_factor = (vehicle->vehicle.squad_index == actor->meta.squad_index) ? 0.75f : 1.2f;
						real turret_factor = (vehicle_definition->vehicle.type == _vehicle_type_turret) ? 1.5f : 1.0f;
						real combat_status_factor = 1.0f;
						if (actor->state.combat_status >= _actor_combat_status_clear_los)
						{
							combat_status_factor = 1.5f;
						}
						else if (actor->state.combat_status < _actor_combat_status_certain)
						{
							combat_status_factor = 0.75f;
						}
						real distance = pref->distance * squad_factor * turret_factor * combat_status_factor;
						if (distance < best_vehicle_distance)
						{
							struct prop_state *prop_state = prop_state_get(pref);
							prop_find_pathfinding_location(iterator.index);
							if (prop_state->pathfinding_sector_index != NONE)
							{
								if (!path_built)
								{
									struct prop_state *target_prop_state = prop_state_get(target);
									path_input input;
									path_input_new(&input, movement_properties->pathfinding_radius, true, NONE, 0.0f);
									path_input_set_start(&input, &actor->input.pathfinding_point, actor->input.pathfinding_sector_index);
									path_input_set_search_bounds(&input, 15.0f);
									path_input_set_attractor(&input, &target_prop_state->body_position, 1.0f, target->object_index, 0.0f, false);
									special_movement special_movement;
									actor_special_movement_new(actor_index, &special_movement);
									path_state_new(&input, path_state.m_path_state, NULL, NULL, &special_movement);
									path_state_find(path_state.m_path_state);
									path_built = true;
								}
								real path_distance;
								real closest_approach_to_target;
								path_state_estimated_distance(path_state.m_path_state, &prop_state->pathfinding_point, prop_state->pathfinding_sector_index, &path_distance, &closest_approach_to_target, NULL);
								if (path_distance < 15.0f && closest_approach_to_target > 0.5f * target->distance)
								{
									best_vehicle = pref->object_index;
									best_vehicle_distance = distance;
									minimum_range = squad_factor * 13.0f;
									maximum_range = squad_factor * 16.0f;
								}
							}
						}
					}
				}
			}
			if (best_vehicle != NONE)
			{
				if (vehicle_is_flipped(best_vehicle))
				{
					new_data->joint.vehicle_flip.vehicle_index = best_vehicle;
					SET_BIT(new_data->joint.vehicle_flip.flags, _vehicle_flip_has_vehicle_bit, true);
					result = _vehicle_flip_behavior;
				}
				else
				{
					behavior_vehicle_setup_impromptu(best_vehicle, minimum_range, maximum_range, &new_data->joint.vehicle);
					result = _vehicle_behavior;
				}
			}
		}
		profile_exit(profile_section_ai_behavior_vehicle_entry);
	}
	return result;
}

static bool vehicle_turret_valid_angle(long actor_index, long vehicle_index, long prop_ref_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
	bool valid = false;
	if (prop_ref_index != NONE && match_assert_return(BEHAVIOR_VEHICLE_INL, 0x149, vehicle_definition)->vehicle.type == _vehicle_type_turret && vehicle->object.parent_object_index == NONE)
	{
		if (vehicle_definition->unit.flags.test(_unit_has_circular_aiming_angles_bit))
		{
			valid = true;
		}
		else
		{
			unit_seat *seat = NULL;
			valid = true;
			for (short i = 0; i < vehicle_definition->unit.seats.count; i++)
			{
				unit_seat *candidate = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, i, unit_seat);
				if (candidate->flags.test(_unit_seat_gunner_bit))
				{
					seat = candidate;
				}
			}
			if (seat != NULL)
			{
				prop_ref_datum *pref = prop_ref_get(prop_ref_index);
				prop_state *prop = prop_state_get(pref);
				real_point3d vehicle_position;
				object_get_origin(vehicle_index, &vehicle_position);
				real_vector3d forward;
				real_vector3d target_vector;
				object_get_orientation(vehicle_index, &forward, NULL);
				forward.k = 0.0f;
				if (normalize3d(&forward) > 0.0f)
				{
					vector_from_points3d(&vehicle_position, &prop->body_position, &target_vector);
					target_vector.k = 0.0f;
					if (normalize3d(&target_vector) > 0.0f)
					{
						real angle = signed_angle_between_vectors2d((real_vector2d *)&forward, (real_vector2d *)&target_vector);
						if (angle <= seat->yaw_minimum || angle > seat->yaw_maximum)
						{
							valid = false;
						}
					}
				}
			}
		}
	}
	return valid;
}

void behavior_vehicle_setup_impromptu(long vehicle_index, real attempt_distance, real continue_distance, vehicle_state_data *data)
{
	data->seat_index = NONE;
	data->attempt_distance = attempt_distance;
	data->continue_distance = continue_distance;
	data->vehicle_index = vehicle_index;
	SET_BIT(data->flags, _vehicle_state_impromptu_bit, true);
	SET_BIT(data->flags, _vehicle_state_initialized_bit, true);
	SET_BIT(data->flags, _vehicle_state_find_new_seat_bit, true);
}

void behavior_vehicle_setup_specific(long vehicle_index, short seat_index, real attempt_distance, real continue_distance, vehicle_state_data *data)
{
	data->seat_index = seat_index;
	data->attempt_distance = attempt_distance;
	data->continue_distance = continue_distance;
	data->vehicle_index = vehicle_index;
	SET_BIT(data->flags, _vehicle_state_impromptu_bit, false);
	SET_BIT(data->flags, _vehicle_state_initialized_bit, true);
	SET_BIT(data->flags, _vehicle_state_find_new_seat_bit, true);
}

void behavior_vehicle_setup_scripted(long vehicle_index, short seat_index, vehicle_state_data *data)
{
	data->seat_index = seat_index;
	data->attempt_distance = k_real_max;
	data->continue_distance = k_real_max;
	data->vehicle_index = vehicle_index;
	SET_BIT(data->flags, _vehicle_state_impromptu_bit, false);
	SET_BIT(data->flags, _vehicle_state_initialized_bit, true);
	SET_BIT(data->flags, _vehicle_state_find_new_seat_bit, false);
	SET_BIT(data->flags, _vehicle_state_scripted_bit, true);
}

short behavior_vehicle_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short desire = _desire_none;
	if (actor->commands.first_command_script_index == NONE)
	{
		joint_invitation_iterator iterator;
		joint_invitation_iterator_new(actor_index, _vehicle_behavior, &iterator);
		invitation_data *invitation;
		while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
		{
			joint_state_datum *jdata = joint_state_get(actor->state.invitation[iterator.invitation_index].jindex);
			if (!jdata->vehicle.scripted)
			{
				if (actor->input.root_vehicle_index != NONE)
				{
					if (actor->input.driver && actor->input.root_vehicle_index == jdata->vehicle.vehicle_index)
					{
						desire = _desire_important;
					}
				}
				else if (actor->situation.highest_prop_class < _prop_class_attacking_enemy)
				{
					desire = _desire_important;
				}
			}
		}
	}
	return desire;
}

long behavior_vehicle_activate(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	joint_invitation_iterator iterator;
	invitation_data *invitation;
	vehicle_state_data *data = &state->joint.vehicle;
	long jindex = NONE;
	joint_state_datum *jdata = NULL;
	bool valid = false;
	unit_datum *unit = unit_get(actor->meta.unit_index);
	if (unit->object.parent_object_index != NONE)
	{
		valid = false;
	}
	else
	{
		joint_invitation_iterator_new(actor_index, _vehicle_behavior, &iterator);
		while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
		{
			joint_state_datum *invited_jdata = joint_state_get(invitation->jindex);
			bool accept = false;
			bool same_vehicle = TEST_BIT(data->flags, _vehicle_state_initialized_bit) &&
				object_get_root_object(invited_jdata->vehicle.vehicle_index) == object_get_root_object(data->vehicle_index);
			if (invited_jdata->vehicle.scripted)
			{
				if (TEST_BIT(data->flags, _vehicle_state_scripted_bit) && same_vehicle)
				{
					accept = true;
				}
			}
			else if (!TEST_BIT(data->flags, _vehicle_state_initialized_bit) || same_vehicle)
			{
				accept = true;
			}
			if (accept)
			{
				if (joint_accept(actor_index, iterator.invitation_index, state))
				{
					jindex = invitation->jindex;
					break;
				}
			}
			else
			{
				joint_decline(actor_index, iterator.invitation_index);
			}
		}
		if (jindex == NONE)
		{
			jindex = joint_new(actor_index, state);
		}
		if (jindex == NONE)
		{
			// No joint was available. Leave the behavior inactive.
		}
		else
		{
			jdata = joint_state_get(jindex);
			if (state->joint.initiator)
			{
				if (TEST_BIT(data->flags, _vehicle_state_initialized_bit))
				{
					jdata->vehicle.vehicle_index = vehicle_get_ultimate_parent(data->vehicle_index);
					jdata->vehicle.scripted = TEST_BIT(data->flags, _vehicle_state_scripted_bit);
					if (actor->input.root_vehicle_index == data->vehicle_index)
					{
						unit_datum *current_unit = unit_get(actor->meta.unit_index);
						data->seat_index = current_unit->unit.parent_seat_index;
					}
				}
#ifdef DEBUG
				else
				{
					error(_error_silent, "AI ERROR: Tried to initiate vehicle behavior without initialized data!");
					if (ai_debug.naimad_spew)
					{
						match_assert(BEHAVIOR_VEHICLE_INL, 1110, false);
					}
				}
#endif
			}
			else if (!TEST_BIT(data->flags, _vehicle_state_initialized_bit))
			{
				behavior_vehicle_setup_impromptu(jdata->vehicle.vehicle_index, 11.0f, 14.0f, &state->joint.vehicle);
			}
			if (!TEST_BIT(data->flags, _vehicle_state_initialized_bit) || data->vehicle_index == NONE || jdata->vehicle.vehicle_index == NONE)
			{
				valid = false;
			}
			else if (vehicle_desirable(actor_index, data->vehicle_index, TEST_BIT(data->flags, _vehicle_state_scripted_bit), data->attempt_distance, data->continue_distance, false))
			{
				if (actor_has_scary_weapon(actor_index) && actor_has_ranged_weapon(actor_index))
				{
					data->seat_index = NONE;
					jdata->vehicle.last_seat_needs_weapon = true;
					valid = true;
				}
				else if (behavior_vehicle_update_seat(actor_index, data, jdata, NULL, true) &&
					data->vehicle_index != NONE &&
					data->seat_index != NONE)
				{
					unit_datum *vehicle = unit_get(data->vehicle_index);
					unit_definition *vehicle_unit_definition = unit_definition_get(vehicle->definition_index);
					match_assert(BEHAVIOR_VEHICLE_INL, 0x485, vehicle_unit_definition);
					unit_seat *vehicle_seat = TAG_BLOCK_GET_ELEMENT(&vehicle_unit_definition->unit.seats, data->seat_index, unit_seat);
					if (actor->input.root_vehicle_index == NONE)
					{
						if (vehicle_seat->flags.test(_unit_seat_driver_bit))
						{
							actor_say(_dialogue_vehicle_entry_start_driver, actor_index, data->vehicle_index, NONE, NULL);
						}
						else if (vehicle_seat->flags.test(_unit_seat_gunner_bit))
						{
							actor_say(_dialogue_vehicle_entry_start_gun, actor_index, data->vehicle_index, NONE, NULL);
						}
						else
						{
							actor_say(_dialogue_vehicle_entry_start_passenger, actor_index, data->vehicle_index, NONE, NULL);
						}
						vehicle_ai_reserve_seat(data->vehicle_index, data->seat_index, true);
					}
					valid = true;
				}
				else
				{
					valid = false;
				}
			}
		}
	}
	if (valid)
	{
		match_assert(BEHAVIOR_VEHICLE_INL, 1194, jindex != NONE);
		actor_path_clear(actor_index);
		state->joint.vehicle.ticks = 0;
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, state);
		jindex = NONE;
	}
	return jindex;
}

static bool behavior_vehicle_update_seat(
	long actor_index,
	vehicle_state_data *data,
	joint_state_datum *jdata,
	seat_entry_info *info,
	bool initial)
{
	bool success = false;
	bool find_new_seat = false;
	if (data->seat_index != NONE)
	{
		if (vehicle_evaluate_seat(actor_index, data->vehicle_index, data->seat_index, false, !initial, false, info))
		{
			success = true;
		}
		else
		{
			vehicle_ai_reserve_seat(data->vehicle_index, data->seat_index, false);
			find_new_seat = TEST_BIT(data->flags, _vehicle_state_find_new_seat_bit);
			data->seat_index = NONE;
			data->vehicle_index = NONE;
		}
	}
	else
	{
		find_new_seat = true;
	}
	if (data->seat_index == NONE && find_new_seat)
	{
		unit_seat_source seats[k_maximum_vehicle_seat_sources];
		long new_vehicle_index;
		short seat_count = unit_get_all_seats(jdata->vehicle.vehicle_index, seats, k_maximum_vehicle_seat_sources);
		bool must_leave_last_seat = jdata->vehicle.last_seat_needs_weapon &&
			(!actor_has_scary_weapon(actor_index) || !actor_has_ranged_weapon(actor_index));
		data->seat_index = vehicle_find_impromptu_seat(
			actor_index,
			jdata->vehicle.vehicle_index,
			seats,
			seat_count,
			must_leave_last_seat,
			&new_vehicle_index,
			info);
		if (data->seat_index != NONE && new_vehicle_index != NONE)
		{
			data->vehicle_index = new_vehicle_index;
			success = true;
		}
	}
	return success;
}

bool behavior_vehicle_perform(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_state_data *state_data = &state->joint.vehicle;
	bool success = true;
	if (state_data->vehicle_index == NONE || jdata->vehicle.vehicle_index == NONE)
	{
		success = false;
	}
	else if (actor->input.root_vehicle_index != NONE)
	{
	}
	else if (!TEST_BIT(state_data->flags, _vehicle_state_started_entry_bit) && (jdata->status > _joint_status_pending || joint_num_undecided(jdata) == 0))
	{
		if (actor->control.stuck ||
			!friendly_vehicle(actor_index, jdata->vehicle.vehicle_index) ||
			!vehicle_desirable(actor_index, jdata->vehicle.vehicle_index, !TEST_BIT(state_data->flags, _vehicle_state_impromptu_bit), state_data->attempt_distance, state_data->continue_distance, true))
		{
			success = false;
		}
		else
		{
			seat_entry_info info;
			if (behavior_vehicle_update_seat(actor_index, state_data, jdata, &info, false))
			{
				vehicle_ai_reserve_seat(state_data->vehicle_index, state_data->seat_index, true);
				state_data->destination_facing = info.entry_facing;
				if (info.could_fake)
				{
					state_data->fake_entry_ticks += 1;
					if (game_ticks_to_seconds((real)state_data->fake_entry_ticks) >= 1.0f)
					{
						info.within_range = info.correct_facing = true;
					}
				}
				else
				{
					state_data->fake_entry_ticks = 0;
				}
				if (info.within_range && info.correct_facing)
				{
					unit_action_request request;
					request.type = _unit_action_vehicle_enter;
					request.vehicle_enter.vehicle_index = state_data->vehicle_index;
					request.vehicle_enter.seat_index = state_data->seat_index;
					request.vehicle_enter.immediate = false;
					request.vehicle_enter.force_entry = false;
					success = unit_action_submit(actor->meta.unit_index, &request);
				}
				else if (info.within_range)
				{
					actor_path_clear(actor_index);
				}
				else if (actor->meta.pathfinding_timeslice)
				{
					bool modified;
					ai_point3d destination_point;
					long sector_index;
					if (vehicle_find_destination(actor_index, state_data->vehicle_index, &info.entry_point, &destination_point, &sector_index, &modified, false))
					{
						success = actor_move_to_point(actor_index, &destination_point, sector_index, modified ? NONE : state_data->vehicle_index, false);
					}
					if (success)
					{
						state_data->pathfinding_failures = 0;
					}
					else
					{
						short failure_tolerance = TEST_BIT(state_data->flags, _vehicle_state_impromptu_bit) ? 5 : 50;
						state_data->pathfinding_failures += 1;
						if (state_data->pathfinding_failures > failure_tolerance)
						{
							success = false;
							actor_relinquish_pathfinding_timeslice(actor_index);
						}
						else
						{
							success = true;
						}
					}
				}
				if (actor_path_executing(actor_index))
				{
					SET_BIT(state_data->flags, _vehicle_state_lock_facing_bit, actor_path_distance_remaining(actor_index) < 1.0f);
				}
				else
				{
					SET_BIT(state_data->flags, _vehicle_state_lock_facing_bit, distance_squared3d(&actor->input.position.body_position, &info.entry_point) < 1.0f);
				}
			}
			else
			{
				success = false;
			}
		}
	}
	return success;
}

static bool friendly_vehicle(long actor_index, long vehicle_index)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	bool vehicle_is_friendly = true;
	long child_index = vehicle->object.first_child_object_index;
	while (child_index != NONE)
	{
		object_datum *object = object_get(child_index);
		if (object->object.object_identifier.get_type() == _object_type_biped)
		{
			unit_datum *unit = (unit_datum *)object;
			if (unit->unit.parent_seat_index != NONE)
			{
				short team = 0;
				if (unit->unit.actor_index != NONE)
				{
					actor_datum *occupant = actor_get(unit->unit.actor_index);
					team = occupant->meta.team_index;
				}
				else if (unit->unit.player_index != NONE)
				{
					player_datum *player = player_get(unit->unit.player_index);
					team = player->configuration.team_index;
				}
				vehicle_is_friendly = !game_team_is_enemy(team, actor->meta.team_index);
				if (!vehicle_is_friendly)
				{
					break;
				}
			}
		}
		child_index = object->object.next_object_index;
	}
	return vehicle_is_friendly;
}

void behavior_vehicle_update(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
}

void behavior_vehicle_control(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_state_data *data = &state->joint.vehicle;
	if (actor->input.root_vehicle_index != NONE)
	{
	}
	else if (TEST_BIT(data->flags, _vehicle_state_lock_facing_bit))
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_vector;
		actor->orders.look.aim_direction.vector = data->destination_facing;
		actor->orders.move.move_face_exactly = true;
	}
	else if (actor->state.combat_status >= _actor_combat_status_visible)
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
		actor->orders.combat.shoot_at_target = true;
	}
	else if (actor_path_has_path(actor_index))
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_movement;
	}
	actor->orders.move.override_movement_type = _string_id_combat;
}

static bool vehicle_desirable(long actor_index, long vehicle_index, bool scripted_request, real attempt_start_distance, real attempt_continue_distance, bool already_attempting_entry)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *vehicle = unit_get(vehicle_index);
	bool desirable = false;
	if (vehicle->object.damage_flags.test(_object_dead_bit))
	{
		desirable = false;
	}
	else if (scripted_request)
	{
		desirable = true;
	}
	else if (vehicle->object.body_vitality < 0.1f)
	{
		desirable = false;
	}
	else
	{
		/* the two distances are the wrong way round: a bug of the original */
		real distance = already_attempting_entry ? attempt_start_distance : attempt_continue_distance;
		real_point3d vehicle_origin;
		object_get_origin(vehicle_index, &vehicle_origin);
		if (distance_squared3d(&actor->input.position.body_position, &vehicle_origin) < SQR(distance))
		{
			desirable = true;
			if (!already_attempting_entry && magnitude_squared3d(&vehicle->object.translational_velocity) > 0.25f)
			{
				desirable = false;
			}
		}
	}
	if (vehicle->object.up.k < 0.5f)
	{
		desirable = false;
	}
	return desirable;
}

bool vehicle_evaluate_seat(
	long actor_index,
	long vehicle_index,
	short seat_index,
	bool allow_any_seat,
	bool scripted,
	bool airborne,
	seat_entry_info *out_info)
{
	actor_datum *actor = actor_get(actor_index);
	bool valid = false;
	if (unit_seat_allowed(actor_index, vehicle_index, seat_index, scripted))
	{
		real_point3d seat_entry_point;
		real_point3d seat_point;
		real_vector3d seat_entry_facing;
		string_id anim = unit_get_best_seat_entrance_animation(actor->meta.unit_index, vehicle_index, seat_index, &seat_point, &seat_entry_point);
		if (anim != NONE)
		{
			bool within_range;
			bool correct_facing;
			bool could_fake;
			real weight = 0.0f;
			valid = true;
			real_point3d origin;
			object_get_origin(vehicle_index, &origin);
			vector_from_points2d((real_point2d *)&seat_entry_point, (real_point2d *)&seat_point, (real_vector2d *)&seat_entry_facing);
			seat_entry_facing.k = 0.0f;
			if (normalize2d((real_vector2d *)&seat_entry_facing) == 0.0f)
			{
				seat_entry_facing = actor->input.facing_vector;
			}
			real distance;
			if (airborne)
			{
				distance = distance3d(&actor->input.position.body_position, &seat_entry_point);
			}
			else
			{
				distance = MIN(distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&seat_entry_point),
					distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&seat_point));
			}
			if (valid)
			{
				unit_datum *vehicle = unit_get(vehicle_index);
				if (vehicle->object.object_identifier.get_type() == _object_type_vehicle && !allow_any_seat)
				{
					struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
					if (unit_seat_is_driver(vehicle_index, seat_index))
					{
						if (vehicle_definition->vehicle.flags.test(_vehicle_ai_driver_enable_bit))
						{
							weight += 50.0f;
						}
						else
						{
							valid = false;
						}
					}
				}
				real facing_dot = dot_product2d((real_vector2d *)&seat_entry_facing, (real_vector2d *)&actor->input.facing_vector);
				within_range = distance < 0.4f;
				correct_facing = facing_dot > 0.6f;
				could_fake = (distance < 1.1f && facing_dot > 0.0f);
				weight += 10.0f / (1.0f + distance);
				if (unit_seat_is_gunner(vehicle_index, seat_index))
				{
					weight += 200.0f;
				}
				if (out_info != NULL)
				{
					out_info->entry_point = seat_entry_point;
					out_info->entry_facing = seat_entry_facing;
					out_info->score = weight;
					out_info->within_range = within_range;
					out_info->correct_facing = correct_facing;
					out_info->could_fake = could_fake;
				}
				/* an original bug: this overwrites the false from above, so actors take the driver seat of vehicles the ai cannot drive */
				valid = true;
			}
		}
	}
	return valid;
}

static bool vehicle_find_destination(
	long actor_index,
	long vehicle_index,
	real_point3d *entry_point,
	ai_point3d *destination_point,
	long *sector_reference,
	bool *modified_out,
	bool airborne)
{
	actor_datum *actor = actor_get(actor_index);
	bool success = false;
	if (modified_out != NULL)
	{
		*modified_out = false;
	}
#ifdef DEBUG
	actor_debug_info *actor_debug = &actor_debug_array[DATUM_INDEX_TO_ABSOLUTE_INDEX(actor_index)];
#endif
	if (!airborne)
	{
		real_point3d modified_destination = *entry_point;
		real_point3d vehicle_center;
		real_vector2d actor_to_vehicle;
		real vehicle_radius;
		object_get_bounding_sphere(vehicle_index, &vehicle_center, &vehicle_radius);
		real_point3d target_point = *entry_point;
		vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&vehicle_center, &actor_to_vehicle);
		real_vector2d actor_to_target_point;
		vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&target_point, &actor_to_target_point);
		real_vector2d target_point_to_vehicle;
		vector_from_points2d((real_point2d *)&target_point, (real_point2d *)&vehicle_center, &target_point_to_vehicle);
#ifdef DEBUG
		actor_debug->vehicle_avoidance_time = game_time_get();
		actor_debug->vehicle_avoidance_point = actor->input.position.body_position;
		actor_debug->vehicle_center = vehicle_center;
		actor_debug->vehicle_radius = vehicle_radius;
		actor_debug->vehicle_intended_entry_point = target_point;
		actor_debug->vehicle_intersect_t = k_real_max;
		actor_debug->vehicle_modified = false;
#endif
		real mag_sq = magnitude_squared2d(&actor_to_target_point);
		if (mag_sq > 0.0f)
		{
			real intersect_t = dot_product2d(&actor_to_target_point, &actor_to_vehicle) / mag_sq;
			bool modified = false;
#ifdef DEBUG
			actor_debug->vehicle_intersect_t = intersect_t;
#endif
			real_vector2d perpendicular;
			if (intersect_t > 0.0f && intersect_t < 1.2f)
			{
				perpendicular2d(&actor_to_target_point, &perpendicular);
				if (dot_product2d(&actor_to_vehicle, &perpendicular) > 0.0f)
				{
					negate_vector2d(&perpendicular, &perpendicular);
				}
				modified = true;
			}
			if (modified && normalize2d(&perpendicular) > 0.0f)
			{
				point_from_line2d((real_point2d *)&vehicle_center, &perpendicular, vehicle_radius * 1.1f, (real_point2d *)&modified_destination);
				real_vector3d actor_to_modified_destination;
				vector_from_points3d(&actor->input.position.body_position, &modified_destination, &actor_to_modified_destination);
				real destination_distance_squared = magnitude_squared3d(&actor_to_modified_destination);
				if (destination_distance_squared > 0.0001f && destination_distance_squared < 4.0f)
				{
					real distance = square_root(destination_distance_squared);
					real_vector3d direction;
					perpendicular2d(&target_point_to_vehicle, (real_vector2d *)&direction);
					if (dot_product2d((real_vector2d *)&direction, (real_vector2d *)&actor_to_modified_destination) < 0.0f)
					{
						negate_vector2d((real_vector2d *)&direction, (real_vector2d *)&direction);
					}
					direction.k = 0.0f;
					if (normalize2d((real_vector2d *)&direction) > 0.0f)
					{
						point_from_line3d(&modified_destination, &direction, 2.0f - distance, &modified_destination);
					}
				}
				if (modified_out != NULL)
				{
					*modified_out = true;
				}
#ifdef DEBUG
				actor_debug->vehicle_modified = true;
				actor_debug->vehicle_modified_point = modified_destination;
#endif
			}
		}
		{
			long sector_index = sector_index_from_point(global_pathfinding_data_get(), &modified_destination, destination_point);
			if (sector_index != NONE)
			{
				success = true;
				if (sector_reference != NULL)
				{
					*sector_reference = sector_index;
				}
			}
		}
	}
	else
	{
		real distance_to_entry = distance2d((real_point2d *)entry_point, (real_point2d *)&actor->input.position.body_position);
		if (distance_to_entry > 2.0f)
		{
			point_from_line3d(entry_point, global_up3d, 1.0f, &destination_point->point);
			destination_point->reference_frame = NONE;
			if (modified_out != NULL)
			{
				*modified_out = true;
			}
		}
		else
		{
			destination_point->point = *entry_point;
			destination_point->reference_frame = NONE;
		}
		success = true;
	}
	return success;
}

static short vehicle_find_impromptu_seat(
	long actor_index,
	long vehicle_index,
	unit_seat_source *seats,
	short seat_count,
	bool must_leave_last_seat,
	long *out_vehicle_index,
	seat_entry_info *out_info)
{
	actor_datum *actor = actor_get(actor_index);
	short best_seat_index = NONE;
	if (actor->input.root_vehicle_index != NONE)
	{
		if (actor->input.root_vehicle_index == vehicle_index && actor->meta.unit_index != NONE)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			if (out_vehicle_index != NULL)
			{
				*out_vehicle_index = unit->object.parent_object_index;
			}
			best_seat_index = unit->unit.parent_seat_index;
			if (out_info != NULL)
			{
				out_info->correct_facing = true;
				out_info->could_fake = true;
				out_info->entry_facing = actor->input.facing_vector;
				out_info->entry_point = actor->input.position.body_position;
				out_info->score = 1.0f;
				out_info->within_range = true;
			}
		}
	}
	else
	{
		long best_vehicle_index = NONE;
		real best_score = 0.0f;
		short valid_seats = 0;
		seat_entry_info best_info;
		for (short i = 0; i < seat_count; i++)
		{
			unit_seat const *seat = seats[i].seat;
			if (!seat->flags.test(_unit_seat_boarding_bit))
			{
				short seat_index = seats[i].seat_index;
				seat_entry_info info;
				if (vehicle_evaluate_seat(actor_index, seats[i].unit_index, seat_index, false, false, false, &info))
				{
					valid_seats++;
					if (info.score > best_score)
					{
						best_vehicle_index = seats[i].unit_index;
						best_seat_index = seat_index;
						best_info = info;
						best_score = info.score;
					}
				}
			}
		}
		if (must_leave_last_seat && valid_seats == 1)
		{
			best_seat_index = NONE;
		}
		if (best_seat_index != NONE)
		{
			if (out_vehicle_index != NULL)
			{
				*out_vehicle_index = best_vehicle_index;
			}
			if (out_info != NULL)
			{
				*out_info = best_info;
			}
		}
	}
	return best_seat_index;
}

short behavior_vehicle_select_actors(
	long actor_index,
	long jindex,
	behavior_state *state,
	ai_information_data *info)
{
	short invited = 0;
	actor_datum *actor = actor_get(actor_index);
	joint_state_datum *joint_state = joint_state_get(jindex);
	short usable_seat_count = 0;
	unit_seat_source seat_sources[k_maximum_vehicle_seat_sources];
	short seat_count = unit_get_all_seats(joint_state->vehicle.vehicle_index, seat_sources, k_maximum_vehicle_seat_sources);
	for (short i = 0; i < seat_count; i++)
	{
		if (!seat_sources[i].seat->flags.test(_unit_seat_boarding_bit))
		{
			usable_seat_count++;
		}
	}
	real_point3d vehicle_position;
	object_get_origin(joint_state->vehicle.vehicle_index, &vehicle_position);
	if (usable_seat_count > 1 && actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, clump);
		actor_datum *other_actor;
		while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (actor != other_actor &&
				(other_actor->input.root_vehicle_index == NONE ||
					(other_actor->input.root_vehicle_index == joint_state->vehicle.vehicle_index && other_actor->input.driver)))
			{
				real distance_squared = distance_squared3d(&vehicle_position, &other_actor->input.position.body_position);
				if (invite_actor(actor_index, iterator.index, jindex, _desire_important, (real)(1.0 / (0.1f + distance_squared))))
				{
					invited++;
				}
			}
		}
	}
	return invited;
}

void vehicle_flush_object(long actor_index, behavior_state *state, long deleted_object_index)
{
	joint_state_datum *jdata = joint_state_get(state->joint.jindex);
	if (state->joint.vehicle.vehicle_index == deleted_object_index || jdata->vehicle.vehicle_index == deleted_object_index)
	{
		state->joint.vehicle.vehicle_index = NONE;
		jdata->vehicle.vehicle_index = NONE;
	}
}

void actor_handle_vehicle_entry(long actor_index, long vehicle_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = actor_get(actor_index);
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		bool actor_is_driver = (vehicle->unit.motion_control_unit_index == actor->meta.unit_index);
		bool keep_actor_in_vehicle = true;
		if (actor->meta.squad_limbo)
		{
			actor->meta.squad_limbo = false;
		}
		else if (actor->meta.squad_index != NONE)
		{
			actor->meta.prevehicle_squad_index = actor->meta.squad_index;
		}
		vehicle_index = ai_get_root_vehicle(vehicle_index);
		vehicle = vehicle_get(vehicle_index);
		if (actor->meta.squad_index != vehicle->vehicle.squad_index && (actor_is_driver || vehicle->unit.motion_control_unit_index != NONE))
		{
			squad_datum *vehicle_squad = NULL;
			if (vehicle->vehicle.squad_index != NONE)
			{
				vehicle_squad = DATUM_GET_ABSOLUTE(squad_data, DATUM_INDEX_TO_ABSOLUTE_INDEX(vehicle->vehicle.squad_index), squad_datum);
			}
			if (vehicle_squad != NULL && !game_team_is_enemy(vehicle_squad->team_index, actor->meta.team_index))
			{
				actor_change_squad(actor_index, (short)vehicle->vehicle.squad_index);
			}
			else if (actor_is_driver)
			{
				if (actor->meta.squad_index == NONE && actor->meta.prevehicle_squad_index != NONE)
				{
					actor_change_squad(actor_index, (short)actor->meta.prevehicle_squad_index);
				}
				if (actor->meta.squad_index != NONE)
				{
					squad_vehicle_change_squad(vehicle_index, actor->meta.squad_index);
				}
			}
			else
			{
				if (unit_get(vehicle->unit.motion_control_unit_index)->unit.player_index != NONE && !game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
				{
					keep_actor_in_vehicle = true;
				}
				else if (vehicle_squad == NULL)
				{
					match_assert(BEHAVIOR_VEHICLE_INL, 0x7ee, !actor_is_driver);
					actor_change_squad(actor_index, NONE);
				}
				else
				{
					match_assert(BEHAVIOR_VEHICLE_INL, 2042, actor->meta.unit_index != NONE);
					unit_datum *unit = unit_get(actor->meta.unit_index);
					unit_datum *parent_unit = unit_get(unit->object.parent_object_index);
					unit_definition *parent_unit_definition = unit_definition_get(parent_unit->definition_index);
					match_assert(BEHAVIOR_VEHICLE_INL, 0x7ff, parent_unit_definition);
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&parent_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);
					if (seat->flags.test(_unit_seat_boarding_bit))
					{
					}
					else
					{
						error(_error_silent, "AI WARNING: Non-driver got into incompatible vehicle");
						keep_actor_in_vehicle = false;
					}
				}
			}
		}
		if (!keep_actor_in_vehicle)
		{
			unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit);
		}
		else if (actor_is_driver)
		{
			unit_seat_source seats[k_maximum_vehicle_seat_sources];
			short number_of_seats = 0;
			long last_vehicle_index = NONE;
			number_of_seats = unit_get_all_seats(vehicle_index, seats, k_maximum_vehicle_seat_sources);
			for (short i = 0; i < number_of_seats; i++)
			{
				if (seats[i].unit_index != last_vehicle_index)
				{
					last_vehicle_index = seats[i].unit_index;
					unit_passenger_iterator it;
					unit_passenger_iterator_new(last_vehicle_index, &it);
					unit_datum *passenger;
					while ((passenger = unit_passenger_iterator_next(&it)) != NULL)
					{
						if (passenger->unit.actor_index != NONE &&
							passenger->unit.actor_index != actor_index &&
							passenger->unit.parent_seat_index != NONE)
						{
							actor_datum *passenger_actor = actor_get(passenger->unit.actor_index);
							if (game_team_is_enemy(passenger_actor->meta.team_index, actor->meta.team_index))
							{
								unit_action_submit(it.passenger_unit_index, _unit_action_vehicle_exit);
							}
							else if (passenger_actor->meta.squad_index != actor->meta.squad_index)
							{
								actor_change_squad(passenger->unit.actor_index, (short)actor->meta.squad_index);
							}
						}
					}
				}
			}
		}
		if (keep_actor_in_vehicle)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			if (unit->unit.parent_seat_index != NONE)
			{
				/* an original bug: vehicle is the root by now, but the seat index belongs to the parent, so for a mounted turret this reads the wrong seat */
				unit_definition *vehicle_unit_definition = unit_definition_get(vehicle->definition_index);
				match_assert(BEHAVIOR_VEHICLE_INL, 0x847, vehicle_unit_definition);
				unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_unit_definition->unit.seats, unit->unit.parent_seat_index, unit_seat);
				match_assert(BEHAVIOR_VEHICLE_INL, 0x848, seat && &seat->flags);
				if (!seat->flags.test(_unit_seat_boarding_bit))
				{
					actor_say(_dialogue_vehicle_enter, actor_index, vehicle_index, NONE, NULL);
				}
			}
		}
		actor->memory.recent_vehicle_index = NONE;
		actor->memory.recent_seat_index = NONE;
		actor->memory.recent_vehicle_exit_ticks = NONE;
		actor->memory.recent_vehicle_flipped = false;
		actor->memory.disallow_vehicle_exit_ticks = (short)game_seconds_to_ticks_round(10.0f);
		actor_unit_control_crouch(actor_index, false);
	}
}

void actor_handle_vehicle_exit_start(long actor_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = actor_get(actor_index);
		actor_say(_dialogue_vehicle_exit, actor_index, actor->input.root_vehicle_index, NONE, NULL);
	}
}

void actor_handle_vehicle_exit(long actor_index, long vehicle_index, short seat_index, bool unused)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = actor_get(actor_index);
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(BEHAVIOR_VEHICLE_INL, 0x872, vehicle_definition);
		if (vehicle_definition->vehicle.type == _vehicle_type_turret && vehicle->object.parent_object_index == NONE)
		{
		}
		else
		{
			character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
			if (vehicle_properties != NULL && TEST_BIT(vehicle_properties->flags, _character_vehicle_passengers_adopt_original_squad_bit) && actor->meta.prevehicle_squad_index != NONE)
			{
				actor_change_squad(actor_index, (short)actor->meta.prevehicle_squad_index);
			}
			else
			{
				real old_squad_distance = k_real_max;
				if (actor->meta.prevehicle_squad_index != NONE)
				{
					old_squad_distance = squad_adoption_distance_to_actor(actor->meta.prevehicle_squad_index, actor_index, 0);
				}
				if (actor->meta.prevehicle_squad_index != NONE && old_squad_distance < k_vehicle_squad_adoption_distance)
				{
					actor_change_squad(actor_index, (short)actor->meta.prevehicle_squad_index);
				}
				else if (vehicle->vehicle.squad_index != NONE && squad_adoption_distance_to_actor(vehicle->vehicle.squad_index, actor_index, 0) < k_vehicle_squad_adoption_distance)
				{
				}
				else
				{
					actor->meta.squad_limbo = true;
					actor->meta.squad_adoption_timeout = (short)game_seconds_integer_to_ticks(10);
					actor_dynamic_firing_set_support_object(actor_index, vehicle_index);
				}
			}
		}
		if (!actor->meta.squad_limbo)
		{
			actor->meta.prevehicle_squad_index = NONE;
		}
		match_assert(BEHAVIOR_VEHICLE_INL, 0x8b2, object_get_type(vehicle_index) == _object_type_vehicle);
		actor->memory.recent_vehicle_index = vehicle_index;
		actor->memory.recent_seat_index = seat_index;
		actor->memory.recent_vehicle_exit_ticks = (short)game_seconds_integer_to_ticks(15);
		actor->memory.recent_vehicle_flipped = vehicle_is_flipped(vehicle_index);
		actor_unit_control_crouch(actor_index, false);
	}
}

void ai_player_handle_vehicle_entry(long player_index, long vehicle_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		player_datum *player = player_get(player_index);
		ai_player_state *player_state = ai_player_state_get(player_index);
		if (player_state != NULL)
		{
			player_state->recent_vehicle_index = NONE;
			player_state->recent_seat_index = NONE;
			player_state->recent_vehicle_ticks = 0;
		}
		unit_datum *player_unit = unit_get(player->unit_index);
		if (player_unit->unit.parent_seat_index != NONE)
		{
			unit_datum *vehicle = unit_get(vehicle_index);
			unit_definition *vehicle_unit_definition = unit_definition_get(vehicle->definition_index);
			match_assert(BEHAVIOR_VEHICLE_INL, 0x8d6, vehicle_unit_definition);
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_unit_definition->unit.seats, player_unit->unit.parent_seat_index, unit_seat);
			match_assert(BEHAVIOR_VEHICLE_INL, 0x8d8, seat && &seat->flags);
			if (!seat->flags.test(_unit_seat_boarding_bit))
			{
				ai_dialogue_event(_dialogue_vehicle_enter, player->unit_index, vehicle_index, NONE, NONE, NULL);
			}
		}
	}
}

void ai_player_handle_vehicle_exit(long player_index, long vehicle_index, short seat_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		ai_player_state *player_state = ai_player_state_get(player_index);
		short player_ai_index = ai_player_index_get(player_index);
		if (player_state != NULL)
		{
			player_state->recent_vehicle_index = vehicle_index;
			player_state->recent_seat_index = seat_index;
			player_state->recent_vehicle_ticks = (short)game_seconds_to_ticks_round(10.0f);
			c_multi_unit_passenger_iterator passenger_iterator;
			passenger_iterator.begin(vehicle_index);
			while (passenger_iterator.next())
			{
				unit_datum *passenger = unit_get(passenger_iterator.m_passenger_unit_index);
				if (passenger->unit.actor_index != NONE)
				{
					actor_datum *passenger_actor = actor_get(passenger->unit.actor_index);
					passenger_actor->memory.player_index_interested = player_ai_index;
					passenger_actor->memory.player_interested_ticks = (short)game_seconds_to_ticks_round(k_player_interested_time);
					passenger_actor->memory.player_uninterested_ticks = 0;
				}
			}
		}
	}
}

void ai_vehicle_handle_driver_change(long vehicle_index)
{
	if (ai_globals->ai_initialized_for_map)
	{
		unit_datum *vehicle = unit_get(vehicle_index);
		long child_object_index = vehicle->object.first_child_object_index;
		while (child_object_index != NONE)
		{
			object_datum *object = object_get(child_object_index);
			if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
			{
				unit_datum *unit = (unit_datum *)object;
				if (unit->unit.parent_seat_index == NONE)
				{
					struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
					match_assert(BEHAVIOR_VEHICLE_INL, 0x918, unit_definition);
					if (unit_definition->unit.automatic_spawn_character.index != NONE)
					{
						if (vehicle->unit.motion_control_unit_index != NONE)
						{
							unit_datum *driver = unit_get(vehicle->unit.motion_control_unit_index);
							if (unit->unit.actor_index != NONE)
							{
								actor_datum *actor = actor_get(unit->unit.actor_index);
								if (actor->meta.team_index != driver->unit.team_index)
								{
									actor_delete(unit->unit.actor_index, false);
								}
							}
							if (unit->unit.actor_index == NONE)
							{
								long new_actor_index = actor_create(child_object_index, unit_definition->unit.automatic_spawn_character.index, NONE, false);
								if (new_actor_index != NONE)
								{
									actor_set_active(new_actor_index, true);
									actor_set_team(new_actor_index, driver->unit.team_index);
								}
							}
						}
						else if (unit->unit.actor_index != NONE)
						{
							actor_delete(unit->unit.actor_index, false);
						}
					}
				}
			}
			child_object_index = object->object.next_object_index;
		}
	}
}

short vehicle_exit_get_impulse(long actor_index, behavior_state *new_data)
{
	bool should_exit = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->commands.first_command_script_index == NONE &&
		actor->input.root_vehicle_index != NONE &&
		!actor->input.boarding)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
		struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(BEHAVIOR_VEHICLE_EXIT_INL, 0x1e, vehicle_definition);
		bool turret_gunner = (vehicle_definition->vehicle.type == _vehicle_type_turret && actor->input.gunner);
		if (!turret_gunner && vehicle_get_driver(actor->input.root_vehicle_index) == NONE)
		{
			c_data_iterator<player_datum> player_iterator;
			long driver_vehicle_index = NONE;
			short driver_seat_index = vehicle_get_driver_seat(actor->input.root_vehicle_index, &driver_vehicle_index);
			should_exit = true;
			if (!game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
			{
				player_iterator.begin(player_data);
				while (player_iterator.next())
				{
					long player_index = player_iterator.get_index();
					if (player_index != NONE)
					{
						player_datum *player = player_iterator.get_datum();
						ai_player_state *player_state = ai_player_state_get(player_index);
						short player_state_index = ai_player_index_get(player_index);
						if (player_state != NULL)
						{
							if (player_state->recent_vehicle_index == driver_vehicle_index &&
								player_state->recent_seat_index == driver_seat_index &&
								player_state->recent_vehicle_ticks > 0)
							{
								should_exit = false;
							}
							if (should_exit && actor->memory.player_index_interested == player_state_index)
							{
								should_exit = false;
							}
						}
						if (should_exit && player->unit_index != NONE)
						{
							real_point3d vehicle_origin;
							object_get_origin(actor->input.root_vehicle_index, &vehicle_origin);
							real_point3d player_origin;
							object_get_origin(player->unit_index, &player_origin);
							if (distance_squared3d(&vehicle_origin, &player_origin) < 6.25f)
							{
								short delay_ticks = (short)game_seconds_to_ticks_round(3.0f);
								if (actor->memory.disallow_vehicle_exit_ticks < delay_ticks)
								{
									actor->memory.disallow_vehicle_exit_ticks = delay_ticks;
								}
								should_exit = false;
							}
						}
						if (!should_exit)
						{
							break;
						}
					}
				}
			}
		}
		if ((should_exit || turret_gunner) && actor->input.gunner)
		{
			if (actor->state.combat_status >= _actor_combat_status_active)
			{
				short delay_ticks = (short)game_seconds_to_ticks_round(10.0f);
				if (actor->memory.disallow_vehicle_exit_ticks < delay_ticks)
				{
					actor->memory.disallow_vehicle_exit_ticks = delay_ticks;
				}
				should_exit = false;
			}
			else
			{
				should_exit = true;
			}
		}
		if (turret_gunner && actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned &&
				!vehicle_turret_valid_angle(actor_index, actor->input.root_vehicle_index, actor->target.target_prop_index))
			{
				actor->memory.disallow_vehicle_exit_ticks = 0;
				should_exit = true;
			}
		}
		if (should_exit && actor->memory.disallow_vehicle_exit_ticks <= 0)
		{
			unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit);
		}
	}
	return k_behavior_return_none;
}

static short vehicle_get_driver_seat(long vehicle_index, long *vehicle_index_ref)
{
	short found_index = NONE;
	long found_vehicle_index = NONE;
	short num_seats = 0;
	unit_seat_source seat_array[k_maximum_vehicle_seat_sources];

	vehicle_index = vehicle_get_ultimate_parent(vehicle_index);
	num_seats = unit_get_all_seats(vehicle_index, seat_array, NUMBEROF(seat_array));
	for (short seat_index = 0; seat_index < num_seats; seat_index++)
	{
		unit_seat const *seat = seat_array[seat_index].seat;
		if (seat->flags.test(_unit_seat_driver_bit))
		{
			found_index = seat_index;
			found_vehicle_index = seat_array[seat_index].unit_index;
			break;
		}
	}
	if (vehicle_index_ref != NULL)
	{
		*vehicle_index_ref = found_vehicle_index;
	}
	return found_index;
}

static long vehicle_get_driver(long vehicle_index)
{
	long driver_index = NONE;
	long driver_vehicle = NONE;
	short driver_seat_index = NONE;

	vehicle_index = vehicle_get_ultimate_parent(vehicle_index);
	driver_seat_index = vehicle_get_driver_seat(vehicle_index, &driver_vehicle);
	if (driver_vehicle != NONE && driver_seat_index != NONE)
	{
		driver_index = unit_seat_get_occupant(driver_vehicle, driver_seat_index);
	}
	return driver_index;
}

short danger_vehicle_exit_get_impulse(long actor_index, behavior_state *new_data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (actor->commands.first_command_script_index == NONE &&
		actor->input.root_vehicle_index != NONE &&
		!actor->input.boarding)
	{
		vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
		if (vehicle->unit.motion_control_unit_index == NONE && vehicle->unit.actor_index == NONE)
		{
			if ((actor->danger_zone.danger_type == _actor_danger_zone_projectile || actor->danger_zone.danger_type == _actor_danger_vehicle_explosion) &&
				prop_ref_get(actor->danger_zone.pref_index)->status >= _prop_status_acknowledged)
			{
				real_vector3d line;
				vector_from_points3d(&actor->danger_zone.position, &actor->danger_zone.predict_danger_position, &line);
				real dist_sq = point_to_line_distance_squared3d(&actor->input.position.body_position, &actor->danger_zone.position, &line);
				bool inside_danger_zone = dist_sq < SQR(actor->danger_zone.danger_radius);
				if (inside_danger_zone)
				{
					result = true;
				}
			}
			if (!result && vehicle->object.body_vitality < 0.1f)
			{
				result = true;
			}
		}
		if (!result && actor->danger_zone.danger_type == _actor_danger_zone_projectile)
		{
			void *danger_object = object_try_and_get_and_verify_type(actor->danger_zone.object_index, NONE);
			if (danger_object != NULL)
			{
				object_datum const *object = (object_datum const *)danger_object;
				if (object->object.parent_object_index == actor->meta.unit_index ||
					object->object.parent_object_index == actor->input.root_vehicle_index)
				{
					result = true;
				}
			}
		}
		if (result)
		{
			unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit);
		}
	}
	return k_behavior_return_none;
}

/* ---------- behavior_vehicle_pickup */

void behavior_pickup_player_flush_prop(long actor_index, behavior_state *state, long pref_index)
{
	if (state->player_pickup.pref_index == pref_index)
	{
		state->player_pickup.pref_index = NONE;
	}
}

long pickup_select_actor(long actor_index, long exclude_actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	long best_index = NONE;
	if (actor->meta.clump_index != NONE)
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		real closest_distance = k_real_max;
		clump_actor_iterator actor_iterator;
		clump_actor_iterator_new(&actor_iterator, clump);
		actor_datum *other_actor;
		while ((other_actor = clump_actor_iterator_next(&actor_iterator)) != NULL)
		{
			if (actor_iterator.index != actor_index && actor_iterator.index != exclude_actor_index && other_actor->input.root_vehicle_index == NONE)
			{
				real dist = distance3d(&other_actor->input.position.body_position, &actor->input.position.body_position);
				if (dist < closest_distance)
				{
					closest_distance = dist;
					best_index = actor_iterator.index;
				}
			}
		}
	}
	return best_index;
}

short behavior_vehicle_pickup_get_desire(long actor_index)
{
	short desire = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index == NONE)
	{
		return desire;
	}
	else
	{
		clump_datum *clump = clump_get(actor->meta.clump_index);
		match_assert(BEHAVIOR_VEHICLE_PICKUP_INL, 0xa3, (actor->input.root_vehicle_index != NONE) && (actor->input.driver));
		if (clump->num_members > 1)
		{
			short occupied_gunner_seats = 0;
			short open_gunner_seats = 0;
			short num_seats = 0;
			unit_seat_source seat_array[k_maximum_vehicle_seat_sources];
			num_seats = unit_get_all_seats(actor->input.root_vehicle_index, seat_array, NUMBEROF(seat_array));
			for (short seat_index = 0; seat_index < num_seats; seat_index++)
			{
				unit_seat const *seat = seat_array[seat_index].seat;
				if (!seat->flags.test(_unit_seat_boarding_bit))
				{
					bool is_gunner = seat->flags.test(_unit_seat_gunner_bit);
					if (unit_seat_filled(seat_array[seat_index].unit_index, seat_array[seat_index].seat_index))
					{
						if (is_gunner)
						{
							occupied_gunner_seats++;
						}
					}
					else if (!unit_seat_disallowed(actor_index, seat_array[seat_index].unit_index, seat_array[seat_index].seat_index, false) && is_gunner)
					{
						open_gunner_seats++;
					}
				}
			}
			if (occupied_gunner_seats == 0 && open_gunner_seats > 0)
			{
				desire = _desire_important;
			}
		}
	}
	return desire;
}

bool behavior_vehicle_pickup_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	if (!data->vehicle_pickup.initialized)
	{
		data->vehicle_pickup.select_new_actor = true;
		data->vehicle_pickup.pickup_distance = 0.0f;
		data->vehicle_pickup.pickup_actor_index = pickup_select_actor(actor_index, NONE);
		data->vehicle_pickup.find_passenger = true;
		data->vehicle_pickup.initialized = true;
		result = data->vehicle_pickup.pickup_actor_index != NONE;
	}
	data->vehicle_pickup.moving_to_actor = false;
	return result;
}

short behavior_vehicle_pickup_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	if (data->vehicle_pickup.pickup_actor_index == NONE)
	{
		result = k_behavior_return_none;
	}
	else if (behavior_vehicle_pickup_get_desire(actor_index) == _desire_none)
	{
		result = k_behavior_return_none;
	}
	else
	{
		actor_datum *pickup_actor = actor_get(data->vehicle_pickup.pickup_actor_index);
		if (data->vehicle_pickup.moving_to_actor)
		{
			vehicle_datum *vehicle = vehicle_get(actor->input.root_vehicle_index);
			character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
			if (vehicle_properties != NULL)
			{
				real dist = distance3d(&actor->input.position.body_position, &pickup_actor->input.position.body_position);
				if (dist < vehicle_properties->ai_pathfinding_radius * 2.0)
				{
					actor_move_halt(actor_index);
					behavior_vehicle_setup_impromptu(actor->input.root_vehicle_index, 11.0f, 14.0f, &next_data->joint.vehicle);
					result = _vehicle_behavior;
				}
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	return result;
}

bool behavior_vehicle_pickup_perform(long actor_index, behavior_state *data)
{
	bool success = true;
	actor_datum *actor = actor_get(actor_index);
	if (data->vehicle_pickup.pickup_actor_index == NONE)
	{
		success = false;
	}
	else if (actor->meta.pathfinding_timeslice)
	{
		actor_datum *target = actor_get(data->vehicle_pickup.pickup_actor_index);
		data->vehicle_pickup.moving_to_actor = true;
		actor_find_pathfinding_location(data->vehicle_pickup.pickup_actor_index);
		if (target->input.pathfinding_sector_index != NONE)
		{
			success = actor_move_to_point(actor_index, &target->input.pathfinding_point, target->input.pathfinding_sector_index, NONE, false);
			if (!success && data->vehicle_pickup.select_new_actor)
			{
				data->vehicle_pickup.pickup_actor_index = pickup_select_actor(actor_index, data->vehicle_pickup.pickup_actor_index);
				success = data->vehicle_pickup.pickup_actor_index != NONE;
				data->vehicle_pickup.moving_to_actor = false;
			}
		}
		else
		{
			success = false;
		}
	}
	return success;
}

void behavior_vehicle_pickup_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor_path_has_path(actor_index))
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_movement;
	}
}

void vehicle_pickup_flush_actor(long actor_index, behavior_state *state, long deleted_actor_index)
{
	if (state->vehicle_pickup.pickup_actor_index == deleted_actor_index)
	{
		state->vehicle_pickup.pickup_actor_index = NONE;
	}
}

/* ---------- behavior_vehicle_fight */

short behavior_vehicle_fight_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->target.target_prop_index != NONE)
	{
		if (prop_ref_get(actor->target.target_prop_index)->perception >= _actor_perception_full)
		{
			result = _desire_important;
		}
	}
	return result;
}

short behavior_vehicle_fight_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	return k_behavior_return_continue;
}

bool behavior_vehicle_fight_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	match_assert(BEHAVIOR_VEHICLE_FIGHT_INL, 0x2f, !actor->meta.swarm);
	match_assert(BEHAVIOR_VEHICLE_FIGHT_INL, 0x30, actor->input.vehicle_driver_type > _actor_vehicle_driver_none);
	if (actor->meta.pathfinding_timeslice)
	{
		firing_position_evaluation_context evaluation_context;
		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_fight;
		if (actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_flying || actor->input.vehicle_driver_type == _actor_vehicle_driver_directional_ground)
		{
			evaluation_context.directional_driving = true;
		}
		if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) &&
			(!actor_path_executing(actor_index) ||
				actor_path_distance_remaining(actor_index) < actor_destination_tolerance(actor_index) * 2.0f))
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
		}
		else
		{
			evaluation_context.former_position_valid = true;
			evaluation_context.former_position_index = actor->firing_positions.current_position_index;
		}
		c_path_state path_state;
		bool area_path_valid;
		long previous_owner;
		firing_position_ref new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, path_state.m_path_state, &area_path_valid);
		if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
		{
			result = false;
		}
		else
		{
			firing_position_ref cached_new_firing_position_index = new_firing_position_index;
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, path_state.m_path_state, area_path_valid);
			if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				actor_discard_firing_position(actor_index, cached_new_firing_position_index, false);
			}
		}
		if (!result)
		{
			actor_relinquish_pathfinding_timeslice(actor_index);
		}
	}
	return result;
}

void behavior_vehicle_fight_update(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor_path_finished(actor_index))
	{
		actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
	}
}

void behavior_vehicle_fight_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->control.path.destination_orders.keep_moving = true;
	actor->orders.combat.shoot_at_target = true;
}

/* ---------- behavior_wander and behavior_ready */

static short behavior_wander_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	squad_area_iterator area_ref_iter;
	squad_area_iterator_new(&area_ref_iter, (short)actor->meta.squad_index, FLAG(_zone_set_default) | FLAG(_zone_set_goal), actor->input.root_vehicle_index != NONE);
	if (squad_area_iterator_next(&area_ref_iter) != NONE)
	{
		result = _desire_possible;
	}
	return result;
}

short behavior_ready_get_desire(long actor_index)
{
	return _desire_important;
}

bool behavior_ready_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->situation.highest_prop_class < _prop_class_damaging_enemy)
	{
		character_ready_properties *ready_properties = character_definition_ready_multi_properties_get(actor_index);
		if (ready_properties != NULL && ready_properties->ready_time_upper_bounds > 0.0f)
		{
			real ready_time = _real_random_range(get_random_seed_address(), "ai-ready-timer", BEHAVIOR_READY_INL, 0x22, ready_properties->ready_time_lower_bounds, ready_properties->ready_time_upper_bounds);
			data->ready.ticks = (short)game_seconds_to_ticks_round(ready_time);
			if (data->ready.ticks > 0)
			{
				if (actor->situation.highest_prop_class >= _prop_class_attacking_enemy)
				{
					data->ready.ticks = data->ready.ticks / 2;
				}
				result = true;
			}
		}
	}
	return result;
}

void behavior_ready_deactivate(long actor_index, behavior_state *data)
{
}

short behavior_ready_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	data->ready.ticks--;
	if (data->ready.ticks <= 0)
	{
		result = k_behavior_return_none;
	}
	return result;
}

short behavior_ready_decide(long actor_index, short layer, behavior_state *new_state_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = behavior_decide_prioritized(actor_index, layer, new_state_data);
	actor_move_halt(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		actor->orders.look.aim_type = _aim_type_facing_fixed;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
	return result;
}

/* ---------- behavior_destroy_obstacle */

short behavior_destroy_obstacle_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->control.path.path.ignorable_object_index != NONE && actor->control.path.path.ignorable_object_type == _obstacle_destructible_bit)
	{
		object_datum *object = object_get(actor->control.path.path.ignorable_object_index);
		if (object->object.body_vitality > 0.0f)
		{
			result = _desire_important;
		}
	}
	return result;
}

bool behavior_destroy_obstacle_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE))
	{
		actor_set_current_firing_position(actor_index, FP_REF_NONE);
	}
	return true;
}

short behavior_destroy_obstacle_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_none;
	if (behavior_destroy_obstacle_get_desire(actor_index) != _desire_none)
	{
		result = k_behavior_return_continue;
	}
	return result;
}

bool behavior_destroy_obstacle_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.pathfinding_timeslice)
	{
		result = false;
		if (actor->control.path.path.ignorable_object_index != NONE && actor->control.path.path.ignorable_object_type == _obstacle_destructible_bit)
		{
			object_datum *object = object_get(actor->control.path.path.ignorable_object_index);
			real_point3d origin;
			object_get_origin(actor->control.path.path.ignorable_object_index, &origin);
			data->destroy_obstacle.visible = false;
			actor_position_data sense_position;
			if (actor_perception_find_sense_position(actor_index, &origin, &sense_position))
			{
				short los = ai_test_line_of_sight(&sense_position.head_position, sense_position.body_location.cluster_index, &origin, object->object.location.cluster_index, _ai_line_of_sight_expand_source, false, actor->control.path.path.ignorable_object_index, false, true, NULL);
				if (los == _ai_line_of_sight_clear)
				{
					data->destroy_obstacle.visible = true;
				}
			}
			result = true;
		}
	}
	return result;
}

void behavior_destroy_obstacle_update(long actor_index, behavior_state *state)
{
}

void behavior_destroy_obstacle_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (data->destroy_obstacle.visible)
	{
		actor->orders.move.scripted_disallow_movement = true;
		if (actor->control.path.path.ignorable_object_index != NONE)
		{
			object_datum *object = object_get(actor->control.path.path.ignorable_object_index);
			actor->orders.combat.shoot_at_target = true;
			actor->orders.combat.use_manual_target_point = true;
			actor->orders.combat.disregard_visibility = true;
			actor->orders.combat.target_point.point = object->object.bounding_sphere_center;
			actor->orders.combat.target_point.reference_frame = NONE;
			actor->orders.look.aim_type = _aim_type_facing_fixed;
			actor->orders.look.aim_direction.type = _direction_specification_object;
			actor->orders.look.aim_direction.object_index = actor->control.path.path.ignorable_object_index;
		}
	}
	else if (actor->control.path.path.ignorable_object_index != NONE)
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_object;
		actor->orders.look.aim_direction.object_index = actor->control.path.path.ignorable_object_index;
	}
}

/* ---------- behavior_destroy_cover */

short behavior_destroy_cover_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && actor->target.target_occluding_object_index != NONE)
	{
		object_datum *object = object_get(actor->target.target_occluding_object_index);
		struct object_definition *object_definition = object_definition_get(object->definition_index);
		match_assert(BEHAVIOR_DESTROY_COVER_INL, 0xae, object_definition);
		if (object_definition->object.ai_properties.count > 0)
		{
			object_ai_properties *ai_properties = TAG_BLOCK_GET_ELEMENT(&object_definition->object.ai_properties, 0, object_ai_properties);
			if (TEST_BIT(ai_properties->flags, _object_ai_properties_destroyable_cover_bit) && object->object.body_vitality > 0.0f)
			{
				result = _desire_important;
			}
		}
	}
	return result;
}

bool behavior_destroy_cover_activate(long actor_index, behavior_state *data)
{
	return true;
}

short behavior_destroy_cover_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_none;
	if (behavior_destroy_cover_get_desire(actor_index) > _desire_none)
	{
		result = k_behavior_return_continue;
	}
	return result;
}

bool behavior_destroy_cover_perform(long actor_index, behavior_state *data)
{
	return true;
}

void behavior_destroy_cover_update(long actor_index, behavior_state *state)
{
}

void behavior_destroy_cover_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->control.moving)
	{
		actor_move_halt(actor_index);
	}
	if (actor->target.target_prop_index != NONE && actor->target.target_occluding_object_index != NONE)
	{
		object_datum *object = object_get(actor->target.target_occluding_object_index);
		actor->orders.combat.shoot_at_target = true;
		actor->orders.combat.use_manual_target_point = true;
		actor->orders.combat.disregard_visibility = true;
		actor->orders.combat.target_point.point = object->object.bounding_sphere_center;
		actor->orders.combat.target_point.reference_frame = NONE;
	}
}

/* ---------- behavior_perch */

static real const k_perch_force_time_max = 0.5f;
static real const k_perch_force_time_min = 0.0f;
static real const k_perch_time_max = 5.0f;
static real const k_perch_time_min = 3.0f;

short behavior_perch_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_none;
	if (actor->target.target_prop_index != NONE)
	{
		character_cover_properties *cover_properties = character_definition_cover_multi_properties_get(actor_index);
		if (cover_properties != NULL)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned && pref->distance < 2.0f * cover_properties->proximity_self_preserve)
			{
				result = _desire_important;
			}
		}
	}
	return result;
}

bool behavior_perch_activate(long actor_index, behavior_state *data)
{
	real perch_time = _real_random_range(get_random_seed_address(), "perch-time", BEHAVIOR_PERCH_INL, 0x2b, k_perch_time_min, k_perch_time_max);
	real force_time = _real_random_range(get_random_seed_address(), "perch-force-time", BEHAVIOR_PERCH_INL, 0x2c, k_perch_force_time_min, k_perch_force_time_max);
	actor_path_clear(actor_index);
	data->perch.perch_position = FP_REF_NONE;
	data->perch.perch_ticks = (short)game_seconds_to_ticks_round(perch_time);
	data->perch.force_ticks = (short)game_seconds_to_ticks_round(force_time);
	return true;
}

void behavior_perch_deactivate(long actor_index, behavior_state *state)
{
}

short behavior_perch_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	perch_data *perch = &data->perch;
	actor_datum *actor = actor_get(actor_index);
	if (fp_ref_equals(perch->perch_position, FP_REF_NONE))
	{
		actor_path_clear(actor_index);
	}
	else if (actor_path_finished(actor_index))
	{
		if (unit_action_get_current_posture(actor->meta.unit_index) == _unit_posture_perch)
		{
			if (perch->force_ticks > 0)
			{
				perch->force_ticks--;
			}
			else if (target_get_prop_class(actor) >= _prop_class_attacking_enemy)
			{
				real perch_time = _real_random_range(get_random_seed_address(), "perch-time", BEHAVIOR_PERCH_INL, 0x62, k_perch_time_min, k_perch_time_max);
				real force_time = _real_random_range(get_random_seed_address(), "perch-force-time", BEHAVIOR_PERCH_INL, 0x63, k_perch_force_time_min, k_perch_force_time_max);
				perch->perch_ticks = (short)game_seconds_to_ticks_round(perch_time);
				perch->force_ticks = (short)game_seconds_to_ticks_round(force_time);
				actor_discard_firing_position(actor_index, perch->perch_position, false);
				actor_path_clear(actor_index);
				perch->perch_position = FP_REF_NONE;
			}
			else
			{
				perch->perch_ticks--;
				if (perch->perch_ticks <= 0)
				{
					global_behavior_list[_cover_behavior]->disallowed = g_action_selection_nonce;
					global_behavior_list[_perch_behavior]->disallowed = g_action_selection_nonce;
					result = k_behavior_return_none;
				}
			}
		}
		else
		{
			result = k_behavior_return_none;
		}
	}
	return result;
}

bool behavior_perch_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	perch_data *perch = &data->perch;
	bool result = true;
	if (!fp_ref_equals(perch->perch_position, FP_REF_NONE) && actor->control.path.path.error_info.error_stage > 0)
	{
		perch->perch_position = FP_REF_NONE;
	}
	if (actor->meta.pathfinding_timeslice)
	{
		long previous_owner = NONE;
		result = false;
		if (fp_ref_equals(perch->perch_position, FP_REF_NONE))
		{
			c_path_state area_path_state;
			bool area_path_valid = false;
			firing_position_evaluation_context evaluation_context;
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_vehicle_cover;
			evaluation_context.flying = true;
			evaluation_context.perch_only = true;
			evaluation_context.evaluation_data.panic.panic_minimum_distance = 5.0f;
			evaluation_context.evaluation_data.panic.panic_minimum_target_distance = 5.0f;
			evaluation_context.evaluation_data.panic.panic_ideal_target_distance = 10.0f;
			perch->perch_position = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, area_path_state.m_path_state, &area_path_valid);
		}
		if (!fp_ref_equals(perch->perch_position, FP_REF_NONE))
		{
			perch->perch_position = actor_change_firing_position(actor_index, perch->perch_position, previous_owner, NULL, false, true);
			if (fp_ref_equals(perch->perch_position, FP_REF_NONE))
			{
				result = false;
			}
			else
			{
				result = true;
			}
		}
	}
	return result;
}

void behavior_perch_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
			actor->orders.combat.shoot_at_target = true;
		}
	}
}

void behavior_perch_flush_firing_position_indices(long actor_index, behavior_state *data, bool dynamic_only)
{
	if (!dynamic_only || FIRING_POSITION_REF_DYNAMIC(data->perch.perch_position))
	{
		data->perch.perch_position = FP_REF_NONE;
	}
}

/* ---------- behavior_vehicle_board and behavior_grapple */

void behavior_board_flush_prop(long actor_index, behavior_state *data, long pref_index)
{
	if (data->vehicle_board.prop_index == pref_index)
	{
		data->vehicle_board.prop_index = NONE;
	}
}

void behavior_board_flush_object(long actor_index, behavior_state *data, long deleted_object_index)
{
	if (data->vehicle_board.vehicle_index == deleted_object_index)
	{
		data->vehicle_board.vehicle_index = NONE;
	}
}

void behavior_grapple_flush_prop(long actor_index, behavior_state *data, long pref_index)
{
	if (data->grapple.pref_index == pref_index)
	{
		data->grapple.pref_index = NONE;
	}
}

void behavior_grapple_flush_object(long actor_index, behavior_state *data, long deleted_object_index)
{
}

/* ---------- behavior_stalk */

short behavior_stalk_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->state.suppress_combat)
	{
		result = _desire_important;
	}
	return result;
}

bool behavior_stalk_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = true;
	actor_path_clear(actor_index);
	data->stalk.avoiding = false;
	data->stalk.pref_index = actor->target.target_prop_index;
	actor->target.loose_target_selection = true;
	actor_compute_prop_target_weight_all(actor_index);
	return result;
}

void behavior_stalk_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->target.loose_target_selection = false;
}

static real const k_stalk_distance = 2.5f;

short behavior_stalk_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_continue;
	match_assert(BEHAVIOR_STALK_INL, 0x3c, actor->target.target_prop_index != NONE);
	if (!actor->state.suppress_combat)
	{
		result = k_behavior_return_none;
	}
	else
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (actor->target.target_prop_index != data->stalk.pref_index)
		{
			data->stalk.pref_index = actor->target.target_prop_index;
			data->stalk.avoiding = false;
			data->stalk.fast = false;
			actor_path_clear(actor_index);
		}
		if (data->stalk.avoiding)
		{
			if (pref->distance > 1.5f * k_stalk_distance)
			{
				actor_path_clear(actor_index);
				data->stalk.avoiding = false;
				data->stalk.fast = false;
			}
		}
		else if (pref->distance < k_stalk_distance)
		{
			actor_path_clear(actor_index);
		}
	}
	return result;
}

bool behavior_stalk_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.pathfinding_timeslice)
	{
		prop_ref_datum *target_pref = prop_ref_get(actor->target.target_prop_index);
		match_assert(BEHAVIOR_STALK_INL, 0x70, actor->target.target_prop_index != NONE);
		if (target_pref->distance > 2.0f * k_stalk_distance)
		{
			if (actor_move_to_prop(actor_index, actor->target.target_prop_index, 0.0f, false))
			{
				actor->control.path.destination_orders.destination_tolerance = k_stalk_distance;
			}
		}
		else if (data->stalk.avoiding || target_pref->distance < 0.7f * k_stalk_distance)
		{
			firing_position_evaluation_context evaluation_context;
			long previous_owner;
			firing_position_ref new_firing_position_index;
			firing_position new_firing_position;
			c_path_state path_state;
			bool area_path_valid;

			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_fight;
			{
				actor_prop_ref_iterator iterator;
				prop_ref_datum *pref;
				actor_prop_ref_iterator_new(&iterator, actor_index);
				while ((pref = actor_prop_ref_iterator_next(&iterator)) != NULL && evaluation_context.influence_point_count < MAXIMUM_FIRING_POSITION_INFLUENCE_POINTS)
				{
					if (pref->type == _prop_type_enemy)
					{
						prop_state *state = prop_state_get(pref);
						evaluation_context.influence_point[evaluation_context.influence_point_count].point = state->body_position;
						evaluation_context.influence_point[evaluation_context.influence_point_count].radius = 1.5f * k_stalk_distance;
						evaluation_context.influence_point_count++;
					}
				}
			}
			new_firing_position_index = actor_active_select_firing_position(actor_index, &evaluation_context,
				&new_firing_position, &previous_owner, path_state.m_path_state, &area_path_valid);
			if (!fp_ref_equals(new_firing_position_index, FP_REF_NONE))
			{
				new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index,
					previous_owner, path_state.m_path_state, area_path_valid);
			}
			data->stalk.avoiding = true;
		}
	}
	return result;
}

void behavior_stalk_update(long actor_index, behavior_state *state)
{
}

void behavior_stalk_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	actor->orders.look.aim_type = _aim_type_facing_fixed;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	if (data->stalk.fast || (data->stalk.avoiding && pref->distance < 0.5f * k_stalk_distance))
	{
		data->stalk.fast = true;
	}
	else
	{
		if (pref->distance < k_stalk_distance)
		{
			actor->orders.move.moving_crouch = true;
		}
		actor->orders.move.walk = true;
	}
	actor->orders.move.stationary_crouch = true;
}

void behavior_stalk_flush_prop(long actor_index, behavior_state *data, long pref_index)
{
	if (data->stalk.pref_index == pref_index)
	{
		data->stalk.pref_index = NONE;
	}
}

/* ---------- behavior_flee and behavior_postcombat */

static void flee_flush_actor(long actor_index, behavior_state *data, long deleted_actor_index)
{
	if (data->flee.flee_actor_index == deleted_actor_index)
	{
		data->flee.flee_actor_index = NONE;
	}
}

static void flee_flush_firing_position_indices(long actor_index, behavior_state *data, bool dynamic_only)
{
	if (!dynamic_only || FIRING_POSITION_REF_DYNAMIC(data->flee.flee_firing_position_index))
	{
		data->flee.flee_firing_position_index = FP_REF_NONE;
	}
}

static void behavior_postcombat_flush_prop(long actor_index, behavior_state *data, long pref_index)
{
	if (data->postcombat.look_prop_index == pref_index)
	{
		data->postcombat.look_prop_index = NONE;
	}
}

static short behavior_postombat_approach_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->meta.clump_index != NONE &&
		!TEST_BIT(actor->memory.postcombat_flags, _postcombat_flags_approached_bit) &&
		!TEST_BIT(actor->memory.postcombat_flags, _postcombat_flags_approach_target_bit))
	{
		result = _desire_important;
	}
	return result;
}

static bool behavior_postombat_approach_activate(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	postcombat_approach_data *approach_data = &state->postcombat_approach;
	approach_data->found_actor = false;
	approach_data->approach_actor_index = NONE;
	actor_path_clear(actor_index);
	SET_BIT(actor->memory.postcombat_flags, _postcombat_flags_approached_bit, true);
	return true;
}

static short behavior_postombat_approach_next(long actor_index, behavior_state *state, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	postcombat_approach_data *approach_data = &state->postcombat_approach;
	if (approach_data->found_actor && approach_data->approach_actor_index == NONE)
	{
		result = k_behavior_return_none;
	}
	else if (actor_path_finished(actor_index))
	{
		if (approach_data->approach_actor_index != NONE)
		{
			actor_datum *approach_actor = actor_get(approach_data->approach_actor_index);
			actor_say(_dialogue_postcombat_status, actor_index, approach_actor->meta.unit_index, NONE, NULL);
		}
		result = k_behavior_return_none;
	}
	return result;
}

static bool behavior_postombat_approach_perform(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	postcombat_approach_data *approach_data = &state->postcombat_approach;
	bool result = true;
	if (actor->meta.clump_index == NONE)
	{
		result = false;
	}
	else if (actor->meta.pathfinding_timeslice && !approach_data->found_actor)
	{
		character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
		match_assert(BEHAVIOR_POSTCOMBAT_INL, 0x1f5, movement_properties);
		actor_find_pathfinding_location(actor_index);
		path_input input;
		path_input_new(&input, movement_properties->pathfinding_radius, false, NONE, 0.0f);
		path_input_set_start(&input, &actor->input.pathfinding_point, actor->input.pathfinding_sector_index);
		path_input_set_search_bounds(&input, 10.0f);
		special_movement special_movement;
		actor_special_movement_new(actor_index, &special_movement);
		c_path_state path_state;
		path_state_new(&input, path_state.m_path_state, NULL, NULL, &special_movement);
		if (path_state_find(path_state.m_path_state))
		{
			long best_actor_index = NONE;
			real best_distance = 50.0f;
			clump_actor_iterator iterator;
			clump_actor_iterator_new(&iterator, actor->meta.clump_index);
			actor_datum *other_actor;
			while ((other_actor = clump_actor_iterator_next(&iterator)) != NULL)
			{
				if (other_actor != actor && !actor_executing(iterator.index, _postcombat_approach_behavior))
				{
					actor_find_pathfinding_location(iterator.index);
					real path_distance;
					if (path_state_estimated_distance(path_state.m_path_state, &other_actor->input.pathfinding_point, other_actor->input.pathfinding_sector_index, &path_distance, NULL, NULL))
					{
						if (path_distance < best_distance)
						{
							best_distance = path_distance;
							best_actor_index = iterator.index;
						}
					}
				}
			}
			if (best_actor_index != NONE)
			{
				actor_datum *best_actor = actor_get(best_actor_index);
				if (actor_move_to_point(actor_index, &best_actor->input.pathfinding_point, best_actor->input.pathfinding_sector_index, best_actor->meta.unit_index, false))
				{
					actor->control.path.destination_orders.destination_tolerance = k_postcombat_approach_distance;
					approach_data->approach_actor_index = best_actor_index;
					SET_BIT(best_actor->memory.postcombat_flags, _postcombat_flags_approach_target_bit, true);
				}
				else
				{
					result = false;
				}
			}
			else
			{
				result = false;
			}
		}
		else
		{
			result = false;
		}
	}
	return result;
}

static void behavior_postombat_approach_control(long actor_index, behavior_state *data)
{
}

static void behavior_postcombat_approach_flush_actor(long actor_index, behavior_state *data, long deleted_actor_index)
{
	if (data->postcombat_approach.approach_actor_index == deleted_actor_index)
	{
		data->postcombat_approach.approach_actor_index = NONE;
	}
}

/* ---------- behavior_presearch and behavior_vehicle */

static short behavior_presearch_decide(long actor_index, short layer, behavior_state *new_state_data, joint_state_datum *jstate)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	if (actor->target.target_prop_index != NONE)
	{
		behavior_state *my_state = &actor->state.behavior_states[layer];
		prop_view *view = prop_view_get(actor->target.target_prop_index);
		if (actor->target.target_prop_index != my_state->joint.presearch.cached_target_prop_index || my_state->joint.presearch.cached_target_prop_index == NONE)
		{
			result = k_behavior_return_none;
		}
		match_assert(BEHAVIOR_PRESEARCH_INL, 0x18f, view);
		if (view->initiate_presearch)
		{
			view->initiate_presearch = false;
			my_state->selected_child = NONE;
		}
		result = behavior_decide_sequential(actor_index, layer, new_state_data);
	}
	return result;
}

static void behavior_vehicle_deactivate(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
	if (state->joint.vehicle.vehicle_index != NONE && state->joint.vehicle.seat_index != NONE)
	{
		vehicle_ai_reserve_seat(state->joint.vehicle.vehicle_index, state->joint.vehicle.seat_index, false);
	}
	if (jdata->vehicle.vehicle_index != NONE && jdata->num_members == 1)
	{
		unit_seat_source seats[k_maximum_vehicle_seat_sources];
		short seat_count = unit_get_all_seats(jdata->vehicle.vehicle_index, seats, k_maximum_vehicle_seat_sources);
		for (short i = 0; i < seat_count; i++)
		{
			if (object_get_type(seats[i].unit_index) == _object_type_vehicle)
			{
				vehicle_ai_reserve_seat(seats[i].unit_index, seats[i].seat_index, false);
			}
		}
	}
}

static short behavior_vehicle_next(long actor_index, behavior_state *state, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	joint_state_datum *jdata = joint_state_get(state->joint.jindex);
	state->joint.vehicle.ticks++;
	if (jdata->vehicle.vehicle_index == NONE ||
		state->joint.vehicle.vehicle_index == NONE ||
		state->joint.vehicle.ticks > game_seconds_to_ticks_round(10.0f))
	{
		result = k_behavior_return_none;
	}
	else if (actor->input.root_vehicle_index != NONE)
	{
		result = k_behavior_return_none;
		if (jdata->num_members > 1)
		{
			if (actor->input.driver)
			{
				result = k_behavior_return_continue;
			}
			if (!jdata->vehicle.vocalized)
			{
				actor_say(_dialogue_vehicle_get_in, actor_index, NONE, NONE, NULL);
			}
		}
	}
	return result;
}

/* ---------- behavior_pickup_player */

static short behavior_pickup_player_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if ((actor->meta.team_index == _campaign_team_player || !game_team_is_enemy(actor->meta.team_index, _campaign_team_player)) &&
		actor->memory.player_index_interested != NONE &&
		actor->memory.player_interested_ticks > game_seconds_to_ticks_round(k_player_interested_time))
	{
		result = _desire_important;
	}
	return result;
}

static bool behavior_pickup_player_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (actor->meta.team_index == _campaign_team_player || !game_team_is_enemy(actor->meta.team_index, _campaign_team_player))
	{
		actor_path_clear(actor_index);
		result = true;
	}
	return result;
}

static void behavior_pickup_player_deactivate(long actor_index, behavior_state *state)
{
}

static short behavior_pickup_player_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	if (data->player_pickup.pref_index == NONE || actor->memory.player_index_interested == NONE)
	{
		result = k_behavior_return_none;
	}
	return result;
}

static bool behavior_pickup_player_perform(long actor_index, behavior_state *data)
{
	return true;
}

static void behavior_pickup_player_control(long actor_index, behavior_state *data)
{
}

/* ---------- behavior_wander and behavior_flight_wander */

static bool behavior_wander_activate(long actor_index, behavior_state *data)
{
	return true;
}

static bool behavior_wander_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.pathfinding_timeslice)
	{
		firing_position_evaluation_context evaluation_context;
		if (!fp_ref_equals(actor->firing_positions.current_position_index, FP_REF_NONE) &&
			(actor_path_finished(actor_index) ||
				actor_path_distance_remaining(actor_index) < (actor->state.berserk ? 1.2f : 0.6f)))
		{
			actor_discard_firing_position(actor_index, actor->firing_positions.current_position_index, false);
		}
		else
		{
			/* an original bug: the csmemset below throws this away */
			evaluation_context.former_position_valid = true;
			evaluation_context.former_position_index = actor->firing_positions.current_position_index;
		}
		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.evaluation_mode = _firing_point_evaluation_mode_guard;
		evaluation_context.allow_outside_range = true;
		evaluation_context.directional_driving = true;
		evaluation_context.goal_points_only = actor->situation.highest_prop_class <= _prop_class_disregarded_orphan;
		c_path_state area_path_state;
		bool area_path_valid;
		long previous_owner;
		firing_position_ref new_firing_position_index = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, area_path_state.m_path_state, &area_path_valid);
		if (fp_ref_equals(new_firing_position_index, FP_REF_NONE))
		{
			actor_relinquish_pathfinding_timeslice(actor_index);
			result = false;
		}
		else
		{
			firing_position_ref cached_firing_position = new_firing_position_index;
			new_firing_position_index = actor_change_firing_position(actor_index, new_firing_position_index, previous_owner, area_path_state.m_path_state, area_path_valid);
			if (fp_ref_equals(new_firing_position_index, FP_REF_NONE) && (actor->control.path.path.error_info.error_stage > 4 || actor->input.root_vehicle_index != NONE))
			{
				actor_discard_firing_position(actor_index, cached_firing_position, false);
			}
		}
	}
	return result;
}

static void behavior_wander_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->control.path.destination_orders.keep_moving = true;
	actor->orders.move.allow_poses = true;
	actor->orders.move.allow_moving_poses = true;
	if (actor->input.root_vehicle_index != NONE)
	{
		actor->control.path.destination_orders.scripted_speed = 0.6f;
	}
}

static short behavior_wander_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	return k_behavior_return_continue;
}

static short behavior_flight_wander_get_desire(long actor_index)
{
	short result = _desire_important;
	return result;
}

static bool behavior_flight_wander_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	unit_action_submit(actor->meta.unit_index, _unit_action_takeoff);
	data->flight_wander.position_index = 0;
	actor_path_clear(actor_index);
	return true;
}

static short behavior_flight_wander_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	if (actor_path_finished(actor_index))
	{
		actor_path_clear(actor_index);
		data->flight_wander.position_index++;
	}
	return k_behavior_return_continue;
}

static bool behavior_flight_wander_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	if (!actor_path_executing(actor_index))
	{
		firing_position_evaluation_context evaluation_context;
		csmemset(&evaluation_context, 0, sizeof(evaluation_context));
		evaluation_context.flying = true;
		firing_position fp_array[k_maximum_available_firing_positions];
		short num_firing_positions = actor_get_available_firing_positions(actor_index, fp_array, k_maximum_available_firing_positions, &evaluation_context);
		if (num_firing_positions > 0)
		{
			if (data->flight_wander.position_index >= num_firing_positions)
			{
				data->flight_wander.position_index = 0;
			}
			real_point3d world_position;
			ai_point_get_position(&fp_array[data->flight_wander.position_index].definition->position, &world_position);
			actor_move_to_point(actor_index, &world_position, NONE, NONE, true);
		}
	}
	return result;
}

static void behavior_flight_wander_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing_fixed;
	actor->orders.look.aim_direction.type = _direction_specification_vector;
	actor->orders.look.aim_direction.vector = *global_forward3d;
}

/* ---------- behavior_cure_isolation */

static short k_cure_isolation_desire = _desire_important;

static short behavior_cure_isolation_get_desire(long actor_index)
{
	return k_cure_isolation_desire;
}

static short behavior_cure_isolation_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	cure_isolation_data const *state_data = &data->cure_isolation;
	short result = k_behavior_return_continue;
	if (state_data->finished)
	{
		result = k_behavior_return_none;
	}
	return result;
}

static bool behavior_cure_isolation_activate(long actor_index, behavior_state *data)
{
	cure_isolation_data *state_data = &data->cure_isolation;
	state_data->flags = 0;
	return true;
}

static bool behavior_cure_isolation_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	cure_isolation_data *state_data = &data->cure_isolation;
	if (actor->control.persistent_movement_override_valid || actor->input.in_midair)
	{
	}
	else if (actor->meta.pathfinding_timeslice)
	{
		actor->control.isolation_count = 1;
		{
			long previous_owner = NONE;
			c_path_state path_storage;
			bool area_path_valid = false;
			firing_position_evaluation_context evaluation_context;
			csmemset(&evaluation_context, 0, sizeof(evaluation_context));
			evaluation_context.evaluation_mode = _firing_point_evaluation_mode_guard;
			evaluation_context.allow_outside_range = true;
			firing_position_ref position_ref = actor_select_firing_position(actor_index, &evaluation_context, NULL, &previous_owner, path_storage.m_path_state, &area_path_valid);
			if (actor->control.isolation_count == 0)
			{
				state_data->finished = true;
			}
		}
		if (!state_data->finished)
		{
			bool tried_something = false;
			actor_find_pathfinding_location(actor_index);
			special_movement special_movement;
			actor_special_movement_new(actor_index, &special_movement);
			path_input input;
			actor_path_input_new(actor_index, &input);
			path_input_set_search_bounds(&input, 20.0f);
			c_path_state area_path_state;
			bool area_path_valid = false;
			path_state_new(&input, area_path_state.m_path_state, NULL, NULL, &special_movement);
			area_path_valid = path_state_find(area_path_state.m_path_state);
			if (!TEST_BIT(state_data->flags, _cure_isolation_flags_attempt_visible_enemy_bit))
			{
				tried_something = cure_isolation_visible_enemy(actor_index, area_path_valid ? area_path_state.m_path_state : NULL);
				SET_BIT(state_data->flags, _cure_isolation_flags_attempt_visible_enemy_bit, true);
			}
			if (!tried_something && !TEST_BIT(state_data->flags, _cure_isolation_flags_attempt_undirected_bit))
			{
				tried_something = cure_isolation_undirected(actor_index, area_path_valid ? area_path_state.m_path_state : NULL);
				SET_BIT(state_data->flags, _cure_isolation_flags_attempt_undirected_bit, true);
			}
			if (!tried_something)
			{
				state_data->flags = 0;
			}
		}
	}
	return true;
}

static void behavior_cure_isolation_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
		{
			actor->orders.look.aim_type = _aim_type_facing_fixed;
			actor->orders.look.aim_direction.type = _direction_specification_target;
			actor->orders.combat.shoot_at_target = true;
		}
	}
}

/* ---------- behavior_leap_on_cover */

bool leap_on_cover_object_get_target_point(long actor_index, long object_index, real_point3d *target_point)
{
	actor_datum *actor = actor_get(actor_index);
	object_datum *object = object_get(object_index);
	bool result = false;
	real pathfinding_radius = 0.2f;
	character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
	if (movement_properties != NULL)
	{
		pathfinding_radius = movement_properties->pathfinding_radius;
	}
	object_marker mount_marker;
	if (ai_hint_find_mount_marker(actor_index, object_index, pathfinding_radius, &mount_marker, target_point))
	{
		result = true;
	}
	else
	{
		*target_point = object->object.bounding_sphere_center;
		target_point->z += object->object.bounding_sphere_radius;
		result = true;
	}
	return result;
}

static real const k_maximum_leap_on_cover_distance = 4.0f;

short behavior_leap_on_cover_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		unit_datum *unit = unit_get(actor->meta.unit_index);
		if (actor->target.target_occluding_object_index != NONE && unit->object.object_identifier.get_type() == _object_type_biped)
		{
			real_point3d origin;
			object_get_origin(actor->target.target_occluding_object_index, &origin);
			if (distance_squared3d(&origin, &actor->input.position.body_position) < SQR(k_maximum_leap_on_cover_distance))
			{
				real_point3d target_point;
				if (leap_on_cover_object_get_target_point(actor_index, actor->target.target_occluding_object_index, &target_point))
				{
					object_datum *object = object_get(actor->target.target_occluding_object_index);
					real_point3d departure_point = target_point;
					departure_point.x -= object->object.bounding_sphere_radius;
					departure_point.z = actor->input.position.body_position.z;
					if (actor_test_jump(actor_index, &departure_point, &target_point))
					{
						result = _desire_important;
					}
				}
			}
		}
	}
	return result;
}

bool behavior_leap_on_cover_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE && actor->target.target_occluding_object_index != NONE)
	{
		object_get_pathfinding_location(actor->target.target_occluding_object_index, &data->leap_on_cover.sector_index, &data->leap_on_cover.point);
		if (data->leap_on_cover.sector_index != NONE)
		{
			data->leap_on_cover.object_index = actor->target.target_occluding_object_index;
			actor_path_clear(actor_index);
			result = true;
		}
	}
	return result;
}

void behavior_leap_on_cover_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.blind = false;
}

short behavior_leap_on_cover_next(long actor_index, behavior_state *state, behavior_state *next_data)
{
	short result = k_behavior_return_none;
	actor_datum *actor = actor_get(actor_index);
	leap_on_cover_data *state_data = &state->leap_on_cover;
	if (actor->target.target_prop_index != NONE && state_data->object_index != NONE &&
		(actor->target.target_occluding_object_index == state_data->object_index || state_data->airborne))
	{
		object_datum *cover_object = object_get(state_data->object_index);
		real cover_speed_squared = magnitude_squared3d(&cover_object->object.translational_velocity);
		if (state_data->jumped || cover_speed_squared < SQR(0.1f))
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			result = k_behavior_return_continue;
			if (unit->object.object_identifier.get_type() == _object_type_biped)
			{
				biped_datum *biped = biped_get(actor->meta.unit_index);
				if (state_data->airborne && !biped_in_airborne_state(actor->meta.unit_index) && biped->biped.landing == NONE)
				{
					prop_state *target_prop_state = prop_state_get(actor->target.target_prop_index);
					real_vector2d direction;
					vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&target_prop_state->body_position, &direction);
					if (normalize2d(&direction) > 0.0f)
					{
						actor_impulse_submit(actor_index, _string_id_berserk, &direction);
					}
					result = k_behavior_return_none;
				}
			}
		}
	}
	return result;
}

bool behavior_leap_on_cover_perform(long actor_index, behavior_state *state)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	leap_on_cover_data *state_data = &state->leap_on_cover;
	if (state_data->object_index == NONE)
	{
		result = false;
	}
	else if (actor->target.target_occluding_object_index == state_data->object_index || state_data->airborne)
	{
		if (state_data->jumped)
		{
			unit_datum *unit = unit_get(actor->meta.unit_index);
			if (unit->object.object_identifier.get_type() == _object_type_biped)
			{
				if (biped_in_airborne_state(actor->meta.unit_index))
				{
					state_data->airborne = true;
				}
			}
			else
			{
				result = false;
			}
		}
		else if (!state_data->jumped && !actor_move_to_point(actor_index, &state_data->point, state_data->sector_index, state_data->object_index, false))
		{
			result = false;
		}
	}
	return result;
}

void behavior_leap_on_cover_update(long actor_index, behavior_state *state)
{
}

void behavior_leap_on_cover_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	leap_on_cover_data *state_data = &state->leap_on_cover;
	if ((actor->target.target_occluding_object_index == state_data->object_index || state_data->airborne) &&
		!state_data->jumped &&
		unit->object.object_identifier.get_type() == _object_type_biped &&
		state_data->object_index != NONE)
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_object;
		actor->orders.look.aim_direction.object_index = state_data->object_index;
		real_point3d target_point;
		if (leap_on_cover_object_get_target_point(actor_index, state_data->object_index, &target_point) &&
			actor_moving_jump(actor_index, NULL, &target_point, false))
		{
			actor->state.blind = true;
			state_data->jumped = true;
		}
	}
	else
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
}

void leap_on_cover_flush_object(long actor_index, behavior_state *data, long object_index)
{
	if (data->leap_on_cover.object_index == object_index)
	{
		data->leap_on_cover.object_index = NONE;
	}
}

void behavior_leap_on_cover_flush_structure_indices(long actor_index, behavior_state *data)
{
	data->leap_on_cover.object_index = NONE;
}

/* ---------- behavior_emerge */

static real const k_group_emerge_friend_distance = 4.0f;
static real const k_group_emerge_friend_time = 4.0f;

short behavior_emerge_get_desire(long actor_index)
{
	return _desire_important;
}

long behavior_emerge_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	long jindex = NONE;
	joint_state_datum *jdata;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _emerge_behavior, &iterator);
	invitation_data *invitation;
	while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
	{
		if (jindex == NONE)
		{
			if (joint_accept(actor_index, iterator.invitation_index, data))
			{
				jindex = invitation->jindex;
			}
		}
		else
		{
			joint_decline(actor_index, iterator.invitation_index);
		}
	}
	if (jindex == NONE)
	{
		jindex = joint_new(actor_index, data);
	}
	if (jindex != NONE)
	{
		jdata = joint_state_get(jindex);
		/* the empty condition is needed for the match */
		if (jdata->num_members > 1)
		{
		}
		result = true;
	}
	if (result)
	{
		match_assert(BEHAVIOR_EMERGE_INL, 0x72, jindex != NONE);
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

short behavior_emerge_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	joint_state_datum *jstate = joint_state_get(data->joint.jindex);
	short num_invited = 0;
	actor_datum *actor = actor_get(actor_index);
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(target);
		if (target->visibility >= _actor_perception_partial || (view != NULL && view->currently_damaging_me))
		{
			result = k_behavior_return_none;
		}
		else if (data->joint.emerge.ticks > 0)
		{
			data->joint.emerge.ticks--;
			if (data->joint.emerge.ticks <= 0)
			{
				result = k_behavior_return_none;
			}
		}
		else
		{
			short num_participating = 0;
			for (short member_index = 0; member_index < MAX_JOINT_PARTICIPANTS; member_index++)
			{
				participant_entry *participant = &jstate->participants[member_index];
				if (participant->actor_index != NONE)
				{
					if (participant->status == _joint_actor_undecided)
					{
						if (emerge_wait_for_actor(actor_index, participant->actor_index, NULL, NULL))
						{
							num_invited++;
						}
						else
						{
							joint_reject(data->joint.jindex, member_index);
						}
					}
					else if (participant->status == _joint_actor_accepted)
					{
						num_participating++;
					}
				}
			}
			if (num_invited == 0)
			{
				result = k_behavior_return_continue;
				data->joint.emerge.ticks = (short)game_seconds_to_ticks_round(1.5f);
				if (num_participating > 1)
				{
					actor_say(_dialogue_emerge, actor_index, NONE, NONE, NULL);
				}
			}
			else
			{
				num_invited += jstate->num_members;
				if (num_invited < 2)
				{
					result = k_behavior_return_none;
				}
			}
		}
	}
	else
	{
		result = k_behavior_return_none;
	}
	return result;
}

static bool emerge_wait_for_actor(long actor_index, long other_actor_index, real *distance_ref, short *ticks_ref)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	actor_datum *other = actor_get(other_actor_index);
	real distance = k_real_max;
	short ticks = SHORT_MAX;
	distance = distance3d(&actor->input.position.body_position, &other->input.position.body_position);
	if (distance < k_group_emerge_friend_distance)
	{
		ticks = behavior_self_preserve_time_left(other_actor_index);
		if (game_ticks_to_seconds((real)ticks) < k_group_emerge_friend_time)
		{
			result = true;
		}
	}
	if (distance_ref != NULL)
	{
		*distance_ref = distance;
	}
	if (ticks_ref != NULL)
	{
		*ticks_ref = ticks;
	}
	return result;
}

bool behavior_emerge_perform(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	return true;
}

void behavior_emerge_update(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
}

void behavior_emerge_control(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	prop_view *view = prop_view_get(pref);
	match_assert(BEHAVIOR_EMERGE_INL, 0xf4, view);
	if (view->orphan_los <= 0 && !view->orphan_inspected)
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
	else
	{
		long object_index = NONE;
		for (short member_index = 0; member_index < MAX_JOINT_PARTICIPANTS; member_index++)
		{
			participant_entry *participant = &jdata->participants[member_index];
			if (participant->actor_index != NONE && participant->actor_index != actor_index)
			{
				actor_datum *other_actor = actor_get(participant->actor_index);
				object_index = other_actor->meta.unit_index;
			}
		}
		if (object_index != NONE)
		{
			actor->orders.look.look_type = _look_type_default;
			actor->orders.look.look_direction.type = _direction_specification_object;
			actor->orders.look.look_direction.object_index = object_index;
			actor->orders.look.idle_look_type = NONE;
		}
	}
	actor->orders.combat.lower_weapon = true;
}

short behavior_emerge_select_actors(long actor_index, long jindex, behavior_state *data, ai_information_data *info)
{
	short num_invited = 0;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.clump_index != NONE)
	{
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, actor->meta.clump_index);
		actor_datum *other;
		while ((other = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (other != actor)
			{
				real distance;
				short ticks;
				if (emerge_wait_for_actor(actor_index, iterator.index, &distance, &ticks))
				{
					real grade = 1.0f / (10.0f * distance + (real)ticks);
					if (invite_actor(actor_index, iterator.index, jindex, _desire_important, grade))
					{
						num_invited++;
					}
				}
			}
		}
	}
	return num_invited;
}

/* ---------- behavior_coverfriend */

static short behavior_coverfriend_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (behavior_suppress_get_desire(actor_index) != _desire_none &&
		cover_friend_continue(actor_index, actor->stimuli.cover_friend_actor_index, actor->stimuli.cover_friend_behavior_index))
	{
		result = _desire_important;
	}
	return result;
}

static bool cover_friend_continue(long actor_index, long cover_friend_actor_index, short cover_friend_behavior_index)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (cover_friend_actor_index != NONE)
	{
		actor_datum *cover_friend = actor_get(cover_friend_actor_index);
		if (cover_friend->target.target_prop_index != NONE && actor->target.target_prop_index != NONE)
		{
			prop_ref_datum *target = prop_ref_get(actor->target.target_prop_index);
			prop_ref_datum *friend_target = prop_ref_get(cover_friend->target.target_prop_index);
			if (target->prop_index == friend_target->prop_index &&
				actor_executing(cover_friend_actor_index, cover_friend_behavior_index))
			{
				result = true;
			}
		}
	}
	return result;
}

static bool behavior_coverfriend_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	actor_datum *actor = actor_get(actor_index);
	if (cover_friend_continue(actor_index, actor->stimuli.cover_friend_actor_index, actor->stimuli.cover_friend_behavior_index))
	{
		data->cover_friend.cover_friend_actor_index = actor->stimuli.cover_friend_actor_index;
		data->cover_friend.cover_friend_behavior_index = actor->stimuli.cover_friend_behavior_index;
		actor->stimuli.cover_friend_actor_index = NONE;
		if (actor->stimuli.cover_friend_dialogue_type != NONE)
		{
			actor_datum *actor_friend = actor_get(data->cover_friend.cover_friend_actor_index);
			actor_say(actor->stimuli.cover_friend_dialogue_type, actor_index, actor_friend->meta.unit_index, NONE, NULL);
		}
		actor_path_clear(actor_index);
		result = true;
	}
	return result;
}

static short behavior_coverfriend_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_none;
	if (cover_friend_continue(actor_index, data->cover_friend.cover_friend_actor_index, data->cover_friend.cover_friend_behavior_index))
	{
		result = k_behavior_return_continue;
	}
	return result;
}

static void behavior_coverfriend_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	prop_state *state = prop_state_get(pref);
	prop_view *view = prop_view_get(pref);
	long weapon_index = actor_get_weapon(actor_index);
	if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
	{
		actor->orders.combat.shoot_at_target = true;
		actor->orders.look.aim_type = _aim_type_facing_fixed;
		actor->orders.look.aim_direction.type = _direction_specification_target;
	}
	else if (view != NULL)
	{
		ai_point3d target_point = view->last_visible_position;
		target_point.point.z += (state->head_position.z - state->body_position.z);
		real_point3d world_position;
		ai_point_get_position(&target_point, &world_position);
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_point;
		actor->orders.look.aim_direction.point = world_position;
		actor->orders.look.look_type = _look_type_default;
		actor->orders.look.look_direction.type = _direction_specification_point;
		actor->orders.look.look_direction.point = world_position;
		actor->orders.look.idle_look_type = NONE;
		actor->orders.combat.shoot_at_target = true;
		actor->orders.combat.disregard_visibility = true;
		actor->orders.combat.use_manual_target_point = true;
		actor->orders.combat.target_point = target_point;
		if (weapon_index != NONE)
		{
			weapon_datum *weapon = weapon_get(weapon_index);
			character_weapon_properties *weapon_properties = character_weapon_properties_get(actor_index, weapon->definition_index);
			if (weapon_properties != NULL)
			{
				short difficulty = game_difficulty_level_get();
				character_accuracy_parameters *accuracy_params;
				switch (difficulty)
				{
				case _campaign_difficulty_level_impossible:
					accuracy_params = &weapon_properties->legendary_accuracy;
					break;
				case _campaign_difficulty_level_hard:
					accuracy_params = &weapon_properties->heroic_accuracy;
					break;
				default:
					accuracy_params = &weapon_properties->normal_accuracy;
					break;
				}
				actor->control.accuracy = accuracy_params->ending_accuracy;
			}
		}
	}
}

static void behavior_coverfriend_flush_actor(long actor_index, behavior_state *data, long deleted_actor_index)
{
	if (data->cover_friend.cover_friend_actor_index == deleted_actor_index)
	{
		data->cover_friend.cover_friend_actor_index = NONE;
	}
}

/* ---------- behavior_vehicle_board */

static real board_range(long actor_index, character_boarding_properties *boarding_properties, bool already_running)
{
	real result = already_running ? boarding_properties->abort_distance : boarding_properties->max_distance;
	return result;
}

static bool boarding_seat_available(long actor_index, long vehicle_index, short occupied_seat_index)
{
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	unit_definition *vehicle_definition = (unit_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);
	match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0x1f, vehicle_definition);
	bool available = false;
	for (short i = 0; i < vehicle_definition->unit.seats.count; i++)
	{
		if (i != occupied_seat_index)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, i, unit_seat);
			if (seat->flags.test(_unit_seat_boarding_bit) &&
				(seat->boarding_seat == occupied_seat_index || seat->boarding_seat == NONE) &&
				unit_seat_allowed(actor_index, vehicle_index, i, false))
			{
				available = true;
				break;
			}
		}
	}
	return available;
}

static short boarding_find_seat(long actor_index, long vehicle_index, short occupied_seat_index, bool airborne)
{
	unit_datum *unit = unit_get(vehicle_index);
	struct unit_definition *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0x40, unit_definition);
	real best_score = 0.0f;
	short best_seat_index = NONE;
	for (short seat_index = 0; seat_index < unit_definition->unit.seats.count; seat_index++)
	{
		if (seat_index != occupied_seat_index)
		{
			unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&unit_definition->unit.seats, seat_index, unit_seat);
			if (seat->flags.test(_unit_seat_boarding_bit) &&
				(seat->boarding_seat == occupied_seat_index || seat->boarding_seat == NONE))
			{
				seat_entry_info temp_info;
				if (vehicle_evaluate_seat(actor_index, vehicle_index, seat_index, false, false, airborne, &temp_info))
				{
					if (seat->boarding_seat == NONE)
					{
						temp_info.score *= 0.5f;
					}
					if (temp_info.score > best_score)
					{
						best_score = temp_info.score;
						best_seat_index = seat_index;
					}
				}
			}
		}
	}
	return best_seat_index;
}

static short behavior_board_get_desire(long actor_index)
{
	short result = _desire_none;
	actor_datum *actor = actor_get(actor_index);
	if (!actor->state.disallow_vehicle_use &&
		actor->target.target_prop_index != NONE &&
		actor->input.root_vehicle_index == NONE &&
		actor->meta.unit_index != NONE)
	{
		character_boarding_properties *boarding_properties = character_definition_boarding_properties_get(actor->meta.character_definition_index);
		if (boarding_properties != NULL)
		{
			prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
			if (pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned)
			{
				if (!actor_has_ranged_weapon(actor_index) || pref->distance < board_range(actor_index, boarding_properties, false))
				{
					prop_state *state = prop_state_get(pref);
					prop_view *view = prop_view_get(pref);
					if (view != NULL && state->vehicle_index != NONE)
					{
						vehicle_datum *vehicle = vehicle_get(state->vehicle_index);
						if (magnitude_squared3d(&vehicle->object.translational_velocity) < SQR(boarding_properties->max_speed))
						{
							object_datum *object = object_get(pref->object_index);
							match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0x8a, TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()));
							unit_datum *unit = (unit_datum *)object;
							if (unit->object.parent_object_index != NONE &&
								boarding_seat_available(actor_index, unit->object.parent_object_index, unit->unit.parent_seat_index))
							{
								result = _desire_important;
							}
						}
					}
				}
			}
		}
	}
	return result;
}

static bool behavior_board_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	character_boarding_properties *boarding_properties = character_definition_boarding_properties_get(actor->meta.character_definition_index);
	vehicle_board_data *board_data = &data->vehicle_board;
	bool result = false;
	match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0xab, actor->target.target_prop_index != NONE);
	match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0xac, boarding_properties);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0xb0, TEST_BIT(_object_mask_unit, object_get_type(pref->object_index)));
	match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0xb1, prop_view_get(pref));
	unit_datum *target_unit = unit_get(pref->object_index);
	if (object_get_type(target_unit->object.parent_object_index) == _object_type_vehicle)
	{
		character_movement_properties *movement_properties = character_definition_movement_properties_get(actor->meta.character_definition_index);
		bool airborne = TEST_BIT(boarding_properties->flags, _character_boarding_airborne_bit) && (actor->state.flying || (movement_properties != NULL && TEST_BIT(movement_properties->flags, _character_movement_has_flying_mode_bit)));
		short boarding_seat = boarding_find_seat(actor_index, target_unit->object.parent_object_index, target_unit->unit.parent_seat_index, airborne);
		if (boarding_seat != NONE)
		{
			board_data->prop_index = actor->target.target_prop_index;
			board_data->vehicle_index = target_unit->object.parent_object_index;
			board_data->boarded_seat_index = target_unit->unit.parent_seat_index;
			board_data->seat_index = boarding_seat;
			board_data->boarded = false;
			board_data->attempted_eviction = false;
			board_data->facing_valid = false;
			board_data->airborne = airborne;
			result = true;
		}
	}
	return result;
}

static void behavior_board_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *actor_unit = unit_get(actor->meta.unit_index);
	if (actor_unit->object.parent_object_index != NONE && actor_unit->unit.parent_seat_index != NONE)
	{
		unit_datum *vehicle_unit = unit_get(actor_unit->object.parent_object_index);
		unit_definition *vehicle_unit_definition = unit_definition_get(vehicle_unit->definition_index);
		match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0xd7, vehicle_unit_definition);
		unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_unit_definition->unit.seats, actor_unit->unit.parent_seat_index, unit_seat);
		match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0xd8, seat && &seat->flags);
		if (seat->flags.test(_unit_seat_boarding_bit))
		{
			string_id mode_name = _string_id_invalid;
			string_id state_name = _string_id_invalid;
			unit_animation_get_seat_and_state(actor->meta.unit_index, &mode_name, &state_name);
			if (state_name != _string_id_board)
			{
				if (!unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit))
				{
					unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_exit_immediate);
				}
			}
		}
	}
}

static short behavior_board_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_board_data *board_data = &data->vehicle_board;
	short result = k_behavior_return_none;
	if (actor->target.target_prop_index == board_data->prop_index && board_data->vehicle_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *board_view = prop_view_get(pref);
		if ((pref->status >= _prop_status_acknowledged && pref->status <= _prop_status_becoming_orphaned) || (board_view != NULL && board_view->prop_class >= _prop_class_certain_orphan))
		{
			result = k_behavior_return_continue;
			match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0x102, TEST_BIT(_object_mask_unit, object_get_type(pref->object_index)));
			unit_datum *unit = unit_get(actor->meta.unit_index);
			unit_datum *target_unit = unit_get(pref->object_index);
			bool target_in_seat = (target_unit->object.parent_object_index == board_data->vehicle_index && target_unit->unit.parent_seat_index == board_data->boarded_seat_index);
			if (actor->input.root_vehicle_index == NONE)
			{
				board_data->boarded = false;
				if (target_in_seat)
				{
					character_boarding_properties *boarding_properties = character_definition_boarding_properties_get(actor->meta.character_definition_index);
					if (boarding_properties == NULL)
					{
						target_in_seat = false;
					}
					else if (actor_has_ranged_weapon(actor_index) && pref->distance > board_range(actor_index, boarding_properties, true))
					{
						target_in_seat = false;
					}
					else
					{
						prop_state *target_state = prop_state_get(pref);
						prop_view *prop_view = prop_view_get(pref);
						if (prop_view != NULL && target_state->vehicle_index != NONE)
						{
							vehicle_datum *vehicle = vehicle_get(target_state->vehicle_index);
							if (magnitude_squared3d(&vehicle->object.translational_velocity) > SQR(1.2f * boarding_properties->max_speed))
							{
								target_in_seat = false;
							}
						}
						else
						{
							target_in_seat = false;
						}
					}
				}
				if (!target_in_seat)
				{
					actor_path_clear(actor_index);
					result = k_behavior_return_none;
				}
			}
			else if (unit->object.parent_object_index == board_data->vehicle_index && unit->unit.parent_seat_index == board_data->seat_index)
			{
				if (board_data->boarded)
				{
					if (target_in_seat)
					{
						// Keep boarding until the target leaves the seat.
					}
					else if (board_data->attempted_eviction)
					{
						result = k_behavior_return_none;
					}
				}
				else
				{
					string_id mode_name;
					string_id state_name;
					if (unit_animation_get_seat_and_state(actor->meta.unit_index, &mode_name, &state_name))
					{
						if (state_name != _string_id_enter)
						{
							board_data->boarded = true;
						}
					}
					else
					{
						result = k_behavior_return_none;
					}
				}
			}
			else
			{
				result = k_behavior_return_none;
			}
		}
	}
	return result;
}

static bool behavior_board_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	vehicle_board_data *board_data = &data->vehicle_board;
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	unit_datum *target_unit = unit_get(pref->object_index);
	if (board_data->boarded)
	{
		if (unit->object.parent_object_index == board_data->vehicle_index && unit->unit.parent_seat_index == board_data->seat_index)
		{
			bool target_still_in_seat = (target_unit->object.parent_object_index == board_data->vehicle_index && target_unit->unit.parent_seat_index == board_data->boarded_seat_index);
			string_id mode_name;
			string_id state_name;
			if (unit_animation_get_seat_and_state(actor->meta.unit_index, &mode_name, &state_name))
			{
				if (state_name == _string_id_idle)
				{
					if (!board_data->attempted_eviction)
					{
						unit_action_submit(actor->meta.unit_index, _unit_action_vehicle_board);
						board_data->attempted_eviction = true;
					}
					else if (target_still_in_seat)
					{
						unit_action_request request;
						request.type = _unit_action_melee_ai;
						request.melee_ai.melee_direction = _unit_melee_direction_front;
						request.melee_ai.align_facing = false;
						if (!unit_action_submit(actor->meta.unit_index, &request))
						{
							result = false;
						}
					}
				}
			}
			else
			{
				result = false;
			}
		}
	}
	else if (actor->input.root_vehicle_index == NONE)
	{
		seat_entry_info info;
		if (vehicle_evaluate_seat(actor_index, board_data->vehicle_index, board_data->seat_index, false, true, board_data->airborne, &info))
		{
			if (info.within_range && info.correct_facing)
			{
				unit_action_request request;
				request.type = _unit_action_vehicle_enter;
				request.vehicle_enter.vehicle_index = board_data->vehicle_index;
				request.vehicle_enter.seat_index = board_data->seat_index;
				request.vehicle_enter.immediate = false;
				request.vehicle_enter.force_entry = false;
				if (!unit_action_submit(actor->meta.unit_index, &request))
				{
					result = false;
				}
			}
			else
			{
				if (actor->meta.pathfinding_timeslice)
				{
					bool success = false;
					ai_point3d destination_point;
					long sector_index;
					bool modified;
					if (vehicle_find_destination(actor_index, board_data->vehicle_index, &info.entry_point, &destination_point, &sector_index, &modified, board_data->airborne))
					{
						if (board_data->airborne)
						{
							success = actor_fly_to_point(actor_index, &destination_point, modified ? NONE : board_data->vehicle_index, false);
						}
						else
						{
							success = actor_move_to_point(actor_index, &destination_point, sector_index, modified ? NONE : board_data->vehicle_index, false);
						}
					}
					if (!success && (actor->state.flying || actor->control.path.path.error_info.error_stage >= k_path_error_max_error_stage))
					{
						result = false;
					}
				}
				if (distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&info.entry_point) < 1.5f)
				{
					board_data->facing_valid = true;
					board_data->facing = info.entry_facing;
					match_assert(BEHAVIOR_VEHICLE_BOARD_INL, 0x1eb, board_data->facing.k == 0.0f);
				}
				else
				{
					board_data->facing_valid = false;
				}
			}
		}
	}
	return result;
}

static void behavior_board_control(long actor_index, behavior_state *state)
{
	vehicle_board_data *board_data = &state->vehicle_board;
	if (board_data->facing_valid)
	{
		actor_datum *actor = actor_get(actor_index);
		actor->orders.look.aim_type = _aim_type_facing_fixed;
		actor->orders.look.aim_direction.type = _direction_specification_vector;
		actor->orders.look.aim_direction.vector = board_data->facing;
	}
}

/* ---------- behavior_grapple */

static short behavior_grapple_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->target.target_prop_index != NONE && actor_can_grapple(actor_index))
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_state *pref_state = prop_state_get(pref);
		if (pref_state->vehicle_index != NONE || object_get_type(pref->object_index) == _object_type_vehicle)
		{
			character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
			if (charge_properties != NULL)
			{
				real distance = distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&pref_state->body_position);
				if (distance <= charge_properties->melee_consider_range &&
					BEHAVIOR_TIMER_EXPIRED(actor, _charge_execute_timer, charge_properties->melee_attack_delay_timer))
				{
					real chance_of_charging_right_now = ai_chance_this_tick(charge_properties->melee_chance);
					if (_real_random(get_random_seed_address(), "ai-melee-charge", BEHAVIOR_GRAPPLE_INL, 54) < chance_of_charging_right_now)
					{
						result = _desire_important;
					}
				}
			}
		}
	}
	return result;
}

static bool actor_can_grapple(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	if (actor->meta.unit_index != NONE)
	{
		object_marker marker;
		if (object_get_markers_by_string_id(actor->meta.unit_index, _string_id_l_thruster_target, &marker, 1) != 0 &&
			object_get_markers_by_string_id(actor->meta.unit_index, _string_id_r_thruster_target, &marker, 1) != 0)
		{
			result = true;
		}
	}
	return result;
}

static bool behavior_grapple_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = true;
	data->grapple.force_field_on = false;
	data->grapple.grappling = false;
	data->grapple.start_time = game_time_get();
	data->grapple.grapple_start_time = game_time_get();
	data->grapple.pref_index = actor->target.target_prop_index;
	actor_path_clear(actor_index);
	return result;
}

static void behavior_grapple_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	BEHAVIOR_TIMER_SET(actor, _charge_execute_timer);
}

static short behavior_grapple_next(long actor_index, behavior_state *data, behavior_state *next_data)
{
	actor_datum *actor = actor_get(actor_index);
	short result = k_behavior_return_none;
	if (actor->target.target_prop_index == data->grapple.pref_index &&
		actor->target.target_prop_index != NONE &&
		actor_can_grapple(actor_index))
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_state *pref_state = prop_state_get(pref);
		if (unit_is_busy(actor->meta.unit_index))
		{
			result = k_behavior_return_continue;
		}
		else if (pref_state->vehicle_index != NONE || object_get_type(pref->object_index) == _object_type_vehicle)
		{
			result = k_behavior_return_continue;
			real distance = distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&pref_state->body_position);
			if (data->grapple.grappling)
			{
				if (game_time_get() - data->grapple.grapple_start_time > game_seconds_to_ticks_round(4.0f))
				{
					result = k_behavior_return_none;
				}
			}
			else
			{
				character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
				match_assert(BEHAVIOR_GRAPPLE_INL, 0x7e, charge_properties);
				if (distance > charge_properties->melee_abort_range ||
					game_time_get() - data->grapple.start_time > game_seconds_to_ticks_round(charge_properties->melee_attack_timer))
				{
					result = k_behavior_return_none;
				}
			}
		}
	}
	if (result == k_behavior_return_none)
	{
		global_behavior_list[_grapple_behavior]->disallowed = g_action_selection_nonce;
	}
	return result;
}

static bool behavior_grapple_perform(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
	character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
	bool result = true;
	match_assert(BEHAVIOR_GRAPPLE_INL, 0x9c, charge_properties);
	real_point3d position;
	object_get_origin(pref->object_index, &position);
	data->grapple.force_field_on = false;
	real ground_distance = distance2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&position);
	if (ground_distance < 2.0f)
	{
		data->grapple.force_field_on = true;
		real z_distance = actor->input.position.body_position.z - position.z;
		if (z_distance >= 0.0f && z_distance < charge_properties->melee_attack_range)
		{
			if (!data->grapple.grappling)
			{
				data->grapple.grappling = true;
				data->grapple.grapple_start_time = game_time_get();
			}
			if (!unit_is_busy(actor->meta.unit_index))
			{
				unit_action_request request;
				request.type = _unit_action_melee_ai;
				request.melee_ai.melee_direction = _unit_melee_direction_front;
				request.melee_ai.align_facing = false;
				unit_action_submit(actor->meta.unit_index, &request);
			}
		}
	}
	if (actor->meta.pathfinding_timeslice)
	{
		struct collision_result collision_result;
		real_vector3d test_vector;
		scale_vector3d(global_down3d, 4.0f, &test_vector);
		point_from_line3d(&position, global_up3d, 1.0f, &position);
		if (global_collision_log_enable)
		{
			match_assert(BEHAVIOR_GRAPPLE_INL, 0xc8, global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
			global_current_collision_users[global_current_collision_user_depth] = _collision_user_ai_move;
			global_current_collision_user_depth++;
		}
		bool found_ground = collision_test_vector(k_movement_collision_flags & ~FLAG(_collision_test_objects_vehicles_bit), &position, &test_vector, pref->object_index, actor->meta.unit_index, &collision_result);
		if (global_collision_log_enable)
		{
			match_assert(BEHAVIOR_GRAPPLE_INL, 0xd0, global_current_collision_user_depth > 1);
			global_current_collision_user_depth--;
		}
		if (found_ground)
		{
			long ignore_object_index = object_get_ultimate_parent(pref->object_index);
			real_point3d destination_point;
			point_from_line3d(&collision_result.point, global_up3d, 2.5f, &destination_point);
			result = actor_move_to_point(actor_index, &destination_point, NONE, ignore_object_index, true);
		}
		else
		{
			result = false;
		}
	}
	return result;
}

static void behavior_grapple_control(long actor_index, behavior_state *data)
{
	if (data->grapple.force_field_on)
	{
		actor_unit_control_force_field(actor_index, true);
	}
	else if (actor_path_executing(actor_index))
	{
		actor_datum *actor = actor_get(actor_index);
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_state *state = prop_state_get(pref);
		real_vector2d actor_to_target;
		vector_from_points2d((real_point2d *)&actor->input.position.body_position, (real_point2d *)&state->body_position, &actor_to_target);
		if (normalize2d(&actor_to_target) > 0.0f)
		{
			real_vector2d facing2d = *(real_vector2d const *)&actor->input.facing_vector;
			if (normalize2d(&facing2d) > 0.0f && dot_product2d(&facing2d, &actor_to_target) > 0.9f)
			{
				actor->orders.move.smart_boost = true;
			}
		}
	}
}

/* ---------- behavior_cure_isolation */

bool cure_isolation_test_vector(long actor_index, real_vector3d *target_vector, path_state *ps)
{
	actor_datum *actor = actor_get(actor_index);
	pathfinding_data *pf_data = global_pathfinding_data_get();
	real last_z = actor->input.position.body_position.z;
	real const k_step_length = 0.25f;
	short const step_count = 4;
	real distance = 0.0f;
	struct collision_result collision_result;
	bool result = false;
	real_point3d start_point = actor->input.position.body_position;
	if (actor->input.pathfinding_sector_index != NONE)
	{
		path_collision_result ray2d_result;
		pathfinding_test_ray2d(pf_data, &actor->input.position.body_position, actor->input.pathfinding_sector_index, NONE, target_vector, 5.0f, &ray2d_result);
		start_point = ray2d_result.point;
		distance = ray2d_result.t;
		if (global_collision_log_enable)
		{
			match_assert(BEHAVIOR_CURE_ISOLATION_INL, 0x2e, global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
			global_current_collision_users[global_current_collision_user_depth] = _collision_user_ai_path;
			global_current_collision_user_depth++;
		}
		bool ray_obstructed = collision_test_vector(k_movement_collision_flags, &start_point, global_down3d, actor->meta.unit_index, NONE, &collision_result);
		if (global_collision_log_enable)
		{
			match_assert(BEHAVIOR_CURE_ISOLATION_INL, 0x30, global_current_collision_user_depth > 1);
			global_current_collision_user_depth--;
		}
		if (ray_obstructed)
		{
			start_point = collision_result.point;
		}
	}

	real_point3d test_point;
	point_from_line3d(&start_point, global_up3d, 0.2f, &test_point);
	for (short ray_index = 0; ray_index < step_count; ray_index++)
	{
		real_point3d origin;
		point_from_line3d(&start_point, target_vector, (real)(ray_index + 1) * k_step_length, &origin);
		point_from_line3d(&origin, global_up3d, 0.4f, &origin);
		real_vector3d test_vector;
		vector_from_points3d(&test_point, &origin, &test_vector);
		if (global_collision_log_enable)
		{
			match_assert(BEHAVIOR_CURE_ISOLATION_INL, 0x46, global_current_collision_user_depth < MAXIMUM_COLLISION_USER_STACK_DEPTH);
			global_current_collision_users[global_current_collision_user_depth] = _collision_user_ai_path;
			global_current_collision_user_depth++;
		}
		bool ray_obstructed = collision_test_vector(k_movement_collision_flags, &test_point, &test_vector, actor->meta.unit_index, NONE, &collision_result);
		if (global_collision_log_enable)
		{
			match_assert(BEHAVIOR_CURE_ISOLATION_INL, 0x48, global_current_collision_user_depth > 1);
			global_current_collision_user_depth--;
		}
		if (!ray_obstructed)
		{
			ai_point3d ai_point;
			long sector_index = sector_index_from_point(pf_data, &origin, global_up3d, &ai_point, collision_result);
			if (collision_result.point.z < (last_z + 0.1f) && start_point.z - collision_result.point.z < 2.0f)
			{
				if (sector_index != NONE &&
					(ps == NULL || path_node_from_hash_table(ps, sector_index) == NONE) &&
					sector_test_flag(pathfinding_get_sector(pf_data, sector_index), _sector_walkable) &&
					(!sector_test_flag(pathfinding_get_sector(pf_data, sector_index), _sector_breakable) ||
						!sector_broken(pf_data, pathfinding_get_sector(pf_data, sector_index))))
				{
					result = actor_set_persistent_movement_override(actor_index, &actor->input.position.body_position, target_vector,
						(real)(ray_index + 1) * k_step_length + distance + 0.5f,
						(short)(game_seconds_to_ticks_round(1.0f) * distance + game_seconds_to_ticks_round(1.5f)));
					break;
				}
				last_z = collision_result.point.z;
			}
			else
			{
				break;
			}
		}
		else
		{
			break;
		}
	}
	return result;
}

bool cure_isolation_visible_enemy(long actor_index, path_state *ps)
{
	actor_prop_ref_iterator iterator;
	real nearest_distance = k_real_max;
	long nearest_prop_index = NONE;
	bool made_attempt = false;
	actor_prop_ref_iterator_new(&iterator, actor_index);
	prop_ref_datum *prop_ref;
	while ((prop_ref = actor_prop_ref_iterator_next(&iterator)) != NULL)
	{
		if (prop_ref->tracking_index != NONE && prop_ref->visibility >= _actor_perception_full && prop_ref->distance < nearest_distance)
		{
			nearest_distance = prop_ref->distance;
			nearest_prop_index = iterator.index;
		}
	}
	if (nearest_prop_index != NONE)
	{
		actor_datum *actor = actor_get(actor_index);
		prop_ref_datum *pref = prop_ref_get(nearest_prop_index);
		prop_state *prop_state = prop_state_get(pref);
		real_point3d const *target_point = &prop_state->body_position;
		real_vector3d target_vector;
		vector_from_points3d(&actor->input.position.body_position, target_point, &target_vector);
		target_vector.k = 0.0f;
		if (normalize3d(&target_vector) == 0.0f)
		{
			target_vector = actor->input.facing_vector;
		}
		cure_isolation_test_vector(actor_index, &target_vector, ps);
		made_attempt = true;
	}
	return made_attempt;
}

bool cure_isolation_undirected(long actor_index, path_state *ps)
{
	real_vector3d test_vectors[8];
	actor_datum *actor = actor_get(actor_index);
	real_vector3d forward = actor->input.facing_vector;
	if (forward.k != 0.0f)
	{
		forward.k = 0.0f;
		if (normalize3d(&forward) == 0.0f)
		{
			forward = *global_forward3d;
		}
	}
	real_vector3d left;
	left.i = -forward.j;
	left.j = forward.i;
	left.k = forward.k;

	test_vectors[0] = forward;
	scale_vector3d(&forward, 0.70710677f, &test_vectors[1]);
	point_from_line3d((real_point3d *)&test_vectors[1], &left, 0.70710677f, (real_point3d *)&test_vectors[1]);
	scale_vector3d(&forward, 0.70710677f, &test_vectors[2]);
	point_from_line3d((real_point3d *)&test_vectors[2], &left, -0.70710677f, (real_point3d *)&test_vectors[2]);
	test_vectors[3] = left;
	scale_vector3d(&left, -1.0f, &test_vectors[4]);
	scale_vector3d(&forward, -0.70710677f, &test_vectors[5]);
	point_from_line3d((real_point3d *)&test_vectors[5], &left, 0.70710677f, (real_point3d *)&test_vectors[5]);
	scale_vector3d(&forward, -0.70710677f, &test_vectors[6]);
	point_from_line3d((real_point3d *)&test_vectors[6], &left, -0.70710677f, (real_point3d *)&test_vectors[6]);
	scale_vector3d(&forward, -1.0f, &test_vectors[7]);

	for (short ray_index = 0; ray_index < 8; ray_index++)
	{
		if (cure_isolation_test_vector(actor_index, &test_vectors[ray_index], ps))
		{
			break;
		}
	}
	return true;
}

/* ---------- behavior_deploy_turret */

bool deploy_turret_find_destination(
	long actor_index,
	long *excluded_points,
	short excluded_count,
	ai_point3d *point_ref,
	long *sector_index_ref,
	long *out_point_ref)
{
	actor_datum *actor = actor_get(actor_index);
	bool result = false;
	match_assert(BEHAVIOR_DEPLOY_TURRET_INL, 0x1a, point_ref);
	match_assert(BEHAVIOR_DEPLOY_TURRET_INL, 0x1b, sector_index_ref);
	if (actor->target.target_prop_index != NONE)
	{
		prop_state *target = prop_state_get(actor->target.target_prop_index);
		scenario *scenario = global_scenario_get();
		real_point3d *target_point = &target->body_position;
		if (scenario->cs_script_data.count > 0)
		{
			cs_script_data *script_data = cs_scenario_get_script_data(scenario);
			real best_score = k_real_max;
			path_input input;
			actor_path_input_new(actor_index, &input);
			path_input_set_search_bounds(&input, k_max_linear_point_distance);
			special_movement movement;
			actor_special_movement_new(actor_index, &movement);
			bool path_valid = false;
			c_path_state search_state;
			path_state_new(&input, search_state.m_path_state, NULL, NULL, &movement);
			if (path_state_find(search_state.m_path_state))
			{
				path_valid = true;
			}
			for (short set_index = 0; set_index < script_data->point_sets.count; set_index++)
			{
				cs_point_set *point_set = TAG_BLOCK_GET_ELEMENT(&script_data->point_sets, set_index, cs_point_set);
				if (TEST_BIT(point_set->flags, _cs_point_set_turret_deployment_bit) && point_set->manual_bsp_index == global_structure_bsp_index_get())
				{
					for (short point_index = 0; point_index < point_set->point_data.count; point_index++)
					{
						long cs_point_ref = CS_POINT_REF_NEW(set_index, point_index);
						bool exclude = false;
						for (short excluded_index = 0; excluded_index < excluded_count; excluded_index++)
						{
							if (excluded_points[excluded_index] == cs_point_ref)
							{
								exclude = true;
								break;
							}
						}
						if (!exclude)
						{
							cs_point *point = TAG_BLOCK_GET_ELEMENT(&point_set->point_data, point_index, cs_point);
							if (ai_distance_squared3d(&point->position, &actor->input.position.body_position) < SQR(k_max_linear_point_distance))
							{
								real path_distance;
								path_state_estimated_distance(search_state.m_path_state, &point->position, point->sector_index, &path_distance, NULL, NULL);
								if (path_distance < k_real_max)
								{
									real target_distance = ai_distance3d(&point->position, target_point);
									real score = target_distance + path_distance;
									real alignment;
									real_vector3d target_direction;
									ai_vector_from_points3d(target_point, &point->position, &target_direction);
									if (normalize3d(&target_direction) > 0.0f)
									{
										real_vector3d point_direction;
										point_direction.i = cosine(point->facing.yaw);
										point_direction.j = sine(point->facing.yaw);
										point_direction.k = 0.0f;
										alignment = -dot_product3d(&point_direction, &target_direction);
										if (alignment > 0.0f)
										{
											score = (2.0f - alignment) * score;
										}
										else
										{
											score = k_real_max;
										}
									}
									else
									{
										score = k_real_max;
									}
									if (score < best_score)
									{
										best_score = score;
										*point_ref = point->position;
										*sector_index_ref = point->sector_index;
										*out_point_ref = cs_point_ref;
										result = true;
									}
								}
							}
						}
					}
				}
			}
		}
	}
	return result;
}

void behavior_deploy_turret_setup(behavior_state *state, long cs_index)
{
	if (valid_point_ref(cs_index))
	{
		state->deploy_turret.scripted_cs_index_valid = true;
		state->deploy_turret.scripted_cs_index = cs_index;
	}
}

short behavior_deploy_turret_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	short result = _desire_none;
	if (actor->state.carrying_turret && !actor->state.suppress_combat && actor->target.target_prop_index != NONE)
	{
		result = _desire_important;
	}
	return result;
}

bool behavior_deploy_turret_activate(long actor_index, behavior_state *state)
{
	bool result = true;
	deploy_turret_data *state_data = &state->deploy_turret;
	actor_path_clear(actor_index);
	state_data->turret_deployed = false;
	state_data->deployed_vehicle_index = NONE;
	state_data->excluded_point_count = 0;
	state_data->alignment_valid = false;
	return result;
}

short behavior_deploy_turret_next(long actor_index, behavior_state *state, behavior_state *next_data)
{
	short result = k_behavior_return_continue;
	actor_datum *actor = actor_get(actor_index);
	deploy_turret_data *state_data = &state->deploy_turret;
	if (actor_path_finished(actor_index))
	{
		if (actor->state.carrying_turret)
		{
			if (!unit_is_busy(actor->meta.unit_index))
			{
				bool launch = true;
				if (state_data->alignment_valid)
				{
					launch = dot_product3d(&state_data->alignment_vector, &actor->input.facing_vector) > 0.9f;
				}
				if (launch)
				{
					unit_action_request request;
					request.type = _unit_action_deploy_turret;
					request.deploy_turret.alignment_valid = state_data->alignment_valid;
					if (state_data->alignment_valid)
					{
						request.deploy_turret.alignment = state_data->alignment_vector;
					}
					state_data->turret_deployed = unit_action_submit(actor->meta.unit_index, &request);
				}
			}
		}
		else if (!unit_is_busy(actor->meta.unit_index))
		{
			result = k_behavior_return_none;
			if (state_data->deployed_vehicle_index != NONE)
			{
				vehicle_datum *vehicle = vehicle_get(state_data->deployed_vehicle_index);
				struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
				match_assert(BEHAVIOR_DEPLOY_TURRET_INL, 0xfc, vehicle_definition);
				short gunner_seat_index = NONE;
				for (short seat_index = 0; seat_index < vehicle_definition->unit.seats.count; seat_index++)
				{
					unit_seat *seat = TAG_BLOCK_GET_ELEMENT(&vehicle_definition->unit.seats, seat_index, unit_seat);
					if (seat->flags.test(_unit_seat_gunner_bit))
					{
						gunner_seat_index = seat_index;
						break;
					}
				}
				if (gunner_seat_index != NONE && !unit_seat_filled(state_data->deployed_vehicle_index, gunner_seat_index))
				{
					unit_action_request request;
					request.type = _unit_action_vehicle_enter;
					request.vehicle_enter.vehicle_index = state_data->deployed_vehicle_index;
					request.vehicle_enter.seat_index = gunner_seat_index;
					request.vehicle_enter.immediate = false;
					request.vehicle_enter.force_entry = false;
					unit_action_submit(actor->meta.unit_index, &request);
				}
			}
		}
	}
	return result;
}

bool behavior_deploy_turret_perform(long actor_index, behavior_state *data)
{
	bool result = true;
	actor_datum *actor = actor_get(actor_index);
	if (actor->meta.pathfinding_timeslice && !actor_path_executing(actor_index) && !actor_path_finished(actor_index))
	{
		deploy_turret_data *turret_data = &data->deploy_turret;
		long sector_index = NONE;
		long point_ref = NONE;
		ai_point3d destination;
		if (turret_data->scripted_cs_index_valid)
		{
			struct cs_point const *cs_point = cs_point_get(turret_data->scripted_cs_index);
			point_ref = turret_data->scripted_cs_index;
			match_assert(BEHAVIOR_DEPLOY_TURRET_INL, 0x132, cs_point);
			destination = cs_point->position;
			sector_index = cs_point->sector_index;
		}
		else
		{
			deploy_turret_find_destination(
				actor_index,
				turret_data->excluded_point_refs,
				turret_data->excluded_point_count,
				&destination,
				&sector_index,
				&point_ref);
		}
		if (point_ref != NONE)
		{
			if (actor_move_to_point(actor_index, &destination, sector_index, NONE, false))
			{
				cs_point const *point = cs_point_get(point_ref);
				result = true;
				turret_data->alignment_vector.i = cosine(point->facing.yaw);
				turret_data->alignment_vector.j = sine(point->facing.yaw);
				turret_data->alignment_vector.k = 0.0f;
				turret_data->alignment_valid = true;
			}
			else if (turret_data->excluded_point_count < k_maximum_excluded_turret_points)
			{
				turret_data->excluded_point_refs[turret_data->excluded_point_count] = point_ref;
				turret_data->excluded_point_count++;
			}
			else
			{
				result = false;
			}
		}
		else
		{
			result = false;
		}
	}
	return result;
}

void behavior_deploy_turret_update(long actor_index, behavior_state *state)
{
}

void behavior_deploy_turret_control(long actor_index, behavior_state *state)
{
	actor_datum *actor = actor_get(actor_index);
	if (actor_path_finished(actor_index))
	{
		deploy_turret_data *deploy_data = &state->deploy_turret;
		if (deploy_data->alignment_valid)
		{
			actor->orders.look.aim_type = _aim_type_facing_fixed;
			actor->orders.look.aim_direction.type = _direction_specification_vector;
			actor->orders.look.aim_direction.vector = deploy_data->alignment_vector;
			actor->orders.move.move_face_exactly = true;
		}
	}
}

void behavior_deploy_turret_flush_object(long actor_index, behavior_state *data, long deleted_object_index)
{
	if (data->deploy_turret.deployed_vehicle_index == deleted_object_index)
	{
		data->deploy_turret.deployed_vehicle_index = NONE;
	}
}

void ai_handle_deployed_turret(long actor_index, long deployed_object_index)
{
	actor_datum *actor = actor_get(actor_index);
	long layer_index = actor_executing_layer(actor_index, _deploy_turret_behavior);
	if (layer_index != NONE)
	{
		behavior_state *data = &actor->state.behavior_states[layer_index];
		match_assert(BEHAVIOR_DEPLOY_TURRET_INL, 0x1ad, data->behavior_index == _deploy_turret_behavior);
		deploy_turret_data *turret_data = &data->deploy_turret;
		turret_data->deployed_vehicle_index = deployed_object_index;
	}
	actor->state.carrying_turret = false;
}

/* ---------- behavior_vehicle_flip */

static bool flipped_vehicle_accessible(long vehicle_index)
{
	bool result = false;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	real speed = magnitude3d(&vehicle->object.translational_velocity);
	if (speed < 0.2f)
	{
		result = true;
	}
	return result;
}

static void actor_set_ready(long actor_index, bool ready, vehicle_flip_data *flip, joint_vehicle_flip_data *jflip)
{
	if (ready)
	{
		if (!TEST_BIT(flip->flags, _vehicle_flip_ready_bit))
		{
			jflip->num_ready += 1;
			SET_BIT(flip->flags, _vehicle_flip_ready_bit, true);
		}
	}
	else if (TEST_BIT(flip->flags, _vehicle_flip_ready_bit))
	{
		jflip->num_ready -= 1;
		SET_BIT(flip->flags, _vehicle_flip_ready_bit, false);
	}
}

static bool try_direction(
	long actor_index,
	long vehicle_index,
	ai_point3d *point,
	long sector_index,
	real_vector3d *direction,
	short position_index,
	bool check_sides,
	ai_point3d *out_point,
	long *out_sector_index)
{
	bool result = false;
	vehicle_datum *vehicle = vehicle_get(vehicle_index);
	character_vehicle_properties *vehicle_properties = character_vehicle_properties_get(actor_index, vehicle->definition_index);
	real_vector3d local_direction;
	ai_reference_frame_inverse_transform_vector(point->reference_frame, direction, &local_direction);
	match_assert(BEHAVIOR_VEHICLE_FLIP_INL, 0x44, (position_index >= 0) && (position_index < 3));
	if (vehicle_properties != NULL)
	{
		real dist = 0.8f * vehicle_properties->ai_pathfinding_radius;
		path_collision_result hits[3];
		if (!pathfinding_test_ray2d(
			global_pathfinding_data_get(),
			&point->point,
			sector_index,
			NONE,
			&local_direction,
			dist,
			&hits[0]))
		{
			if (check_sides)
			{
				real_vector3d forward;
				ai_reference_frame_inverse_transform_vector(
					point->reference_frame,
					&vehicle->object.forward,
					&forward);
				forward.k = 0.0f;
				if (normalize3d(&forward) != 0.0f)
				{
					if (!pathfinding_test_ray2d(
						global_pathfinding_data_get(),
						&hits[0].point,
						hits[0].sector_index,
						NONE,
						&forward,
						0.5f,
						&hits[1]))
					{
						scale_vector3d(&forward, -1.0f, &forward);
						result = !pathfinding_test_ray2d(
							global_pathfinding_data_get(),
							&hits[0].point,
							hits[0].sector_index,
							NONE,
							&forward,
							0.5f,
							&hits[2]);
					}
				}
			}
			else
			{
				result = true;
			}
			if (result)
			{
				if (out_point != NULL)
				{
					out_point->point = hits[position_index].point;
					out_point->reference_frame = point->reference_frame;
				}
				if (out_sector_index != NULL)
				{
					*out_sector_index = hits[position_index].sector_index;
				}
			}
		}
	}
	return result;
}

static bool vehicle_flip_find_target(long actor_index, vehicle_flip_data *flip, joint_vehicle_flip_data *joint_flip)
{
	bool result = false;
	vehicle_datum *vehicle = vehicle_get(flip->vehicle_index);
	long pref_index = prop_ref_get_by_object_index(actor_index, flip->vehicle_index, false);
	if (pref_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(pref_index);
		prop_state *state = prop_state_get(pref);
		prop_find_pathfinding_location(pref_index);
		if (state->pathfinding_sector_index != NONE)
		{
			real_vector3d base_direction = vehicle->object.up;
			base_direction.k = 0.0f;
			if (normalize3d(&base_direction) == 0.0f)
			{
				cross_product3d(
					&vehicle->object.up,
					&vehicle->object.forward,
					&base_direction);
			}
			ai_reference_frame_inverse_transform_vector(state->pathfinding_point.reference_frame, &base_direction, &base_direction);
			ai_point3d position;
			long target_sector_index;
			result = try_direction(
				actor_index,
				flip->vehicle_index,
				&state->pathfinding_point,
				state->pathfinding_sector_index,
				&base_direction,
				flip->position_index,
				joint_flip->num_required > 1,
				&position,
				&target_sector_index);
			if (!result)
			{
				scale_vector3d(&base_direction, -1.0f, &base_direction);
				result = try_direction(
					actor_index,
					flip->vehicle_index,
					&state->pathfinding_point,
					state->pathfinding_sector_index,
					&base_direction,
					flip->position_index,
					joint_flip->num_required > 1,
					&position,
					&target_sector_index);
			}
			if (result)
			{
				flip->target_point = position;
				flip->target_sector_index = target_sector_index;
				scale_vector3d(&base_direction, -1.0f, &joint_flip->target_direction);
			}
		}
	}
	SET_BIT(flip->flags, _vehicle_flip_target_valid_bit, result);
	return result;
}

bool behavior_vehicle_flip_perform(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	bool success = true;
	actor_datum *actor = actor_get(actor_index);
	vehicle_flip_data *flip = &data->joint.vehicle_flip;
	joint_vehicle_flip_data *jflip = &jdata->vehicle_flip;
	if (jflip->vehicle_index == NONE || data->joint.vehicle_flip.vehicle_index == NONE)
	{
		success = false;
	}
	else
	{
		if (flip->position_index == NONE && jdata->status == _joint_status_started)
		{
			flip->position_index = jflip->current_position_index;
			jflip->current_position_index++;
		}
		if (flip->position_index != NONE)
		{
			match_assert(BEHAVIOR_VEHICLE_FLIP_INL, 0x18d, (flip->position_index >= 0) && (flip->position_index < 3));
			bool vehicle_accessible = flipped_vehicle_accessible(jflip->vehicle_index);
			if (vehicle_accessible)
			{
				if (TEST_BIT(flip->flags, _vehicle_flip_target_valid_bit))
				{
					if (!TEST_BIT(flip->flags, _vehicle_flip_in_place_bit))
					{
						long pref_index = prop_ref_get_by_object_index(actor_index, jflip->vehicle_index, false);
						real distance = ai_distance3d(&actor->input.pathfinding_point, &flip->target_point);
						if (pref_index != NONE)
						{
							prop_ref_datum *pref = prop_ref_get(pref_index);
							if (pref->stimulus == _prop_stimulus_bump && distance < 0.4f)
							{
								SET_BIT(flip->flags, _vehicle_flip_in_place_bit, true);
								SET_BIT(flip->flags, _vehicle_flip_finished_path_bit, true);
							}
						}
						if (!TEST_BIT(flip->flags, _vehicle_flip_in_place_bit) && TEST_BIT(flip->flags, _vehicle_flip_finished_path_bit) && distance < 0.4f)
						{
							SET_BIT(flip->flags, _vehicle_flip_in_place_bit, true);
							actor_path_clear(actor_index);
						}
						if (actor_path_finished(actor_index))
						{
							SET_BIT(flip->flags, _vehicle_flip_finished_path_bit, true);
							SET_BIT(flip->flags, _vehicle_flip_in_place_bit, true);
						}
					}
					if (TEST_BIT(flip->flags, _vehicle_flip_in_place_bit) && dot_product3d(&actor->input.facing_vector, &jflip->target_direction) > 0.95f)
					{
						actor_set_ready(actor_index, true, flip, jflip);
					}
				}
				else
				{
					SET_BIT(flip->flags, _vehicle_flip_in_place_bit, false);
					actor_set_ready(actor_index, false, flip, jflip);
				}
				if (jflip->num_ready == jdata->num_members)
				{
					unit_action_request request;
					request.type = _unit_action_vehicle_flip;
					request.vehicle_flip.flipper_unit_index = actor->meta.unit_index;
					unit_action_submit(flip->vehicle_index, &request);
				}
			}
			else
			{
				actor_set_ready(actor_index, false, flip, jflip);
				SET_BIT(flip->flags, _vehicle_flip_in_place_bit, false);
				SET_BIT(flip->flags, _vehicle_flip_target_valid_bit, false);
			}
			if (actor->meta.pathfinding_timeslice && vehicle_accessible && !TEST_BIT(flip->flags, _vehicle_flip_in_place_bit))
			{
				if (vehicle_flip_find_target(actor_index, flip, jflip))
				{
					bool modified = false;
					real_point3d world_target_point;
					ai_point_get_position(&flip->target_point, &world_target_point);
					match_assert(BEHAVIOR_VEHICLE_FLIP_INL, 0x1f0, TEST_BIT(flip->flags, _vehicle_flip_target_valid_bit));
					ai_point3d unused_point;
					long unused_sector;
					if (vehicle_find_destination(
						actor_index,
						flip->vehicle_index,
						&world_target_point,
						&unused_point,
						&unused_sector,
						&modified,
						false))
					{
						success = actor_move_to_point(
							actor_index,
							&flip->target_point,
							flip->target_sector_index,
							modified ? NONE : flip->vehicle_index,
							false);
					}
					if (!success)
					{
						actor_relinquish_pathfinding_timeslice(actor_index);
					}
				}
				else
				{
					success = false;
				}
			}
		}
	}
	return success;
}

void behavior_vehicle_flip_update(long actor_index, behavior_state *state, joint_state_datum *jdata)
{
}

void behavior_vehicle_flip_control(long actor_index, behavior_state *data, joint_state_datum *jdata)
{
	actor_datum *actor = actor_get(actor_index);
	vehicle_flip_data *flip = &data->joint.vehicle_flip;
	joint_vehicle_flip_data *jflip = &joint_state_get(data->joint.jindex)->vehicle_flip;
	if (jdata->status == _joint_status_pending)
	{
		actor->orders.look.aim_type = _aim_type_default;
		actor->orders.look.aim_direction.type = _direction_specification_target;
		if (actor->state.combat_status >= _actor_combat_status_visible)
		{
			actor->orders.combat.shoot_at_target = true;
			actor->orders.look.aim_type = _aim_type_facing;
			actor->orders.look.aim_direction.type = _direction_specification_target;
		}
	}
	else if (TEST_BIT(flip->flags, _vehicle_flip_in_place_bit) && TEST_BIT(flip->flags, _vehicle_flip_target_valid_bit))
	{
		actor->orders.look.aim_type = _aim_type_facing;
		actor->orders.look.aim_direction.type = _direction_specification_vector;
		actor->orders.look.aim_direction.vector = jflip->target_direction;
		actor->orders.move.move_face_exactly = true;
		actor->control.path.destination_orders.destination_tolerance = 0.2f;
	}
	else
	{
		actor->orders.look.look_type = _look_type_default;
		actor->orders.look.look_direction.type = _direction_specification_object;
		actor->orders.look.look_direction.object_index = flip->vehicle_index;
		actor->orders.look.idle_look_type = NONE;
	}
}

void behavior_vehicle_flip_flush_object(long actor_index, behavior_state *data, long deleted_object_index)
{
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	if ((TEST_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_has_vehicle_bit) && data->joint.vehicle_flip.vehicle_index == deleted_object_index) ||
		jdata->vehicle_flip.vehicle_index == deleted_object_index)
	{
		SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_has_vehicle_bit, false);
		data->joint.vehicle_flip.vehicle_index = NONE;
		SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_target_valid_bit, false);
		jdata->vehicle_flip.vehicle_index = NONE;
	}
}

void behavior_vehicle_flip_flush_structure_indices(long actor_index, behavior_state *data)
{
	SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_target_valid_bit, false);
	data->joint.vehicle_flip.target_sector_index = 0;
}

static short behavior_vehicle_flip_get_desire(long actor_index)
{
	short result = _desire_none;
	joint_invitation_iterator iterator;
	joint_invitation_iterator_new(actor_index, _vehicle_flip_behavior, &iterator);
	if (joint_invitation_iterator_next(&iterator) != NULL)
	{
		result = _desire_important;
	}
	return result;
}

static long behavior_vehicle_flip_activate(long actor_index, behavior_state *data)
{
	bool result = false;
	long jindex = NONE;
	long vehicle_index = NONE;
	actor_datum *actor = actor_get(actor_index);
	if (TEST_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_has_vehicle_bit))
	{
		vehicle_index = data->joint.vehicle_flip.vehicle_index;
	}
	if (actor->target.target_prop_index != NONE)
	{
		prop_ref_datum *pref = prop_ref_get(actor->target.target_prop_index);
		prop_view *view = prop_view_get(pref);
		if (view != NULL)
		{
			joint_state_datum *jdata;
			joint_invitation_iterator iterator;
			joint_invitation_iterator_new(actor_index, _vehicle_flip_behavior, &iterator);
			invitation_data *invitation;
			while ((invitation = joint_invitation_iterator_next(&iterator)) != NULL)
			{
				joint_state_datum *joint_state = joint_state_get(invitation->jindex);
				if ((vehicle_index == NONE || joint_state->vehicle_flip.vehicle_index == vehicle_index) &&
					joint_accept(actor_index, iterator.invitation_index, data))
				{
					jindex = invitation->jindex;
					break;
				}
			}
			if (jindex == NONE && vehicle_index != NONE)
			{
				jindex = joint_new(actor_index, data);
			}
			if (jindex != NONE)
			{
				jdata = joint_state_get(jindex);
				result = true;
				if (data->joint.initiator)
				{
					match_assert(BEHAVIOR_VEHICLE_FLIP_INL, 0x11a, vehicle_index != NONE);
					jdata->vehicle_flip.vehicle_index = vehicle_index;
					jdata->vehicle_flip.num_ready = 0;
					jdata->vehicle_flip.current_position_index = 0;
					vehicle_datum *vehicle = vehicle_get(vehicle_index);
					struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
					if (vehicle_definition->vehicle.vehicle_size > 0)
					{
						jdata->vehicle_flip.num_required = 3;
					}
					else
					{
						jdata->vehicle_flip.num_required = 1;
					}
				}
				SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_ready_bit, false);
				SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_in_place_bit, false);
				SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_has_vehicle_bit, true);
				SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_target_valid_bit, false);
				SET_BIT(data->joint.vehicle_flip.flags, _vehicle_flip_finished_path_bit, false);
				data->joint.vehicle_flip.vehicle_index = jdata->vehicle_flip.vehicle_index;
				data->joint.vehicle_flip.position_index = NONE;
			}
		}
	}
	if (result)
	{
		match_assert(BEHAVIOR_VEHICLE_FLIP_INL, 0x13e, jindex != NONE);
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

static short behavior_vehicle_flip_next(long actor_index, behavior_state *data, behavior_state *new_data)
{
	short result = k_behavior_return_continue;
	joint_state_datum *jdata = joint_state_get(data->joint.jindex);
	bool finished = false;
	if (jdata->vehicle_flip.vehicle_index == NONE || data->joint.vehicle_flip.vehicle_index == NONE)
	{
		finished = true;
	}
	else if (jdata->num_members < jdata->vehicle_flip.num_required)
	{
		finished = true;
	}
	else if (!vehicle_is_flipped(jdata->vehicle_flip.vehicle_index))
	{
		finished = true;
	}
	if (finished)
	{
		jdata->status = _joint_status_finished;
		result = k_behavior_return_none;
	}
	return result;
}

static short behavior_vehicle_flip_select_actors(
	long actor_index,
	long jindex,
	behavior_state *data,
	ai_information_data *info)
{
	short result = 0;
	actor_datum *actor = actor_get(actor_index);
	joint_state_datum *jdata = joint_state_get(jindex);
	real_point3d vehicle_position;
	object_get_origin(jdata->vehicle_flip.vehicle_index, &vehicle_position);
	if (jdata->vehicle_flip.num_required > 1)
	{
		clump_actor_iterator iterator;
		clump_actor_iterator_new(&iterator, actor->meta.clump_index);
		actor_datum *reservation_actor;
		while ((reservation_actor = clump_actor_iterator_next(&iterator)) != NULL)
		{
			if (reservation_actor != actor)
			{
				real dist = distance3d(&reservation_actor->input.position.body_position, &vehicle_position);
				if (dist < 10.0f)
				{
					real priority = 1.0f / (dist + 0.1f);
					if (invite_actor(actor_index, iterator.index, jindex, _desire_important, priority))
					{
						result++;
					}
				}
			}
		}
	}
	return result;
}

/* ---------- behaviors */

long ambush_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
long dive_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long avoid_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long melee_charge_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_certain, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long leaping_melee_charge_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_certain, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long vehicle_charge_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_certain, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);
long vehicle_cover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);
long impulse_proximity_ambush_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
long cower_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
long impulse_danger_crouch_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long impulse_grenade_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long behavior_formation_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long idle_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_idle) | ALL_VEHICLE_CONDITIONS;
long investigate_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
long shoot_corpse_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long check_friend_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long postcombat_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_active) | ALL_VEHICLE_CONDITIONS;
long presearch_uncover_impulse_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long impulse_grenade_uncover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long presearch_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long impulse_danger_retreat_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
long impulse_low_shield_retreat_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
long impulse_nowhere_to_run_ambush_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
long search_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
long pursuit_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
long proximity_melee_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long damage_vehicle_cover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_definite, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);
long danger_cover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_definite, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long exposed_rear_cover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_definite, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);
long stunned_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long suppress_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
long uncover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
long impulse_vehicle_turtle_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);
long impulse_vehicle_entry_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long impulse_vehicle_entry_engage_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
long vehicle_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
long vehicle_exit_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_passenger);
long impulse_danger_vehicle_exit_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver) | VEHICLE_CONDITION(_vehicle_passenger);
long vehicle_fight_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);
long ready_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_passenger);
static long alert_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
static long vehicle_avoid_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);
static long vehicle_ram_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver);
static long cover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
static long impulse_vulnerable_enemy_ambush_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
static long coordinated_ambush_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
static long impulse_anti_vehicle_grenade_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static long impulse_evasion_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static long engage_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
static long fight_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_passenger);
static long flee_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
static long follow_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
static long overheated_weapon_retreat_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static long impulse_scary_target_retreat_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
static long impulse_proximity_retreat_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
static long retreat_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
static long postsearch_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_certain) | VEHICLE_CONDITION(_vehicle_none);
static long pursuit_sync_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static long self_preservation_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
static long surprise_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static long vehicle_flip_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_alert, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static long destroy_obstacle_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static long destroy_cover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
static long leap_on_cover_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
static long emerge_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);
static long coverfriend_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_idle, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver);
static long board_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_uninspected, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS;
static long stalk_condition_flags = COMBAT_STATUS_CONDITIONS(_actor_combat_status_visible, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none);

child_entry behavior_alert_children[] =
{
	{ _vehicle_engage_patrol_impulse, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_engage_wander_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	/* the original leaves the timer at 0, so this entry also sets the timer of the vehicle entry */
	{ _guard_behavior, false, _vehicle_impulse_check_timer, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_ambush_children[] =
{
	{ _null_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_cower_children[] =
{
	{ _vulnerable_enemy_ambush_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _proximity_ambush_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _flee_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _coordinated_ambush_behavior, true, _coordinated_ambush_check_timer, 2.0f, NULL, _child_entry_pre },
};

child_entry behavior_engage_children[] =
{
	{ _evasion_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _danger_cover_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _damage_vehicle_cover_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _exposed_rear_cover_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _player_endangered_cover_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _scary_target_self_preservation_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _unreachable_enemy_self_preservation_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _stalk_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _board_behavior, true, _vehicle_board_timer, 1.0f, NULL, _child_entry_pre },
	{ _proximity_self_preserve_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _grenade_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _anti_vehicle_grenade_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _surprise_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_entry_engage_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _melee_leaping_charge_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _melee_charge_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _danger_crouch_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _fight_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_avoid_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_charge_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_fight_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _presearch_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _search_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _berserk_wander_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_engage_patrol_impulse, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_engage_wander_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _guard_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_idle_children[] =
{
	{ _sleep_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _patrol_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _wander_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _guard_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _null_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_postcombat_children[] =
{
	{ _shoot_corpse_behavior, false, _child_entry_timer_once, -1.0f, NULL, _child_entry_pre },
	{ _guard_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_postpostcombat_children[] =
{
	{ _check_friend_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _postcombat_approach_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _guard_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_presearch_children[] =
{
	{ _leap_on_cover_behavior, false, _child_entry_timer_once, -1.0f, NULL, _child_entry_pre },
	{ _grenade_uncover_impulse, false, _grenade_uncover_check_timer, 1.0f, NULL, _child_entry_pre },
	{ _destroy_cover_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _presearch_uncover_impulse, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _suppress_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _guard_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_retreat_children[] =
{
	{ _retreat_grenade_impulse, true, _child_entry_timer_once, -1.0f, NULL, _child_entry_pre },
	{ _flee_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _nowhere_to_run_ambush_impulse, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _cower_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_root_children[] =
{
	{ _stunned_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _obey_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _dive_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _smash_obstacle_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _retreat_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _overheated_weapon_retreat_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _low_shield_retreat_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _scary_target_retreat_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _danger_retreat_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _proximity_retreat_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _avoid_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _danger_vehicle_exit_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _pickup_player_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_turtle_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_exit_impulse, true, _self_preserve_vehicle_exit_timer, 1.0f, NULL, _child_entry_pre },
	{ _self_preservation_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_entry_impulse, true, _vehicle_impulse_check_timer, 0.5f, NULL, _child_entry_pre },
	{ _vehicle_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_reentry_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_flip_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_pickup_behavior, true, _vehicle_pickup_timer, 2.5f, NULL, _child_entry_pre },
	{ _engage_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_avoid_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _postcombat_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _alert_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _idle_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_search_children[] =
{
	{ _uncover_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _coverme_investigate_impulse, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _investigate_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _pursuit_sync_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _find_pursuit_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_self_preservation_children[] =
{
	{ _board_behavior, true, _vehicle_board_timer, 1.0f, NULL, _child_entry_pre },
	{ _proximity_melee_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _anti_vehicle_grenade_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _danger_crouch_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_avoid_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _evasion_impulse, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _vehicle_cover_behavior, true, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
	{ _cover_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

child_entry behavior_ready_children[] =
{
	{ _null_behavior, false, _child_entry_timer_none, 0.0f, NULL, _child_entry_pre },
};

static Mutex_group alert_behavior(
	_alert_behavior,
	alert_condition_flags,
	behavior_alert_get_desire,
	behavior_alert_next,
	behavior_alert_activate,
	NULL,
	NONE,
	behavior_decide_prioritized,
	NUMBEROF(behavior_alert_children),
	behavior_alert_children);

Mutex_group ambush_behavior(
	_ambush_behavior,
	ambush_condition_flags,
	NULL,
	behavior_ambush_next,
	behavior_ambush_activate,
	behavior_ambush_deactivate,
	_root_behavior,
	behavior_ambush_decide,
	NUMBEROF(behavior_ambush_children),
	behavior_ambush_children);

Behavior_impulse dive_impulse(_dive_impulse, dive_condition_flags, dive_get_impulse);

Primitive_behavior avoid_behavior(
	_avoid_behavior,
	avoid_condition_flags,
	behavior_avoid_get_desire,
	behavior_avoid_next,
	NULL,
	NULL,
	NONE,
	behavior_avoid_perform,
	NULL,
	behavior_avoid_control);

Primitive_behavior vehicle_avoid_behavior(
	_vehicle_avoid_behavior,
	vehicle_avoid_condition_flags,
	behavior_vehicle_avoid_get_desire,
	behavior_vehicle_avoid_next,
	behavior_vehicle_avoid_activate,
	NULL,
	NONE,
	behavior_vehicle_avoid_perform,
	NULL,
	behavior_vehicle_avoid_control);

static Behavior_impulse last_man_berserk_impulse(_last_man_berserk_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none), last_man_berserk_get_impulse);

static Behavior_impulse stuck_with_grenade_berserk_impulse(_stuck_with_grenade_berserk_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none), stuck_with_grenade_berserk_get_impulse);

Primitive_behavior melee_charge_behavior(
	_melee_charge_behavior,
	melee_charge_condition_flags,
	behavior_melee_charge_get_desire,
	charge_children_next,
	behavior_melee_charge_activate,
	behavior_melee_charge_deactivate,
	NONE,
	behavior_melee_charge_perform,
	NULL,
	behavior_melee_charge_control);

Primitive_behavior melee_leaping_charge_behavior(
	_melee_leaping_charge_behavior,
	leaping_melee_charge_condition_flags,
	behavior_melee_leaping_charge_get_desire,
	charge_children_next,
	behavior_melee_leaping_charge_activate,
	behavior_melee_leaping_charge_deactivate,
	NONE,
	behavior_melee_leaping_charge_perform,
	behavior_melee_leaping_charge_update,
	behavior_melee_leaping_charge_control);

Primitive_behavior vehicle_ram_behavior(
	_vehicle_ram_behavior,
	vehicle_ram_condition_flags,
	behavior_vehicle_ram_get_desire,
	behavior_vehicle_ram_next,
	behavior_vehicle_ram_activate,
	NULL,
	NONE,
	behavior_vehicle_ram_perform,
	NULL,
	behavior_vehicle_ram_control);

Primitive_behavior vehicle_charge_behavior(
	_vehicle_charge_behavior,
	vehicle_charge_condition_flags,
	behavior_vehicle_charge_get_desire,
	behavior_vehicle_charge_next,
	behavior_vehicle_charge_activate,
	behavior_vehicle_charge_deactivate,
	NONE,
	behavior_vehicle_charge_perform,
	NULL,
	behavior_vehicle_charge_control);

Primitive_behavior cover_peek_behavior(
	_cover_peek_behavior,
	cover_condition_flags,
	NULL,
	behavior_cover_peek_next,
	behavior_cover_peek_activate,
	behavior_cover_peek_deactivate,
	NONE,
	behavior_cover_peek_perform,
	behavior_cover_peek_update,
	behavior_cover_peek_control);

Primitive_behavior cover_behavior(
	_cover_behavior,
	cover_condition_flags,
	behavior_cover_get_desire,
	behavior_cover_next,
	behavior_cover_activate,
	behavior_cover_deactivate,
	NONE,
	behavior_cover_perform,
	behavior_cover_update,
	behavior_cover_control,
	NULL,
	NULL,
	NULL,
	cover_flush_structure_indices,
	NULL,
	NULL);

Primitive_behavior vehicle_cover_behavior(
	_vehicle_cover_behavior,
	vehicle_cover_condition_flags,
	behavior_vehicle_cover_get_desire,
	behavior_vehicle_cover_next,
	behavior_vehicle_cover_activate,
	NULL,
	NONE,
	behavior_vehicle_cover_perform,
	NULL,
	behavior_vehicle_cover_control);

Behavior_impulse proximity_ambush_impulse(_proximity_ambush_impulse, impulse_proximity_ambush_condition_flags, impulse_proximity_ambush_get_impulse);

Behavior_impulse vulnerable_enemy_ambush_impulse(_vulnerable_enemy_ambush_impulse, impulse_vulnerable_enemy_ambush_condition_flags, impulse_vulnerable_enemy_ambush_get_impulse);

Joint_primitive_behavior coordinated_ambush_behavior(
	_coordinated_ambush_behavior,
	coordinated_ambush_condition_flags,
	behavior_coordinated_ambush_get_desire,
	behavior_coordinated_ambush_next,
	behavior_coordinated_ambush_activate,
	NULL,
	NONE,
	NULL,
	NULL,
	NULL,
	behavior_coordinated_ambush_select_actors,
	2,
	MAX_JOINT_PARTICIPANTS,
	1.0f);

Mutex_group cower_behavior(
	_cower_behavior,
	cower_condition_flags,
	behavior_cower_get_desire,
	behavior_cower_next,
	behavior_cower_activate,
	NULL,
	NONE,
	behavior_cower_decide,
	NUMBEROF(behavior_cower_children),
	behavior_cower_children,
	NULL,
	NULL,
	NULL,
	behavior_cower_flush_structure_indices,
	NULL,
	NULL);

Behavior_impulse berserk_wander_impulse(_berserk_wander_impulse, NONE, berserk_wander_get_impulse);

Behavior_impulse danger_crouch_impulse(_danger_crouch_impulse, impulse_danger_crouch_condition_flags, danger_crouch_get_impulse);

Behavior_impulse anti_vehicle_grenade_impulse(_anti_vehicle_grenade_impulse, impulse_anti_vehicle_grenade_condition_flags, impulse_anti_vehicle_grenade_get_impulse);

Behavior_impulse grenade_impulse(_grenade_impulse, impulse_grenade_condition_flags, impulse_grenade_get_impulse);

Behavior_impulse evasion_impulse(_evasion_impulse, impulse_evasion_condition_flags, impulse_evasion_get_impulse);

Mutex_group engage_behavior(
	_engage_behavior,
	engage_condition_flags,
	behavior_engage_get_desire,
	behavior_engage_next,
	behavior_engage_activate,
	NULL,
	_root_behavior,
	behavior_engage_decide,
	NUMBEROF(behavior_engage_children),
	behavior_engage_children);

Primitive_behavior fight_behavior(
	_fight_behavior,
	fight_condition_flags,
	behavior_fight_get_desire,
	behavior_fight_next,
	behavior_fight_activate,
	NULL,
	NONE,
	behavior_fight_perform,
	behavior_fight_update,
	behavior_fight_control);

Primitive_behavior flee_behavior(
	_flee_behavior,
	flee_condition_flags,
	behavior_flee_get_desire,
	behavior_flee_next,
	behavior_flee_activate,
	behavior_flee_deactivate,
	_retreat_behavior,
	behavior_flee_perform,
	behavior_flee_update,
	behavior_flee_control,
	flee_flush_actor,
	NULL,
	NULL,
	NULL,
	flee_flush_firing_position_indices,
	NULL);

Primitive_behavior follow_behavior(
	_follow_behavior,
	follow_condition_flags,
	behavior_follow_get_desire,
	behavior_follow_next,
	behavior_follow_activate,
	NULL,
	NONE,
	behavior_follow_perform,
	behavior_follow_update,
	behavior_follow_control);

Joint_primitive_behavior formation_behavior(
	_formation_behavior,
	behavior_formation_condition_flags,
	behavior_formation_get_desire,
	behavior_formation_next,
	behavior_formation_activate,
	NULL,
	NONE,
	behavior_formation_perform,
	NULL,
	behavior_formation_control,
	behavior_formation_select_actors,
	3,
	MAX_JOINT_PARTICIPANTS,
	1.0f);

Primitive_behavior guard_behavior(
	_guard_behavior,
	NONE,
	behavior_guard_get_desire,
	behavior_guard_next,
	behavior_guard_activate,
	NULL,
	NONE,
	behavior_guard_perform,
	NULL,
	behavior_guard_control,
	NULL,
	NULL,
	NULL,
	NULL,
	behavior_guard_flush_firing_position_indices,
	NULL);

Behavior_impulse sleep_impulse(_sleep_impulse, NONE, sleep_impulse_get_impulse);

Mutex_group idle_behavior(
	_idle_behavior,
	idle_condition_flags,
	behavior_idle_get_desire,
	behavior_idle_next,
	behavior_idle_activate,
	NULL,
	NONE,
	behavior_decide_prioritized,
	NUMBEROF(behavior_idle_children),
	behavior_idle_children);

Primitive_behavior investigate_behavior(
	_investigate_behavior,
	investigate_condition_flags,
	behavior_investigate_get_desire,
	behavior_investigate_next,
	behavior_investigate_activate,
	NULL,
	NONE,
	action_investigate_perform,
	NULL,
	action_investigate_control);

static Primitive_behavior null_behavior(
	_null_behavior,
	NONE,
	behavior_null_get_desire,
	behavior_null_next,
	NULL,
	NULL,
	NONE,
	NULL,
	NULL,
	NULL);

static Primitive_behavior null_discrete_behavior(
	_null_discrete_behavior,
	NONE,
	behavior_null_get_desire,
	behavior_null_discrete_next,
	NULL,
	NULL,
	NONE,
	NULL,
	NULL,
	NULL);

Mutex_group obey_behavior(
	_obey_behavior,
	NONE,
	behavior_obey_get_desire,
	behavior_obey_next,
	behavior_obey_activate,
	behavior_obey_deactivate,
	NONE,
	behavior_obey_decide,
	0,
	NULL);

static Primitive_behavior patrol_behavior(
	_patrol_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver),
	behavior_patrol_get_desire,
	behavior_patrol_next,
	behavior_patrol_activate,
	NULL,
	NONE,
	behavior_patrol_perform,
	NULL,
	behavior_patrol_control);

Primitive_behavior shoot_corpse_behavior(
	_shoot_corpse_behavior,
	shoot_corpse_condition_flags,
	behavior_shoot_corpse_get_desire,
	behavior_shoot_corpse_next,
	behavior_shoot_corpse_activate,
	NULL,
	NONE,
	postcombat_behavior_perform,
	NULL,
	behavior_shoot_corpse_control,
	NULL,
	behavior_postcombat_flush_prop,
	NULL,
	NULL,
	NULL,
	NULL);

Primitive_behavior check_friend_behavior(
	_check_friend_behavior,
	check_friend_condition_flags,
	behavior_check_friend_get_desire,
	post_combat_behavior_next,
	behavior_check_friend_activate,
	NULL,
	NONE,
	postcombat_behavior_perform,
	NULL,
	behavior_check_friend_control,
	NULL,
	behavior_postcombat_flush_prop,
	NULL,
	NULL,
	NULL,
	NULL);

Primitive_behavior postcombat_approach_behavior(
	_postcombat_approach_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none),
	behavior_postombat_approach_get_desire,
	behavior_postombat_approach_next,
	behavior_postombat_approach_activate,
	NULL,
	NONE,
	behavior_postombat_approach_perform,
	NULL,
	behavior_postombat_approach_control,
	behavior_postcombat_approach_flush_actor,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL);

Mutex_group postcombat_behavior(
	_postcombat_behavior,
	postcombat_condition_flags,
	behavior_postcombat_get_desire,
	behavior_postcombat_next,
	behavior_postcombat_activate,
	NULL,
	NONE,
	behavior_postcombat_decide,
	NUMBEROF(behavior_postcombat_children),
	behavior_postcombat_children,
	NULL,
	behavior_postcombat_flush_prop,
	NULL,
	postcombat_flush_structure_indices,
	NULL,
	NULL);

Mutex_group postpostcombat_behavior(
	_postpostcombat_behavior,
	postcombat_condition_flags,
	NULL,
	NULL,
	behavior_postpostcombat_activate,
	NULL,
	NONE,
	postcombat_decide,
	NUMBEROF(behavior_postpostcombat_children),
	behavior_postpostcombat_children,
	NULL,
	behavior_postcombat_flush_prop,
	NULL,
	postcombat_flush_structure_indices,
	NULL,
	NULL);

Behavior_impulse presearch_uncover_impulse(_presearch_uncover_impulse, presearch_uncover_impulse_condition_flags, presearch_uncover_get_impulse);

Behavior_impulse grenade_uncover_impulse(_grenade_uncover_impulse, impulse_grenade_uncover_condition_flags, impulse_grenade_uncover_get_impulse);

Joint_mutex_group presearch_behavior(
	_presearch_behavior,
	presearch_condition_flags,
	behavior_presearch_get_desire,
	behavior_presearch_next,
	behavior_presearch_activate,
	behavior_presearch_deactivate,
	NONE,
	behavior_presearch_decide,
	NUMBEROF(behavior_presearch_children),
	behavior_presearch_children,
	behavior_presearch_select_actors,
	1,
	MAX_JOINT_PARTICIPANTS,
	50.0f,
	NULL,
	behavior_presearch_flush_prop,
	NULL,
	NULL,
	NULL,
	NULL);

Behavior_impulse overheated_weapon_retreat_impulse(_overheated_weapon_retreat_impulse, overheated_weapon_retreat_condition_flags, overheated_weapon_retreat_get_impulse);

Behavior_impulse surprise_retreat_impulse(_surprise_retreat_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none), surprise_retreat_get_impulse);

Behavior_impulse scary_target_retreat_impulse(_scary_target_retreat_impulse, impulse_scary_target_retreat_condition_flags, impulse_scary_target_retreat_get_impulse);

Behavior_impulse danger_retreat_impulse(_danger_retreat_impulse, impulse_danger_retreat_condition_flags, impulse_danger_retreat_get_impulse);

Behavior_impulse low_shield_retreat_impulse(_low_shield_retreat_impulse, impulse_low_shield_retreat_condition_flags, impulse_low_shield_retreat_get_impulse);

Behavior_impulse proximity_retreat_impulse(_proximity_retreat_impulse, impulse_proximity_retreat_condition_flags, impulse_proximity_retreat_get_impulse);

Behavior_impulse leader_dead_retreat_impulse(_leader_dead_retreat_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none), leader_dead_retreat_get_impulse);

Behavior_impulse peer_dead_retreat_impulse(_peer_dead_retreat_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none), peer_dead_retreat_get_impulse);

Behavior_impulse nowhere_to_run_ambush_impulse(_nowhere_to_run_ambush_impulse, impulse_nowhere_to_run_ambush_condition_flags, impulse_nowhere_to_run_ambush_get_impulse);

Behavior_impulse retreat_grenade_impulse(_retreat_grenade_impulse, NONE, retreat_grenade_get_impulse);

Mutex_group retreat_behavior(
	_retreat_behavior,
	retreat_condition_flags,
	behavior_retreat_get_desire,
	behavior_retreat_next,
	behavior_retreat_activate,
	behavior_retreat_deactivate,
	_root_behavior,
	behavior_retreat_decide,
	NUMBEROF(behavior_retreat_children),
	behavior_retreat_children,
	NULL,
	retreat_flush_prop,
	NULL,
	NULL,
	NULL,
	NULL);

Mutex_group root_behavior(
	_root_behavior,
	NONE,
	behavior_root_get_desire,
	behavior_root_next,
	NULL,
	NULL,
	NONE,
	behavior_decide_prioritized,
	NUMBEROF(behavior_root_children),
	behavior_root_children);

Behavior_impulse coverme_investigate_impulse(_coverme_investigate_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none), coverme_investigate_get_impulse);

Mutex_group search_behavior(
	_search_behavior,
	search_condition_flags,
	behavior_search_get_desire,
	behavior_search_next,
	behavior_search_activate,
	behavior_search_deactivate,
	NONE,
	behavior_search_decide,
	NUMBEROF(behavior_search_children),
	behavior_search_children);

Primitive_behavior postsearch_behavior(
	_postsearch_behavior,
	postsearch_condition_flags,
	NULL,
	behavior_postsearch_next,
	behavior_postsearch_activate,
	NULL,
	NONE,
	action_postsearch_perform,
	NULL,
	behavior_postsearch_control);

Joint_primitive_behavior pursuit_sync_behavior(
	_pursuit_sync_behavior,
	pursuit_sync_condition_flags,
	behavior_pursuit_sync_get_desire,
	behavior_pursuit_sync_next,
	behavior_pursuit_sync_activate,
	NULL,
	NONE,
	NULL,
	NULL,
	behavior_pursuit_sync_control,
	behavior_pursuit_sync_select_actors,
	2,
	MAX_JOINT_PARTICIPANTS,
	150.0f,
	NULL,
	NULL,
	behavior_pursuit_sync_flush_object,
	behavior_pursuit_sync_flush_structure_indices,
	NULL,
	NULL);

Primitive_behavior find_pursuit_behavior(
	_find_pursuit_behavior,
	pursuit_condition_flags,
	behavior_pursuit_get_desire,
	behavior_pursuit_next,
	behavior_pursuit_activate,
	NULL,
	NONE,
	NULL,
	NULL,
	behavior_pursuit_control);

Behavior_impulse scary_target_self_preservation_impulse(_scary_target_self_preservation_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none), scary_target_self_preservation_get_impulse);

Behavior_impulse unreachable_enemy_self_preservation_impulse(_unreachable_enemy_self_preservation_impulse, NONE, unreachable_enemy_self_preservation_get_impulse);

Behavior_impulse proximity_melee_impulse(_proximity_melee_impulse, proximity_melee_condition_flags, proximity_melee_get_impulse);

Behavior_impulse proximity_self_preserve_impulse(_proximity_self_preserve_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none), proximity_self_preserve_get_impulse);

Behavior_impulse damage_vehicle_cover_impulse(_damage_vehicle_cover_impulse, damage_vehicle_cover_condition_flags, damage_vehicle_cover_get_impulse);

Behavior_impulse danger_cover_impulse(_danger_cover_impulse, danger_cover_condition_flags, danger_cover_get_impulse);

static Behavior_impulse player_endangered_cover_impulse(_player_endangered_cover_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver), player_endangered_cover_get_impulse);

Behavior_impulse exposed_rear_cover_impulse(_exposed_rear_cover_impulse, exposed_rear_cover_condition_flags, exposed_rear_cover_get_impulse);

Mutex_group self_preservation_behavior(
	_self_preservation_behavior,
	self_preservation_condition_flags,
	behavior_self_preservation_get_desire,
	behavior_self_preservation_next,
	behavior_self_preservation_activate,
	NULL,
	_root_behavior,
	behavior_self_preservation_decide,
	NUMBEROF(behavior_self_preservation_children),
	behavior_self_preservation_children);

Primitive_behavior stunned_behavior(
	_stunned_behavior,
	stunned_condition_flags,
	behavior_stunned_get_desire,
	behavior_stunned_next,
	behavior_stunned_activate,
	NULL,
	NONE,
	NULL,
	behavior_stunned_update,
	behavior_stunned_control);

Primitive_behavior suppress_behavior(
	_suppress_behavior,
	suppress_condition_flags,
	behavior_suppress_get_desire,
	behavior_suppress_next,
	behavior_suppress_activate,
	NULL,
	NONE,
	NULL,
	behavior_suppress_update,
	behavior_suppress_control);

Joint_primitive_behavior surprise_behavior(
	_surprise_behavior,
	surprise_condition_flags,
	behavior_surprise_get_desire,
	behavior_surprise_next,
	behavior_surprise_activate,
	NULL,
	NONE,
	behavior_surprise_perform,
	behavior_surprise_update,
	behavior_surprise_control,
	behavior_surprise_select_actors,
	1,
	MAX_JOINT_PARTICIPANTS,
	1.0f,
	NULL,
	NULL,
	behavior_surprise_flush_object,
	NULL,
	NULL,
	NULL);

Primitive_behavior uncover_behavior(
	_uncover_behavior,
	uncover_condition_flags,
	behavior_uncover_get_desire,
	behavior_uncover_next,
	behavior_uncover_activate,
	behavior_uncover_deactivate,
	NONE,
	action_uncover_perform,
	action_uncover_update,
	action_uncover_control);

Behavior_impulse vehicle_engage_patrol_impulse(_vehicle_engage_patrol_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver), vehicle_engage_patrol_get_impulse);

Behavior_impulse vehicle_engage_wander_impulse(_vehicle_engage_wander_impulse, COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver), vehicle_engage_wander_get_impulse);

Behavior_impulse vehicle_turtle_impulse(_vehicle_turtle_impulse, impulse_vehicle_turtle_condition_flags, vehicle_turtle_get_impulse);

Behavior_impulse vehicle_entry_impulse(_vehicle_entry_impulse, impulse_vehicle_entry_condition_flags, vehicle_entry_get_impulse);

Behavior_impulse vehicle_reentry_impulse(_vehicle_reentry_impulse, impulse_vehicle_entry_condition_flags, vehicle_reentry_get_impulse);

Behavior_impulse vehicle_entry_engage_impulse(_vehicle_entry_engage_impulse, impulse_vehicle_entry_engage_condition_flags, vehicle_entry_engage_get_impulse);

Joint_primitive_behavior vehicle_behavior(
	_vehicle_behavior,
	vehicle_condition_flags,
	behavior_vehicle_get_desire,
	behavior_vehicle_next,
	behavior_vehicle_activate,
	behavior_vehicle_deactivate,
	_root_behavior,
	behavior_vehicle_perform,
	behavior_vehicle_update,
	behavior_vehicle_control,
	behavior_vehicle_select_actors,
	1,
	MAX_JOINT_PARTICIPANTS,
	1.5f,
	NULL,
	NULL,
	vehicle_flush_object,
	NULL,
	NULL,
	NULL);

static Behavior_impulse vehicle_exit_impulse(_vehicle_exit_impulse, vehicle_exit_condition_flags, vehicle_exit_get_impulse);

Behavior_impulse danger_vehicle_exit_impulse(_danger_vehicle_exit_impulse, impulse_danger_vehicle_exit_condition_flags, danger_vehicle_exit_get_impulse);

static Primitive_behavior pickup_player_behavior(
	_pickup_player_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver),
	behavior_pickup_player_get_desire,
	behavior_pickup_player_next,
	behavior_pickup_player_activate,
	behavior_pickup_player_deactivate,
	NONE,
	behavior_pickup_player_perform,
	NULL,
	behavior_pickup_player_control,
	NULL,
	behavior_pickup_player_flush_prop,
	NULL,
	NULL,
	NULL,
	NULL);

Primitive_behavior vehicle_pickup_behavior(
	_vehicle_pickup_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_driver),
	behavior_vehicle_pickup_get_desire,
	behavior_vehicle_pickup_next,
	behavior_vehicle_pickup_activate,
	NULL,
	NONE,
	behavior_vehicle_pickup_perform,
	NULL,
	behavior_vehicle_pickup_control,
	vehicle_pickup_flush_actor,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL);

Primitive_behavior vehicle_fight_behavior(
	_vehicle_fight_behavior,
	vehicle_fight_condition_flags,
	behavior_vehicle_fight_get_desire,
	behavior_vehicle_fight_next,
	NULL,
	NULL,
	NONE,
	behavior_vehicle_fight_perform,
	behavior_vehicle_fight_update,
	behavior_vehicle_fight_control);

Primitive_behavior wander_behavior(
	_wander_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver),
	behavior_wander_get_desire,
	behavior_wander_next,
	behavior_wander_activate,
	NULL,
	NONE,
	behavior_wander_perform,
	NULL,
	behavior_wander_control);

Primitive_behavior flight_wander_behavior(
	_flight_wander_behavior,
	NONE,
	behavior_flight_wander_get_desire,
	behavior_flight_wander_next,
	behavior_flight_wander_activate,
	NULL,
	NONE,
	behavior_flight_wander_perform,
	NULL,
	behavior_flight_wander_control);

Mutex_group ready_behavior(
	_ready_behavior,
	ready_condition_flags,
	behavior_ready_get_desire,
	behavior_ready_next,
	behavior_ready_activate,
	behavior_ready_deactivate,
	NONE,
	behavior_ready_decide,
	NUMBEROF(behavior_ready_children),
	behavior_ready_children);

Joint_primitive_behavior vehicle_flip_behavior(
	_vehicle_flip_behavior,
	vehicle_flip_condition_flags,
	behavior_vehicle_flip_get_desire,
	behavior_vehicle_flip_next,
	behavior_vehicle_flip_activate,
	NULL,
	_root_behavior,
	behavior_vehicle_flip_perform,
	behavior_vehicle_flip_update,
	behavior_vehicle_flip_control,
	behavior_vehicle_flip_select_actors,
	1,
	3,
	0.2f,
	NULL,
	NULL,
	behavior_vehicle_flip_flush_object,
	behavior_vehicle_flip_flush_structure_indices,
	NULL,
	NULL);

Primitive_behavior destroy_obstacle_behavior(
	_destroy_obstacle_behavior,
	destroy_obstacle_condition_flags,
	behavior_destroy_obstacle_get_desire,
	behavior_destroy_obstacle_next,
	behavior_destroy_obstacle_activate,
	NULL,
	NONE,
	behavior_destroy_obstacle_perform,
	behavior_destroy_obstacle_update,
	behavior_destroy_obstacle_control);

Primitive_behavior destroy_cover_behavior(
	_destroy_cover_behavior,
	destroy_cover_condition_flags,
	behavior_destroy_cover_get_desire,
	behavior_destroy_cover_next,
	behavior_destroy_cover_activate,
	NULL,
	NONE,
	behavior_destroy_cover_perform,
	behavior_destroy_cover_update,
	behavior_destroy_cover_control);

Primitive_behavior leap_on_cover_behavior(
	_leap_on_cover_behavior,
	leap_on_cover_condition_flags,
	behavior_leap_on_cover_get_desire,
	behavior_leap_on_cover_next,
	behavior_leap_on_cover_activate,
	behavior_leap_on_cover_deactivate,
	NONE,
	behavior_leap_on_cover_perform,
	behavior_leap_on_cover_update,
	behavior_leap_on_cover_control,
	NULL,
	NULL,
	leap_on_cover_flush_object,
	behavior_leap_on_cover_flush_structure_indices,
	NULL,
	NULL);

Joint_primitive_behavior emerge_behavior(
	_emerge_behavior,
	emerge_condition_flags,
	behavior_emerge_get_desire,
	behavior_emerge_next,
	behavior_emerge_activate,
	NULL,
	NONE,
	behavior_emerge_perform,
	behavior_emerge_update,
	behavior_emerge_control,
	behavior_emerge_select_actors,
	2,
	3,
	4.0f,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL);

Primitive_behavior perch_behavior(
	_perch_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none),
	behavior_perch_get_desire,
	behavior_perch_next,
	behavior_perch_activate,
	behavior_perch_deactivate,
	NONE,
	behavior_perch_perform,
	NULL,
	behavior_perch_control,
	NULL,
	NULL,
	NULL,
	NULL,
	behavior_perch_flush_firing_position_indices,
	NULL);

Primitive_behavior coverfriend_behavior(
	_coverfriend_behavior,
	coverfriend_condition_flags,
	behavior_coverfriend_get_desire,
	behavior_coverfriend_next,
	behavior_coverfriend_activate,
	NULL,
	NONE,
	NULL,
	NULL,
	behavior_coverfriend_control,
	behavior_coverfriend_flush_actor,
	NULL,
	NULL,
	NULL,
	NULL,
	NULL);

static Primitive_behavior board_behavior(
	_board_behavior,
	board_condition_flags,
	behavior_board_get_desire,
	behavior_board_next,
	behavior_board_activate,
	behavior_board_deactivate,
	NONE,
	behavior_board_perform,
	NULL,
	behavior_board_control,
	NULL,
	behavior_board_flush_prop,
	behavior_board_flush_object,
	NULL,
	NULL,
	NULL);

static Primitive_behavior grapple_behavior(
	_grapple_behavior,
	NONE,
	behavior_grapple_get_desire,
	behavior_grapple_next,
	behavior_grapple_activate,
	behavior_grapple_deactivate,
	NONE,
	behavior_grapple_perform,
	NULL,
	behavior_grapple_control,
	NULL,
	behavior_grapple_flush_prop,
	behavior_grapple_flush_object,
	NULL,
	NULL,
	NULL);

static Primitive_behavior deploy_turret_behavior(
	_deploy_turret_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_active, _actor_combat_status_dangerous) | ALL_VEHICLE_CONDITIONS,
	behavior_deploy_turret_get_desire,
	behavior_deploy_turret_next,
	behavior_deploy_turret_activate,
	NULL,
	NONE,
	behavior_deploy_turret_perform,
	behavior_deploy_turret_update,
	behavior_deploy_turret_control,
	NULL,
	NULL,
	behavior_deploy_turret_flush_object,
	NULL,
	NULL,
	NULL);

static Primitive_behavior stalk_behavior(
	_stalk_behavior,
	stalk_condition_flags,
	behavior_stalk_get_desire,
	behavior_stalk_next,
	behavior_stalk_activate,
	behavior_stalk_deactivate,
	NONE,
	behavior_stalk_perform,
	behavior_stalk_update,
	behavior_stalk_control,
	NULL,
	behavior_stalk_flush_prop,
	NULL,
	NULL,
	NULL,
	NULL);

Primitive_behavior cure_isolation_behavior(
	_cure_isolation_behavior,
	COMBAT_STATUS_CONDITIONS(_actor_combat_status_asleep, _actor_combat_status_dangerous) | VEHICLE_CONDITION(_vehicle_none) | VEHICLE_CONDITION(_vehicle_driver),
	behavior_cure_isolation_get_desire,
	behavior_cure_isolation_next,
	behavior_cure_isolation_activate,
	NULL,
	NONE,
	behavior_cure_isolation_perform,
	NULL,
	behavior_cure_isolation_control);

Behavior_header *global_behavior_list[NUMBER_OF_BEHAVIORS] =
{
	NULL,
	&root_behavior,
	&null_behavior,
	&null_discrete_behavior,
	&obey_behavior,
	&guard_behavior,
	&follow_behavior,
	&ready_behavior,
	&smash_obstacle_impulse,
	&destroy_obstacle_behavior,
	&perch_behavior,
	&coverfriend_behavior,
	&blind_panic_behavior,
	NULL,
	&engage_behavior,
	&fight_behavior,
	&melee_charge_behavior,
	&melee_leaping_charge_behavior,
	&surprise_behavior,
	&grenade_impulse,
	&anti_vehicle_grenade_impulse,
	&stalk_behavior,
	&berserk_wander_impulse,
	NULL,
	&last_man_berserk_impulse,
	&stuck_with_grenade_berserk_impulse,
	NULL,
	&presearch_behavior,
	&presearch_uncover_impulse,
	&destroy_cover_behavior,
	&suppress_behavior,
	&grenade_uncover_impulse,
	&leap_on_cover_behavior,
	NULL,
	&search_behavior,
	&uncover_behavior,
	&investigate_behavior,
	&pursuit_sync_behavior,
	&find_pursuit_behavior,
	&postsearch_behavior,
	&coverme_investigate_impulse,
	NULL,
	&self_preservation_behavior,
	&cover_behavior,
	&cover_peek_behavior,
	&avoid_behavior,
	&evasion_impulse,
	&dive_impulse,
	&danger_cover_impulse,
	&danger_crouch_impulse,
	&proximity_melee_impulse,
	&proximity_self_preserve_impulse,
	&unreachable_enemy_self_preservation_impulse,
	&scary_target_self_preservation_impulse,
	&emerge_behavior,
	NULL,
	&retreat_behavior,
	&retreat_grenade_impulse,
	&flee_behavior,
	&cower_behavior,
	&low_shield_retreat_impulse,
	&scary_target_retreat_impulse,
	&leader_dead_retreat_impulse,
	&peer_dead_retreat_impulse,
	&danger_retreat_impulse,
	&proximity_retreat_impulse,
	&charge_when_cornered_impulse,
	&surprise_retreat_impulse,
	&overheated_weapon_retreat_impulse,
	NULL,
	&ambush_behavior,
	&coordinated_ambush_behavior,
	&proximity_ambush_impulse,
	&vulnerable_enemy_ambush_impulse,
	&nowhere_to_run_ambush_impulse,
	NULL,
	&vehicle_behavior,
	&vehicle_entry_impulse,
	&vehicle_reentry_impulse,
	&vehicle_entry_engage_impulse,
	&board_behavior,
	&vehicle_fight_behavior,
	&vehicle_charge_behavior,
	&vehicle_ram_behavior,
	&vehicle_cover_behavior,
	&damage_vehicle_cover_impulse,
	&exposed_rear_cover_impulse,
	&player_endangered_cover_impulse,
	&vehicle_avoid_behavior,
	&vehicle_pickup_behavior,
	&pickup_player_behavior,
	&vehicle_exit_impulse,
	&danger_vehicle_exit_impulse,
	&vehicle_flip_behavior,
	&vehicle_turtle_impulse,
	&vehicle_engage_patrol_impulse,
	&vehicle_engage_wander_impulse,
	NULL,
	&postcombat_behavior,
	&postpostcombat_behavior,
	&check_friend_behavior,
	&shoot_corpse_behavior,
	&postcombat_approach_behavior,
	NULL,
	&alert_behavior,
	NULL,
	&idle_behavior,
	&wander_behavior,
	&flight_wander_behavior,
	&patrol_behavior,
	&sleep_impulse,
	NULL,
	&bugger_group_uncover_behavior,
	NULL,
	&swarm_root_behavior,
	&swarm_attack_behavior,
	&support_attack_behavior,
	&infect_impulse,
	&swarm_scatter_behavior,
	&flood_eject_parasite_behavior,
	&flood_self_preservation_behavior,
	&juggernaut_flurry_behavior,
	NULL,
	&sentinel_enforcer_weapon_control_impulse,
	&grapple_behavior,
	NULL,
	&formation_behavior,
	&scared_by_leader_behavior,
	&stunned_behavior,
	&cure_isolation_behavior,
	&deploy_turret_behavior,
};
