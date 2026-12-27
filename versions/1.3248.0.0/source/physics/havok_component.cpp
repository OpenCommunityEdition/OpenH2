#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "memory/data.h"

#include "game/game_time.h"
#include "cache/cache_files.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "objects/objects.h"
#include "objects/crates.h"
#include "cseries/allocation.h"
#include <new>
#include "physics/character_physics.h"
#include "physics/havok.h"
#include "models/model_definitions.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/havok_component.h"
#include "havok_entity_layout.h"
#include "physics_model_layout.h"
#include "physics/havok_utilities.h"
#include "units/biped_definitions.h"
#include "units/bipeds.h"
#include "physics/impacts.h"
#include <string.h>
#undef memset
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_component.cpp"
#define DATA_ARRAY_GET_DATA(data) ((data)->data_ofs ? (void*)((byte*)(data) + (data)->data_ofs) : 0)
enum
{
	k_havok_component_alignment_bits = 4,
	k_havok_component_alignment_mask = MASK(k_havok_component_alignment_bits)
};

// Read-only counterpart of the MCC object pool accessor in havok.cpp.
object_datum const *object_header_get_datum(object_header_datum const *object_header);

enum { k_maximum_rigid_bodies_per_physics_model = 64 };

static real const k_havok_component_velocity_clipping_time = 0.35f;
#define IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(tick) ((game_time_get() - (tick)) < game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time))

void havok_components_initialize_for_new_map()
{
	data_make_valid(g_havok_component_data);
}

bool c_havok_component::is_last_velocity_clipping_active() const
{
	return IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick);
}

real c_havok_component::get_last_velocity_clipped_change_in_speed() const
{
	match_assert(THIS_FILE, 967, is_last_velocity_clipping_active());
	return m_last_velocity_clipped_change_in_speed;
}

void c_havok_component::expire_next_update_last_clipping_velocity()
{
	match_assert(THIS_FILE, 975, IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
	m_last_velocity_clipped_tick = game_time_get() - game_seconds_to_ticks_round(k_havok_component_velocity_clipping_time) + 1;
	match_assert(THIS_FILE, 980, IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick));
	match_assert(THIS_FILE, 981, !IS_HAVOK_COMPONENT_VELOCITY_CLIPPING_TIME_ACTIVE(m_last_velocity_clipped_tick-1));
}

real calculate_acceleration_magnitude_from_phantom(bool unlimited_velocity, bool acceleration_is_force, real mass, real distance, real base_acceleration, real current_velocity, real maximum_velocity, real stop_distance, real falloff_exponent, bool ignore_distance, real *scale)
{
	real acceleration = falloff_exponent > _valid_real_epsilon ? power(ABS(distance), falloff_exponent) * base_acceleration : base_acceleration;
	real velocity_delta = (acceleration_is_force && mass > _valid_real_epsilon) ? (acceleration / mass) * game_tick_length() : acceleration * game_tick_length();
	real const maximum_change = ABS(velocity_delta);
	real distance_traveled = current_velocity * game_tick_length();
	real target_velocity = current_velocity;
	distance = distance - stop_distance;
	match_assert(THIS_FILE, 3010, scale!=NULL);

	if (velocity_delta > _valid_real_epsilon)
	{
		real speed_ratio = 1.0f + current_velocity / velocity_delta;
		real stopping_distance = 0.5f * speed_ratio * distance_traveled;
		if (ignore_distance)
		{
			target_velocity = target_velocity + velocity_delta;
		}
		else if (stopping_distance < distance && velocity_delta < distance)
		{
			target_velocity = target_velocity + velocity_delta;
		}
		else if (distance < 0.0f)
		{
			target_velocity = current_velocity;
		}
		else
		{
			target_velocity = square_root(2.0f * distance * velocity_delta);
		}
		target_velocity = PIN(target_velocity, unlimited_velocity ? k_real_min : current_velocity, maximum_velocity);
	}
	else
	{
		target_velocity = PIN(target_velocity + velocity_delta, -maximum_velocity, unlimited_velocity ? k_real_max : current_velocity);
	}

	*scale = ABS(maximum_velocity) > _valid_real_epsilon ? ABS(current_velocity / maximum_velocity) : 0.0f;
	return PIN(target_velocity - current_velocity, -maximum_change, maximum_change);
}

void c_havok_component::notify_back_stepped()
{
	m_last_back_step_tick = game_time_get();
}

void c_havok_component::notify_matrices_clean()
{
	DEBUG_validate();
	SET_BIT(m_flags, _matrices_dirty_bit, false);
}

