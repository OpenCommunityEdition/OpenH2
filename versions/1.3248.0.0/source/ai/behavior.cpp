#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior.cpp"
#define BEHAVIOR_AVOID_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_avoid.inl"
#define BEHAVIOR_CHARGE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_charge.inl"
#define BEHAVIOR_COVER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_cover.inl"
#define BEHAVIOR_COWER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_cower.inl"
#define BEHAVIOR_CURE_ISOLATION_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_cure_isolation.inl"
#define BEHAVIOR_DEPLOY_TURRET_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_deploy_turret.inl"
#define BEHAVIOR_DESTROY_COVER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_destroy_cover.inl"
#define BEHAVIOR_EMERGE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_emerge.inl"
#define BEHAVIOR_ENGAGE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_engage.inl"
#define BEHAVIOR_FIGHT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_fight.inl"
#define BEHAVIOR_FLEE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_flee.inl"
#define BEHAVIOR_FOLLOW_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_follow.inl"
#define BEHAVIOR_FORMATION_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_formation.inl"
#define BEHAVIOR_GRAPPLE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_grapple.inl"
#define BEHAVIOR_GUARD_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_guard.inl"
#define BEHAVIOR_INVESTIGATE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_investigate.inl"
#define BEHAVIOR_OBEY_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_obey.inl"
#define BEHAVIOR_PERCH_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_perch.inl"
#define BEHAVIOR_POSTCOMBAT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_postcombat.inl"
#define BEHAVIOR_PRESEARCH_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_presearch.inl"
#define BEHAVIOR_PURSUIT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_pursuit.inl"
#define BEHAVIOR_READY_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_ready.inl"
#define BEHAVIOR_RETREAT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_retreat.inl"
#define BEHAVIOR_SEARCH_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_search.inl"
#define BEHAVIOR_SELF_PRESERVE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_self_preserve.inl"
#define BEHAVIOR_STALK_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_stalk.inl"
#define BEHAVIOR_STUNNED_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_stunned.inl"
#define BEHAVIOR_SUPPRESS_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_suppress.inl"
#define BEHAVIOR_SURPRISE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_surprise.inl"
#define BEHAVIOR_UNCOVER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_uncover.inl"
#define BEHAVIOR_VEHICLE_BOARD_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_board.inl"
#define BEHAVIOR_VEHICLE_CHARGE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_charge.inl"
#define BEHAVIOR_VEHICLE_COVER_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_cover.inl"
#define BEHAVIOR_VEHICLE_EXIT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_exit.inl"
#define BEHAVIOR_VEHICLE_FIGHT_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_fight.inl"
#define BEHAVIOR_VEHICLE_FLIP_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_flip.inl"
#define BEHAVIOR_VEHICLE_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle.inl"
#define BEHAVIOR_VEHICLE_PICKUP_INL "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\ai\\behavior\\behavior_vehicle_pickup.inl"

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
bool attach_stimulus_children(short parent_index, child_entry **children, short count);
static void stimulus_attach_sibling(child_entry *base, child_entry *sibling, short type);
short behavior_decide_sequential(long actor_index, short layer, behavior_state *new_state_data);
short behavior_decide_internal(long actor_index, child_entry **children, short start_index, short end_index, behavior_state *state_data, behavior_state *new_state_data, short running_child_behavior, bool has_stimulus, bool skip_start, short *out_desire, short *out_child_index);
void test_child_entry(long actor_index, child_entry *child, short *bindex, short *desire, behavior_state *state_data, behavior_state *new_state_data);
short behavior_decide_sequential_looping(long actor_index, short layer, behavior_state *new_state_data);
void generate_style_vector(long actor_index, c_static_flags<k_behavior_names_count> *style_vector);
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
bool behavior_cover_find_cover_point(long actor_index, cover_state_data *cover_state);
static bool behavior_cover_find_dynamic_cover_points(long actor_index, real_point3d *threat_position, object_marker *out_markers, short *out_node_indices);
bool behavior_cover_navigate_to_cover_point(long actor_index, firing_position_ref fp_ref, firing_position *fp, cover_state_data *cover_state, path_state *pstate, bool area_path_valid, long previous_owner, object_marker *markers);
bool cover_point_exposed(long actor_index, cover_state_data *cover_state, prop_ref_datum *target);
short behavior_flee_get_desire(long actor_index);
short behavior_wander_get_desire(long actor_index);
bool actor_action_try_to_evade(long actor_index);
static bool flee_at_flee_position(long actor_index, flee_state_data *data);
static bool action_flee_current_position_exposed(long actor_index, flee_state_data *flee_data);
static void action_flee_find_flee_position(long actor_index, bool respect_direction, flee_state_data *flee_data);
static bool patrol_choose_next_area(long actor_index, patrol_state_data *data);
short postcombat_decide(long actor_index, short layer, behavior_state *new_state_data);
void retreat_setup(behavior_state *data, long prop_index, short dialogue_type);
static bool unit_seat_disallowed(long actor_index, long vehicle_index, short seat_index, bool scripted);
bool cure_isolation_visible_enemy(long actor_index, path_state *ps);
bool cure_isolation_undirected(long actor_index, path_state *ps);
bool emerge_wait_for_actor(long actor_index, long other_actor_index, real *distance_ref, short *ticks_ref);
bool cover_friend_continue(long actor_index, long cover_friend_actor_index, short cover_friend_behavior_index);
bool unit_seat_allowed(long actor_index, long vehicle_index, short seat_index, bool scripted);
bool vehicle_evaluate_seat(long actor_index, long vehicle_index, short seat_index, bool allow_any_seat, bool scripted, bool airborne, seat_entry_info *out_info);
static bool vehicle_find_destination(long actor_index, long vehicle_index, real_point3d *entry_point, ai_point3d *destination_point, long *sector_reference, bool *modified_out, bool airborne);
static bool actor_can_grapple(long actor_index);
static bool fight_choose_fight_point(long actor_index, fight_state_data *state_data);
static bool fight_get_weapon_bounds(long actor_index, real *out_min, real *out_max);
static short fight_predict_visibility(long actor_index, real_point3d const *world_point, long pref_index, short estimation_type);
bool actor_action_find_escape_from_danger(long actor_index, short *escape_direction_reference, real *escape_distance_reference, real_vector2d *alignment_vector_reference, bool *escape_is_ledge_reference);
bool actor_action_try_to_dive(long actor_index, short escape_direction, real dive_distance, real_vector2d *alignment_vector, real maximum_ledge_height);
bool vehicle_charge_range_valid(long actor_index, real *out_predicted_travel_distance, long pref_index);
bool vehicle_charge_angle_valid(long actor_index, character_vehicle_properties *vehicle_properties, real predicted_travel_distance, long pref_index, bool currently_running);
bool vehicle_cover_safe(long actor_index, long pref_index);
short behavior_vehicle_avoid_get_desire(long actor_index);
bool vehicle_seats_available(long actor_index, long vehicle_index);
bool vehicle_desirable(long actor_index, long vehicle_index, bool scripted_request, real attempt_start_distance, real attempt_continue_distance, bool already_attempting_entry);
bool vehicle_turret_valid_angle(long actor_index, long vehicle_index, long prop_ref_index);
bool behavior_vehicle_update_seat(long actor_index, vehicle_state_data *data, joint_state_datum *jdata, seat_entry_info *info, bool initial);
bool friendly_vehicle(long actor_index, long vehicle_index);
static short vehicle_find_impromptu_seat(long actor_index, long vehicle_index, unit_seat_source *seats, short seat_count, bool must_leave_last_seat, long *out_vehicle_index, seat_entry_info *out_info);
__declspec(noinline) short vehicle_get_driver_seat(long vehicle_index, long *vehicle_index_ref);
long vehicle_get_driver(long vehicle_index);
bool vehicle_wants_to_move_at_all_costs(long actor_index);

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

