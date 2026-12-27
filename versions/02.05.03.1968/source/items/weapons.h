#ifndef __WEAPONS_H__
#define __WEAPONS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "items/items.h"
#include "items/weapon_definitions.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"

/* ---------- constants */

enum
{
	k_magazines_per_weapon_datum = 2,
	k_triggers_per_weapon_datum = 2
};

enum
{
	_magazine_idle = 0,
	_magazine_reloading,
	_magazine_unchambered,
	_magazine_chambering,
	NUMBER_OF_WEAPON_MAGAZINE_STATES
};

enum
{
	_trigger_idle = 0,
	_trigger_overloading,
	_trigger_charging,
	_trigger_charged,
	_trigger_recovering,
	_trigger_tracking,
	_trigger_spewing,
	_trigger_locked,
	_trigger_uninitialized,
	NUMBER_OF_TRIGGER_STATES
};

enum
{
	_weapon_trigger_released_since_last_shot_bit = 0,
	_weapon_trigger_was_down_bit,
	_weapon_trigger_toggled_bit,
	_weapon_trigger_useless_bit,
	_weapon_trigger_blurred_bit,
	_weapon_trigger_fired_before_charging_bit,
	NUMBER_OF_WEAPON_TRIGGER_DATUM_FLAGS
};

enum
{
	_weapon_state_idle = 0,
	_weapon_state_primary_recoil,
	_weapon_state_secondary_recoil,
	_weapon_state_primary_chamber,
	_weapon_state_secondary_chamber,
	_weapon_state_primary_reload,
	_weapon_state_secondary_reload,
	_weapon_state_primary_charged,
	_weapon_state_secondary_charged,
	_weapon_state_ready,
	_weapon_state_put_away,
	NUMBER_OF_WEAPON_STATES
};

enum
{
	_weapon_overheated_bit = 0,
	_weapon_overheated_exit_bit,
	_weapon_overheat_recoil_bit,
	_weapon_needs_to_reload_bit,
	_weapon_integrated_light_on_bit,
	_weapon_multiplayer_inventory_flag,
	_weapon_multiplayer_flag,
	NUMBER_OF_WEAPON_FLAGS
};

enum
{
	_weapon_control_integrated_light_bit = 0,
	_weapon_control_primary_trigger_bit,
	_weapon_control_secondary_trigger_bit,
	_weapon_control_reload_bit,
	_weapon_control_user_busy_bit,
	_weapon_control_user_switching_weapons_bit,
	_weapon_control_zoomed_bit,
	NUMBER_OF_WEAPON_CONTROL_FLAGS
};

enum
{
	_first_person_animation_time_end = 0,
	_first_person_animation_time_key,
	NUMBER_OF_FIRST_PERSON_ANIMATION_TIME_MODES
};

enum
{
	_shotgun_reload_type_first_round = 0,
	_shotgun_reload_type_last_round,
	_shotgun_reload_type_first_and_last_round,
	NUMBER_OF_SHOTGUN_RELOAD_TYPES
};

/* ---------- forward declarations */

enum string_id;
struct real_orientation;
struct s_scenario_weapon;
union real_point3d;
union real_vector3d;

/* ---------- types */

struct weapon_trigger
{
	char idle_ticks;
	char state;
	short state_timer;
	unsigned long flags;
	word firing_effects_used_flags;
	short firing_effect_index;
	short firing_effect_shots_remaining;
	short sequential_non_tracer_rounds;
	real rate_of_fire;
	real ejection_port_position;
	real illumination;
	real error;
	real angle_change_scale;
	long charging_effect_index;
};

struct weapon_magazine
{
	short state;
	short state_timer;
	short original_time;
	short rounds_total;
	short rounds_loaded;
	short rounds_fractional_recharged;
};

struct _weapon_datum
{
	unsigned long flags;
	word control_flags;
	real primary_trigger;
	long state;
	short state_timer;
	real heat;
	real age;
	real overcharged;
	real integrated_light_power;
	char integrated_light_delay_ticks;
	long tracked_object_index;
	real recoil_angular_velocity;
	short recoil_recovery_time;
	short shots_until_demotion;
	short alternate_shots_loaded;
	weapon_trigger triggers[k_triggers_per_weapon_datum];
	weapon_magazine magazines[k_magazines_per_weapon_datum];
	short animation_index;
	short animation_frame_index;
	long overheated_effect_index;
	long game_time_last_fired;
};

struct weapon_datum
{
	long definition_index;
	_object_datum object;
	_item_datum item;
	_weapon_datum weapon;
};

struct weapon_interface_magazine_state
{
	bool reloading;
	bool can_fire;
	short rounds_loaded;
	short rounds_loaded_maximum;
	short rounds_inventory;
	short rounds_inventory_maximum;
};

struct weapon_interface_state
{
	real heat;
	real age;
	bool overheated;
	short magazine_count;
	weapon_interface_magazine_state magazines[k_magazines_per_weapon_datum];
};

/* ---------- macros */

#define weapon_get(index) ((weapon_datum *)object_get_and_verify_type(index, _object_mask_weapon))
#define weapon_try_and_get(index) ((weapon_datum *)object_try_and_get_and_verify_type(index, _object_mask_weapon))

/* ---------- prototypes */

void weapons_initialize(void);
void weapons_initialize_for_new_map(void);
void weapons_dispose_from_old_map(void);
void weapons_dispose(void);
long weapon_place(long weapon_index, s_scenario_weapon *scenario_weapon);
bool weapon_new(long weapon_index);
void weapon_delete(long weapon_index);
void weapon_owner_submit_reload_action(long weapon_index, short magazine_index);
bool weapon_update(long weapon_index);
void weapon_export_function_values(long weapon_index);
void weapon_preprocess_node_orientations(long weapon_index, real_orientation *node_orientations);
string_id weapon_get_label(long weapon_index);
bool weapon_handle_potential_inventory_item(long weapon_index, long item_index, long local_player_parent_index, short *rounds_picked_up);
void weapon_ready(long weapon_index);
bool weapon_put_away(long weapon_index, bool immediate);
void weapon_owner_update(long weapon_index, unsigned long control_flags, real primary_trigger);
void weapon_build_weapon_interface_state(long weapon_index, weapon_interface_state *state);
bool weapon_reloading(long weapon_index);
void weapon_set_integrated_light_power(long weapon_index, real light_power);
bool weapon_aim(long weapon_index, short trigger_index, real_point3d const *origin, real_point3d const *target_point, bool lob, real_vector3d *result_aim_vector, real *result_ticks, real *result_distance, bool *result_linear);
real weapon_estimate_time_to_target(long weapon_index, short trigger_index, real target_distance);
bool weapon_can_be_fired(long weapon_index);
bool weapon_useful(long weapon_index);
real weapon_compute_movement_penalty(long weapon_index, bool forward, bool zoomed);
short weapon_rotate_zoom_level(long weapon_index, short zoom_level);
real weapon_get_zoom_magnification(long weapon_index, short zoom_level);
real weapon_get_field_of_view(long weapon_index, real default_field_of_view, short zoom_level);
void weapon_melee_attack(long weapon_index);
bool weapon_must_be_readied(long weapon_index);
bool weapon_is_flag(long weapon_index);
bool weapon_prevents_melee_attack(long weapon_index);
bool weapon_prevents_grenade_throwing(long weapon_index);
void weapon_stop_reload(long weapon_index);
bool weapon_overcharged(long weapon_index);
void weapon_set_total_rounds(long weapon_index, short *rounds_array);
void weapon_set_current_amount(long weapon_index, real current_amount);

#endif // __WEAPONS_H__