e_rigid_body_size c_havok_component::get_maximum_rigid_body_size() const
{
	match_assert(THIS_FILE, 2054, IN_RANGE(m_maximum_rigid_body_size, 0, k_rigid_body_size_count-1));
	return (e_rigid_body_size)m_maximum_rigid_body_size;
}

bool c_havok_component::is_force_deactivated()
{
	return TEST_BIT(m_flags, _force_deactivated_bit);
}

void c_havok_component::notify_activated(long havok_component_index)
{
	match_assert(THIS_FILE, 2742, havok_component_get(havok_component_index)==this);
	match_assert(THIS_FILE, 2743, havok_can_modify_state());

	SET_BIT(m_flags, _force_deactivated_bit, false);
	object_wake(get_object_index());
	impacts_create_constraint_impacts_for_havok_component(havok_component_index);
}

void c_havok_component::notify_force_deactivated()
{
	match_assert(THIS_FILE, 2775, havok_can_modify_state());
	SET_BIT(m_flags, _force_deactivated_bit, true);
}

void c_havok_component::update_phantom_physics_version()
{
	match_assert(THIS_FILE, 3053, havok_can_modify_state());

	if (TEST_BIT(m_flags, _has_phantom_shape_in_at_least_one_rigid_body_bit) || TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
	{
		if (!TEST_BIT(m_flags, _phantoms_powered_bit))
		{
			if (TEST_BIT(m_flags, _has_rigid_body_with_no_phantom_power_version_bit) && !TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
			{
				havok_object_rebuild(get_object_index());
			}
		}
		else if (TEST_BIT(m_flags, _using_rigid_body_no_phantom_power_version_bit))
		{
			havok_object_rebuild(get_object_index(), FLAG(_phantoms_powered_bit));
		}
	}
}

bool c_havok_component::compute_function_value(string_id function, real *value, bool *active)
{
	bool result = true;
	match_assert(THIS_FILE, 3512, value!=NULL);

	// MCC uses different string IDs for the phantom functions.
	enum
	{
		k_phantom_speed_string_id = 0x0D00069D,
		k_phantom_power_string_id = 0x0D00069E,
		k_phantom_on_string_id = 0x0A00069F
	};

	switch (function)
	{
	case k_phantom_power_string_id:
		*value = (real)m_phantom_power_scale / 255.0f;
		break;
	case k_phantom_speed_string_id:
		*value = (real)m_phantom_speed_scale / 255.0f;
		break;
	case k_phantom_on_string_id:
		*value = TEST_BIT(m_flags, _phantoms_powered_bit) ? 1.0f : 0.0f;
		break;
	default:
		result = false;
		break;
	}

	if (result)
	{
		*active = *value > 0.0f;
	}
	return result;
}

void c_havok_component::build_creature_component()
{
	creature_datum *creature = creature_get(get_object_index());
	creature_definition *definition = (creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);
	match_assert(THIS_FILE, 5529, definition);
	bool const is_dead = creature->creature.physics.get_mode() == c_character_physics_component::_mode_dead;
	match_assert(THIS_FILE, 5533, havok_can_modify_state());

	build_character_component(&definition->creature.physics, &creature->creature.physics, _havok_group_creatures, _havok_group_creatures, false, is_dead);
}

void c_havok_component::build_machine_component()
{
	match_assert(THIS_FILE, 5658, havok_can_modify_state());

	SET_BIT(m_flags, _is_keyframed_bit, true);
	m_maximum_rigid_body_size = build_physics_model_component(false, true, false);
}

void c_havok_component::DEBUG_validate()
{
	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		real_matrix4x3 matrix;
		get_rigid_body_transform(rigid_body_index, &matrix);
		match_assert_valid_real_matrix4x3(THIS_FILE, 850, &matrix);
	}
}

bool c_havok_component::has_dynamic_object_position_controlling_rigid_body()
{
	long rigid_body_index = get_object_postion_controlling_rigid_body_index();
	bool has_dynamic_object_position_controlling_rigid_body = false;
	if (rigid_body_index != NONE)
	{
		has_dynamic_object_position_controlling_rigid_body = !get_rigid_body_is_keyframed(rigid_body_index) && !get_rigid_body_is_fixed(rigid_body_index);
	}
	return has_dynamic_object_position_controlling_rigid_body;
}

void c_havok_component::notify_deactivated()
{
	match_assert(THIS_FILE, 2759, havok_can_modify_state());

	if (is_connected_to_world())
	{
		for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
		{
			update_rigid_body_pre_simulation_state(rigid_body_index);
		}
	}
}

void c_havok_component::calculate_object_transform(real_matrix4x3 *object_transform)
{
	real_matrix4x3 object_space_rigid_body_transform;
	match_assert(THIS_FILE, 3990, havok_can_modify_state());

	if (get_object_postion_controlling_rigid_body_index() != NONE)
	{
		get_rigid_body_transform(get_object_postion_controlling_rigid_body_index(), &object_space_rigid_body_transform);
	}
	else
	{
		object_get_world_matrix(get_object_index(), &object_space_rigid_body_transform);
	}
	calculate_object_transform(object_transform, &object_space_rigid_body_transform);
}

void c_havok_component::build_biped_component()
{
	biped_datum *biped = biped_get(get_object_index());
	biped_definition *definition = biped_definition_get(biped->definition_index);
	match_assert(THIS_FILE, 5492, definition);
	s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, definition->object.model.index);
	bool const crouching = biped->unit.flags.test(_unit_crouching_bit) || biped_is_running_invisible_crouched_uber_melee(get_object_index());
	bool const is_dead = biped->biped.physics.get_mode() == c_character_physics_component::_mode_dead;
	match_assert(THIS_FILE, 5498, havok_can_modify_state());

	if (is_dead && model_definition->physics_model.index != NONE &&
		(biped->biped.relaxation_state == _biped_relaxation_state_in_progress || definition->biped.flags.test(_biped_always_ragdoll_when_dead_bit)))
	{
		m_maximum_rigid_body_size = build_physics_model_component(false, false, true);
		if (get_rigid_body_count() == 0)
		{
			clear_rigid_bodies();
			build_character_component(&definition->biped.physics, &biped->biped.physics, _havok_group_bipeds, _havok_group_dead_bipeds, crouching, is_dead);
		}
		else
		{
			SET_BIT(m_flags, _automatic_conveyor_motion_disabled_bit, true);
		}
	}
	else
	{
		build_character_component(&definition->biped.physics, &biped->biped.physics, _havok_group_bipeds,
			biped->biped.relaxation_state == _biped_relaxation_state_finished ? _havok_group_ragdoll_bipeds : _havok_group_dead_bipeds, crouching, is_dead);
	}
}

