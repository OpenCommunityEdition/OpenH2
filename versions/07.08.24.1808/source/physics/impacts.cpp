/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <search.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "cache/cache_files.h"
#include "camera/observer.h"
#include "cseries/allocation.h"
#include "cseries/profile.h"
#include "cseries/sort.h"
#include "effects/effects.h"
#include "effects/material_effect_definitions.h"
#include "effects/material_effects.h"
#include "game/game_time.h"
#include "game/players.h"
#include "game/materials.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/render_models.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/havok.h"
#include "physics/havok_component.h"
#include "physics/havok_vehicle_physics.h"
#include "physics/havok_vehicle_physics_definitions.h"
#include "physics/impacts.h"
#include "physics/physics_model_definitions.h"
#include "render/render_debug.h"
#include "scenario/scenario.h"
#include "sound/game_sound.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

#include <hkbase/hkBase.h>
#include <hkdynamics2/entity/hkRigidBody.h>

/* ---------- constants */

#define THIS_FILE "..\\physics\\impacts.cpp"

static real const g_maximum_impact_score = 25000000.0f;
static real const g_impact_maximum_time_unreferenced = 0.2f;
static real const g_maximum_impacts_merging_radius = 2.0f;
static real const g_maximum_contact_point_distance_in_impact_squared = 16.0f;
#ifdef TAG_BUILD
static real const g_maximum_contact_point_distance_in_impact_without_checking_normal_squared = 0.25f;
#else
#define g_maximum_contact_point_distance_in_impact_without_checking_normal_squared 0.25f
#endif
static real const g_minimum_contact_point_dot_normal_in_impact = cosine(45.0f);
static real const g_minimum_time_in_looping_effect_state = 0.5f;
static real const g_minimum_time_desiring_looping_effect_state = 0.3f;
static real const g_minimum_time_between_collision_effects = 0.2f;
static real const g_minimum_rolling_velocity = 0.05f;
static real const g_maximum_rolling_velocity = 0.5f;
static real const g_minimum_rolling_friction_velocity = 0.05f;
static real const g_maximum_rolling_friction_velocity = 7.0f;
static real const g_minimum_rolling_to_grinding_ratio = 1.25f;
static real const g_minimum_rolling_to_grinding_friction_ratio = 8.0f;
static real const g_minimum_grinding_velocity = 0.05f;
static real const g_maximum_grinding_velocity = 4.0f;
static real const g_minimum_grinding_friction_velocity = 0.05f;
static real const g_maximum_grinding_friction_velocity = 4.0f;
static real const g_orphaned_impacts_score_scale = 1.1f;
static real const g_impacts_playing_effects_score_scale = 1.5f;

#define IS_IMPACT_IMPULSE_STATE(state) ((state) == c_impact::_state_collision)
#define IS_IMPACT_LOOPING_STATE(state) IN_RANGE(state, c_impact::_first_looping_state, c_impact::_last_looping_state)

enum e_impact_sound_scale_type
{
	_impact_sound_scale_type_character = 0,
	_impact_sound_scale_type_dynamic_on_dynamic,
	_impact_sound_scale_type_default
};

enum
{
	k_maximum_havok_components_per_update = 32
};

/* ---------- macros */

#define impact_array_get(impact_array_index) (DATUM_GET(g_impact_array_data, impact_array_index, s_impact_array_datum))

/* ---------- types */

struct s_impact_array_datum
{
	short identifier;
	short impact_indexes_count;
	long impact_indexes[k_maximum_impacts_per_havok_component];
};

struct s_impact_globls
{
	long highest_score_index;
	long sorted_indexes[c_impact::k_maximum_impact_count];
	c_data_iterator<c_havok_component> havok_component_iterator;
};

/* ---------- prototypes */

static void impacts_create_orphaned_impacts();
static void impacts_merge();
static void impacts_quicksort();
static bool impacts_score_compare(long impact_index_a, long impact_index_b, void *ignored);
static bool impact_has_valid_reference_count(long impact_datum_index);
static e_impact_sound_scale_type get_impact_sound_scale_type(long friction_point_index, long havok_component_index_a, long havok_component_index_b);
static real get_impact_maximum_collision_magnitude(e_impact_sound_scale_type impact_sound_scale_type);
static real get_impact_minimum_collision_magnitude(e_impact_sound_scale_type impact_sound_scale_type);
static real get_impact_minimum_collision_pre_simulation_linear_velocity_magnitude(e_impact_sound_scale_type impact_sound_scale_type);
static real get_impact_minimum_collision_pre_simulation_angular_velocity_magnitude(e_impact_sound_scale_type impact_sound_scale_type);

/* ---------- globals */

s_impact_globls g_impact_globals;
s_data_array *g_impact_array_data;
s_data_array *g_impact_data;

static profile_section profile_section_impacts = { "impacts", NONE, true };

/* ---------- code */

void impacts_initialize_global_allocations()
{
	match_assert(THIS_FILE, 109, g_impact_data==NULL);
	match_assert(THIS_FILE, 110, g_impact_array_data==NULL);

	g_impact_data = data_new("impacts", c_impact::k_maximum_impact_count, sizeof(c_impact), 0, THIS_FILE, 112, g_normal_allocation);
	g_impact_array_data = data_new("impact arrarys", c_impact::k_maximum_impact_count, sizeof(s_impact_array_datum), 0, THIS_FILE, 113, g_normal_allocation);

	match_assert(THIS_FILE, 115, g_impact_data!=NULL);
	match_assert(THIS_FILE, 116, g_impact_array_data!=NULL);
}

void impacts_dispose_global_allocations()
{
	match_assert(THIS_FILE, 124, g_impact_data!=NULL);
	match_assert(THIS_FILE, 125, g_impact_array_data!=NULL);

	data_dispose(g_impact_data, THIS_FILE, 127);
	data_dispose(g_impact_array_data, THIS_FILE, 128);

	g_impact_data = NULL;
	g_impact_array_data = NULL;
}

void impacts_initialize()
{
}

void impacts_dispose()
{
}

void impacts_initialize_for_new_map()
{
	data_make_valid(g_impact_data);
	data_make_valid(g_impact_array_data);

	g_impact_globals.highest_score_index = NONE;
}

void impacts_dispose_from_old_map()
{
	data_make_invalid(g_impact_data);
	data_make_invalid(g_impact_array_data);
}

void impacts_initialize_for_new_structure_bsp()
{
	g_impact_globals.havok_component_iterator.begin(g_havok_component_data);
}

void impacts_dispose_from_old_structure_bsp()
{
}

void impacts_flush()
{
	match_assert(THIS_FILE, 182, g_impact_data);
	match_assert(THIS_FILE, 183, g_impact_array_data);

	data_delete_all(g_impact_data);
	data_delete_all(g_impact_array_data);

	match_assert(THIS_FILE, 188, g_impact_data->actual_count==0);
	match_assert(THIS_FILE, 189, g_impact_array_data->actual_count==0);
}

long impact_new(c_impact::s_contact_description const *contact_description, c_impact::e_states state)
{
	match_assert(THIS_FILE, 198, contact_description != NULL);
	match_assert(THIS_FILE, 199, g_impact_data != NULL);

	long impact_index = datum_new(g_impact_data);
	c_impact *impact = impact_get(impact_index);

	c_havok_component *havok_component_a = havok_component_get(contact_description->havok_component_index_a);
	object_datum *object_a = object_get(havok_component_a->get_object_index());
	object_definition *object_definition_a = object_definition_get(object_a->definition_index);

	if (contact_description->havok_component_index_b != NONE)
	{
		c_havok_component *havok_component_b = havok_component_get(contact_description->havok_component_index_b);
		object_datum *object_b = object_get(havok_component_b->get_object_index());
		object_definition *object_definition_b = object_definition_get(object_b->definition_index);

		impact->m_sweetener_size = MIN(object_definition_a->object.sweetener_size, object_definition_b->object.sweetener_size);
	}
	else
	{
		impact->m_sweetener_size = object_definition_a->object.sweetener_size;
	}

	match_assert(THIS_FILE, 220, IN_RANGE(impact->m_sweetener_size, 0, k_sweetener_size_count-1));

	impact->m_flags = 0;
	impact->m_score = c_impact::calculate_score(&contact_description->world_space_position, state);
	impact->m_state = state;
	impact->m_reference_count = 0;
	impact->m_ticks_unreferenced = 0;
	impact->m_havok_component_index_a = contact_description->havok_component_index_a;
	impact->m_havok_component_index_b = contact_description->havok_component_index_b;
	impact->m_vehicle_friction_point_index = (char)contact_description->vehicle_friction_point_index;
	impact->m_vehicle_friction_point_sound_only = contact_description->vehicle_friction_point_sound_only;
	impact->m_vehicle_friction_point_breaking = false;
	impact->m_global_material_index_a = contact_description->global_material_a;
	impact->m_global_material_index_b = contact_description->global_material_b;
	impact->m_looping_sound_index_a = NONE;
	impact->m_looping_sound_index_b = NONE;
	impact->m_effect_index_a = NONE;
	impact->m_effect_index_b = NONE;
	impact->m_looping_effect_state = NONE;
	impact->m_ticks_at_collision_state = 0;
	impact->m_queued_collision = false;
	impact->m_best_collision_scale = 0.0f;
	impact->m_queued_collision_scale = 0.0f;
	impact->m_ticks_at_impulse_effect_state = CHAR_MAX;
	impact->m_ticks_at_looping_effect_state = CHAR_MAX;
	impact->m_desired_looping_effect_state = NONE;
	impact->m_ticks_desiring_looping_effect_state = CHAR_MAX;
	impact->m_normal = contact_description->normal;
	normalize3d_with_default(&impact->m_normal, global_up3d);
	impact->m_world_space_position = contact_description->world_space_position;
	impact->m_grinding_scale = 0.0f;
	impact->m_rolling_scale = 0.0f;
	impact->m_score_sorted_order = NONE;
	impact->m_last_pre_simulation_velocity_squared_maximum = 0.0f;
	impact->m_last_pre_simulation_velocity_squared_age = 0;
	impact->m_ticks_at_looping_state = 0;
	impact->m_constraint_reference = contact_description->constraint_reference;
	impact->m_last_collision_effect_game_time = NONE;
	impact->m_last_collision_effect_scale = 0.0f;

	SET_BIT(impact->m_flags, c_impact::_flag_havok_component_b_is_dominant_bit, c_impact::is_b_dominant_body(contact_description->havok_component_index_a, contact_description->havok_component_index_b));

	if (contact_description->vehicle_friction_point_index == NONE)
	{
		impact->add_reference(impact_index);
		impact->update_rigid_body_space_positions(&impact->m_world_space_position, contact_description->rigid_body_index_a, contact_description->rigid_body_index_b);
		impact->remove_reference(impact_index);
	}

	return impact_index;
}

void impact_delete(long impact_datum_index)
{
	c_impact *impact = impact_get(impact_datum_index);
	c_havok_component *havok_component = havok_component_get(impact->m_havok_component_index_a);

	match_assert(THIS_FILE, 293, impact_has_valid_reference_count(impact_datum_index));

	if (impact->m_score_sorted_order != NONE)
	{
		match_assert(THIS_FILE, 297, IN_RANGE(impact->m_score_sorted_order, 0, c_impact::k_maximum_impact_count-1));
		g_impact_globals.sorted_indexes[impact->m_score_sorted_order] = NONE;
	}

	impact->halt_managed_effects(true, true);

	if (impact->get_reference_count() != 0)
	{
		if (impact->get_vehicle_friction_point_index() != NONE)
		{
			impact->remove_reference(impact_datum_index);
		}
		else
		{
			for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
			{
				c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);
				if (contact_point->get_impact_datum_index() == impact_datum_index)
				{
					impact->remove_reference(impact_datum_index);
					contact_point->set_impact_datum_index(NONE);
				}
			}

			for (long constraint_index = 0; constraint_index < havok_component->get_constraint_count(); constraint_index++)
			{
				if (havok_component->get_constraint_impact_datum_index(constraint_index) == impact_datum_index)
				{
					impact->remove_reference(impact_datum_index);
					havok_component->set_constraint_impact_datum_index(constraint_index, NONE);
				}
			}
		}
	}

	match_assert(THIS_FILE, 334, impact_has_valid_reference_count(impact_datum_index));
	match_assert(THIS_FILE, 335, impact->get_reference_count()==0);

	havok_component->remove_impact(impact_datum_index);
	datum_delete(g_impact_data, impact_datum_index);
}

