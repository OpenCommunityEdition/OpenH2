/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game_globals.h"
#include "game/game_time.h"
#include "game/materials.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/damage.h"
#include "objects/damage_reporting.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/character_physics.h"
#include "physics/collision_bsp_definitions.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_collision_damage.h"
#include "physics/havok_component.h"
#include "physics/havok_shapes.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "..\\physics\\havok_collision_damage.cpp"

enum
{
	k_max_debug_collision_damage_cache_count = 32
};

static real const k_game_damage_minimum_acceleration_fraction = 0.25f;
static real const k_minimum_game_damage_speed = 1.5f;
static real const k_minimum_velocity_for_absolute_damage = 4.0f;
static real const k_minimum_breakable_surface_instantaneous_acceleration = 0.4f;

/* ---------- types */

struct s_breakable_surface_damage_cache
{
	s_damage_data damage_data;
	long instanced_geometry_instance_index;
	long breakable_surface_index;
	long surface_index;
};

struct s_game_collision_damage_cache
{
	real_point3d origin;
	long object_index_a;
	real object_velocity_magnitude_a;
	real_vector3d object_velocity_a;
	long object_index_b;
	real object_acceleration;
	real environment_acceleration;
};

#ifndef TAG_BUILD
/* what game_globals.h has for the tools */
struct s_game_globals_collision_damage
{
	tag_reference collision_damage;
	real minimum_game_acceleration;
	real maximum_game_acceleration;
	real minimum_game_scale;
	real maximum_game_scale;
	real minimum_absolute_acceleration;
	real maximum_absolute_acceleration;
	real minimum_absolute_scale;
	real maximum_absolute_scale;
	long unused[8];
};
#endif

/* ---------- prototypes */

static bool havok_collision_damage_apply_breakable_surface_damage(long object_index, long contact_point_index, s_breakable_surface_damage_cache *breakable_surface_damage_cach);
static bool havok_collision_damage_apply_game_damage(real_point3d const *origin, long object_index_a, real object_velocity_magnitude_a, real_vector3d const *object_velocity_a, long object_index_b, real object_acceleration_maximum, real environment_acceleration_maximum);
static bool havok_collision_damage_apply_absolute_damage(real_point3d const *origin, long object_index_a, real object_velocity_magnitude_a, real environment_acceleration_maximum, real object_acceleration_maximum, bool recieved_game_damage, long game_damage_owner_object_index);
static bool havok_collision_damage_can_apply_to_object(long object_index);
static bool havok_collision_damage_game_can_apply_to_object(long object_index_a, long object_index_b);
static bool havok_collision_damage_object_is_running_melee_physics(long object_index);

/* ---------- globals */

c_debug_collision_damage_cache_entry g_debug_collision_damage_cache_entries[k_max_debug_collision_damage_cache_count];
long g_debug_collision_damage_current_entry_index;

/* ---------- code */

void havok_collision_damage_initialize_for_new_map()
{
	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		cache_entry->clear();
	}
}

void havok_collision_damage_dispose_from_old_map()
{
}

void havok_collision_damage_render_debug()
{
	long best_index = NONE;
	real best_score = k_real_min;

	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		if (cache_entry->is_alive())
		{
			real_vector3d camera_to_cache;

			vector_from_points3d(&render.camera.position, cache_entry->get_position(), &camera_to_cache);

			if (magnitude3d(&camera_to_cache) < 15.0f)
			{
				normalize3d(&camera_to_cache);

				real dot_product = dot_product3d(&camera_to_cache, &render.camera.forward);

				if (dot_product > best_score)
				{
					best_score = dot_product;
					best_index = collision_damage_cache_entry_index;
				}
			}
		}
	}

	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		if (cache_entry->is_alive())
		{
			cache_entry->render(best_index == collision_damage_cache_entry_index);
		}
	}
}