real c_havok_contact_point::get_distance() const
{
	return m_distance;
}

real c_havok_contact_point::get_instantaneous_acceleration_applied() const
{
	return m_instantaneous_acceleration_applied;
}

real_point3d const *c_havok_contact_point::get_position() const
{
	return &m_position;
}

real_vector3d const *c_havok_contact_point::get_normal() const
{
	return &m_normal;
}

bool c_havok_contact_point::is_surface_climbable() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_climbable_bit);
}

bool c_havok_contact_point::is_physics_only_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_invisible_bit);
}

bool c_havok_contact_point::is_conveyor_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_conveyor_bit);
}

bool c_havok_contact_point::is_breakable_surface() const
{
	return TEST_BIT(m_surface_flags, _collision_surface_breakable_bit);
}

long c_havok_contact_point::get_contact_point_object_index() const
{
	return m_contact_point_object_index;
}

long c_havok_contact_point::get_contact_havok_component_index() const
{
	return m_contact_havok_component_index;
}

long c_havok_contact_point::get_contact_surfce_index() const
{
	return m_surface_index;
}

void havok_components_initialize_global_allocations()
{
	match_assert(THIS_FILE, 117, g_havok_component_data == NULL);
	g_havok_component_data = data_new("havok components", c_havok_component::k_maximum_havok_component_count, sizeof(c_havok_component), k_havok_component_alignment_bits, THIS_FILE, 119, g_normal_allocation);
	match_assert(THIS_FILE, 121, g_havok_component_data!=NULL);
	match_assert(THIS_FILE, 122, DATA_ARRAY_GET_DATA(g_havok_component_data)==align_pointer(DATA_ARRAY_GET_DATA(g_havok_component_data), k_havok_component_alignment_bits));
}

void havok_components_dispose_global_allocations()
{
	match_assert(THIS_FILE, 130, g_havok_component_data != NULL);
	data_dispose(g_havok_component_data, THIS_FILE, 132);
	g_havok_component_data = NULL;
}

void havok_components_dispose_from_old_map()
{
	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		havok_component_get(iterator.get_index())->~c_havok_component();
	}
	data_make_invalid(g_havok_component_data);
}