void impact_array_add_impact(long impact_array_index, long impact_datum_index)
{
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	match_assert(THIS_FILE, 350, _tmpl_IN_RANGE<int>(impact_array->impact_indexes_count, 0, static_cast<long>(NUMBEROF(impact_array->impact_indexes)-1)));

	impact_array->impact_indexes[impact_array->impact_indexes_count++] = impact_datum_index;
}

void impact_array_remove_impact(long impact_array_index, long impact_datum_index)
{
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	bool found = false;

	match_assert(THIS_FILE, 365, _tmpl_IN_RANGE<int>(impact_array->impact_indexes_count, 1, static_cast<long>(NUMBEROF(impact_array->impact_indexes))));

	for (long imapct_datum_array_index = 0; imapct_datum_array_index < impact_array->impact_indexes_count; imapct_datum_array_index++)
	{
		if (impact_array->impact_indexes[imapct_datum_array_index] == impact_datum_index)
		{
			impact_array->impact_indexes[imapct_datum_array_index] = impact_array->impact_indexes[impact_array->impact_indexes_count - 1];
			impact_array->impact_indexes_count--;
			found = true;
			break;
		}
	}

	match_assert(THIS_FILE, 379, found);
}

long impact_array_new()
{
	match_assert(THIS_FILE, 387, g_impact_array_data!=NULL);

	long impact_array_index = datum_new(g_impact_array_data);
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	impact_array->impact_indexes_count = 0;

	return impact_array_index;
}

void impact_array_delete(long impact_array_index)
{
	match_assert(THIS_FILE, 401, impact_array_get(impact_array_index)->impact_indexes_count==0);

	datum_delete(g_impact_array_data, impact_array_index);
}

long impact_array_impact_count(long impact_array_index)
{
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	return impact_array->impact_indexes_count;
}

long impact_array_impact_get(long impact_array_index, long impact_array_impact_index)
{
	s_impact_array_datum *impact_array = impact_array_get(impact_array_index);

	match_assert(THIS_FILE, 422, _tmpl_IN_RANGE<long>(impact_array_impact_index, 0, static_cast<long>(NUMBEROF(impact_array->impact_indexes))-1));

	return impact_array->impact_indexes[impact_array_impact_index];
}

void impacts_update()
{
	profile_enter(profile_section_impacts);
	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_impacts);

	impacts_create_orphaned_impacts();

	c_data_iterator<c_impact> iterator;
	iterator.begin(g_impact_data);
	while (iterator.next())
	{
		c_impact *impact = iterator.get_datum();
		c_havok_component *havok_component_a = havok_component_get(impact->get_havok_component_index_a());
		/* the original has this assignment */
		havok_component_a = havok_component_a;
		bool delete_impact = false;

		match_assert(THIS_FILE, 448, impact_has_valid_reference_count(iterator.get_index()));

		if (impact->get_reference_count() != 0 && havok_component_a->is_active())
		{
			impact->m_ticks_unreferenced = 0;
			impact->update(iterator.get_index());
		}
		else
		{
			impact->m_ticks_unreferenced = MIN(impact->m_ticks_unreferenced + 1, CHAR_MAX - 1);
			delete_impact = !impact->is_managing_effect() && !impact->recently_played_impulse_effect() || game_ticks_to_seconds(impact->m_ticks_unreferenced) >= g_impact_maximum_time_unreferenced;
		}

		if (delete_impact)
		{
			match_assert(THIS_FILE, 464, impact->get_reference_count()==0 || !havok_component_a->is_active());
			impact_delete(iterator.get_index());
		}
		else
		{
			impact->update_score();
		}
	}

	impacts_merge();
	impacts_quicksort();

	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_impacts);
	profile_exit(profile_section_impacts);
}

void impacts_create_constraint_impacts_for_havok_component(long havok_component_index)
{
	c_havok_component *havok_component = havok_component_get(havok_component_index);

	if (havok_component->is_physics_model_havok_component() && havok_component->is_active())
	{
		object_datum *object = object_get(havok_component->get_object_index());
		object_definition *object_definition = object_definition_get(object->definition_index);
		s_model_definition *model = model_definition_get(object_definition->object.model.index);
		s_physics_model_definition *physics_model = physics_model_definition_get(model->physics_model.index);

		for (long constraint_index = 0; constraint_index < havok_component->get_constraint_count(); constraint_index++)
		{
			if (havok_component->get_constraint_impact_datum_index(constraint_index) == NONE)
			{
				s_physics_model_constraint_reference reference = havok_component->get_physics_model_constraint_reference(constraint_index);
				s_physics_model_constraint_bodies *bodies = physics_model_constraint_reference_get_constraint_bodies(physics_model, &reference);

				if (bodies->node_edge_index != NONE)
				{
					s_physics_model_node_constraint_edge *edge = TAG_BLOCK_GET_ELEMENT(&physics_model->node_constraint_edges, bodies->node_edge_index, s_physics_model_node_constraint_edge);
					bool plays_effects = true;

					for (long edge_constraint_index = 0; edge_constraint_index < edge->constraint_references.count; edge_constraint_index++)
					{
						s_physics_model_node_constraint_edge_constraint *constraint_edge_constraint = TAG_BLOCK_GET_ELEMENT(&edge->constraint_references, edge_constraint_index, s_physics_model_node_constraint_edge_constraint);
						if (constraint_edge_constraint->constraint_reference.constraint_type == reference.constraint_type && constraint_edge_constraint->constraint_reference.constraint_type_index == reference.constraint_type_index)
						{
							if (TEST_BIT(constraint_edge_constraint->flags, _physics_model_rigid_body_constraint_edge_constraint_does_not_generate_impacts_bit))
							{
								plays_effects = false;
							}
							break;
						}
					}

					if (plays_effects)
					{
						c_impact::s_contact_description contact_description;
						long impact_datum_index;
						long rigid_body_index_a;
						long rigid_body_index_b;
						real_matrix4x3 matrix;

						havok_component->get_constraint_rigid_bodies(constraint_index, &rigid_body_index_a, &rigid_body_index_b);
						havok_component->get_rigid_body_transform(rigid_body_index_a, &matrix);

						c_impact::initialize_contact_description(&contact_description, false, havok_component_index, rigid_body_index_a, edge->runtime_material_type_a, rigid_body_index_b != NONE ? havok_component_index : NONE, rigid_body_index_b, edge->runtime_material_type_b, &matrix.position, &matrix.forward, NONE, &reference);

						impact_datum_index = havok_component->find_impact_which_includes_contact(&contact_description, false);
						if (impact_datum_index == NONE)
						{
							c_impact::e_states const state = c_impact::_state_contact;
							real score = c_impact::calculate_score(&contact_description.world_space_position, state) * g_orphaned_impacts_score_scale;

							match_assert(THIS_FILE, 557, impact_datum_index==NONE);

							if (havok_component->make_space_for_new_impact(score, NONE))
							{
								impact_datum_index = impact_new(&contact_description, state);
								havok_component->add_impact(impact_datum_index);
							}
						}
						else
						{
							match_assert(THIS_FILE, 568, impact_datum_index == NONE || impact_has_valid_reference_count(impact_datum_index));
						}

						if (impact_datum_index != NONE)
						{
							c_impact *impact = impact_get(impact_datum_index);

							match_assert(THIS_FILE, 575, impact_has_valid_reference_count(impact_datum_index));
							match_assert(THIS_FILE, 576, havok_component->get_constraint_impact_datum_index(constraint_index)==NONE);

							havok_component->set_constraint_impact_datum_index(constraint_index, impact_datum_index);
							impact->add_reference(impact_datum_index);

							match_assert(THIS_FILE, 581, impact_has_valid_reference_count(impact_datum_index));
						}
					}
				}
			}
		}
	}
}

static void impacts_create_orphaned_impacts()
{
	long havok_components_updated = 0;

	if (!g_impact_globals.havok_component_iterator.next())
	{
		g_impact_globals.havok_component_iterator.begin(g_havok_component_data);
	}

	while (g_impact_globals.havok_component_iterator.next())
	{
		c_havok_component *havok_component = g_impact_globals.havok_component_iterator.get_datum();

		if (havok_component->is_active() && havok_component->get_impact_count() < k_maximum_impacts_per_havok_component)
		{
			for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
			{
				c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);
				if (contact_point->get_impact_datum_index() == NONE)
				{
					c_impact::s_contact_description contact_description;
					c_havok_component *havok_component_b = contact_point->get_contact_havok_component_index() != NONE ? havok_component_get(contact_point->get_contact_havok_component_index()) : NULL;
					long impact_datum_index = NONE;

					c_impact::initialize_contact_description(&contact_description, false, g_impact_globals.havok_component_iterator.get_index(), contact_point->get_rigid_body_index_a(), contact_point->get_global_material_type_a(), contact_point->get_contact_havok_component_index(), contact_point->get_rigid_body_index_b(), contact_point->get_global_material_type_b(), contact_point->get_position(), contact_point->get_normal(), NONE, NULL);

					impact_datum_index = havok_component->find_impact_which_includes_contact(&contact_description, true);
					if (impact_datum_index == NONE && (havok_component_b == NULL || havok_component_b->find_impact_which_includes_contact(&contact_description, false) == NONE) && c_impact::passes_the_biped_test(contact_description.havok_component_index_a, contact_description.havok_component_index_b, &contact_description.world_space_position, &contact_description.normal))
					{
						c_impact::e_states const state = c_impact::_state_contact;
						real score = c_impact::calculate_score(&contact_description.world_space_position, state) * g_orphaned_impacts_score_scale;

						match_assert(THIS_FILE, 640, impact_datum_index == NONE);
						match_assert(THIS_FILE, 641, havok_component_b == NULL || havok_component_b->find_impact_which_includes_contact(&contact_description, false) == NONE);

						if (havok_component->make_space_for_new_impact(score, contact_point->get_rigid_body_index_a()))
						{
							impact_datum_index = impact_new(&contact_description, state);
							havok_component->add_impact(impact_datum_index);
						}
					}
					else
					{
						match_assert(THIS_FILE, 652, impact_datum_index == NONE || impact_has_valid_reference_count(impact_datum_index));
					}

					if (impact_datum_index != NONE)
					{
						c_impact *impact = impact_get(impact_datum_index);

						match_assert(THIS_FILE, 659, impact_has_valid_reference_count(impact_datum_index));
						match_assert(THIS_FILE, 661, contact_point->get_impact_datum_index() == NONE);

						contact_point->set_impact_datum_index(impact_datum_index);
						impact->add_reference(impact_datum_index);

						match_assert(THIS_FILE, 665, impact_has_valid_reference_count(impact_datum_index));
					}
				}
			}
		}

		impacts_create_constraint_impacts_for_havok_component(g_impact_globals.havok_component_iterator.get_index());

		havok_components_updated++;
		if (havok_components_updated > k_maximum_havok_components_per_update)
		{
			break;
		}
	}
}