void havok_collision_damage_update_havok_component_collision_damage(long havok_component_index)
{
	c_havok_component *havok_component_a = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
	match_assert(THIS_FILE, 137, havok_component_a);

	if (havok_component_a->get_contact_point_count() != 0
		&& havok_component_a->is_active()
		&& !havok_collision_damage_is_disabled()
		&& (havok_component_a->get_object_index() == NONE
			|| !TEST_BIT(_object_mask_biped, object_get_type(havok_component_a->get_object_index()))
			|| !biped_physics_are_localized(havok_component_a->get_object_index())))
	{
		long object_index_a = havok_component_a->get_object_index();
		long const k_maximum_breakable_surface_damage_entries = 16;
		s_breakable_surface_damage_cache breakable_surface_damage_cache_entries[k_maximum_breakable_surface_damage_entries];
		long damage_data_breakable_surface_count = 0;
		long const k_maximum_game_damage_collision_entries = 16;
		s_game_collision_damage_cache collision_damage_cache_entries[k_maximum_game_damage_collision_entries];
		long game_collision_damage_cache_count = 0;
		object_datum *object_a = object_get(object_index_a);
		object_definition *object_definition_a = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_a->definition_index);
		match_assert(THIS_FILE, 158, object_definition_a);
		real_vector3d const *object_velocity_a = havok_component_a->get_rigid_body_pre_simulation_linear_velocity(0);
		real object_velocity_magnitude_a = magnitude3d(object_velocity_a);
		bool can_cause_damage_a = !object_definition_a->object.flags.test(_object_cannot_cause_collision_damage_bit);
		real mass_sum_a = 0.0f;

		if (havok_component_a->is_last_velocity_clipping_active())
		{
			object_velocity_magnitude_a += havok_component_a->get_last_velocity_clipped_change_in_speed();
		}

		for (long rigid_body_index_a = 0; rigid_body_index_a < havok_component_a->get_rigid_body_count(); rigid_body_index_a++)
		{
			mass_sum_a += havok_component_a->get_rigid_body_mass(rigid_body_index_a);
		}

		match_assert(THIS_FILE, 175, havok_component_a->get_rigid_body_count()==0 || mass_sum_a>_valid_real_epsilon);

		{
			real environment_acceleration_maximum = 0.0f;
			real best_object_acceleration_maximum = 0.0f;
			long best_object_index = NONE;

			for (long contact_point_index = 0; contact_point_index < havok_component_a->get_contact_point_count(); contact_point_index++)
			{
				c_havok_contact_point *havok_contact_point = havok_component_a->get_contact_point(contact_point_index);
				long havok_component_index_b = havok_contact_point->get_contact_havok_component_index();
				long object_index_b = havok_contact_point->get_contact_point_object_index();
				c_havok_component *havok_component_b = havok_component_index_b != NONE ? DATUM_GET(g_havok_component_data, havok_component_index_b, c_havok_component) : NULL;
				real instantaneous_acceleration_applied = havok_contact_point->get_instantaneous_acceleration_applied() * (havok_component_a->get_rigid_body_mass(havok_contact_point->get_rigid_body_index_a()) / mass_sum_a);
				bool is_environment_sum = havok_component_b == NULL;
				bool can_cause_damage_b = true;

				if (havok_component_b != NULL)
				{
					if (havok_component_b->get_rigid_body_is_fixed(havok_contact_point->get_rigid_body_index_b())
						|| havok_component_b->get_rigid_body_is_keyframed(havok_contact_point->get_rigid_body_index_b()))
					{
						is_environment_sum = true;
					}
				}

				if (is_environment_sum)
				{
					environment_acceleration_maximum = MAX(environment_acceleration_maximum, instantaneous_acceleration_applied);
				}

				if (object_index_b != NONE)
				{
					object_datum *object_b = object_get(object_index_b);
					object_definition *object_definition_b = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_b->definition_index);

					can_cause_damage_b = !object_definition_b->object.flags.test(_object_cannot_cause_collision_damage_bit);
				}

				if (!is_environment_sum && can_cause_damage_b && (best_object_index == NONE || instantaneous_acceleration_applied > best_object_acceleration_maximum))
				{
					best_object_acceleration_maximum = instantaneous_acceleration_applied;
					best_object_index = object_index_b;

					match_assert(THIS_FILE, 219, best_object_index!=NONE);
				}

				if (havok_contact_point->is_breakable_surface() && damage_data_breakable_surface_count < NUMBEROF(breakable_surface_damage_cache_entries))
				{
					if (havok_collision_damage_apply_breakable_surface_damage(havok_component_a->get_object_index(), contact_point_index, &breakable_surface_damage_cache_entries[damage_data_breakable_surface_count]))
					{
						damage_data_breakable_surface_count++;
					}
				}

				if (is_environment_sum
					&& can_cause_damage_a
					&& object_index_b != NONE
					&& instantaneous_acceleration_applied >= _valid_real_epsilon
					&& game_collision_damage_cache_count < NUMBEROF(collision_damage_cache_entries))
				{
					real object_acceleration_maximum = instantaneous_acceleration_applied;
					real environment_acceleration_maximum_a = environment_acceleration_maximum;
					long best_index = NONE;
					real best_acceleration_maximum = k_real_min;

					if (havok_component_a->is_last_velocity_clipping_active())
					{
						object_acceleration_maximum += havok_component_a->get_last_velocity_clipped_change_in_speed();
						environment_acceleration_maximum_a += havok_component_a->get_last_velocity_clipped_change_in_speed();
					}

					for (long contact_point_index_b = 0; contact_point_index_b < havok_component_a->get_contact_point_count(); contact_point_index_b++)
					{
						c_havok_contact_point *contact_point = havok_component_a->get_contact_point(contact_point_index_b);
						real acceleration = contact_point->get_instantaneous_acceleration_applied() * (havok_component_a->get_rigid_body_mass(contact_point->get_rigid_body_index_a()) / mass_sum_a);

						if (contact_point->get_contact_point_object_index() == object_index_b && acceleration > best_acceleration_maximum)
						{
							best_index = contact_point_index_b;
							best_acceleration_maximum = acceleration;
						}
					}

					match_assert(THIS_FILE, 262, _tmpl_IN_RANGE<long>(game_collision_damage_cache_count, 0, static_cast<long>(NUMBEROF(collision_damage_cache_entries)-1)));

					collision_damage_cache_entries[game_collision_damage_cache_count].origin = *havok_component_a->get_contact_point(best_index)->get_position();
					collision_damage_cache_entries[game_collision_damage_cache_count].object_index_a = object_index_b;
					collision_damage_cache_entries[game_collision_damage_cache_count].object_velocity_magnitude_a = 0.0f;
					collision_damage_cache_entries[game_collision_damage_cache_count].object_velocity_a = *global_zero_vector3d;
					collision_damage_cache_entries[game_collision_damage_cache_count].object_index_b = object_index_a;
					collision_damage_cache_entries[game_collision_damage_cache_count].object_acceleration = object_acceleration_maximum;
					collision_damage_cache_entries[game_collision_damage_cache_count].environment_acceleration = environment_acceleration_maximum_a;
					game_collision_damage_cache_count++;
				}
			}

			if (best_object_index != NONE)
			{
				object_datum *object_b = object_get(best_object_index);

				if (object_b->object.havok_component_index != NONE)
				{
					c_havok_component *havok_component_b = DATUM_GET(g_havok_component_data, object_b->object.havok_component_index, c_havok_component);
					real_vector3d const *object_velocity_b = havok_component_b->get_rigid_body_pre_simulation_linear_velocity(0);
					real object_velocity_magnitude_b = magnitude3d(object_velocity_b);

					if (havok_component_b->is_last_velocity_clipping_active())
					{
						object_velocity_magnitude_b += havok_component_b->get_last_velocity_clipped_change_in_speed();
					}

					if (object_velocity_magnitude_b > object_velocity_magnitude_a)
					{
						s_damage_owner damage_owner_of_b;

						damage_compute_damage_owner_from_object_index(havok_component_b->get_object_index(), &damage_owner_of_b);
						object_a->object.owner_player_index = damage_owner_of_b.damage_owner_player_index;
						object_a->object.owner_object_index = damage_owner_of_b.damage_owner_object_index;
						object_a->object.owner_team_index = damage_owner_of_b.damage_owner_team_index;
					}
				}
			}

			if ((environment_acceleration_maximum >= _valid_real_epsilon || best_object_acceleration_maximum >= 0.0f)
				&& !object_a->object.damage_flags.test(_object_dead_bit)
				&& object_definition_a->object.model.index != NONE
				&& ((s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition_a->object.model.index))->damage_info.count > 0)
			{
				long best_object_contact_point_index = NONE;
				real best_object_acceleration = k_real_min;
				long best_absolute_index = NONE;
				real best_absolute_acceleration_maximum = k_real_min;

				if (havok_component_a->is_last_velocity_clipping_active())
				{
					environment_acceleration_maximum += havok_component_a->get_last_velocity_clipped_change_in_speed();
					best_object_acceleration_maximum += havok_component_a->get_last_velocity_clipped_change_in_speed();
				}

				for (long contact_point_index = 0; contact_point_index < havok_component_a->get_contact_point_count(); contact_point_index++)
				{
					c_havok_contact_point *contact_point = havok_component_a->get_contact_point(contact_point_index);
					real instantaneous_acceleration_applied = contact_point->get_instantaneous_acceleration_applied() * (havok_component_a->get_rigid_body_mass(contact_point->get_rigid_body_index_a()) / mass_sum_a);

					if (instantaneous_acceleration_applied > best_absolute_acceleration_maximum)
					{
						best_absolute_index = contact_point_index;
						best_absolute_acceleration_maximum = instantaneous_acceleration_applied;
					}

					if (contact_point->get_contact_point_object_index() == best_object_index && instantaneous_acceleration_applied > best_object_acceleration)
					{
						best_object_contact_point_index = contact_point_index;
						best_object_acceleration = instantaneous_acceleration_applied;
					}
				}

				if ((best_object_index == NONE || best_object_contact_point_index != NONE) && best_absolute_index != NONE)
				{
					real_point3d absolute_damage_origin = *havok_component_a->get_contact_point(best_absolute_index)->get_position();
					bool const recieved_game_damage = best_object_index != NONE
						&& havok_collision_damage_apply_game_damage(
							havok_component_a->get_contact_point(best_object_contact_point_index)->get_position(),
							havok_component_a->get_object_index(),
							object_velocity_magnitude_a,
							object_velocity_a,
							best_object_index,
							best_object_acceleration_maximum,
							environment_acceleration_maximum);

					havok_collision_damage_apply_absolute_damage(
						&absolute_damage_origin,
						havok_component_a->get_object_index(),
						object_velocity_magnitude_a,
						environment_acceleration_maximum,
						best_object_acceleration_maximum,
						recieved_game_damage,
						best_object_index);
				}
			}
		}

		match_assert(THIS_FILE, 369, _tmpl_IN_RANGE<long>(damage_data_breakable_surface_count, 0, static_cast<long>(NUMBEROF(breakable_surface_damage_cache_entries))));

		for (long breakable_surface_damage_cache_index = 0; breakable_surface_damage_cache_index < damage_data_breakable_surface_count; breakable_surface_damage_cache_index++)
		{
			breakable_surface_damage(
				breakable_surface_damage_cache_entries[breakable_surface_damage_cache_index].instanced_geometry_instance_index,
				breakable_surface_damage_cache_entries[breakable_surface_damage_cache_index].breakable_surface_index,
				&breakable_surface_damage_cache_entries[breakable_surface_damage_cache_index].damage_data,
				breakable_surface_damage_cache_entries[breakable_surface_damage_cache_index].surface_index);
		}

		match_assert(THIS_FILE, 383, _tmpl_IN_RANGE<long>(game_collision_damage_cache_count, 0, static_cast<long>(NUMBEROF(collision_damage_cache_entries))));

		for (long game_collision_damage_cache_index = 0; game_collision_damage_cache_index < game_collision_damage_cache_count; game_collision_damage_cache_index++)
		{
			havok_collision_damage_apply_game_damage(
				&collision_damage_cache_entries[game_collision_damage_cache_index].origin,
				collision_damage_cache_entries[game_collision_damage_cache_index].object_index_a,
				collision_damage_cache_entries[game_collision_damage_cache_index].object_velocity_magnitude_a,
				&collision_damage_cache_entries[game_collision_damage_cache_index].object_velocity_a,
				collision_damage_cache_entries[game_collision_damage_cache_index].object_index_b,
				collision_damage_cache_entries[game_collision_damage_cache_index].object_acceleration,
				collision_damage_cache_entries[game_collision_damage_cache_index].environment_acceleration);
		}
	}
}