void DEBUG_validate_havok_components()
{
	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		c_havok_component *havok_component = iterator.get_datum();
		havok_component->DEBUG_validate();
	}
}

void havok_components_disconnect_from_havok_world()
{
	match_assert(THIS_FILE, 200, havok_can_modify_state());

	c_data_iterator<c_havok_component> iterator;
	iterator.begin(g_havok_component_data);
	while (iterator.next())
	{
		c_havok_component *havok_component = iterator.get_datum();
		if (havok_component->is_connected_to_world())
		{
			havok_component->disconnect_from_havok_world();
		}
	}
}

long havok_component_new(long object_index)
{
	long havok_component_index = datum_new(g_havok_component_data);
	match_assert(THIS_FILE, 336, havok_can_modify_state());

	c_havok_component *havok_component = havok_component_get(havok_component_index);
	new (havok_component) c_havok_component(object_index);
	match_vassert(THIS_FILE, 342, (reinterpret_cast<size_t>(havok_component)&k_havok_component_alignment_mask) == 0, "(reinterpret_cast<long>(havok_component)&k_havok_component_alignment_mask) == 0");

	havok_notify_havok_component_created(object_index);
	return havok_component_index;
}

void havok_component_construct_rigid_bodies(long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	object_header_datum const *object_header = DATUM_GET(object_header_data, havok_component->get_object_index(), object_header_datum);
	object_datum const *object = object_header_get_datum(object_header);
	bool const active = TEST_BIT(object_header->flags, _object_header_active_bit);

	match_assert(THIS_FILE, 357, havok_can_modify_state());
	match_assert(THIS_FILE, 358, havok_component->get_rigid_body_count() == 0);

	switch (object->object.object_identifier.get_type())
	{
	case _object_type_crate:
		havok_component->build_crate_component();
		break;
	case _object_type_biped:
		havok_component->build_biped_component();
		break;
	case _object_type_creature:
		havok_component->build_creature_component();
		break;
	case _object_type_machine:
		havok_component->build_machine_component();
		break;
	case _object_type_vehicle:
		havok_component->build_vehicle_component();
		break;
	default:
		match_unreachable(THIS_FILE, 383);
		break;
	}

	havok_object_set_velocities(havok_component->get_object_index(), &object->object.translational_velocity, &object->object.angular_velocity, false);
	SET_BIT(havok_component->m_flags, c_havok_component::_records_contact_points_bit, true);
	SET_BIT(havok_component->m_flags, c_havok_component::_was_constructed_active_bit, active);
	havok_component->DEBUG_validate();
}

void havok_component_delete(long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);
	long object_index = havok_component->get_object_index();
	match_assert(THIS_FILE, 408, havok_can_modify_state());

	havok_component->~c_havok_component();
	datum_delete(g_havok_component_data, havok_component_index);
	havok_notify_havok_component_deleted(object_index);
}

long c_havok_component::get_last_back_step_tick() const
{
	return m_last_back_step_tick;
}