static void impacts_merge()
{
	c_data_iterator<c_impact> iterator;
	iterator.begin(g_impact_data);
	while (iterator.next())
	{
		c_impact *impact = iterator.get_datum();
		c_havok_component *havok_component = havok_component_get(impact->get_havok_component_index_a());
		bool const impact_has_effect = impact->is_managing_effect();
		bool needs_update = false;

		match_assert(THIS_FILE, 697, impact_has_valid_reference_count(iterator.get_index()));

		for (long impact_index = 0; impact_index < havok_component->get_impact_count(); impact_index++)
		{
			long impact_datum_index = havok_component->get_impact_datum_index(impact_index);
			if (impact_datum_index != iterator.get_index())
			{
				c_impact *impact_test = impact_get(impact_datum_index);
				bool const test_impact_has_effect = impact_test->is_managing_effect();

				if (impact_test->get_reference_count() != 0)
				{
					if (distance_squared3d(impact->get_world_space_position(), impact_test->get_world_space_position()) < g_maximum_impacts_merging_radius * g_maximum_impacts_merging_radius &&
						(impact_has_effect && !test_impact_has_effect || impact_has_effect == test_impact_has_effect))
					{
						bool test_needs_update = false;

						match_assert(THIS_FILE, 715, impact_test->get_havok_component_index_a() == impact->get_havok_component_index_a());

						for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
						{
							c_havok_contact_point *contact_point = havok_component->get_contact_point(contact_point_index);
							if (contact_point->get_impact_datum_index() == impact_datum_index)
							{
								c_impact::s_contact_description contact_description;
								c_impact::initialize_contact_description(&contact_description, false, impact_test->get_havok_component_index_a(), contact_point->get_rigid_body_index_a(), impact_test->get_global_material_index_a(), impact_test->get_havok_component_index_b(), contact_point->get_rigid_body_index_b(), impact_test->get_global_material_index_b(), contact_point->get_position(), contact_point->get_normal(), NONE, NULL);

								if (impact->includes_point(&contact_description, true))
								{
									match_assert(THIS_FILE, 741, impact_get(contact_point->get_impact_datum_index()) == impact_test);

									impact_test->remove_reference(impact_datum_index);
									impact->add_reference(impact_datum_index);
									contact_point->set_impact_datum_index(iterator.get_index());
									needs_update = true;
									test_needs_update = true;

									match_assert(THIS_FILE, 748, impact_has_valid_reference_count(iterator.get_index()));
									match_assert(THIS_FILE, 749, impact_has_valid_reference_count(impact_datum_index));
								}
							}
						}

						if (test_needs_update && impact_test->get_reference_count() != 0)
						{
							match_assert(THIS_FILE, 756, impact_has_valid_reference_count(impact_datum_index));
							impact_test->update(impact_datum_index);
						}
					}
				}
			}
		}

		if (needs_update)
		{
			match_assert(THIS_FILE, 765, impact->get_reference_count()!=0);
			match_assert(THIS_FILE, 766, impact_has_valid_reference_count(iterator.get_index()));
			impact->update(iterator.get_index());
		}

		match_assert(THIS_FILE, 770, impact_has_valid_reference_count(iterator.get_index()));
	}
}

static void impacts_quicksort()
{
	c_data_iterator<c_impact> iterator;
	long sorted_indexes_count = 0;

	iterator.begin(g_impact_data);
	while (iterator.next())
	{
		match_assert(THIS_FILE, 784, IN_RANGE(sorted_indexes_count, 0, c_impact::k_maximum_impact_count-1));

		g_impact_globals.sorted_indexes[sorted_indexes_count++] = iterator.get_index();
	}

	if (sorted_indexes_count > 1)
	{
		qsort_4byte(g_impact_globals.sorted_indexes, sorted_indexes_count, (sort_4byte_compare_function)impacts_score_compare, NULL);
	}

	match_assert(THIS_FILE, 794, sorted_indexes_count==g_impact_data->actual_count);

	{
		for (long sorted_indexes_index = 0; sorted_indexes_index < sorted_indexes_count; sorted_indexes_index++)
		{
			c_impact *impact = impact_get(g_impact_globals.sorted_indexes[sorted_indexes_index]);
			impact->m_score_sorted_order = (char)sorted_indexes_index;
		}
	}

	g_impact_globals.highest_score_index = sorted_indexes_count > 0 ? sorted_indexes_count - 1 : NONE;

	match_assert(THIS_FILE, 805, g_impact_globals.highest_score_index==NONE || (IN_RANGE(g_impact_globals.highest_score_index, 0, c_impact::k_maximum_impact_count-1)&&IN_RANGE(g_impact_globals.highest_score_index, 0, sorted_indexes_count-1)));

	{
		real last_score = k_real_min;
		for (long sorted_indexes_index = 0; sorted_indexes_index < sorted_indexes_count; sorted_indexes_index++)
		{
			c_impact *impact = impact_get(g_impact_globals.sorted_indexes[sorted_indexes_index]);

			match_assert(THIS_FILE, 815, impact->get_score() >= last_score);

			last_score = impact->get_score();
		}
	}
}

static bool impacts_score_compare(long impact_index_a, long impact_index_b, void *ignored)
{
	c_impact *impact_a = impact_get(impact_index_a);
	c_impact *impact_b = impact_get(impact_index_b);

	return impact_a->get_score() > impact_b->get_score();
}

long impacts_get_highest_score_datum_index()
{
	long highest_score_impact_datum_index = NONE;

	if (g_impact_globals.highest_score_index != NONE)
	{
		match_assert(THIS_FILE, 840, IN_RANGE(g_impact_globals.highest_score_index, 0, c_impact::k_maximum_impact_count-1));

		long impact_datum_index = g_impact_globals.sorted_indexes[g_impact_globals.highest_score_index];
		while (g_impact_globals.highest_score_index >= 0)
		{
			if (g_impact_globals.sorted_indexes[g_impact_globals.highest_score_index] != NONE)
			{
				highest_score_impact_datum_index = g_impact_globals.sorted_indexes[g_impact_globals.highest_score_index];
				break;
			}
			g_impact_globals.highest_score_index--;
		}

		/* an original bug: this overwrites the result of the search with the value from before it: NONE, if the impact with the highest score
		   was deleted, and then no room is made for a new impact */
		highest_score_impact_datum_index = impact_datum_index;
	}

	return highest_score_impact_datum_index;
}

void impacts_pop_highest_score_datum_index()
{
	match_assert(THIS_FILE, 865, g_impact_globals.highest_score_index==NONE || IN_RANGE(g_impact_globals.highest_score_index, 0, c_impact::k_maximum_impact_count-1));

	g_impact_globals.highest_score_index = g_impact_globals.highest_score_index > 0 ? g_impact_globals.highest_score_index - 1 : NONE;
}

void impacts_render_debug()
{
	c_data_iterator<c_impact> iterator;
	iterator.begin(g_impact_data);
	while (iterator.next())
	{
		c_impact *impact = iterator.get_datum();
		if (impact->get_reference_count() > 0)
		{
			impact->render_debug(iterator.get_index());
		}
	}
}

static bool impact_has_valid_reference_count(long impact_datum_index)
{
	c_impact *impact = impact_get(impact_datum_index);
	c_havok_component *havok_component_a = havok_component_get(impact->get_havok_component_index_a());
	long impact_count = 0;

	for (long contact_point_index = 0; contact_point_index < havok_component_a->get_contact_point_count(); contact_point_index++)
	{
		c_havok_contact_point *havok_contact_point = havok_component_a->get_contact_point(contact_point_index);
		if (havok_contact_point->get_impact_datum_index() == impact_datum_index)
		{
			impact_count++;
		}
	}

	for (long constraint_index = 0; constraint_index < havok_component_a->get_constraint_count(); constraint_index++)
	{
		if (havok_component_a->get_constraint_impact_datum_index(constraint_index) == impact_datum_index)
		{
			impact_count++;
		}
	}

	return impact->get_vehicle_friction_point_index() != NONE && (impact_count == 0 || impact_count == 1) || impact_count == impact->get_reference_count();
}

static e_impact_sound_scale_type get_impact_sound_scale_type(long friction_point_index, long havok_component_index_a, long havok_component_index_b)
{
	e_impact_sound_scale_type impact_sound_scale_type = _impact_sound_scale_type_default;

	if (friction_point_index == NONE)
	{
		long const object_character_mask = _object_mask_biped | _object_mask_creature;
		long object_index = havok_component_get(havok_component_index_a)->get_object_index();
		object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);

		if (TEST_BIT(object_character_mask, object_header->type))
		{
			impact_sound_scale_type = _impact_sound_scale_type_character;
		}
	}

	if (havok_component_index_a != NONE && havok_component_index_b != NONE)
	{
		c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
		c_havok_component *havok_component_b = havok_component_get(havok_component_index_b);
		long const rigid_body_index_a = havok_component_a->get_object_postion_controlling_rigid_body_index();
		long const rigid_body_index_b = havok_component_b->get_object_postion_controlling_rigid_body_index();

		if (rigid_body_index_a != NONE &&
			rigid_body_index_b != NONE &&
			!havok_component_a->get_rigid_body_is_fixed(rigid_body_index_a) &&
			!havok_component_a->get_rigid_body_is_keyframed(rigid_body_index_a) &&
			!havok_component_b->get_rigid_body_is_fixed(rigid_body_index_b) &&
			!havok_component_b->get_rigid_body_is_keyframed(rigid_body_index_b))
		{
			impact_sound_scale_type = _impact_sound_scale_type_dynamic_on_dynamic;
		}
	}

	return impact_sound_scale_type;
}

static real get_impact_maximum_collision_magnitude(e_impact_sound_scale_type impact_sound_scale_type)
{
	real const k_maximum_collision_magnitude_default = 2.0f;
	real const k_maximum_collision_magnitude_character = 5.0f;
	static real const k_maximum_collision_magnitude_dynamic_on_dynamic = 0.5f;
	real scale;

	switch (impact_sound_scale_type)
	{
	case _impact_sound_scale_type_character:
		scale = k_maximum_collision_magnitude_character;
		break;
	case _impact_sound_scale_type_dynamic_on_dynamic:
		scale = k_maximum_collision_magnitude_dynamic_on_dynamic;
		break;
	default:
		scale = k_maximum_collision_magnitude_default;
		break;
	}

	return scale;
}

static real get_impact_minimum_collision_magnitude(e_impact_sound_scale_type impact_sound_scale_type)
{
	real const k_minimum_collision_magnitude_default = 0.3f;
	real const k_minimum_collision_magnitude_character = 1.0f;
	static real const k_minimum_collision_magnitude_dynamic_on_dynamic = 0.05f;
	real scale;

	switch (impact_sound_scale_type)
	{
	case _impact_sound_scale_type_character:
		scale = k_minimum_collision_magnitude_character;
		break;
	case _impact_sound_scale_type_dynamic_on_dynamic:
		scale = k_minimum_collision_magnitude_dynamic_on_dynamic;
		break;
	default:
		scale = k_minimum_collision_magnitude_default;
		break;
	}

	return scale;
}

static real get_impact_minimum_collision_pre_simulation_linear_velocity_magnitude(e_impact_sound_scale_type impact_sound_scale_type)
{
	static real const k_minimum_collision_pre_simulation_linear_velocity_magnitude_character = 1.0f;
	static real const k_minimum_collision_pre_simulation_linear_velocity_magnitude_default = 0.5f;
	real scale;

	switch (impact_sound_scale_type)
	{
	case _impact_sound_scale_type_character:
		scale = k_minimum_collision_pre_simulation_linear_velocity_magnitude_character;
		break;
	default:
		scale = k_minimum_collision_pre_simulation_linear_velocity_magnitude_default;
		break;
	}

	return scale;
}

static real get_impact_minimum_collision_pre_simulation_angular_velocity_magnitude(e_impact_sound_scale_type impact_sound_scale_type)
{
	static real const k_minimum_collision_pre_simulation_angular_velocity_magnitude_character = 0.5f * _pi;
	static real const k_minimum_collision_pre_simulation_angular_velocity_magnitude_default = 0.5f * _pi;
	real scale;

	switch (impact_sound_scale_type)
	{
	case _impact_sound_scale_type_character:
		scale = k_minimum_collision_pre_simulation_angular_velocity_magnitude_character;
		break;
	default:
		scale = k_minimum_collision_pre_simulation_angular_velocity_magnitude_default;
		break;
	}

	return scale;
}

bool c_impact::includes_point(s_contact_description const *contact_description, bool spatial_check)
{
	real distance_squared;

	match_assert(THIS_FILE, 1053, contact_description != NULL);

	bool const included = included_in_impact_type(m_havok_component_index_a, m_havok_component_index_b, contact_description->havok_component_index_a, contact_description->havok_component_index_b, m_global_material_index_a, m_global_material_index_b, contact_description->global_material_a, contact_description->global_material_b, m_vehicle_friction_point_index, contact_description->vehicle_friction_point_index, m_vehicle_friction_point_sound_only, contact_description->vehicle_friction_point_sound_only, m_constraint_reference.constraint_type, contact_description->constraint_reference.constraint_type) &&
		(!spatial_check || included_in_impact_space(&m_world_space_position, &m_normal, &contact_description->world_space_position, &contact_description->normal, &distance_squared)) &&
		passes_the_biped_test(contact_description->havok_component_index_a, contact_description->havok_component_index_b, &contact_description->world_space_position, &contact_description->normal);
	return included;
}

bool c_impact::included_in_impact_material(long havok_component_index, c_global_material_type global_material_type_a1, c_global_material_type global_material_type_a2, c_global_material_type global_material_type_b1, c_global_material_type global_material_type_b2)
{
	bool included = (global_material_type_a1 == global_material_type_b1 && global_material_type_a2 == global_material_type_b2) ||
		(global_material_type_a2 == global_material_type_b1 && global_material_type_a1 == global_material_type_b2);
	return included;
}