static bool havok_collision_damage_apply_breakable_surface_damage(long object_index, long contact_point_index, s_breakable_surface_damage_cache *breakable_surface_damage_cach)
{
	object_datum *object = object_get(object_index);
	c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
	c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);
	bool result = false;

	match_assert(THIS_FILE, 412, breakable_surface_damage_cach!=NULL);

	if (contact_point->get_instantaneous_acceleration_applied() > k_minimum_breakable_surface_instantaneous_acceleration)
	{
		long instanced_geometry_index = NONE;
		long breakable_surface_index = NONE;
		long surface_index = NONE;
		long index_value;
		long sub_index_value;
		long identifier_value;

		values_from_shape_key(&index_value, &sub_index_value, &identifier_value, contact_point->get_environment_shape_key());

		switch (identifier_value)
		{
		case c_environment_surface_shape::_identifier_key_surface:
		{
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&global_collision_bsp_get()->surfaces, index_value, collision_surface);
			match_assert(THIS_FILE, 431, surface);

			match_assert(THIS_FILE, 432, TEST_BIT(surface->flags, _collision_surface_breakable_bit));

			breakable_surface_index = surface->breakable_surface_index;
			surface_index = index_value;
		}
		break;
		case c_environment_surface_shape::_identifier_key_virtual_poop_surface:
		{
			structure_instanced_geometry_instance *instanced_geometry_instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, index_value, structure_instanced_geometry_instance);
			match_assert(THIS_FILE, 442, instanced_geometry_instance);
			structure_instanced_geometry_definition *instanced_geometry_definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instanced_geometry_instance->definition_block_index, structure_instanced_geometry_definition);
			collision_surface *surface = TAG_BLOCK_GET_ELEMENT(&instanced_geometry_definition->bsp.surfaces, sub_index_value, collision_surface);

			match_assert(THIS_FILE, 446, TEST_BIT(surface->flags, _collision_surface_breakable_bit));

			instanced_geometry_index = index_value;
			breakable_surface_index = surface->breakable_surface_index;
			surface_index = sub_index_value;
		}
		break;
		default:
			match_unreachable(THIS_FILE, 455);
			break;
		}

		{
			s_game_globals_collision_damage *collision_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->collision_damage, 0, s_game_globals_collision_damage);
			match_assert(THIS_FILE, 461, collision_damage);

			damage_data_new(&breakable_surface_damage_cach->damage_data, collision_damage->collision_damage.index);
			breakable_surface_damage_cach->damage_data.epicenter = *contact_point->get_position();
			breakable_surface_damage_cach->damage_data.origin = breakable_surface_damage_cach->damage_data.epicenter;
			breakable_surface_damage_cach->damage_data.direction = *contact_point->get_normal();
			normalize3d_with_default(&breakable_surface_damage_cach->damage_data.direction, global_forward3d);
			breakable_surface_damage_cach->damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_collision_damage, _damage_reporting_modifier_none);
			breakable_surface_damage_cach->damage_data.global_material_type = contact_point->get_global_material_type_b();
			breakable_surface_damage_cach->damage_data.location = object->object.location;
			SET_BIT(breakable_surface_damage_cach->damage_data.flags, _damage_collision_bit, true);
			breakable_surface_damage_cach->instanced_geometry_instance_index = instanced_geometry_index;
			breakable_surface_damage_cach->breakable_surface_index = breakable_surface_index;
			breakable_surface_damage_cach->surface_index = surface_index;
		}

		result = true;
	}

	return result;
}