real_vector3d const *c_havok_component::get_rigid_body_pre_simulation_linear_velocity(long rigid_body_index)
{
	match_assert(THIS_FILE, 1984, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_linear_velocity();
}

real_vector3d const *c_havok_component::get_rigid_body_pre_simulation_angular_velocity(long rigid_body_index)
{
	match_assert(THIS_FILE, 1994, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_angular_velocity();
}

real_point3d const *c_havok_component::get_rigid_body_pre_simulation_position(long rigid_body_index)
{
	match_assert(THIS_FILE, 2004, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->get_pre_simulation_position();
}

bool c_havok_component::rigid_body_plays_impact_effects(long rigid_body_index)
{
	match_assert(THIS_FILE, 2024, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->plays_impact_effects();
}

void c_havok_component::build_crate_component()
{
	crate_datum *crate = crate_get(get_object_index());
	match_assert(THIS_FILE, 4642, havok_can_modify_state());

	m_maximum_rigid_body_size = build_physics_model_component(false, false, true);
	crate->crate.flags.set(_crate_non_collidable_bit, get_maximum_rigid_body_size() <= _rigid_body_size_tiny);
}

void c_havok_component::save_rigid_body_state(s_havok_component_rigid_body_state *state)
{
	memset(&state->m_valid_bitvector, 0, sizeof(state->m_valid_bitvector));
	match_assert(THIS_FILE, 2596, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			if (physics_model_rigid_body_index >= 0 && physics_model_rigid_body_index < k_maximum_rigid_bodies_per_physics_model)
			{
				state->m_valid_bitvector.set(physics_model_rigid_body_index, true);
				get_rigid_body_transform(rigid_body_index, &state->initial_rigid_body_transforms[physics_model_rigid_body_index]);
				get_rigid_body_linear_velocity(rigid_body_index, &state->initial_rigid_body_linear_velocities[physics_model_rigid_body_index]);
				get_rigid_body_angular_velocity(rigid_body_index, &state->initial_rigid_body_angular_velocities[physics_model_rigid_body_index]);
			}
		}
	}
}

void c_havok_component::restore_rigid_body_state(s_havok_component_rigid_body_state const *state)
{
	match_assert(THIS_FILE, 2622, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		if (get_physics_model_rigid_body_index_count(rigid_body_index) > 0)
		{
			long physics_model_rigid_body_index = get_physics_model_rigid_body_index(rigid_body_index, 0);
			if (physics_model_rigid_body_index >= 0 && physics_model_rigid_body_index < k_maximum_rigid_bodies_per_physics_model && state->m_valid_bitvector.test(physics_model_rigid_body_index))
			{
				set_rigid_body_transform(rigid_body_index, &state->initial_rigid_body_transforms[physics_model_rigid_body_index]);
				set_rigid_body_linear_velocity(rigid_body_index, &state->initial_rigid_body_linear_velocities[physics_model_rigid_body_index]);
				set_rigid_body_angular_velocity(rigid_body_index, &state->initial_rigid_body_angular_velocities[physics_model_rigid_body_index]);
			}
		}
	}
}

bool c_havok_component::make_space_for_new_impact(real score, long rigid_body_index)
{
	long index_to_delete = NONE;
	bool has_space = false;

	match_assert(THIS_FILE, 4582, havok_can_modify_state());

	if (rigid_body_index == NONE || rigid_body_plays_impact_effects(rigid_body_index))
	{
		if (get_impact_count() == k_maximum_impacts_per_havok_component)
		{
			for (long impact_index = 0; impact_index < get_impact_count(); impact_index++)
			{
				c_impact *impact = impact_get(get_impact_datum_index(impact_index));
				if (impact->get_score() > score)
				{
					index_to_delete = impact_index;
				}
			}
		}

		if (get_impact_count() < k_maximum_impacts_per_havok_component || index_to_delete != NONE)
		{
			match_assert(THIS_FILE, 4604, g_impact_data != NULL);
			match_assert(THIS_FILE, 4605, g_impact_data->maximum_count == c_impact::k_maximum_impact_count);
			match_assert(THIS_FILE, 4606, IN_RANGE(g_impact_data->actual_count, 0, c_impact::k_maximum_impact_count));

			if (index_to_delete != NONE)
			{
				impact_delete(get_impact_datum_index(index_to_delete));

				match_assert(THIS_FILE, 4612, get_impact_count()<c_impact::k_maximum_impact_count);
			}
			else if (g_impact_data->actual_count == c_impact::k_maximum_impact_count)
			{
				long datum_index_to_delete = impacts_get_highest_score_datum_index();
				if (datum_index_to_delete != NONE)
				{
					c_impact *impact = impact_get(datum_index_to_delete);
					if (impact->get_score() > score)
					{
						impact_delete(datum_index_to_delete);
						impacts_pop_highest_score_datum_index();
					}
				}
			}

			has_space = g_impact_data->actual_count < c_impact::k_maximum_impact_count && get_impact_count() < k_maximum_impacts_per_havok_component;
		}
	}

	return has_space;
}

c_havok_component::e_conveyor_belt_state c_havok_component::get_rigid_body_conveyor_belt_state(long rigid_body_index)
{
	match_assert(THIS_FILE, 2062, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	return m_havok_rigid_bodies[rigid_body_index].get_conveyor_belt_state();
}

struct s_simulation_island_layout
{
	byte unknown00[0xF0];
	long flags_update_time;
	short flags;
};

struct s_rigid_body_motion_layout
{
	byte unknown00[0x68];
	s_motion_velocity_layout const *motion;
	byte fixed;
	byte unknown71[7];
	s_simulation_island_layout *island;
};

static_assert(offsetof(s_rigid_body_motion_layout, island) == 0x78);
static_assert(offsetof(s_motion_velocity_layout, position) == 0xC0);
static_assert(offsetof(s_motion_velocity_layout, center_of_mass) == 0x80);
static_assert(offsetof(s_simulation_island_layout, flags_update_time) == 0xF0);
static_assert(offsetof(s_simulation_island_layout, flags) == 0xF4);

static_assert(offsetof(s_rigid_body_motion_layout, motion) == 0x68);
static_assert(offsetof(s_rigid_body_motion_layout, fixed) == 0x70);

hkRigidBody *c_havok_component::get_rigid_body(long rigid_body_index)
{
	match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_component.h", 654, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
	return m_havok_rigid_bodies[rigid_body_index].get_rigid_body();
}

void c_havok_component::rigid_body_apply_acceleration(long rigid_body_index, real_vector3d const *acceleration)
{
	match_assert(THIS_FILE, 2238, havok_can_modify_state());
	match_assert(THIS_FILE, 2239, acceleration);

	real_vector3d linear_velocity;
	get_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
	add_vectors3d(&linear_velocity, acceleration, &linear_velocity);
	set_rigid_body_linear_velocity(rigid_body_index, &linear_velocity);
}

void c_havok_component::get_rigid_body_linear_velocity(long rigid_body_index, real_vector3d *linear_velocity)
{
	match_assert(THIS_FILE, 1882, linear_velocity!=NULL);

	if (!reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index))->fixed)
	{
		s_rigid_body_motion_layout const *body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
		real_vector3d_from_hkVector4(linear_velocity, reinterpret_cast<hkVector4 const *>(body->motion->linear_velocity));
	}
	else
	{
		*linear_velocity = *global_zero_vector3d;
	}
}

void c_havok_component::get_rigid_body_angular_velocity(long rigid_body_index, real_vector3d *angular_velocity)
{
	match_assert(THIS_FILE, 1927, angular_velocity!=NULL);

	if (!reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index))->fixed)
	{
		s_rigid_body_motion_layout const *body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
		real_vector3d_from_hkVector4(angular_velocity, reinterpret_cast<hkVector4 const *>(body->motion->angular_velocity));
	}
	else
	{
		*angular_velocity = *global_zero_vector3d;
	}
}