__declspec(noinline) bool actor_executing(long actor_index, short behavior_index)
{
	return actor_executing_layer(actor_index, behavior_index) != NONE;
}

void clear_stimulus_children(child_entry **children, short num_children)
{
	for (short i = 0; i < num_children; i++)
	{
		children[i]->next = NULL;
	}
}

bool attach_stimulus_children(short parent_index, child_entry **children, short count)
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

void generate_style_vector(long actor_index, c_static_flags<k_behavior_names_count> *style_vector)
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

#endif

/* ---------- behavior_alert */

bool behavior_alert_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.mode = _actor_mode_combat;
	return true;
}

/* ---------- behavior_ambush */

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

/* ---------- behavior_vehicle_avoid, behavior_vehicle_charge and behavior_vehicle_cover */

void behavior_vehicle_ram_control(long actor_index, behavior_state *data)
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

bool behavior_vehicle_charge_activate(long actor_index, behavior_state *data)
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

void behavior_vehicle_charge_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->emotions.last_vehicle_charge_time = game_time_get();
}

void behavior_vehicle_cover_control(long actor_index, behavior_state *data)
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

static real leaping_range = 0.5f;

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

void behavior_melee_leaping_charge_deactivate(long actor_index, behavior_state *state_data)
{
	actor_datum *actor = actor_get(actor_index);
	BEHAVIOR_TIMER_SET(actor, _leap_charge_execute_timer);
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
									match_assert(BEHAVIOR_COVER_INL, 0x166, firing_set);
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

/* ---------- behavior_coordinated_ambush */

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

/* ---------- behavior_engage */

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

bool behavior_engage_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->state.mode = _actor_mode_combat;
	actor_clear_discarded_firing_positions(actor_index, false);
	data->engage.crouch_latched = false;
	return true;
}