static bool havok_collision_damage_apply_game_damage(real_point3d const *origin, long object_index_a, real object_velocity_magnitude_a, real_vector3d const *object_velocity_a, long object_index_b, real object_acceleration_maximum, real environment_acceleration_maximum)
{
	object_datum *object_a = object_get(object_index_a);
	object_datum *object_b = object_get(object_index_b);
	object_definition *object_definition_a = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_a->definition_index);
	real acceleration_maximum = MAX(environment_acceleration_maximum, object_acceleration_maximum);
	bool recieved_game_damage = false;

	if (object_acceleration_maximum > k_game_damage_minimum_acceleration_fraction * environment_acceleration_maximum
		&& object_b->object.havok_component_index != NONE
		&& havok_collision_damage_can_apply_to_object(object_index_a))
	{
		c_havok_component *havok_component_b = DATUM_GET(g_havok_component_data, object_b->object.havok_component_index, c_havok_component);

		if (havok_collision_damage_game_can_apply_to_object(object_index_a, havok_component_b->get_object_index())
			&& havok_component_b->get_rigid_body_count() > 0)
		{
			object_definition *object_definition_b = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_b->definition_index);
			real_vector3d object_velocity_b = *havok_component_b->get_rigid_body_pre_simulation_linear_velocity(0);
			real object_velocity_magnitude_b = magnitude3d(&object_velocity_b);
			real cumulative_scale = 1.0f;

			if (object_velocity_magnitude_a >= _valid_real_epsilon)
			{
				real dot = dot_product3d(object_velocity_a, &object_velocity_b);

				if (dot > 0.0f)
				{
					point_from_line3d((real_point3d *)&object_velocity_b, object_velocity_a, -dot / (object_velocity_magnitude_a * object_velocity_magnitude_a), (real_point3d *)&object_velocity_b);
				}
			}

			if (havok_component_b->is_last_velocity_clipping_active())
			{
				object_velocity_magnitude_b += havok_component_b->get_last_velocity_clipped_change_in_speed();

				if (acceleration_maximum >= _valid_real_epsilon)
				{
					cumulative_scale *= (havok_component_b->get_last_velocity_clipped_change_in_speed() + acceleration_maximum) / acceleration_maximum;
				}
			}

			real max_object_velocity_magniutude = MAX(object_velocity_magnitude_a, object_velocity_magnitude_b);
			bool const slow_speed_collision = object_velocity_magnitude_a < k_minimum_game_damage_speed && object_velocity_magnitude_b < k_minimum_game_damage_speed;

			if (!slow_speed_collision)
			{
				real velocity_scale = object_velocity_magnitude_b / max_object_velocity_magniutude;
				s_game_globals_collision_damage *collision_damage_globals = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->collision_damage, 0, s_game_globals_collision_damage);

				cumulative_scale = object_definition_b->object.apply_collision_damage_scale * velocity_scale * cumulative_scale;

				real game_acceleration_maximum = acceleration_maximum * cumulative_scale;
				real environment_acceleration = environment_acceleration_maximum * cumulative_scale;
				real object_acceleration = object_acceleration_maximum * cumulative_scale;

				match_assert(THIS_FILE, 549, slow_speed_collision || max_object_velocity_magniutude>=_valid_real_epsilon);

				if (max_object_velocity_magniutude >= _valid_real_epsilon
					&& game_acceleration_maximum > object_definition_a->object.minimum_game_acceleration
					&& object_definition_a->object.maximum_game_acceleration - object_definition_a->object.minimum_game_acceleration >= _valid_real_epsilon)
				{
					real const scale_minimum = object_definition_a->object.minimum_game_scale;
					real const scale_maximum = object_definition_a->object.maximum_game_scale;
					real scale_range = scale_maximum - scale_minimum;
					s_damage_data damage_data;

					damage_data_new(&damage_data, collision_damage_globals->collision_damage.index);
					damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_collision_damage, _damage_reporting_modifier_none);

					if (object_definition_b->object.model.index != NONE)
					{
						s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition_b->object.model.index);

						if (model_definition->damage_info.count != 0)
						{
							s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);

							if (damage_info->collision_damage_reporting_type != _damage_reporting_type_unknown)
							{
								damage_data.damage_reporting_info = damage_reporting_info_build(damage_info->collision_damage_reporting_type, _damage_reporting_modifier_collision_damage);
							}
						}
					}

					damage_data.scale = (game_acceleration_maximum - object_definition_a->object.minimum_game_acceleration) * scale_range / (object_definition_a->object.maximum_game_acceleration - object_definition_a->object.minimum_game_acceleration);
					damage_data.scale = PIN(damage_data.scale + scale_minimum, scale_minimum, scale_maximum);
					damage_compute_damage_owner_from_object_index(havok_component_b->get_object_index(), &damage_data.damage_owner);
					damage_data.collision_damage_object_index = havok_component_b->get_object_index();
					SET_BIT(damage_data.flags, _damage_collision_bit, true);
					SET_BIT(damage_data.flags, _damage_area_of_effect_bit, true);
					object_cause_damage_simple(&damage_data, object_index_a);

					if (havok_component_b->is_last_velocity_clipping_active())
					{
						havok_component_b->expire_next_update_last_clipping_velocity();
					}

					if (object_a->object.havok_component_index != NONE)
					{
						c_havok_component *havok_component_a = DATUM_GET(g_havok_component_data, object_a->object.havok_component_index, c_havok_component);

						if (havok_component_a->is_last_velocity_clipping_active())
						{
							havok_component_a->expire_next_update_last_clipping_velocity();
						}
					}

					if (object_definition_a->object.type == _object_type_biped && object_definition_b->object.type == _object_type_vehicle)
					{
						biped_stun(object_index_a);
					}

					recieved_game_damage = true;

					{
						c_debug_collision_damage_cache_entry *cache_entry = c_debug_collision_damage_cache_entry::get_next_free_entry();

						cache_entry->set(true, object_index_a, havok_component_b->get_object_index(), velocity_scale, damage_data.scale, game_acceleration_maximum, environment_acceleration, object_acceleration, object_velocity_a, &object_velocity_b);
					}
				}
			}
		}
	}

	return recieved_game_damage;
}