__forceinline bool c_havok_component::c_rigid_body::is_fixed() const
{
	match_assert(THIS_FILE, 6610, m_rigid_body!=NULL);
	return reinterpret_cast<s_rigid_body_motion_layout const *>(m_rigid_body)->fixed != 0;
}

__forceinline bool c_havok_component::c_rigid_body::is_keyframed() const
{
	match_assert(THIS_FILE, 6618, m_rigid_body!=NULL);
	s_motion_velocity_layout const *motion = reinterpret_cast<s_rigid_body_motion_layout const *>(m_rigid_body)->motion;
	enum { k_motion_keyframed = 6 };
	return motion->get_motion_type() == k_motion_keyframed;
}

void c_havok_component::get_rigid_body_position(long rigid_body_index, real_point3d *position)
{
	if (has_phantom_transform())
	{
		match_assert(THIS_FILE, 1804, position!=NULL);

		real_matrix4x3 matrix;
		get_rigid_body_transform(rigid_body_index, &matrix);
		*position = matrix.position;
	}
	else
	{
		s_rigid_body_motion_layout const *rigid_body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
		real_point3d_from_hkVector4(position, reinterpret_cast<hkVector4 const *>(rigid_body->motion->position));
	}
}

void c_havok_component::get_rigid_body_center_of_mass(long rigid_body_index, real_point3d *center_of_mass)
{
	s_rigid_body_motion_layout const *rigid_body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
	real_point3d_from_hkVector4(center_of_mass, reinterpret_cast<hkVector4 const *>(rigid_body->motion->center_of_mass));
}

void c_havok_component::get_rigid_body_world_center_of_mass(long rigid_body_index, real_point3d *center_of_mass)
{
	match_assert(THIS_FILE, 1966, center_of_mass!=NULL);

	s_rigid_body_motion_layout const *rigid_body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
	real_point3d_from_hkVector4(center_of_mass, reinterpret_cast<hkVector4 const *>(rigid_body->motion->center_of_mass));
}