bool c_impact::included_in_impact_type(long havok_component_index_a1, long havok_component_index_a2, long havok_component_index_b1, long havok_component_index_b2, c_global_material_type global_material_type_a1, c_global_material_type global_material_type_a2, c_global_material_type global_material_type_b1, c_global_material_type global_material_type_b2, long vehicle_friction_point_index_a, long vehicle_friction_point_index_b, bool vehicle_friction_point_sound_only_a, bool vehicle_friction_point_sound_only_b, long constraint_type_index_a, long constraint_type_index_b)
{
	bool const included = (vehicle_friction_point_sound_only_a &&
			vehicle_friction_point_sound_only_b &&
			included_in_impact_material(havok_component_index_a1, global_material_type_a1, global_material_type_a2, global_material_type_b1, global_material_type_b2)) ||
		(!vehicle_friction_point_sound_only_a &&
			!vehicle_friction_point_sound_only_b &&
			((havok_component_index_a1 == havok_component_index_b1 && havok_component_index_a2 == havok_component_index_b2) ||
				(havok_component_index_a1 == havok_component_index_b2 && havok_component_index_a2 == havok_component_index_b1)) &&
			included_in_impact_material(havok_component_index_a1, global_material_type_a1, global_material_type_a2, global_material_type_b1, global_material_type_b2) &&
			constraint_type_index_a == constraint_type_index_b &&
			vehicle_friction_point_index_a == vehicle_friction_point_index_b);
	return included;
}

bool c_impact::included_in_impact_space(real_point3d const *position_a, real_vector3d const *normal_a, real_point3d const *position_b, real_vector3d const *normal_b, real *distance_squared)
{
	match_assert(THIS_FILE, 1148, position_a != NULL);
	match_assert(THIS_FILE, 1149, normal_a != NULL);
	match_assert(THIS_FILE, 1150, position_b != NULL);
	match_assert(THIS_FILE, 1151, normal_b != NULL);
	match_assert(THIS_FILE, 1152, distance_squared != NULL);

	bool included = false;
	real_vector3d distance_vector;

	vector_from_points3d(position_a, position_b, &distance_vector);
	*distance_squared = magnitude_squared3d(&distance_vector);

	match_assert(THIS_FILE, 1161, g_maximum_contact_point_distance_in_impact_without_checking_normal_squared < g_maximum_contact_point_distance_in_impact_squared);

	if (*distance_squared < g_maximum_contact_point_distance_in_impact_without_checking_normal_squared)
	{
		included = true;
	}
	else if (*distance_squared < g_maximum_contact_point_distance_in_impact_squared)
	{
		real dot_product = dot_product3d(normal_b, normal_a);
		if (dot_product > g_minimum_contact_point_dot_normal_in_impact)
		{
			included = true;
		}
	}

	return included;
}

bool c_impact::passes_the_biped_test(long havok_component_index_a, long havok_component_index_b, real_point3d const *position, real_vector3d const *normal)
{
	bool const a_is_biped = havok_component_index_a != NONE && TEST_BIT(_object_mask_biped, object_get_type(havok_component_get(havok_component_index_a)->get_object_index()));
	bool const b_is_biped = havok_component_index_b != NONE && TEST_BIT(_object_mask_biped, object_get_type(havok_component_get(havok_component_index_b)->get_object_index()));
	bool a_passes = true;
	bool b_passes = true;

	if (a_is_biped)
	{
		a_passes = havok_component_get(havok_component_index_a)->is_physics_model_havok_component();
	}

	if (b_is_biped)
	{
		b_passes = havok_component_get(havok_component_index_b)->is_physics_model_havok_component();
	}

	return a_passes && b_passes;
}

long c_impact::get_reference_count() const
{
	match_assert(THIS_FILE, 1207, m_reference_count >= 0);
	return m_reference_count;
}

void c_impact::add_reference(long impact_datum_index)
{
	match_assert(THIS_FILE, 1215, m_reference_count >= 0);
	m_reference_count++;
}

void c_impact::remove_reference(long impact_datum_index)
{
	match_assert(THIS_FILE, 1225, m_reference_count > 0);
	match_assert(THIS_FILE, 1226, impact_get(impact_datum_index)==this);

	if (m_reference_count == 1 && IN_RANGE(m_ticks_at_collision_state, 1, 1))
	{
		long rigid_body_index_a;
		long rigid_body_index_b;

		calculate_rigid_body_indexes(impact_datum_index, &rigid_body_index_a, &rigid_body_index_b);
		queue_collision(m_best_collision_scale);
		update_effects(impact_datum_index, rigid_body_index_a, rigid_body_index_b);
	}

	m_reference_count--;
}

c_global_material_type c_impact::get_global_material_index_a() const
{
	return m_global_material_index_a;
}

c_global_material_type c_impact::get_global_material_index_b() const
{
	return m_global_material_index_b;
}

c_impact::e_states c_impact::get_state() const
{
	match_assert(THIS_FILE, 1259, IN_RANGE(m_state, 0, k_state_count-1));
	return (e_states)m_state;
}

long c_impact::get_vehicle_friction_point_index() const
{
	return m_vehicle_friction_point_index;
}

bool c_impact::get_vehicle_friction_point_sound_only() const
{
	return m_vehicle_friction_point_sound_only;
}

void c_impact::calculate_impact_matrix(long havok_component_index, real_matrix3x3 *matrix)
{
	match_assert(THIS_FILE, 1280, matrix!=NULL);
	match_assert(THIS_FILE, 1281, havok_component_index==get_havok_component_index_a() || havok_component_index==get_havok_component_index_b());

	c_havok_component *havok_component = havok_component_get(havok_component_index);
	object_datum *object = object_get(havok_component->get_object_index());
	real_vector3d up_component;

	matrix->up = *get_normal();

	real const dot = dot_product3d(&object->object.forward, get_normal());
	bool const use_forward = ABS(dot) < 0.9f;
	real_vector3d const *reference_vector = use_forward ? &object->object.forward : &object->object.up;

	matrix->forward = *reference_vector;

	scale_vector3d(&matrix->up, dot_product3d(&matrix->forward, &matrix->up), &up_component);
	subtract_vectors3d(&matrix->forward, &up_component, &matrix->forward);
	normalize3d(&matrix->forward);

	match_assert(THIS_FILE, 1299, realcmp(magnitude3d(&matrix->forward), 1.0f));

	cross_product3d(&matrix->up, &matrix->forward, &matrix->left);
	normalize3d(&matrix->left);

	match_assert(THIS_FILE, 1304, valid_real_vector3d_axes3(&matrix->forward, &matrix->left, &matrix->up));
}

void c_impact::calculate_rigid_body_indexes(long impact_datum_index, long *rigid_body_index_a, long *rigid_body_index_b)
{
	c_havok_component *havok_component = havok_component_get(get_havok_component_index_a());

	match_assert(THIS_FILE, 1316, rigid_body_index_a!=NULL);
	match_assert(THIS_FILE, 1317, rigid_body_index_b!=NULL);
	match_assert(THIS_FILE, 1318, impact_get(impact_datum_index)==this);

	if (m_constraint_reference.constraint_type != NONE)
	{
		long matched_constaint_index = NONE;

		for (long constraint_index = 0; constraint_index < havok_component->get_constraint_count(); constraint_index++)
		{
			s_physics_model_constraint_reference test_reference = havok_component->get_physics_model_constraint_reference(constraint_index);
			if (test_reference.constraint_type == m_constraint_reference.constraint_type && test_reference.constraint_type_index == m_constraint_reference.constraint_type_index)
			{
				matched_constaint_index = constraint_index;
			}
		}

		match_assert(THIS_FILE, 1335, matched_constaint_index!=NONE);

		havok_component->get_constraint_rigid_bodies(matched_constaint_index, rigid_body_index_a, rigid_body_index_b);
	}
	else if (m_vehicle_friction_point_index != NONE)
	{
		*rigid_body_index_a = havok_component->get_object_postion_controlling_rigid_body_index();
		*rigid_body_index_b = NONE;

		match_assert(THIS_FILE, 1343, get_havok_component_index_b()==NONE);
	}
	else
	{
		*rigid_body_index_a = NONE;
		*rigid_body_index_b = NONE;

		for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point *havok_contact_point = havok_component->get_contact_point(contact_point_index);

			match_assert(THIS_FILE, 1354, havok_contact_point->get_rigid_body_index_a()!=NONE);

			if (havok_contact_point->get_impact_datum_index() == impact_datum_index)
			{
				if (*rigid_body_index_a == NONE || havok_contact_point->get_rigid_body_index_a() < *rigid_body_index_a)
				{
					*rigid_body_index_a = havok_contact_point->get_rigid_body_index_a();
				}

				if (havok_contact_point->get_contact_havok_component_index() != NONE)
				{
					match_assert(THIS_FILE, 1366, havok_contact_point->get_rigid_body_index_b()!=NONE);

					if (*rigid_body_index_b == NONE || havok_contact_point->get_rigid_body_index_b() < *rigid_body_index_b)
					{
						*rigid_body_index_b = havok_contact_point->get_rigid_body_index_b();
					}
				}
			}
		}

		match_assert(THIS_FILE, 1377, *rigid_body_index_a!=NONE);
		match_assert(THIS_FILE, 1378, (*rigid_body_index_b==NONE) == (get_havok_component_index_b()==NONE));
	}
}