static bool havok_collision_damage_apply_absolute_damage(real_point3d const *origin, long object_index_a, real object_velocity_magnitude_a, real environment_acceleration_maximum, real object_acceleration_maximum, bool recieved_game_damage, long game_damage_owner_object_index)
{
	object_datum *object_a = object_get(object_index_a);
	object_definition *object_definition_a = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_a->definition_index);
	bool recieved_absolute_damage = false;
	real acceleration_maximum = MAX(object_acceleration_maximum, environment_acceleration_maximum);

	if (object_a->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component_a = DATUM_GET(g_havok_component_data, object_a->object.havok_component_index, c_havok_component);

		if ((object_velocity_magnitude_a > k_minimum_velocity_for_absolute_damage || match_assert_return(THIS_FILE, 659, havok_component_a)->is_last_velocity_clipping_active())
			&& acceleration_maximum > match_assert_return(THIS_FILE, 660, object_definition_a)->object.minimum_absolute_acceleration
			&& object_definition_a->object.maximum_absolute_acceleration - object_definition_a->object.minimum_absolute_acceleration >= _valid_real_epsilon
			&& havok_collision_damage_can_apply_to_object(object_index_a))
		{
			s_game_globals_collision_damage *collision_damage = TAG_BLOCK_GET_ELEMENT(&scenario_get_game_globals()->collision_damage, 0, s_game_globals_collision_damage);
			real const scale_minimum = object_definition_a->object.minimum_absolute_scale;
			real const scale_maximum = object_definition_a->object.maximum_absolute_scale;
			real scale_range = scale_maximum - scale_minimum;
			s_damage_data damage_data;

			match_assert(THIS_FILE, 670, collision_damage);

			damage_data_new(&damage_data, collision_damage->collision_damage.index);
			damage_data.damage_reporting_info = damage_reporting_info_build(_damage_reporting_type_collision_damage, _damage_reporting_modifier_none);
			damage_data.scale = (acceleration_maximum - object_definition_a->object.minimum_absolute_acceleration) * scale_range / (object_definition_a->object.maximum_absolute_acceleration - object_definition_a->object.minimum_absolute_acceleration);
			damage_data.scale = PIN(damage_data.scale + scale_minimum, scale_minimum, scale_maximum);
			damage_data.epicenter = *origin;
			damage_data.origin = damage_data.epicenter;

			if (recieved_game_damage)
			{
				damage_compute_damage_owner_from_object_index(game_damage_owner_object_index, &damage_data.damage_owner);
				damage_data.collision_damage_object_index = game_damage_owner_object_index;
			}
			else
			{
				damage_compute_damage_owner_from_object_index(havok_component_a->get_object_index(), &damage_data.damage_owner);
			}

			SET_BIT(damage_data.flags, _damage_collision_bit, true);
			object_cause_damage_simple(&damage_data, havok_component_a->get_object_index());

			if (havok_component_a->is_last_velocity_clipping_active())
			{
				havok_component_a->expire_next_update_last_clipping_velocity();
			}

			recieved_absolute_damage = true;

			{
				c_debug_collision_damage_cache_entry *cache_entry = c_debug_collision_damage_cache_entry::get_next_free_entry();

				cache_entry->set(false, object_index_a, NONE, 0.0f, damage_data.scale, acceleration_maximum, environment_acceleration_maximum, 0.0f, &object_a->object.translational_velocity, NULL);
			}
		}
	}

	return recieved_absolute_damage;
}