bool c_havok_component::get_rigid_body_is_fixed(long rigid_body_index)
{
	match_assert(THIS_FILE, 2034, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->is_fixed();
}

bool c_havok_component::get_rigid_body_is_keyframed(long rigid_body_index)
{
	match_assert(THIS_FILE, 2044, IN_RANGE(rigid_body_index, 0, get_rigid_body_count()-1));

	c_rigid_body *rigid_body = &m_havok_rigid_bodies[rigid_body_index];
	return rigid_body->is_keyframed();
}

void c_havok_component::set_rigid_body_simulation_island_flag(long rigid_body_index, long flag, bool value)
{
	s_rigid_body_motion_layout const *rigid_body = reinterpret_cast<s_rigid_body_motion_layout const *>(get_rigid_body(rigid_body_index));
	s_simulation_island_layout *simulation_island = rigid_body->island;
	match_assert(THIS_FILE, 2192, havok_can_modify_state());

	if (simulation_island != NULL)
	{
		if (simulation_island->flags_update_time != game_time_get())
		{
			simulation_island->flags = 0;
		}
		SET_BIT(simulation_island->flags, flag, value);
		simulation_island->flags_update_time = game_time_get();
	}
}

void havok_components_initialize()
{
}

void havok_components_dispose()
{
}

enum e_havok_property
{
	_havok_property_havok_component_index = 0x2001,
	_havok_property_havok_component_rigid_body_index,
	_havok_property_surface_velocity_vector
};

__declspec(noinline) long havok_entity_get_havok_component_index(hkEntity const *entity)
{
	match_assert(THIS_FILE, 421, havok_can_modify_state());
	match_assert(THIS_FILE, 422, entity != NULL);

	s_entity_property_value property_value = {};
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_havok_component_index)
		{
			property_value = entity->properties[i].value;
			break;
		}
	}
	return property_value.asInt;
}

void havok_entity_set_havok_component_index(hkEntity *entity, long havok_component_index)
{
	match_assert(THIS_FILE, 435, havok_can_modify_state());

	s_entity_property_value hk_property_value;
	hk_property_value.asInt = havok_component_index;
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_havok_component_index)
		{
			entity->removeProperty(_havok_property_havok_component_index);
			break;
		}
	}
	entity->addProperty(_havok_property_havok_component_index, hk_property_value);
}

long havok_entity_get_havok_component_rigid_body_index(hkEntity const *entity)
{
	match_assert(THIS_FILE, 452, entity != NULL);
	match_assert(THIS_FILE, 453, havok_can_modify_state());

	s_entity_property_value property_value = {};
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_havok_component_rigid_body_index)
		{
			property_value = entity->properties[i].value;
			break;
		}
	}
	return property_value.asInt;
}

hkVector4 const *__cdecl havok_entity_get_surface_velocity_vector(hkEntity const *entity)
{
	match_assert(THIS_FILE, 485, entity != NULL);
	match_assert(THIS_FILE, 486, havok_can_modify_state());

	s_entity_property_value property_value = {};
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_surface_velocity_vector)
		{
			property_value = entity->properties[i].value;
			break;
		}
	}
	match_assert(THIS_FILE, 492, !is_havok_environment_rigid_body(static_cast<const hkRigidBody *>(entity)));
	match_assert(THIS_FILE, 494, property_value.asPtr==NULL || !havok_component_get(havok_entity_get_havok_component_index(entity))->automatic_conveyor_motion_disabled());
	return static_cast<hkVector4 const *>(property_value.asPtr);
}

void havok_entity_set_surface_velocity_vector(hkEntity *entity, hkVector4 *surface_velocity)
{
	match_assert(THIS_FILE, 507, havok_can_modify_state());

	s_entity_property_value hk_property_value;
	hk_property_value.asPtr = surface_velocity;
	for (long i = 0; i < entity->property_count; i++)
	{
		if (entity->properties[i].key == _havok_property_surface_velocity_vector)
		{
			entity->removeProperty(_havok_property_surface_velocity_vector);
			break;
		}
	}
	entity->addProperty(_havok_property_surface_velocity_vector, hk_property_value);
}

bool c_havok_component::is_active()
{
	bool active = false;
	match_assert(THIS_FILE, 2649, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		hkRigidBody *rigid_body = get_rigid_body(rigid_body_index);
		if (rigid_body->isActive().value != 0)
		{
			active = true;
			break;
		}
	}
	return active;
}

bool c_havok_component::is_active(long rigid_body_index)
{
	match_assert(THIS_FILE, 2669, havok_can_modify_state());
	return get_rigid_body(rigid_body_index)->isActive().value != 0;
}