void c_impact::calculate_effect_parameters(long impact_datum_index, long rigid_body_index_a, long rigid_body_index_b, real_point3d *rectangle_center, real_vector3d *rectangle_forward, real_vector3d *rectangle_up, real_vector3d *rectangle_left, real *half_x_dimension, real *half_y_dimension, bool render_debug)
{
	match_assert(THIS_FILE, 1396, impact_get(impact_datum_index)==this);
	match_assert(THIS_FILE, 1397, rectangle_center!=NULL);
	match_assert(THIS_FILE, 1398, rectangle_forward!=NULL);
	match_assert(THIS_FILE, 1399, rectangle_up!=NULL);
	match_assert(THIS_FILE, 1400, rectangle_left!=NULL);
	match_assert(THIS_FILE, 1401, half_x_dimension!=NULL);
	match_assert(THIS_FILE, 1402, half_y_dimension!=NULL);

	*rectangle_up = *get_normal();
	*rectangle_center = *get_world_space_position();

	if (m_constraint_reference.constraint_type != NONE)
	{
		c_havok_component *havok_component_a = havok_component_get(get_havok_component_index_a());
		real_matrix4x3 matrix;

		havok_component_a->get_rigid_body_transform(rigid_body_index_a, &matrix);

		*rectangle_center = matrix.position;
		*rectangle_forward = matrix.forward;
		*rectangle_up = matrix.up;
		*rectangle_left = matrix.left;
		*half_x_dimension = 0.0f;
		*half_y_dimension = 0.0f;
	}
	else if (get_reference_count() <= 1 && !(m_vehicle_friction_point_sound_only && render_debug))
	{
		*half_x_dimension = 0.0f;
		*half_y_dimension = 0.0f;

		cross_product3d(rectangle_up, global_up3d, rectangle_forward);
		if (normalize3d(rectangle_forward) < _valid_real_epsilon)
		{
			cross_product3d(rectangle_up, global_forward3d, rectangle_forward);
			normalize3d(rectangle_forward);
		}

		match_assert(THIS_FILE, 1432, magnitude3d(rectangle_forward)>_valid_real_epsilon);

		cross_product3d(rectangle_up, rectangle_forward, rectangle_left);
		normalize3d(rectangle_left);

		match_assert(THIS_FILE, 1437, valid_real_vector3d_axes3(rectangle_forward, rectangle_left, rectangle_up));
	}
	else
	{
		c_havok_component *havok_component_a = havok_component_get(get_havok_component_index_a());
		bool const is_pair = is_between_pair_of_dynamic_rigid_bodies();
		real_matrix3x3 matrix_a;
		real_matrix3x3 matrix_b;
		real half_x_min_a = k_real_max;
		real half_x_max_a = k_real_min;
		real half_y_min_a = k_real_max;
		real half_y_max_a = k_real_min;
		real half_x_min_b = k_real_max;
		real half_x_max_b = k_real_min;
		real half_y_min_b = k_real_max;
		real half_y_max_b = k_real_min;

		calculate_impact_matrix(get_havok_component_index_a(), &matrix_a);

		if (is_pair)
		{
			calculate_impact_matrix(get_havok_component_index_b(), &matrix_b);
		}

		for (long contact_point_index = 0; contact_point_index < havok_component_a->get_contact_point_count(); contact_point_index++)
		{
			c_havok_contact_point *contact_point = havok_component_a->get_contact_point(contact_point_index);
			if (contact_point->get_impact_datum_index() == impact_datum_index)
			{
				real_vector3d point_vector;
				real_vector3d transformed_point_vector;

				vector_from_points3d(rectangle_center, contact_point->get_position(), &point_vector);
				matrix3x3_inverse_transform_vector(&matrix_a, &point_vector, &transformed_point_vector);

				half_x_max_a = MAX(half_x_max_a, transformed_point_vector.i);
				half_x_min_a = MIN(half_x_min_a, transformed_point_vector.i);
				half_y_max_a = MAX(half_y_max_a, transformed_point_vector.j);
				half_y_min_a = MIN(half_y_min_a, transformed_point_vector.j);

				if (is_pair)
				{
					matrix3x3_transform_vector(&matrix_b, &point_vector, &transformed_point_vector);

					half_x_max_b = MAX(half_x_max_b, transformed_point_vector.i);
					half_x_min_b = MIN(half_x_min_b, transformed_point_vector.i);
					half_y_max_b = MAX(half_y_max_b, transformed_point_vector.j);
					half_y_min_b = MIN(half_y_min_b, transformed_point_vector.j);
				}
			}
		}

		if (m_vehicle_friction_point_sound_only)
		{
			s_havok_vehicle_physics_instance instance;
			c_havok_component *havok_component_a = havok_component_get(get_havok_component_index_a());
			long points_in_impact_count = 0;

			match_assert(THIS_FILE, 1497, render_debug);

			if (havok_vehicle_physics_instance_new(&instance, havok_component_a->get_object_index()))
			{
				for (long friction_point_index = 0; friction_point_index < instance.physics->friction_points.count; friction_point_index++)
				{
					for (long havok_component_impact_array_index = 0; havok_component_impact_array_index < havok_component_a->get_impact_count(); havok_component_impact_array_index++)
					{
						long test_impact_datum_index = havok_component_a->get_impact_datum_index(havok_component_impact_array_index);
						if (impact_datum_index != test_impact_datum_index)
						{
							c_impact *impact = impact_get(test_impact_datum_index);
							if (impact->get_vehicle_friction_point_index() == friction_point_index &&
								impact->get_global_material_index_a() == get_global_material_index_a() &&
								impact->get_global_material_index_b() == get_global_material_index_b())
							{
								s_friction_vehicle_physics_point_datum *friction_point = &instance.friction_points[friction_point_index];
								real_vector3d point_vector;
								real_vector3d transformed_point_vector;

								vector_from_points3d(rectangle_center, &friction_point->position, &point_vector);
								matrix3x3_inverse_transform_vector(&matrix_a, &point_vector, &transformed_point_vector);

								half_x_max_a = MAX(half_x_max_a, transformed_point_vector.i);
								half_x_min_a = MIN(half_x_min_a, transformed_point_vector.i);
								half_y_max_a = MAX(half_y_max_a, transformed_point_vector.j);
								half_y_min_a = MIN(half_y_min_a, transformed_point_vector.j);

								points_in_impact_count++;
							}
						}
					}
				}
			}

			if (points_in_impact_count == 0)
			{
				half_x_max_a = half_x_min_a = half_x_max_b = half_x_min_b = 0.0f;
				half_y_max_a = half_y_min_a = half_y_max_b = half_y_min_b = 0.0f;
			}
		}

		if (!is_pair || (half_x_max_a - half_x_min_a) * (half_y_max_a - half_y_min_a) > (half_x_max_b - half_x_min_b) * (half_y_max_b - half_y_min_b))
		{
			*half_x_dimension = (half_x_max_a - half_x_min_a) * 0.5f;
			*half_y_dimension = (half_y_max_a - half_y_min_a) * 0.5f;
			*rectangle_forward = matrix_a.forward;
			*rectangle_left = matrix_a.left;

			point_from_line3d(rectangle_center, rectangle_forward, (half_x_max_a + half_x_min_a) * 0.5f, rectangle_center);
			point_from_line3d(rectangle_center, rectangle_left, (half_y_max_a + half_y_min_a) * 0.5f, rectangle_center);
		}
		else
		{
			match_assert(THIS_FILE, 1554, is_pair);

			*half_x_dimension = (half_x_max_b - half_x_min_b) * 0.5f;
			*half_y_dimension = (half_y_max_b - half_y_min_b) * 0.5f;
			*rectangle_forward = matrix_b.forward;
			*rectangle_left = matrix_b.left;

			point_from_line3d(rectangle_center, rectangle_forward, (half_x_max_b + half_x_min_b) * 0.5f, rectangle_center);
			point_from_line3d(rectangle_center, rectangle_left, (half_y_max_b + half_y_min_b) * 0.5f, rectangle_center);
		}
	}

	match_assert(THIS_FILE, 1565, valid_real_vector3d_axes3(rectangle_forward, rectangle_left, rectangle_up));
}

void c_impact::update_rigid_body_space_positions(real_point3d const *world_space_position, long rigid_body_index_a, long rigid_body_index_b)
{
	match_assert(THIS_FILE, 1575, world_space_position != NULL);

	c_havok_component *havok_component = havok_component_get(m_havok_component_index_a);
	real_matrix4x3 rigid_body_transform;
	real_matrix4x3 rigid_body_transform_inverse;

	havok_component->get_rigid_body_transform(rigid_body_index_a, &rigid_body_transform);

	if (m_constraint_reference.constraint_type != NONE)
	{
		m_world_space_position = rigid_body_transform.position;
	}
	else
	{
		matrix4x3_inverse(&rigid_body_transform, &rigid_body_transform_inverse);
		matrix4x3_transform_point(&rigid_body_transform_inverse, &m_world_space_position, &m_rigid_body_space_position_a);

		if (is_between_pair_of_dynamic_rigid_bodies())
		{
			c_havok_component *havok_component_b = havok_component_get(get_havok_component_index_b());

			havok_component_b->get_rigid_body_transform(rigid_body_index_b, &rigid_body_transform);
			matrix4x3_inverse(&rigid_body_transform, &rigid_body_transform_inverse);
			matrix4x3_transform_point(&rigid_body_transform_inverse, &m_world_space_position, &m_rigid_body_space_position_b);
		}
	}
}

bool c_impact::is_b_dominant_body(long havok_component_index_a, long havok_component_index_b)
{
	bool b_is_dominant = false;

	match_assert(THIS_FILE, 1612, havok_component_index_a!=NONE);

	if (havok_component_index_b != NONE)
	{
		c_havok_component *havok_component_a = havok_component_get(havok_component_index_a);
		c_havok_component *havok_component_b = havok_component_get(havok_component_index_b);
		object_datum *object_a = object_get(havok_component_a->get_object_index());
		object_datum *object_b = object_get(havok_component_b->get_object_index());

		b_is_dominant = magnitude_squared3d(&object_b->object.translational_velocity) > magnitude_squared3d(&object_a->object.translational_velocity);
	}

	return b_is_dominant;
}

void c_impact::get_material_effects(long havok_component_index, long vehicle_friction_point_index, real_vector3d const *normal, e_sweetener_size sweetener_size, bool is_between_pair_of_dynamic_rigid_bodies, real_point3d const *origin, c_global_material_type object_material_type, c_global_material_type surface_material_type, e_states state, long *sound_definition_index, long *effect_definition_index, long *sweetener_sound_definition_index, long *sweetener_effect_definition_index, long *secondary_sound_definition_index, long *secondary_effect_definition_index)
{
	long material_effects_definition_index = NONE;
	e_effect_type effect_type;

	{
		real_point3d water_sample_point = *origin;
		location effect_location;
		c_global_material_type underwater_material_type;

		if (!is_between_pair_of_dynamic_rigid_bodies)
		{
			/* the parentheses belong to the original: they change the code */
			point_from_line3d(&water_sample_point, normal, (get_havok_constants()->havok_collision_tolerance), &water_sample_point);
		}

		scenario_location_from_point(&effect_location, &water_sample_point);
		if (effect_location.cluster_index == NONE)
		{
			c_havok_component *havok_component = havok_component_get(havok_component_index);
			object_datum *object = object_get(havok_component->get_object_index());
			effect_location = object->object.location;
		}

		if (scenario_location_underwater(&effect_location, &water_sample_point, &underwater_material_type))
		{
			surface_material_type = underwater_material_type;
		}
	}

	if (havok_component_index != NONE && vehicle_friction_point_index == NONE)
	{
		c_havok_component *havok_component = havok_component_get(havok_component_index);
		object_datum *object = object_get(havok_component->get_object_index());
		match_assert(THIS_FILE, 1736, object);
		object_definition *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 1738, object_definition);
		material_effects_definition_index = object_definition->object.material_effects.index;
	}

	match_assert(THIS_FILE, 1743, sound_definition_index!=NULL);

	switch (state)
	{
	case _state_collision:
		effect_type = get_collision_material_effect_type_from_sweetener_size(sweetener_size);
		break;
	case _state_rolling:
		effect_type = _material_effect_rolling;
		break;
	case _state_grinding:
		effect_type = _material_effect_grinding;
		break;
	default:
		match_unreachable(THIS_FILE, 1757);
	}

	match_assert(THIS_FILE, 1761, IN_RANGE(sweetener_size, 0, k_sweetener_size_count-1));
	match_assert(THIS_FILE, 1762, sound_definition_index!=NULL);

	material_effect_find_effects(false, origin, material_effects_definition_index, object_material_type, surface_material_type, effect_type, sweetener_size, sound_definition_index, effect_definition_index, sweetener_sound_definition_index, sweetener_effect_definition_index, secondary_sound_definition_index, secondary_effect_definition_index);
}

void c_impact::get_material_effects(real_point3d const *origin, c_global_material_type global_material_index_a, c_global_material_type global_material_index_b, e_states state, long *sound_definition_index, long *effect_definition_index, long *sweetener_sound_definition_index, long *sweetener_effect_definition_index, long *secondary_sound_definition_index, long *secondary_effect_definition_index)
{
	bool use_material_effects_of_b = false;

	if (is_between_pair_of_dynamic_rigid_bodies())
	{
		c_havok_component *havok_component_a = havok_component_get(get_havok_component_index_a());
		object_datum *object = object_get(havok_component_a->get_object_index());
		match_assert(THIS_FILE, 1645, object);
		object_definition *object_definition = object_definition_get(object->definition_index);
		match_assert(THIS_FILE, 1647, object_definition);

		if (object_definition->object.material_effects.index == NONE)
		{
			c_havok_component *havok_component_b = havok_component_get(get_havok_component_index_b());
			object_datum *object_b = object_get(havok_component_b->get_object_index());
			struct object_definition *object_definition_b = object_definition_get(object_b->definition_index);

			if (object_definition_b->object.material_effects.index != NONE)
			{
				use_material_effects_of_b = true;
			}
		}
	}

	get_material_effects(
		use_material_effects_of_b ? get_havok_component_index_b() : get_havok_component_index_a(),
		get_vehicle_friction_point_index(),
		get_normal(),
		(e_sweetener_size)m_sweetener_size,
		is_between_pair_of_dynamic_rigid_bodies(),
		origin,
		use_material_effects_of_b ? global_material_index_b : global_material_index_a,
		use_material_effects_of_b ? global_material_index_a : global_material_index_b,
		state,
		sound_definition_index,
		effect_definition_index,
		sweetener_sound_definition_index,
		sweetener_effect_definition_index,
		secondary_sound_definition_index,
		secondary_effect_definition_index);
}