static bool havok_collision_damage_can_apply_to_object(long object_index)
{
	bool can_apply = true;

	if (TEST_BIT(_object_mask_biped, object_get_type(object_index)))
	{
		biped_datum *biped = (biped_datum *)object_get_and_verify_type(object_index, _object_mask_biped);

		if (biped->biped.physics.is_immune_to_collision_damage())
		{
			/* An original bug: this is not returned, so the immunity does nothing here. */
			can_apply = false;
		}
	}

	return !havok_collision_damage_object_is_running_melee_physics(object_index);
}

static bool havok_collision_damage_game_can_apply_to_object(long object_index_a, long object_index_b)
{
	return !havok_collision_damage_object_is_running_melee_physics(object_index_a) && !havok_collision_damage_object_is_running_melee_physics(object_index_b);
}

static bool havok_collision_damage_object_is_running_melee_physics(long object_index)
{
	bool melee_phyiscs = false;

	if (TEST_BIT(_object_mask_biped, object_get_type(object_index)))
	{
		biped_datum *biped = (biped_datum *)object_get_and_verify_type(object_index, _object_mask_biped);

		if (biped->biped.physics.get_mode() == c_character_physics_component::_mode_melee)
		{
			melee_phyiscs = true;
		}
	}

	return melee_phyiscs;
}