__declspec(noinline) bool c_havok_component::is_connected_to_world()
{
	match_assert(THIS_FILE, 2566, havok_can_modify_state());

	for (long rigid_body_index = 0; rigid_body_index < get_rigid_body_count(); rigid_body_index++)
	{
		match_assert("c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok_component.h", 654, m_havok_rigid_bodies[rigid_body_index].get_rigid_body()!=NULL);
		hkRigidBody *rigid_body = m_havok_rigid_bodies[rigid_body_index].get_rigid_body();
		if (TEST_BIT(m_flags, _connected_to_world_bit))
		{
			match_vassert(THIS_FILE, 2576, rigid_body->simulation_island != NULL, "rigid_body->getSimulationIsland() != NULL");
		}
		else
		{
			match_vassert(THIS_FILE, 2580, rigid_body->simulation_island == NULL, "rigid_body->getSimulationIsland() == NULL");
		}
	}

	match_vassert(THIS_FILE, 2584, TEST_BIT(m_flags, _connected_to_world_bit)==object_get(get_object_index())->object.physics_flags.test(_object_connected_to_physics_bit), "TEST_BIT(m_flags, _connected_to_world_bit)==TEST_FLAG(object_get(get_object_index())->object.physics_flags, _object_connected_to_physics_bit)");
	return TEST_BIT(m_flags, _connected_to_world_bit);
}

void c_havok_component::notify_velocity_clipped(real change_in_speed, long rigid_body_index, hkContactPointAddedEvent *event)
{
	match_assert(THIS_FILE, 922, havok_can_modify_state());
	match_assert(THIS_FILE, 923, event!=NULL);

	short const count = 2;
	real restitutions[count];
	for (long body_index = 0; body_index < count; body_index++)
	{
		hkCdBody const *body = body_index == 0 ? event->body_a : event->body_b;
		hkCdBody const *root = body;
		while (root->parent)
		{
			root = root->parent;
		}
		hkCollidable const *collidable = reinterpret_cast<hkCollidable const *>(root);
		hkRigidBody const *rigid_body = collidable->type == 1 ? collidable->rigid_body : NULL;
		hkShape const *shape = body->shape;
		c_global_material_type global_material_type;
		real friction;
		calculate_havok_shape_properties(shape, rigid_body, &friction, &restitutions[body_index], &global_material_type);
	}

	{
		real combined_restitution = sqrtf(restitutions[0] * restitutions[1]);
		change_in_speed *= combined_restitution;
		if (change_in_speed > m_last_velocity_clipped_change_in_speed || !is_last_velocity_clipping_active())
		{
			m_last_velocity_clipped_change_in_speed = change_in_speed;
		}
	}
	m_last_velocity_clipped_tick = game_time_get();
}

object_datum *object_header_get_datum(object_header_datum *object_header);

bool entity_belongs_in_phantom(long havok_component_index, long body_havok_component_index, long body_rigid_body_index, long physics_model_material_index)
{
	bool in_phantom = false;

	match_assert(THIS_FILE, 2790, havok_can_modify_state());

	if (body_havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		object_datum *object = object_get(havok_component->get_object_index());
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
		s_physics_model_material *material = TAG_BLOCK_GET_ELEMENT(&physics_model->materials, physics_model_material_index, s_physics_model_material);
		match_assert(THIS_FILE, 2800, material);
		s_physics_model_phantom_type *phantom_type = TAG_BLOCK_GET_ELEMENT(&physics_model->phantom_types, material->phantom_type_block_index, s_physics_model_phantom_type);
		c_havok_component *body_havok_component = havok_component_get(body_havok_component_index);
		object_header_datum *body_object_header = DATUM_GET(object_header_data, body_havok_component->get_object_index(), object_header_datum);
		object_datum *body_object = object_header_get_datum(body_object_header);
		e_rigid_body_size rigid_body_size = body_havok_component->get_maximum_rigid_body_size();
		bool is_player = (FLAG(body_object_header->type) & _object_mask_unit) && unit_get(body_havok_component->get_object_index())->unit.player_index != NONE ? true : false;
		bool is_dead_biped = (FLAG(body_object_header->type) & _object_mask_biped) && body_object->object.damage_flags.test(_object_dead_bit) ? true : false;

		if (rigid_body_size == _rigid_body_size_default || IN_RANGE(rigid_body_size, phantom_type->minimum_physics_size, phantom_type->maximum_physics_size))
		{
			if ((!is_player || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_players_bit)) &&
				(is_player || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_nonplayers_bit)) &&
				(!is_dead_biped || !TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_dead_bipeds_bit)) &&
				!TEST_BIT(phantom_type->flags, _physics_model_phantom_flag_ignores_first_object_type_bit + body_object_header->type))
			{
				in_phantom = true;
			}
		}
	}

	return in_phantom;
}