void c_impact::update(long impact_datum_index)
{
	c_havok_component *havok_component = havok_component_get(m_havok_component_index_a);
	long rigid_body_index_a;
	long rigid_body_index_b;

	match_assert(THIS_FILE, 1776, impact_get(impact_datum_index)==this);

	calculate_rigid_body_indexes(impact_datum_index, &rigid_body_index_a, &rigid_body_index_b);

	if (m_vehicle_friction_point_index != NONE)
	{
		update_state(impact_datum_index, rigid_body_index_a, rigid_body_index_b);
		update_effects(impact_datum_index, rigid_body_index_a, rigid_body_index_b);
	}
	else
	{
		real_matrix4x3 rigid_body_transform;

		havok_component->get_rigid_body_transform(rigid_body_index_a, &rigid_body_transform);
		matrix4x3_transform_point(&rigid_body_transform, &m_rigid_body_space_position_a, &m_world_space_position);

		if (is_between_pair_of_dynamic_rigid_bodies())
		{
			c_havok_component *havok_component_b = havok_component_get(get_havok_component_index_b());
			real_point3d world_space_position_b;
			real_vector3d distance_vector;

			havok_component_b->get_rigid_body_transform(rigid_body_index_b, &rigid_body_transform);
			matrix4x3_transform_point(&rigid_body_transform, &m_rigid_body_space_position_b, &world_space_position_b);

			vector_from_points3d(&m_world_space_position, &world_space_position_b, &distance_vector);
			point_from_line3d(&m_world_space_position, &distance_vector, 0.5f, &m_world_space_position);
		}

		real_vector3d normal_sum = *global_zero_vector3d;
		long verify_reference_count = 0;

		m_grinding_magnitude = 0.0f;
		m_collision_magnitude = 0.0f;

		real_point3d average_position = *global_origin3d;

		if (m_constraint_reference.constraint_type != NONE)
		{
			for (long constraint_index = 0; constraint_index < havok_component->get_constraint_count(); constraint_index++)
			{
				if (havok_component->get_constraint_impact_datum_index(constraint_index) == impact_datum_index)
				{
					verify_reference_count++;
				}
			}
		}
		else
		{
			real mass_scale = 1.0f;

			if (is_between_pair_of_dynamic_rigid_bodies() && get_reference_count() != 0)
			{
				c_havok_component *havok_component_b = havok_component_get(get_havok_component_index_b());
				long local_rigid_body_index_a;
				long local_rigid_body_index_b;

				calculate_rigid_body_indexes(impact_datum_index, &local_rigid_body_index_a, &local_rigid_body_index_b);

				real const mass_a = havok_component->get_rigid_body_mass(local_rigid_body_index_a);
				real const mass_b = havok_component_b->get_rigid_body_mass(local_rigid_body_index_b);

				if (mass_b < mass_a)
				{
					mass_scale = mass_a / mass_b;
				}
			}

			for (long contact_point_index = 0; contact_point_index < havok_component->get_contact_point_count(); contact_point_index++)
			{
				c_havok_contact_point *havok_contact_point = havok_component->get_contact_point(contact_point_index);
				if (havok_contact_point->get_impact_datum_index() == impact_datum_index)
				{
					real distance_squared;

					if (included_in_impact_space(&m_world_space_position, &m_normal, havok_contact_point->get_position(), havok_contact_point->get_normal(), &distance_squared))
					{
						match_assert(THIS_FILE, 1900, havok_contact_point->get_instantaneous_acceleration_applied()>= 0);

						m_collision_magnitude = _tmpl_MAX<real>(havok_contact_point->get_instantaneous_acceleration_applied() * mass_scale, m_collision_magnitude);
						add_vectors3d(havok_contact_point->get_normal(), &normal_sum, &normal_sum);
						add_vectors3d((real_vector3d *)&average_position, (real_vector3d const *)havok_contact_point->get_position(), (real_vector3d *)&average_position);
						verify_reference_count++;
					}
					else
					{
						match_assert(THIS_FILE, 1909, impact_has_valid_reference_count(impact_datum_index));

						remove_reference(impact_datum_index);
						havok_contact_point->set_impact_datum_index(NONE);

						match_assert(THIS_FILE, 1912, impact_has_valid_reference_count(impact_datum_index));
					}
				}
			}

			if (havok_component->is_last_velocity_clipping_active())
			{
				m_collision_magnitude += havok_component->get_last_velocity_clipped_change_in_speed();
			}
		}

		match_assert(THIS_FILE, 1923, verify_reference_count==get_reference_count());

		if (get_reference_count() != 0)
		{
			real_vector3d velocity_at_collision_point_a;
			real_vector3d velocity_at_collision_point_b;
			real_vector3d velocity_at_collison_point;

			m_normal = normal_sum;
			normalize3d_with_default(&m_normal, global_up3d);

			match_assert(THIS_FILE, 1934, !realcmp(magnitude_squared3d(&m_normal), 0.0f));

			havok_component->get_rigid_body_linear_velocity_at_point(rigid_body_index_a, &velocity_at_collision_point_a, &m_world_space_position);

			if (is_between_pair_of_dynamic_rigid_bodies())
			{
				c_havok_component *havok_component_b = havok_component_get(get_havok_component_index_b());

				havok_component_b->get_rigid_body_linear_velocity_at_point(rigid_body_index_b, &velocity_at_collision_point_b, &m_world_space_position);
				subtract_vectors3d(&velocity_at_collision_point_a, &velocity_at_collision_point_b, &velocity_at_collison_point);
			}
			else
			{
				velocity_at_collison_point = velocity_at_collision_point_a;
			}

			if (m_constraint_reference.constraint_type == NONE)
			{
				real_vector3d velocity_at_impact;

				havok_component->get_rigid_body_linear_velocity_at_point(rigid_body_index_a, &velocity_at_impact, &m_world_space_position);

				if (is_between_pair_of_dynamic_rigid_bodies())
				{
					c_havok_component *havok_component_b = havok_component_get(get_havok_component_index_b());
					real_vector3d surface_velocity;

					havok_component_b->get_rigid_body_linear_velocity_at_point(rigid_body_index_b, &surface_velocity, &m_world_space_position);
					subtract_vectors3d(&velocity_at_impact, &surface_velocity, &velocity_at_impact);
				}

				real const velocity_dot_normal = dot_product3d(&velocity_at_impact, &m_normal);
				real_vector3d velocity_normal_component;

				scale_vector3d(&m_normal, velocity_dot_normal, &velocity_normal_component);
				subtract_vectors3d(&velocity_at_impact, &velocity_normal_component, &m_effect_direction);

				m_grinding_magnitude = normalize3d(&m_effect_direction);
				if (m_grinding_magnitude == 0.0f)
				{
					m_effect_direction = *global_up3d;
				}
			}

			scale_vector3d((real_vector3d *)&average_position, 1.0f / get_reference_count(), (real_vector3d *)&average_position);
			m_world_space_position = average_position;
			update_rigid_body_space_positions(&m_world_space_position, rigid_body_index_a, rigid_body_index_b);

			{
				real_vector3d net_linear_velocity = *havok_component->get_rigid_body_pre_simulation_linear_velocity(rigid_body_index_a);

				if (m_havok_component_index_b != NONE)
				{
					subtract_vectors3d(&net_linear_velocity, havok_component_get(m_havok_component_index_b)->get_rigid_body_pre_simulation_linear_velocity(rigid_body_index_b), &net_linear_velocity);
				}

				real const current_pre_simulation_linear_velocity_squared_magnitude = magnitude_squared3d(&net_linear_velocity);
				long const k_maximum_last_pre_simulation_age = 3;

				if (m_last_pre_simulation_velocity_squared_age >= k_maximum_last_pre_simulation_age)
				{
					m_last_pre_simulation_velocity_squared_maximum = 0.0f;
					m_last_pre_simulation_velocity_squared_age = 0;
				}

				if (current_pre_simulation_linear_velocity_squared_magnitude > m_last_pre_simulation_velocity_squared_maximum)
				{
					m_last_pre_simulation_velocity_squared_maximum = current_pre_simulation_linear_velocity_squared_magnitude;
					m_last_pre_simulation_velocity_squared_age = 0;
				}

				m_last_pre_simulation_velocity_squared_age++;
			}

			match_assert(THIS_FILE, 2014, impact_has_valid_reference_count(impact_datum_index));

			update_state(impact_datum_index, rigid_body_index_a, rigid_body_index_b);
			update_effects(impact_datum_index, rigid_body_index_a, rigid_body_index_b);
		}
	}
}

void c_impact::update_state(long impact_datum_index, long rigid_body_index_a, long rigid_body_index_b)
{
	match_assert(THIS_FILE, 2026, IN_RANGE(m_state, 0, k_state_count-1));
	match_assert(THIS_FILE, 2027, m_collision_magnitude>=0.0f);

	c_havok_component *havok_component_a = havok_component_get(get_havok_component_index_a());
	e_impact_sound_scale_type impact_sound_scale_type = get_impact_sound_scale_type(m_vehicle_friction_point_index, m_havok_component_index_a, m_havok_component_index_b);
	real const maximum_collision_magnitude = get_impact_maximum_collision_magnitude(impact_sound_scale_type);
	real const minimum_collision_magnitude = get_impact_minimum_collision_magnitude(impact_sound_scale_type);
	real const minimum_collision_pre_simulation_linear_velocity_magnitude = get_impact_minimum_collision_pre_simulation_linear_velocity_magnitude(impact_sound_scale_type);
	real const minimum_collision_pre_simulation_angular_velocity_magnitude = get_impact_minimum_collision_pre_simulation_angular_velocity_magnitude(impact_sound_scale_type);
	real const pre_simulation_linear_velocity_squared_magnitude = m_last_pre_simulation_velocity_squared_maximum;
	real_vector3d net_angular_velocity = *havok_component_a->get_rigid_body_pre_simulation_angular_velocity(rigid_body_index_a);
	real collision_scale = 0.0f;

	if (m_havok_component_index_b != NONE)
	{
		subtract_vectors3d(&net_angular_velocity, havok_component_get(m_havok_component_index_b)->get_rigid_body_pre_simulation_angular_velocity(rigid_body_index_b), &net_angular_velocity);
	}

	real const pre_simulation_angular_velocity_squared_magnitude = magnitude_squared3d(&net_angular_velocity);

	m_state = NONE;

	if ((pre_simulation_linear_velocity_squared_magnitude > minimum_collision_pre_simulation_linear_velocity_magnitude * minimum_collision_pre_simulation_linear_velocity_magnitude ||
		pre_simulation_angular_velocity_squared_magnitude > minimum_collision_pre_simulation_angular_velocity_magnitude * minimum_collision_pre_simulation_angular_velocity_magnitude) &&
		m_collision_magnitude > minimum_collision_magnitude)
	{
		m_state = _state_collision;
		collision_scale = (MIN(m_collision_magnitude, maximum_collision_magnitude) - minimum_collision_magnitude) / (maximum_collision_magnitude - minimum_collision_magnitude);
	}
	else
	{
		if (m_vehicle_friction_point_sound_only)
		{
			long rolling_count = 0;
			real rolling_sum = 0.0f;
			long grinding_count = 0;
			real grinding_sum = 0.0f;

			for (long havok_component_impact_index = 0; havok_component_impact_index < havok_component_a->get_impact_count(); havok_component_impact_index++)
			{
				long impact_index = havok_component_a->get_impact_datum_index(havok_component_impact_index);
				if (impact_index != impact_datum_index)
				{
					c_impact *impact = impact_get(impact_index);
					if (!impact->m_vehicle_friction_point_sound_only &&
						get_global_material_index_a() == impact->get_global_material_index_a() &&
						get_global_material_index_b() == impact->get_global_material_index_b() &&
						impact->get_vehicle_friction_point_index() != NONE)
					{
						switch (impact->get_state())
						{
						case _state_rolling:
							rolling_count++;
							rolling_sum += impact->m_rolling_scale;
							break;
						case _state_grinding:
							grinding_count++;
							grinding_sum += impact->m_grinding_scale;
							break;
						}
					}
				}
			}

			if (grinding_count > 0 && grinding_count >= rolling_count)
			{
				m_state = _state_grinding;
				m_grinding_scale = grinding_sum / grinding_count;
			}
			else if (rolling_count > 0)
			{
				m_state = _state_rolling;
				m_rolling_scale = rolling_sum / rolling_count;
			}
			else
			{
				m_state = _state_contact;
			}
		}
		else
		{
			c_havok_component *havok_component_a = havok_component_get(m_havok_component_index_a);
			real_vector3d linear_velocity;
			real const minimum_rolling_velocity = m_vehicle_friction_point_index != NONE ? g_minimum_rolling_friction_velocity : g_minimum_rolling_velocity;
			real const maximum_rolling_velocity = m_vehicle_friction_point_index != NONE ? g_maximum_rolling_friction_velocity : g_maximum_rolling_velocity;
			real const minimum_grinding_velocity = m_vehicle_friction_point_index != NONE ? g_minimum_grinding_friction_velocity : g_minimum_grinding_velocity;
			real const maximum_grinding_velocity = m_vehicle_friction_point_index != NONE ? g_maximum_grinding_friction_velocity : g_maximum_grinding_velocity;
			real const minimum_rolling_to_grinding_ratio = m_vehicle_friction_point_index != NONE ? g_minimum_rolling_to_grinding_friction_ratio : g_minimum_rolling_to_grinding_ratio;

			havok_component_a->get_rigid_body_linear_velocity(rigid_body_index_a, &linear_velocity);

			if (m_havok_component_index_b != NONE)
			{
				c_havok_component *havok_component_b = havok_component_get(m_havok_component_index_b);
				real_vector3d linear_velocity_b;

				havok_component_b->get_rigid_body_linear_velocity(rigid_body_index_b, &linear_velocity_b);
				subtract_vectors3d(&linear_velocity, &linear_velocity_b, &linear_velocity);
			}

			real const velocity_magnitude = magnitude3d(&linear_velocity);

			if (velocity_magnitude > minimum_rolling_velocity && !m_vehicle_friction_point_breaking && (m_grinding_magnitude < 0.001f || velocity_magnitude / m_grinding_magnitude > minimum_rolling_to_grinding_ratio))
			{
				m_state = _state_rolling;
				m_rolling_scale = (MIN(velocity_magnitude, maximum_rolling_velocity) - minimum_rolling_velocity) / (maximum_rolling_velocity - minimum_rolling_velocity);
			}
			else
			{
				if (m_grinding_magnitude > minimum_grinding_velocity)
				{
					m_state = _state_grinding;
					m_grinding_scale = (MIN(m_grinding_magnitude, maximum_grinding_velocity) - minimum_grinding_velocity) / (maximum_grinding_velocity - minimum_grinding_velocity);
				}
				else
				{
					m_state = _state_contact;
				}
			}
		}
	}

	if (m_state == _state_collision)
	{
		if (m_ticks_at_collision_state == 0)
		{
			m_best_collision_scale = 0.0f;
		}

		m_best_collision_scale = MAX(m_best_collision_scale, collision_scale);

		if (m_ticks_at_collision_state == 1)
		{
			queue_collision(m_best_collision_scale);
		}

		m_ticks_at_collision_state = MIN(m_ticks_at_collision_state + 1, 1);
	}
	else
	{
		if (m_ticks_at_collision_state != 0)
		{
			queue_collision(m_best_collision_scale);
		}

		m_ticks_at_collision_state = 0;
	}

	m_ticks_at_looping_state = IS_IMPACT_LOOPING_STATE(m_state) ? MIN(m_ticks_at_looping_state + 1, CHAR_MAX - 1) : 0;

	match_assert(THIS_FILE, 2179, m_state!=NONE);
}