c_debug_collision_damage_cache_entry::c_debug_collision_damage_cache_entry()
{
	m_game_time = NONE;
}

void c_debug_collision_damage_cache_entry::set(bool game_damage, long object_index_a, long object_index_b, real game_damage_scale, real damage_scale, real total_acceleration, real environment_accleration, real best_rigid_body_acceleration, real_vector3d const *object_velocity_vector_a, real_vector3d const *object_velocity_vector_b)
{
	m_game_damage = game_damage;
	m_object_index_a = object_index_a;
	m_object_index_b = object_index_b;
	m_game_damage_scale = game_damage_scale;
	m_damage_scale = damage_scale;
	m_total_acceleration = total_acceleration;
	m_environment_accleration = environment_accleration;
	m_best_rigid_body_acceleration = best_rigid_body_acceleration;
	m_object_velocity_vector_a = *object_velocity_vector_a;

	real_vector3d const *velocity_b = object_velocity_vector_b == NULL ? global_zero_vector3d : object_velocity_vector_b;

	m_object_velocity_vector_b = *velocity_b;
	m_game_time = game_time_get();
	object_get_origin(object_index_a, &m_position);
}

long c_debug_collision_damage_cache_entry::get_game_time()
{
	return m_game_time;
}

bool c_debug_collision_damage_cache_entry::is_alive()
{
	real const k_display_time = 10.0f;

	return m_game_time != NONE
		&& object_try_and_get_and_verify_type(m_object_index_a, _object_mask_all) != NULL
		&& game_ticks_to_seconds((real)(game_time_get() - m_game_time)) < k_display_time;
}