/* ---------- behavior_engage and behavior_fight */

short behavior_fight_get_desire(long actor_index)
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

bool behavior_fight_perform(long actor_index, behavior_state *state)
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

void behavior_fight_control(long actor_index, behavior_state *data)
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

__declspec(noinline) short behavior_flee_get_desire(long actor_index)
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

bool formation_get_position(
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

behavior_state *formation_member_get_state(joint_state_datum *jdata, short member_index)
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

short formation_find_position(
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

/* ---------- behavior_null */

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

void behavior_obey_deactivate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	if (!data->obey.finished && actor->commands.active_list != NONE)
	{
		cs_actor_interrupt_command_script(actor_index, actor->commands.active_list);
	}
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

/* ---------- behavior_postcombat */

static real const k_postcombat_timeout = 15.0f;
static real const k_postcombat_phase1_min = 10.0f;
static real const k_postcombat_phase1_max = 15.0f;
static real const k_check_body_distance = 3.5f;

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

/* ---------- behavior_root */

/* ---------- behavior_search */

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

/* ---------- behavior_pursuit */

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

/* ---------- behavior_suppress */

__declspec(noinline) short behavior_suppress_get_desire(long actor_index)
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

__declspec(noinline) bool unit_seat_allowed(long actor_index, long vehicle_index, short seat_index, bool scripted)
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

bool vehicle_wants_to_move_at_all_costs(long actor_index)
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

bool behavior_vehicle_update_seat(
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

void vehicle_flush_object(long actor_index, behavior_state *state, long deleted_object_index)
{
	joint_state_datum *jdata = joint_state_get(state->joint.jindex);
	if (state->joint.vehicle.vehicle_index == deleted_object_index || jdata->vehicle.vehicle_index == deleted_object_index)
	{
		state->joint.vehicle.vehicle_index = NONE;
		jdata->vehicle.vehicle_index = NONE;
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

short vehicle_get_driver_seat(long vehicle_index, long *vehicle_index_ref)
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

/* ---------- behavior_vehicle_pickup */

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

void behavior_vehicle_fight_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing;
	actor->orders.look.aim_direction.type = _direction_specification_target;
	actor->control.path.destination_orders.keep_moving = true;
	actor->orders.combat.shoot_at_target = true;
}

/* ---------- behavior_wander and behavior_ready */

short behavior_wander_get_desire(long actor_index)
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

/* ---------- behavior_flee and behavior_postcombat */

void flee_flush_firing_position_indices(long actor_index, behavior_state *data, bool dynamic_only)
{
	if (!dynamic_only || FIRING_POSITION_REF_DYNAMIC(data->flee.flee_firing_position_index))
	{
		data->flee.flee_firing_position_index = FP_REF_NONE;
	}
}

/* ---------- behavior_presearch and behavior_vehicle */

void behavior_vehicle_deactivate(long actor_index, behavior_state *state, joint_state_datum *jdata)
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

/* ---------- behavior_pickup_player */

bool behavior_pickup_player_activate(long actor_index, behavior_state *data)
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

/* ---------- behavior_wander and behavior_flight_wander */

void behavior_wander_control(long actor_index, behavior_state *data)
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

bool behavior_flight_wander_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	unit_action_submit(actor->meta.unit_index, _unit_action_takeoff);
	data->flight_wander.position_index = 0;
	actor_path_clear(actor_index);
	return true;
}

void behavior_flight_wander_control(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	actor->orders.look.aim_type = _aim_type_facing_fixed;
	actor->orders.look.aim_direction.type = _direction_specification_vector;
	actor->orders.look.aim_direction.vector = *global_forward3d;
}

/* ---------- behavior_cure_isolation */

static short k_cure_isolation_desire = _desire_important;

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

/* ---------- behavior_emerge */

static real const k_group_emerge_friend_distance = 4.0f;
static real const k_group_emerge_friend_time = 4.0f;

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

bool emerge_wait_for_actor(long actor_index, long other_actor_index, real *distance_ref, short *ticks_ref)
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

short behavior_coverfriend_get_desire(long actor_index)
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

bool cover_friend_continue(long actor_index, long cover_friend_actor_index, short cover_friend_behavior_index)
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

bool behavior_coverfriend_activate(long actor_index, behavior_state *data)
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

void behavior_coverfriend_control(long actor_index, behavior_state *data)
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

/* ---------- behavior_vehicle_board */

bool behavior_board_perform(long actor_index, behavior_state *data)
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

void behavior_board_control(long actor_index, behavior_state *state)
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

short behavior_grapple_get_desire(long actor_index)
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

bool behavior_grapple_activate(long actor_index, behavior_state *data)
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

void behavior_grapple_control(long actor_index, behavior_state *data)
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

bool try_direction(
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

bool vehicle_flip_find_target(long actor_index, vehicle_flip_data *flip, joint_vehicle_flip_data *joint_flip)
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

short behavior_vehicle_flip_get_desire(long actor_index)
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

bool behavior_vehicle_ram_activate(long actor_index, behavior_state *data)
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

short behavior_vehicle_charge_get_desire(long actor_index)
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

bool behavior_fight_activate(long actor_index, behavior_state *data)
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

void behavior_fight_update(long actor_index, behavior_state *state)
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

bool vehicle_seats_available(long actor_index, long vehicle_index)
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

short behavior_vehicle_flip_select_actors(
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

bool friendly_vehicle(long actor_index, long vehicle_index);
bool vehicle_desirable(long actor_index, long vehicle_index, bool scripted_request, real attempt_start_distance, real attempt_continue_distance, bool already_attempting_entry);
real board_range(long actor_index, character_boarding_properties *boarding_properties, bool already_running);
bool boarding_seat_available(long actor_index, long vehicle_index, short occupied_seat_index);
short boarding_find_seat(long actor_index, long vehicle_index, short occupied_seat_index, bool airborne);


bool actor_action_find_escape_from_danger(long actor_index, short *escape_direction_reference, real *escape_distance_reference, real_vector2d *alignment_vector_reference, bool *escape_is_ledge_reference)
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

short behavior_vehicle_ram_get_desire(long actor_index)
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

bool vehicle_turret_valid_angle(long actor_index, long vehicle_index, long prop_ref_index)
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

short behavior_board_get_desire(long actor_index)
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

bool behavior_board_activate(long actor_index, behavior_state *data)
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




short behavior_melee_leaping_charge_get_desire(long actor_index)
{
	actor_datum *actor = actor_get(actor_index);
	unit_datum *unit = unit_get(actor->meta.unit_index);
	character_charge_properties *charge_properties = character_definition_charge_multi_properties_get(actor_index);
	short desire = _desire_none;
	match_assert(BEHAVIOR_CHARGE_INL, 0x318, !actor->meta.swarm);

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
					if (_real_random(get_random_seed_address(), "ai-melee-leap", BEHAVIOR_CHARGE_INL, 0x332) < chance_of_leaping_right_now)
					{
						desire = _desire_important;
					}
				}
			}
		}
	}

	return desire;
}

bool behavior_cover_peek_activate(long actor_index, behavior_state *state)
{
	cover_state_data *cover_data = &state->cover;
	real peek_time = _real_random_range(get_random_seed_address(), "cover-peek", BEHAVIOR_COVER_INL, 0x1a, 2.0f, 4.0f);
	cover_data->cover_ticks = (short)game_seconds_to_ticks_round(peek_time);
	cover_data->peeking = false;
	return true;
}

bool behavior_cover_activate(long actor_index, behavior_state *state)
{
	cover_state_data *data = &state->cover;

	if (!data->initialized)
	{
		character_cover_properties *defense_properties = character_definition_cover_multi_properties_get(actor_index);
		match_assert(BEHAVIOR_COVER_INL, 0xbd, defense_properties);

		real cover_time = _real_random_range(get_random_seed_address(), "cover-activate", BEHAVIOR_COVER_INL, 0xbf, defense_properties->hide_time_lower_bound, defense_properties->hide_time_upper_bound);
		real vocalization_time = _real_random_range(get_random_seed_address(), "cover-vocalization", BEHAVIOR_COVER_INL, 0xc0, 1.0f, 3.0f);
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

bool behavior_cover_navigate_to_cover_point(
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

	match_assert(BEHAVIOR_COVER_INL, 0x1ab, runtime_firing_position);
	if (runtime_firing_position->cornering_type != _action_corner_none &&
		!sector_index_null(match_assert_return(BEHAVIOR_COVER_INL, 0x1ad, firing_position)->sector_index))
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

bool behavior_cower_activate(long actor_index, behavior_state *data)
{
	bool result = true;
	character_retreat_properties *retreat_properties = character_definition_retreat_multi_properties_get(actor_index);
	if (retreat_properties != NULL)
	{
		real forced_time = _real_random_range(get_random_seed_address(), "ai-cower-forced-timer", BEHAVIOR_COWER_INL, 0x110, retreat_properties->min_forced_cower_time, retreat_properties->max_forced_cower_time);
		real timeout_time = _real_random_range(get_random_seed_address(), "ai-cower-timeout", BEHAVIOR_COWER_INL, 0x111, retreat_properties->min_timeout_cower_time, retreat_properties->max_timeout_cower_time);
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

bool actor_action_try_to_evade(long actor_index)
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
			match_assert(BEHAVIOR_ENGAGE_INL, 0xff, general_properties);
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
						match_assert(BEHAVIOR_ENGAGE_INL, 0x12e, evade_direction == _actor_evade_left);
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

bool behavior_postcombat_activate(long actor_index, behavior_state *data)
{
	actor_datum *actor = actor_get(actor_index);
	postcombat_state_data *state_data = &data->postcombat;
	real timeout_seconds = _real_random_range(get_random_seed_address(), "postcombat-timeout", BEHAVIOR_POSTCOMBAT_INL, 0x27c, k_postcombat_phase1_min, k_postcombat_phase1_max);
	actor_say(_dialogue_postcombat_start, actor_index, NONE, NONE, NULL);
	state_data->wait_ticks = 0;
	state_data->post_combat_vocalized = false;
	state_data->look_prop_index = actor->target.target_prop_index;
	state_data->finished = false;
	state_data->timeout = (short)game_seconds_to_ticks_round(timeout_seconds);
	actor->memory.postcombat_flags = 0;
	return true;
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
				real min_time = _real_random_range(get_random_seed_address(), "presearch-min-time", BEHAVIOR_PRESEARCH_INL, 0xd4, presearch_properties->min_presearch_time_min, presearch_properties->min_presearch_time_max);
				real max_time = _real_random_range(get_random_seed_address(), "presearch-max-time", BEHAVIOR_PRESEARCH_INL, 0xd5, presearch_properties->max_presearch_time_min, presearch_properties->max_presearch_time_max);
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

			real vocalization_time = _real_random_range(get_random_seed_address(), "ai-presearch-timer", BEHAVIOR_PRESEARCH_INL, 0x12b, 2.0f, 4.0f);
			data->joint.presearch.vocalization_ticks = (short)game_seconds_to_ticks_round(vocalization_time);
			data->joint.presearch.cached_target_prop_index = actor->target.target_prop_index;
			result = true;
		}
	}

	if (result)
	{
		match_assert(BEHAVIOR_PRESEARCH_INL, 0x134, jindex != NONE);
	}
	else if (jindex != NONE)
	{
		joint_withdraw(actor_index, data);
		jindex = NONE;
	}
	return jindex;
}

void actor_handle_vehicle_exit(long actor_index, long vehicle_index, short seat_index, bool unused)
{
	if (ai_globals->ai_initialized_for_map)
	{
		actor_datum *actor = actor_get(actor_index);
		vehicle_datum *vehicle = vehicle_get(vehicle_index);
		struct vehicle_definition *vehicle_definition = vehicle_definition_get(vehicle->definition_index);
		match_assert(BEHAVIOR_VEHICLE_INL, 0x876, vehicle_definition);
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
		match_assert(BEHAVIOR_VEHICLE_INL, 0x8b6, object_get_type(vehicle_index) == _object_type_vehicle);
		actor->memory.recent_vehicle_index = vehicle_index;
		actor->memory.recent_seat_index = seat_index;
		actor->memory.recent_vehicle_exit_ticks = (short)game_seconds_integer_to_ticks(15);
		actor->memory.recent_vehicle_flipped = vehicle_is_flipped(vehicle_index);
		actor_unit_control_crouch(actor_index, false);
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
					match_assert(BEHAVIOR_VEHICLE_INL, 0x91c, unit_definition);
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

long vehicle_get_driver(long vehicle_index)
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