void c_impact::queue_collision(real scale)
{
	if (!m_queued_collision || scale > m_queued_collision_scale)
	{
		real const k_overscale_required_for_replacement = 1.3f;

		if (m_last_collision_effect_game_time == NONE ||
			game_time_get() - m_last_collision_effect_game_time > game_seconds_to_ticks_round(g_minimum_time_between_collision_effects) ||
			scale > m_last_collision_effect_scale * k_overscale_required_for_replacement)
		{
			m_queued_collision = true;
			m_queued_collision_scale = scale;
		}
	}
}

void c_impact::update_effects(long impact_datum_index, long rigid_body_index_a, long rigid_body_index_b)
{
	match_assert(THIS_FILE, 2207, impact_get(impact_datum_index)==this);

	c_havok_component *havok_component_a = havok_component_get(get_havok_component_index_a());
	object_datum *object_a = object_get(havok_component_a->get_object_index());

	{
		long impulse_effect_index_a = NONE;
		long impulse_effect_index_b = NONE;
		s_effect_vector effect_vectors;

		effect_vectors.name = _string_id_impact;
		effect_vectors.position = *get_world_space_position();
		effect_vectors.forward = *get_normal();

		if (m_queued_collision &&
			get_havok_constants()->havok_play_impact_effects &&
			m_ticks_at_impulse_effect_state > 2 &&
			(!IS_IMPACT_LOOPING_STATE(m_looping_effect_state) || can_impulse_state_interupt_looping_state(m_looping_effect_state, m_looping_effect_state == _state_grinding ? m_grinding_scale : m_rolling_scale, _state_collision, m_queued_collision_scale)))
		{
			real const scale = PIN(m_queued_collision_scale, 0.0f, 1.0f);
			long sound_definition_index = NONE;
			long effect_definition_index = NONE;
			long sweetener_sound_definition_index = NONE;
			long sweetener_effect_definition_index = NONE;
			long secondary_sound_definition_index = NONE;
			long secondary_effect_definition_index = NONE;
			s_sound_location location;

			location.position = m_world_space_position;
			location.quantized_forward = game_sound_quantize_normal3d(&m_effect_direction);
			location.translational_velocity = *global_zero_vector3d;
			location.game_location = object_a->object.location;

			get_material_effects(&m_world_space_position, get_global_material_index_a(), get_global_material_index_b(), _state_collision, &sound_definition_index, &effect_definition_index, &sweetener_sound_definition_index, &sweetener_effect_definition_index, &secondary_sound_definition_index, &secondary_effect_definition_index);

			if (sound_definition_index != NONE)
			{
				c_game_sound_impulse_parameters(sound_definition_index, scale).submit_unattached_sound(&location);
			}

			if (sweetener_sound_definition_index != NONE)
			{
				c_game_sound_impulse_parameters(sweetener_sound_definition_index, scale).submit_unattached_sound(&location);
			}

			if (secondary_sound_definition_index != NONE)
			{
				c_game_sound_impulse_parameters(secondary_sound_definition_index, scale).submit_unattached_sound(&location);
			}

			if (m_constraint_reference.constraint_type == NONE)
			{
				if (effect_definition_index != NONE)
				{
					impulse_effect_index_a = effect_new_unattached_from_markers(effect_definition_index, NULL, NULL, 1, &effect_vectors, scale, _effect_not_deterministic);
				}

				if (sweetener_effect_definition_index != NONE)
				{
					impulse_effect_index_b = effect_new_unattached_from_markers(sweetener_effect_definition_index, NULL, NULL, 1, &effect_vectors, scale, _effect_not_deterministic);
				}

				if (secondary_effect_definition_index != NONE)
				{
					impulse_effect_index_b = effect_new_unattached_from_markers(secondary_effect_definition_index, NULL, NULL, 1, &effect_vectors, scale, _effect_not_deterministic);
				}
			}

			m_last_collision_effect_game_time = game_time_get();
			m_last_collision_effect_scale = scale;
			m_ticks_at_impulse_effect_state = 0;
			m_ticks_at_collision_state = 0;
		}
		else if (m_state == _state_contact && game_ticks_to_seconds(m_ticks_at_looping_effect_state) > g_minimum_time_in_looping_effect_state && is_managing_effect())
		{
			halt_managed_effects(true, true);
			m_looping_effect_state = NONE;
		}
		else if (IS_IMPACT_LOOPING_STATE(m_state) && m_ticks_at_looping_state > 2 && m_state != m_looping_effect_state && game_ticks_to_seconds(m_ticks_at_looping_effect_state) > g_minimum_time_in_looping_effect_state)
		{
			bool preserve_looping_sounds = false;

			if (m_state != m_desired_looping_effect_state)
			{
				m_ticks_desiring_looping_effect_state = 0;
				m_desired_looping_effect_state = m_state;
			}

			if (m_desired_looping_effect_state == m_state)
			{
				if (game_ticks_to_seconds(m_ticks_desiring_looping_effect_state) > g_minimum_time_desiring_looping_effect_state || !is_managing_effect())
				{
					if (is_managing_effect())
					{
						preserve_looping_sounds = IS_IMPACT_LOOPING_STATE(m_looping_effect_state) && IS_IMPACT_LOOPING_STATE(m_desired_looping_effect_state);
						halt_managed_effects(true, !preserve_looping_sounds);
					}

					m_looping_effect_state = NONE;
				}
			}

			if (get_havok_constants()->havok_play_impact_effects && (!is_managing_effect() || preserve_looping_sounds))
			{
				bool const play_sound_effects = m_vehicle_friction_point_index == NONE || m_vehicle_friction_point_sound_only;
				bool const play_visual_effects = (m_vehicle_friction_point_index == NONE || !m_vehicle_friction_point_sound_only) && m_constraint_reference.constraint_type == NONE;
				real const scale = m_state == _state_grinding ? PIN(m_grinding_scale, 0.0f, 1.0f) : PIN(m_rolling_scale, 0.0f, 1.0f);
				long sound_definition_index_a = NONE;
				long sweetener_sound_definition_index = NONE;
				long effect_definition_index = NONE;
				long sweetener_effect_definition_index = NONE;

				get_material_effects(&m_world_space_position, get_global_material_index_a(), get_global_material_index_b(), (e_states)m_state, &sound_definition_index_a, &effect_definition_index, &sweetener_sound_definition_index, &sweetener_effect_definition_index, NULL, NULL);

				match_assert(THIS_FILE, 2333, preserve_looping_sounds || m_looping_sound_index_a==NONE);
				match_assert(THIS_FILE, 2334, preserve_looping_sounds || m_looping_sound_index_b==NONE);
				match_assert(THIS_FILE, 2335, m_effect_index_a==NONE);
				match_assert(THIS_FILE, 2336, m_effect_index_b==NONE);

				if (play_sound_effects)
				{
					if (preserve_looping_sounds)
					{
						if (m_looping_sound_index_a != NONE)
						{
							impact_looping_sound_set_alternate(m_looping_sound_index_a, m_state != _state_rolling);
						}

						if (m_looping_sound_index_b != NONE)
						{
							impact_looping_sound_set_alternate(m_looping_sound_index_b, m_state != _state_rolling);
						}
					}
					else
					{
						if (sound_definition_index_a != NONE)
						{
							m_looping_sound_index_a = impact_looping_sound_start(sound_definition_index_a, impact_datum_index);

							if (m_looping_sound_index_a != NONE)
							{
								impact_looping_sound_set_alternate(m_looping_sound_index_a, m_state != _state_rolling);
							}
						}

						if (sweetener_sound_definition_index != NONE)
						{
							m_looping_sound_index_b = impact_looping_sound_start(sweetener_sound_definition_index, impact_datum_index);

							if (m_looping_sound_index_b != NONE)
							{
								impact_looping_sound_set_alternate(m_looping_sound_index_b, m_state != _state_rolling);
							}
						}
					}
				}

				if (play_visual_effects)
				{
					if (effect_definition_index != NONE)
					{
						m_effect_index_a = effect_new_unattached_from_markers(effect_definition_index, NULL, NULL, 1, &effect_vectors, scale, _effect_not_deterministic);
					}

					if (sweetener_effect_definition_index != NONE)
					{
						m_effect_index_b = effect_new_unattached_from_markers(sweetener_effect_definition_index, NULL, NULL, 1, &effect_vectors, scale, _effect_not_deterministic);
					}
				}

				if (is_managing_effect())
				{
					m_ticks_at_looping_effect_state = 0;
					m_looping_effect_state = m_state;
				}
			}
		}

		m_ticks_desiring_looping_effect_state = MIN(m_ticks_desiring_looping_effect_state + 1, CHAR_MAX - 1);
		m_ticks_at_impulse_effect_state = MIN(m_ticks_at_impulse_effect_state + 1, CHAR_MAX - 1);
		m_ticks_at_looping_effect_state = MIN(m_ticks_at_looping_effect_state + 1, CHAR_MAX - 1);

		if (m_effect_index_a != NONE || m_effect_index_b != NONE || impulse_effect_index_a != NONE || impulse_effect_index_b != NONE)
		{
			real const scale = m_looping_effect_state == _state_grinding ? PIN(m_grinding_scale, 0.0f, 1.0f) : PIN(m_rolling_scale, 0.0f, 1.0f);
			c_havok_component *havok_component_a = havok_component_get(get_havok_component_index_a());
			real_matrix4x3 matrix;
			real_point2d half_size;
			real_vector3d linear_velocity;

			calculate_effect_parameters(impact_datum_index, rigid_body_index_a, rigid_body_index_b, &matrix.position, &matrix.up, &matrix.forward, &matrix.left, &half_size.x, &half_size.y, false);
			scale_vector3d(&matrix.left, -1.0f, &matrix.left);

			havok_component_a->get_rigid_body_linear_velocity(rigid_body_index_a, &linear_velocity);

			if (get_reference_count() != 0 && get_havok_component_index_b() != NONE)
			{
				c_havok_component *havok_component_b = havok_component_get(get_havok_component_index_b());
				real_vector3d linear_velocity_b;

				havok_component_b->get_rigid_body_linear_velocity(rigid_body_index_b, &linear_velocity_b);
				subtract_vectors3d(&linear_velocity, &linear_velocity_b, &linear_velocity);
			}

			if (m_effect_index_a != NONE)
			{
				if (!effect_ping_from_impact(m_effect_index_a, scale, 0.0f, &matrix, &linear_velocity, &half_size))
				{
					m_effect_index_a = NONE;
				}
			}

			if (m_effect_index_b != NONE)
			{
				if (!effect_ping_from_impact(m_effect_index_b, scale, 0.0f, &matrix, &linear_velocity, &half_size))
				{
					m_effect_index_b = NONE;
				}
			}

			if (impulse_effect_index_a != NONE)
			{
				effect_ping_from_impact(impulse_effect_index_a, PIN(m_queued_collision_scale, 0.0f, 1.0f), scale, &matrix, &linear_velocity, &half_size);
			}

			if (impulse_effect_index_b != NONE)
			{
				effect_ping_from_impact(impulse_effect_index_b, PIN(m_queued_collision_scale, 0.0f, 1.0f), scale, &matrix, &linear_velocity, &half_size);
			}
		}
	}

	m_queued_collision = false;
}