real_point3d const *c_debug_collision_damage_cache_entry::get_position()
{
	return &m_position;
}

void c_debug_collision_damage_cache_entry::clear()
{
	m_game_time = NONE;
}

long c_debug_collision_damage_cache_entry::get_object_index_a() const
{
	return m_object_index_a;
}

long c_debug_collision_damage_cache_entry::get_object_index_b() const
{
	return m_object_index_b;
}

void c_debug_collision_damage_cache_entry::render(bool has_focus)
{
	real_argb_color const *color = has_focus ? global_real_argb_green : (m_game_damage ? global_real_argb_red : global_real_argb_blue);
	char buffer[1024];

	csnzprintf(buffer, sizeof(buffer), "%s(%f) %f [%x]", m_game_damage ? "game" : "absolute", m_damage_scale, m_total_acceleration, m_object_index_a);
	render_debug_string_at_point(&m_position, buffer, color);

	if (object_try_and_get_and_verify_type(m_object_index_a, _object_mask_all) != NULL)
	{
		real_point3d origin;

		object_get_origin(m_object_index_a, &origin);
		csnzprintf(buffer, sizeof(buffer), "[%x]", m_object_index_a);
		render_debug_string_at_point(&origin, buffer, global_real_argb_grey);
	}

	if (has_focus)
	{
		console_clear();
		console_printf(buffer);
		console_printf("damage fraction %.3f", m_damage_scale);
		console_printf("speed a %.3f", magnitude3d(&m_object_velocity_vector_a));
		console_printf("total acceleration %.3f", m_total_acceleration);
		console_printf("environment acceleration %.3f", m_environment_accleration);
		console_printf("best rigid body acceleration %.3f", m_best_rigid_body_acceleration);

		if (m_game_damage)
		{
			console_printf("speed b %.3f", magnitude3d(&m_object_velocity_vector_b));
			console_printf("game damage scale %.3f", m_game_damage_scale);
		}
	}
}

c_debug_collision_damage_cache_entry *c_debug_collision_damage_cache_entry::get_next_free_entry()
{
	match_assert(THIS_FILE, 891, IN_RANGE(g_debug_collision_damage_current_entry_index, 0, k_max_debug_collision_damage_cache_count-1));

	c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[g_debug_collision_damage_current_entry_index];

	g_debug_collision_damage_current_entry_index = (g_debug_collision_damage_current_entry_index + 1) % k_max_debug_collision_damage_cache_count;

	return cache_entry;
}

bool c_debug_collision_damage_cache_entry::havok_component_applied_damage_in_cache_entry(long havok_component_index)
{
	c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
	bool result = false;

	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		if (cache_entry->is_alive())
		{
			real_point3d position;

			havok_component->get_rigid_body_position(0, &position);

			if (cache_entry->get_object_index_b() == havok_component->get_object_index())
			{
				result = true;
				break;
			}
		}
	}

	return result;
}

bool c_debug_collision_damage_cache_entry::havok_component_recieved_damage_in_cache_entry(long havok_component_index)
{
	c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
	bool result = false;

	for (long collision_damage_cache_entry_index = 0; collision_damage_cache_entry_index < k_max_debug_collision_damage_cache_count; collision_damage_cache_entry_index++)
	{
		c_debug_collision_damage_cache_entry *cache_entry = &g_debug_collision_damage_cache_entries[collision_damage_cache_entry_index];

		if (cache_entry->is_alive())
		{
			real_point3d position;

			havok_component->get_rigid_body_position(0, &position);

			if (cache_entry->get_object_index_a() == havok_component->get_object_index())
			{
				result = true;
				break;
			}
		}
	}

	return result;
}
