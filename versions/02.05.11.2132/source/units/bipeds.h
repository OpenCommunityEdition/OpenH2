#ifndef __BIPEDS_H__
#define __BIPEDS_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "objects/object_scenario_definitions.h"
#include "memory/static_arrays.h"
#include "objects/objects.h"
#include "units/units.h"

/* ---------- constants */

enum e_biped_flag
{
	_biped_airborne_bit = 0,
	_biped_slipping_bit,
	_biped_absolute_movement_bit,
	_biped_no_collision_bit,
	_biped_movement_passes_through_bipeds_bit,
	_biped_limp_body_physics_active_bit,
	k_biped_flag_count
};

enum e_biped_state
{
	_biped_state_idle = 0,
	_biped_state_moving,
	_biped_state_unknown,
	k_biped_state_count
};

/* _biped_datum.landing */
enum
{
	_biped_landing_soft = 0,
	_biped_landing_hard,
	NUMBER_OF_BIPED_LANDING_TYPES
};

/* ---------- forward declarations */

enum string_id;
struct object_placement_data;
struct real_matrix4x3;
struct real_orientation;
union real_point3d;
union real_vector3d;

/* ---------- types */

/* What follows the unit in every biped. */
struct _biped_datum
{
	unsigned long flags;                             /* e_biped_flag */
	char landing_recovery_counter;
	char landing_recovery_time;
	char state;
	char elevator_ticks;
	long elevator_object_index;
	long support_surface_index;
	long support_object_index;
	unsigned long support_bsp_reference;
	long pathfinding_surface_index;
	long pathfinding_object_index;
	unsigned long pathfinding_bsp_reference;
	real_point3d pathfinding_point;
	long last_pathfinding_attempt_time;
	long last_pathfinding_surface_index;
	long last_pathfinding_object_index;
	unsigned long last_pathfinding_bsp_reference;
	long impact_target_object_index;
	long last_falling_communication_time;
	long bump_object_index;
	char bump_ticks;
	char airborne_ticks;
	char slipping_ticks;
	char stop_ticks;
	char jump_recovery_timer;
	char player_melee_ticks;
	char player_melee_attack_tick;
	char player_melee_combo_tick;
	string_id player_melee_impulse;
	bool player_melee_combo_requested;
	real sprint_meter;                               /* from 0 to 1 */
	short landing;
	real crouch;
	real bank;
	real_plane3d ground_plane;
	real lean;                                       /* from -1, left, to 1 */
	byte limp_body_current_relaxation_iterations;
	byte limp_body_max_relaxation_iterations;
};

struct biped_datum
{
	long definition_index;
	_object_datum object;
	_unit_datum unit;
	_biped_datum biped;
};

struct s_scenario_biped
{
	s_scenario_object_header header;
	s_scenario_object_datum object;
	s_scenario_object_permutation permutation;
	s_scenario_unit_datum unit;
};

/* ---------- macros */

#define biped_get(index) ((biped_datum *)object_get_and_verify_type(index, _object_mask_biped))
#define biped_try_and_get(index) ((biped_datum *)object_try_and_get_and_verify_type(index, _object_mask_biped))

/* ---------- prototypes */

void bipeds_initialize(void);
void bipeds_dispose(void);
void bipeds_initialize_for_new_map(void);
void bipeds_dispose_from_old_map(void);
void biped_initialize_for_new_structure_bsp(long biped_index);
void biped_dispose_from_old_structure_bsp(long biped_index);
void biped_place(long biped_index, s_scenario_biped *scenario_biped);
void biped_adjust_placement(long object_index, object_placement_data *data);
bool biped_new(long biped_index);
void biped_delete(long biped_index);
bool biped_update(long biped_index);
void biped_export_function_values(long biped_index);
void biped_preprocess_node_orientations(long biped_index, real_orientation *node_orientations);
void biped_postprocess_node_orientations(long biped_index, real_matrix4x3 *node_matrices);
void biped_reset(long biped_index);
void biped_accelerate(long biped_index, real_vector3d *acceleration);
void biped_get_sight_position(long biped_index, short estimate_mode, real_point3d const *estimated_body_position, real_vector3d *desired_facing_vector, real_vector3d const *desired_gun_offset, real_point3d *sight_position);
void biped_get_physics_pill_from_definition(long biped_index, bool spherical_for_ai, real_point3d *base, real *height, real *width);
void biped_get_physics_pill(long biped_index, real_point3d *base, real *height, real *width);
void biped_get_autoaim_pill(long biped_index, real_point3d *base, real_vector3d *height, real *width);
bool biped_fix_position(long biped_index, long line_of_site_object_index, real_point3d const *new_position, real_point3d *final_position, real max_radius_fudge_factor, bool fix_below_new_position, bool dont_teleport, bool use_radius_as_multiplier);
void biped_render_debug(long biped_index);
bool biped_approximate_surface_index(long biped_index, real_point3d *surface_point, long *surface_index, long *object_index, unsigned long *bsp_reference);
void biped_find_pathfinding_location(long biped_index, long *surface_index, long *sector_index, real_point3d *pathfinding_point);
bool biped_verify_surface_reference(long surface_index, long object_index, long bsp_reference);
void biped_stop_melee_attack(long biped_index);
void biped_start_limp_body_physics(long biped_index);
void biped_stop_limp_body_physics(long biped_index);
void biped_exit_seat_end(long biped_index, long old_vehicle_index);
bool biped_flying_through_air(long biped_index);
void biped_build_flying_axes(real_vector3d const *forward_vector, real_vector3d *left_vector, real_vector3d *up_vector);

/* ---------- globals */

extern bool rider_ejection;
extern bool debug_biped_physics;
extern bool debug_biped_skip_update;
extern bool debug_biped_skip_collision;
extern bool debug_biped_limp_body_disable;
extern bool debug_objects_biped_autoaim_pills;
extern bool debug_objects_biped_physics_pills;
extern bool biped_meter_display;

#endif // __BIPEDS_H__