bool c_impact::can_impulse_state_interupt_looping_state(long looping_state, real looping_scale, long impulse_state, real impulse_scale)
{
	bool can_interupt = false;

	match_assert(THIS_FILE, 2458, IS_IMPACT_IMPULSE_STATE(impulse_state));
	match_assert(THIS_FILE, 2459, IS_IMPACT_LOOPING_STATE(looping_state));

	if (looping_state == _state_rolling && (looping_scale < 0.5f || impulse_scale > 0.25f))
	{
		can_interupt = true;
	}

	return can_interupt;
}

void c_impact::halt_managed_effects(bool halt_visual_effects, bool halt_sound_effects)
{
	if (halt_sound_effects)
	{
		if (m_looping_sound_index_a != NONE)
		{
			impact_looping_sound_stop(m_looping_sound_index_a);
			m_looping_sound_index_a = NONE;
		}

		if (m_looping_sound_index_b != NONE)
		{
			impact_looping_sound_stop(m_looping_sound_index_b);
			m_looping_sound_index_b = NONE;
		}
	}

	if (halt_visual_effects)
	{
		if (m_effect_index_a != NONE)
		{
			effect_stop(m_effect_index_a, true);
			m_effect_index_a = NONE;
		}

		if (m_effect_index_b != NONE)
		{
			effect_stop(m_effect_index_b, true);
			m_effect_index_b = NONE;
		}
	}
}

void c_impact::update_score()
{
	m_score = calculate_score(&m_world_space_position, (e_states)m_state);

	if (is_managing_effect())
	{
		m_score = m_score * g_impacts_playing_effects_score_scale;
	}
}

bool c_impact::is_managing_effect() const
{
	return m_looping_sound_index_a != NONE || m_looping_sound_index_b != NONE || m_effect_index_a != NONE || m_effect_index_b != NONE;
}

bool c_impact::recently_played_impulse_effect() const
{
	return m_last_collision_effect_game_time != NONE && game_time_get() - m_last_collision_effect_game_time <= game_seconds_to_ticks_round(g_minimum_time_between_collision_effects);
}

void c_impact::update_looping_sound(s_sound_location *sound_source, real *scale)
{
	match_assert(THIS_FILE, 2539, sound_source!=NULL);
	match_assert(THIS_FILE, 2540, scale!=NULL);

	c_havok_component *havok_component_a = havok_component_get(get_havok_component_index_a());
	object_datum *object_a = object_get(havok_component_a->get_object_index());
	real const looping_effect_scale = m_looping_effect_state == _state_grinding ? m_grinding_scale : m_rolling_scale;

	if (m_vehicle_friction_point_sound_only)
	{
		object_marker marker;

		if (object_get_markers_by_string_id(havok_component_a->get_object_index(), _string_id_bumper, &marker, 1) == 1)
		{
			sound_source->position = marker.matrix.position;
		}
		else
		{
			object_get_origin(havok_component_a->get_object_index(), &sound_source->position);
		}
	}
	else
	{
		sound_source->position = m_world_space_position;

		if (get_reference_count() > 0)
		{
			if (is_between_pair_of_dynamic_rigid_bodies())
			{
				/* an original bug: takes component a twice; the sound comes from the center of a instead of from between the two bodies */
				c_havok_component *havok_component_b = havok_component_get(get_havok_component_index_a());
				real_point3d a_position;
				bool has_a_position = false;
				real_point3d b_position;
				bool has_b_position = false;

				if (havok_component_a->get_maximum_rigid_body_size() <= _rigid_body_size_medium && havok_component_a->get_object_postion_controlling_rigid_body_index() != NONE)
				{
					havok_component_a->get_rigid_body_center_of_mass(havok_component_a->get_object_postion_controlling_rigid_body_index(), &a_position);
					sound_source->position = a_position;
					has_a_position = true;
				}

				if (havok_component_b->get_maximum_rigid_body_size() <= _rigid_body_size_medium && havok_component_b->get_object_postion_controlling_rigid_body_index() != NONE)
				{
					havok_component_b->get_rigid_body_center_of_mass(havok_component_b->get_object_postion_controlling_rigid_body_index(), &b_position);
					sound_source->position = b_position;
					has_b_position = true;
				}

				if (has_a_position && has_b_position)
				{
					add_vectors3d((real_vector3d const *)&a_position, (real_vector3d const *)&b_position, (real_vector3d *)&sound_source->position);
					scale_vector3d((real_vector3d const *)&sound_source->position, 0.5f, (real_vector3d *)&sound_source->position);
				}
			}
			else if (havok_component_a->get_maximum_rigid_body_size() <= _rigid_body_size_medium && havok_component_a->get_object_postion_controlling_rigid_body_index() != NONE)
			{
				havok_component_a->get_rigid_body_center_of_mass(havok_component_a->get_object_postion_controlling_rigid_body_index(), &sound_source->position);
			}
		}
	}

	sound_source->quantized_forward = game_sound_quantize_normal3d(&m_effect_direction);
	sound_source->translational_velocity = *global_zero_vector3d;
	sound_source->game_location = object_a->object.location;
	*scale = PIN(looping_effect_scale, 0.0f, 1.0f);
}

void c_impact::update_vehicle_impact(long impact_datum_index, s_contact_description const *contact_description, real_vector3d const *effect_direction, real grinding_magnitude, bool breaking)
{
	match_assert(THIS_FILE, 2622, m_vehicle_friction_point_index!=NONE);
	match_assert(THIS_FILE, 2623, impact_get(impact_datum_index)==this);
	match_assert(THIS_FILE, 2624, contact_description!=NULL);
	match_assert(THIS_FILE, 2625, m_vehicle_friction_point_index==contact_description->vehicle_friction_point_index);
	match_assert(THIS_FILE, 2626, effect_direction!=NULL);

	m_normal = contact_description->normal;
	m_world_space_position = contact_description->world_space_position;
	m_collision_magnitude = 0.0f;
	m_grinding_magnitude = grinding_magnitude;
	m_effect_direction = *effect_direction;
	m_vehicle_friction_point_breaking = breaking;
}

void c_impact::update_vehicle_impact_sound_only(long impact_datum_index)
{
	match_assert(THIS_FILE, 2641, impact_get(impact_datum_index)==this);

	c_havok_component *havok_component_a = havok_component_get(get_havok_component_index_a());
	object_datum *object_a = object_get(havok_component_a->get_object_index());

	m_normal = object_a->object.up;
	object_get_origin(havok_component_a->get_object_index(), &m_world_space_position);
	m_collision_magnitude = 0.0f;
	m_grinding_magnitude = 0.0f;
	m_effect_direction = object_a->object.translational_velocity;

	if (normalize3d(&m_effect_direction) == 0.0f)
	{
		m_effect_direction = object_a->object.forward;
	}
}

void c_impact::render_debug(long impact_datum_index)
{
	real_argb_color const *color = NULL;
	char buffer[1024];
	real scale = 0.0f;

	switch (m_state)
	{
	case _state_rolling:
		color = global_real_argb_green;
		scale = m_rolling_scale;
		break;
	case _state_grinding:
		color = global_real_argb_blue;
		scale = m_grinding_scale;
		break;
	case _state_collision:
		color = global_real_argb_red;
		scale = m_best_collision_scale;
		break;
	case _state_contact:
		color = global_real_argb_black;
		break;
	default:
		match_unreachable(THIS_FILE, 2686);
		break;
	}

	match_assert(THIS_FILE, 2690, color!=NULL);

	if (m_state != _state_contact)
	{
		s_global_material_definition *material_a = m_global_material_index_a.get_material(scenario_get_game_globals());
		s_global_material_definition *material_b = m_global_material_index_b.get_material(scenario_get_game_globals());

		match_vassert(THIS_FILE, 2696, material_a && material_b, "material_a && material_b");

		char const *material_name_a = string_id_get_string_const(material_a->material_name);
		char const *material_name_b = string_id_get_string_const(material_b->material_name);

		render_debug_string_at_point(&m_world_space_position, csnzprintf(buffer, sizeof(buffer), "scale: %.3f, a: %s, b: %s", scale, material_name_a, material_name_b), is_managing_effect() ? global_real_argb_red : global_real_argb_blue);
	}

	{
		enum
		{
			k_point_count = 4
		};

		real_point3d center;
		real_matrix3x3 matrix;
		real half_x;
		real half_y;
		long rigid_body_index_a;
		long rigid_body_index_b;
		real_vector3d vectors[k_point_count];
		real_point3d points[k_point_count];

		calculate_rigid_body_indexes(impact_datum_index, &rigid_body_index_a, &rigid_body_index_b);
		calculate_effect_parameters(impact_datum_index, rigid_body_index_a, rigid_body_index_b, &center, &matrix.forward, &matrix.up, &matrix.left, &half_x, &half_y, true);

		half_x += 0.05f;
		half_y += 0.05f;

		set_real_vector3d(&vectors[0], half_x, half_y, 0.0f);
		set_real_vector3d(&vectors[1], half_x, -half_y, 0.0f);
		set_real_vector3d(&vectors[2], -half_x, -half_y, 0.0f);
		set_real_vector3d(&vectors[3], -half_x, half_y, 0.0f);

		for (long i = 0; i < k_point_count; i++)
		{
			points[i] = center;
			matrix3x3_transform_vector(&matrix, &vectors[i], &vectors[i]);
			point_from_line3d(&points[i], &vectors[i], 1.0f, &points[i]);
		}

		for (long line_index = 0; line_index < k_point_count; line_index++)
		{
			long j = (line_index + 1) % k_point_count;

			render_debug_line(true, &points[line_index], &points[j], color);
		}
	}
}

real_point3d const *c_impact::get_world_space_position() const
{
	return &m_world_space_position;
}

real_vector3d const *c_impact::get_normal() const
{
	return &m_normal;
}

real c_impact::get_score() const
{
	return m_score;
}

real c_impact::calculate_score(real_point3d const *position, e_states state)
{
	real best_score = g_maximum_impact_score;
	c_data_iterator<player_datum> player_iterator;

	player_iterator.begin(player_data);
	while (player_iterator.next())
	{
		player_datum *player = player_iterator.get_datum();
		if (player->user_index != NONE)
		{
			s_observer_result const *observer_result = observer_get_camera(player->user_index);
			real_vector3d score_vector;

			vector_from_points3d(position, &observer_result->position, &score_vector);
			scale_vector3d(&score_vector, get_impact_state_score_scale(state), &score_vector);

			real const player_score = magnitude_squared3d(&score_vector);
			best_score = MIN(player_score, best_score);
		}
	}

	return best_score;
}

inline real c_impact::get_impact_state_score_scale(e_states state)
{
	real scale = 1.0f;

	switch (state)
	{
	case _state_rolling:
		scale = 1.0f;
		break;
	case _state_grinding:
		scale = 1.0f;
		break;
	case _state_collision:
		scale = 1.0f;
		break;
	case _state_contact:
		scale = 1.0f;
		break;
	default:
		match_unreachable(THIS_FILE, 2788);
	}

	return scale;
}
