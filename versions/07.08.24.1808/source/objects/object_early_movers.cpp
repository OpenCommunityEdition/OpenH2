/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\object_early_movers.cpp"

enum
{
	MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP = 32,
	MAXIMUM_OBJECTS_PER_EARLY_MOVER = 1024
};

/* ---------- types */

struct s_object_early_movers_globals
{
	struct s_meta
	{
		real_point3d last_frame_center_of_mass;
		real_point3d frame_center_of_mass;
		real_vector3d last_frame_linear_velocity;
		real_vector3d frame_linear_velocity;
		real_vector3d last_frame_angular_velocity;
		real_vector3d frame_angular_velocity;
		real_matrix4x3 last_frame_transform;
		real_matrix4x3 frame_transform;
		real_matrix4x3 step_transform;
		bool valid_last_frame_transform;
		bool valid_frame_transform;
	};

	s_meta meta[MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP];
	long object_indexes[MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP];
	long object_index_count;
	bool map_initialized;
};

/* ---------- globals */

s_object_early_movers_globals *g_object_early_movers_globals;

/* ---------- public code */

void object_early_movers_initialize(void)
{
	match_assert(THIS_FILE, 50, g_object_early_movers_globals==NULL);

	g_object_early_movers_globals = (s_object_early_movers_globals *)game_state_malloc("object early movers", NULL, sizeof(s_object_early_movers_globals));
	csmemset(g_object_early_movers_globals, 0, sizeof(s_object_early_movers_globals));
}

void object_early_movers_dispose(void)
{
	match_assert(THIS_FILE, 62, g_object_early_movers_globals!=NULL);

	g_object_early_movers_globals = NULL;
}

void object_early_movers_initialize_for_new_map(void)
{
	match_assert(THIS_FILE, 72, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 73, !g_object_early_movers_globals->map_initialized);

	csmemset(g_object_early_movers_globals, 0, sizeof(s_object_early_movers_globals));
	g_object_early_movers_globals->map_initialized = true;
}

void object_early_movers_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 85, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 86, g_object_early_movers_globals->map_initialized);

	g_object_early_movers_globals->map_initialized = false;
}

void object_early_mover_new(long early_mover_object_index)
{
	match_assert(THIS_FILE, 96, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 97, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 98, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	object_datum *object = object_get(early_mover_object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 102, object_definition);

	if (object_definition->object.flags.test(_object_early_mover_bit))
	{
		if (g_object_early_movers_globals->object_index_count < MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP)
		{
			object->object.physics_flags.set(_object_is_early_mover_bit, true);
			g_object_early_movers_globals->object_indexes[g_object_early_movers_globals->object_index_count++] = early_mover_object_index;
		}
		else
		{
			error(_error_silent, "you have register 1 too many early movers for this map, %s will not be an early mover", object_describe(early_mover_object_index));
		}
	}
}

void object_early_mover_delete(long early_mover_object_index)
{
	match_assert(THIS_FILE, 124, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 125, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 126, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	object_datum *early_mover_object = object_get(early_mover_object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, early_mover_object->definition_index);
	match_assert(THIS_FILE, 130, object_definition);

	if (object_definition->object.flags.test(_object_early_mover_bit))
	{
		bool found = false;

		for (long object_index_array_index = 0; object_index_array_index < g_object_early_movers_globals->object_index_count; object_index_array_index++)
		{
			if (g_object_early_movers_globals->object_indexes[object_index_array_index] == early_mover_object_index)
			{
				early_mover_object->object.physics_flags.set(_object_is_early_mover_bit, false);
				g_object_early_movers_globals->object_indexes[object_index_array_index] = g_object_early_movers_globals->object_indexes[g_object_early_movers_globals->object_index_count - 1];
				g_object_early_movers_globals->object_index_count--;
				found = true;
				break;
			}
		}

		if (found)
		{
			c_data_iterator<object_header_datum> object_header_iterator;

			object_header_iterator.begin(object_header_data);
			while (object_header_iterator.next())
			{
				long object_index = object_header_iterator.get_index();
				object_header_datum *object_header = object_header_iterator.get_datum();
				object_datum *object = object_get(object_index);

				if (TEST_BIT(object_header->flags, _object_header_active_bit)
					&& !TEST_BIT(object_header->flags, _object_header_being_deleted_bit)
					&& (object->object.physics_flags.test(_object_was_in_local_physics_bit) || object->object.physics_flags.test(_object_in_local_physics_bit))
					&& object->object.local_physics_space_object_index == early_mover_object_index)
				{
					if (TEST_MASK(FLAG(object_header->type), _object_mask_item))
					{
						object_set_at_rest(object_index, false);
						object_wake(object_index);
					}
					else if (TEST_MASK(FLAG(object_header->type), _object_mask_biped))
					{
						biped_notify_early_mover_deleted(object_index);
						object_set_at_rest(object_index, false);
						object_wake(object_index);
					}
				}
			}
		}
	}
}

void object_get_early_movers(long const **object_early_movers, long *object_early_movers_count)
{
	match_assert(THIS_FILE, 192, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 193, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 194, object_early_movers!=NULL);
	match_assert(THIS_FILE, 195, object_early_movers_count!=NULL);
	match_assert(THIS_FILE, 196, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	*object_early_movers = g_object_early_movers_globals->object_indexes;
	*object_early_movers_count = g_object_early_movers_globals->object_index_count;
}

void object_early_mover_notify_local_objects(long early_mover_object_index)
{
	object_datum *early_mover_object = object_get(early_mover_object_index);
	long objects_in_early_mover[MAXIMUM_OBJECTS_PER_EARLY_MOVER];

	match_assert(THIS_FILE, 210, object_is_valid_early_mover(early_mover_object_index, false));
	match_assert(THIS_FILE, 211, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 212, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 213, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	long object_in_early_mover_count = objects_in_sphere(
		0,
		_object_mask_unit | _object_mask_item | _object_mask_projectile,
		&early_mover_object->object.location,
		&early_mover_object->object.bounding_sphere_center,
		early_mover_object->object.bounding_sphere_radius,
		objects_in_early_mover,
		NUMBEROF(objects_in_early_mover));

	for (long object_indexes_index = 0; object_indexes_index < object_in_early_mover_count; object_indexes_index++)
	{
		long object_index = objects_in_early_mover[object_indexes_index];
		object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);

		if (TEST_BIT(object_header->flags, _object_header_active_bit)
			&& !TEST_BIT(object_header->flags, _object_header_being_deleted_bit)
			&& !TEST_BIT(object_header->flags, _object_header_post_update_bit)
			&& !object_header->datum->object.physics_flags.test(_object_in_local_physics_bit))
		{
			object_notify_in_local_physics_object(object_index, early_mover_object_index);
			object_wake(object_index);

			if (TEST_MASK(FLAG(object_header->type), _object_mask_item | _object_mask_projectile))
			{
				object_set_requires_motion(object_index);
				SET_BIT(object_header->flags, _object_header_post_update_bit, true);
			}
		}
	}
}

void object_early_mover_move(long early_mover_object_index, long early_mover_arrary_index)
{
	match_assert(THIS_FILE, 247, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 248, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 249, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));
	match_assert(THIS_FILE, 250, IN_RANGE(early_mover_arrary_index, 0, g_object_early_movers_globals->object_index_count-1));

	object_datum *early_mover_object = object_get(early_mover_object_index);
	bool valid_step_transform = false;
	s_object_early_movers_globals::s_meta *meta = &g_object_early_movers_globals->meta[early_mover_arrary_index];

	if (early_mover_object->object.havok_component_index != NONE)
	{
		c_havok_component *early_mover_havok_component = havok_component_get(early_mover_object->object.havok_component_index);
		object_definition *local_space_object_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, early_mover_object->definition_index);
		match_assert(THIS_FILE, 260, local_space_object_definition);
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, local_space_object_definition->object.model.index);

		if (model->physics_model.index != NONE)
		{
			s_physics_model_definition *physics_model = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model->physics_model.index);
			long local_space_rigid_body_index = early_mover_havok_component->get_object_postion_controlling_rigid_body_index();
			bool found = false;

			for (long rigid_body_index = 0; rigid_body_index < early_mover_havok_component->get_rigid_body_count() && !found; rigid_body_index++)
			{
				for (long index = 0; index < early_mover_havok_component->get_physics_model_rigid_body_index_count(rigid_body_index) && !found; index++)
				{
					long rigid_body_block_index = early_mover_havok_component->get_physics_model_rigid_body_index(rigid_body_index, index);
					s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model->rigid_bodies, rigid_body_block_index, s_physics_model_rigid_body);

					if (TEST_BIT(rigid_body->flags, _rigid_body_flags_best_early_mover_choice_bit))
					{
						local_space_rigid_body_index = rigid_body_index;
						found = true;
						break;
					}
				}
			}

			if (local_space_rigid_body_index != NONE)
			{
				if (meta->valid_frame_transform)
				{
					meta->last_frame_transform = meta->frame_transform;
					meta->last_frame_linear_velocity = meta->frame_linear_velocity;
					meta->last_frame_angular_velocity = meta->frame_angular_velocity;
					meta->last_frame_center_of_mass = meta->frame_center_of_mass;
					meta->valid_last_frame_transform = true;
				}

				early_mover_havok_component->get_rigid_body_transform(local_space_rigid_body_index, &meta->frame_transform);
				early_mover_havok_component->get_rigid_body_linear_velocity(local_space_rigid_body_index, &meta->frame_linear_velocity);
				early_mover_havok_component->get_rigid_body_angular_velocity(local_space_rigid_body_index, &meta->frame_angular_velocity);
				early_mover_havok_component->get_rigid_body_center_of_mass(local_space_rigid_body_index, &meta->frame_center_of_mass);
				meta->valid_frame_transform = true;
				valid_step_transform = true;
			}
		}
	}

	if (!valid_step_transform)
	{
		meta->valid_frame_transform = false;
		meta->valid_last_frame_transform = false;
	}
	else if (meta->valid_frame_transform && meta->valid_last_frame_transform)
	{
		real_matrix4x3 inverse_last_frame_transform;

		matrix4x3_inverse(&meta->last_frame_transform, &inverse_last_frame_transform);
		matrix4x3_multiply(&meta->frame_transform, &inverse_last_frame_transform, &meta->step_transform);

		normalize3d(&meta->step_transform.forward);
		normalize3d(&meta->step_transform.left);
		normalize3d(&meta->step_transform.up);

		{
			real up_forward_dot = dot_product3d(&meta->step_transform.up, &meta->step_transform.forward);
			real_vector3d component;

			scale_vector3d(&meta->step_transform.forward, up_forward_dot, &component);
			subtract_vectors3d(&meta->step_transform.up, &component, &meta->step_transform.up);
			normalize3d(&meta->step_transform.up);

			cross_product3d(&meta->step_transform.up, &meta->step_transform.forward, &meta->step_transform.left);
			normalize3d(&meta->step_transform.left);
		}
	}
}

bool object_move_in_early_mover_local_space(long moving_object_index, real_vector3d *local_space_velocity, real_vector3d *unswept_velocity, bool moving_object_can_use_early_mover_localized_physics)
{
	match_assert(THIS_FILE, 349, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 350, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 351, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));
	match_assert(THIS_FILE, 352, local_space_velocity!=NULL);
	match_assert(THIS_FILE, 353, unswept_velocity!=NULL);

	object_datum *moving_object = object_get(moving_object_index);
	bool result = false;

	if (moving_object->object.physics_flags.test(_object_in_local_physics_bit))
	{
		long early_mover_object_index = moving_object->object.local_physics_space_object_index;

		for (long early_mover_array_index = 0; early_mover_array_index < g_object_early_movers_globals->object_index_count; early_mover_array_index++)
		{
			if (g_object_early_movers_globals->object_indexes[early_mover_array_index] == early_mover_object_index)
			{
				s_object_early_movers_globals::s_meta *meta = &g_object_early_movers_globals->meta[early_mover_array_index];

				if (meta->valid_last_frame_transform && meta->valid_frame_transform && moving_object->object.parent_object_index == NONE)
				{
					object_datum *early_mover_object = object_get(early_mover_object_index);
					object_definition *early_mover_object_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, early_mover_object->definition_index);

					if (early_mover_object->object.havok_component_index != NONE)
					{
						c_havok_component *early_mover_havok_component = havok_component_get(early_mover_object->object.havok_component_index);
						long rigid_body_index = early_mover_havok_component->get_object_postion_controlling_rigid_body_index();

						if (rigid_body_index != NONE)
						{
							real_matrix4x3 world_matrix;

							object_get_world_matrix(moving_object_index, &world_matrix);

							if (moving_object_can_use_early_mover_localized_physics && early_mover_object_definition->object.flags.test(_object_early_mover_localized_physics_bit))
							{
								real_matrix4x3 transformed_world_matrix;
								real_vector3d last_frame_relative_position;
								real_vector3d last_frame_early_mover_point_velocity;

								matrix4x3_multiply(&meta->step_transform, &world_matrix, &transformed_world_matrix);

								vector_from_points3d(&meta->last_frame_center_of_mass, &world_matrix.position, &last_frame_relative_position);
								cross_product3d(&meta->last_frame_angular_velocity, &last_frame_relative_position, &last_frame_early_mover_point_velocity);
								add_vectors3d(&last_frame_early_mover_point_velocity, &meta->last_frame_linear_velocity, &last_frame_early_mover_point_velocity);
								subtract_vectors3d(&moving_object->object.translational_velocity, &last_frame_early_mover_point_velocity, &moving_object->object.translational_velocity);
								matrix4x3_transform_vector(&meta->step_transform, &moving_object->object.translational_velocity, &moving_object->object.translational_velocity);

								{
									real_vector3d frame_relative_position;

									vector_from_points3d(&meta->frame_center_of_mass, &transformed_world_matrix.position, &frame_relative_position);
									cross_product3d(&meta->frame_angular_velocity, &frame_relative_position, local_space_velocity);
									add_vectors3d(local_space_velocity, &meta->frame_linear_velocity, local_space_velocity);
								}

								object_set_position(moving_object_index, &transformed_world_matrix.position, &transformed_world_matrix.forward, &transformed_world_matrix.up, NULL);
								*unswept_velocity = moving_object->object.translational_velocity;
							}
							else
							{
								real_point3d new_position;
								real_vector3d sweep_velocity;

								matrix4x3_transform_point(&meta->step_transform, &world_matrix.position, &new_position);
								vector_from_points3d(&new_position, &world_matrix.position, &sweep_velocity);
								scale_vector3d(&sweep_velocity, (real)game_tick_rate(), &sweep_velocity);

								object_set_position(moving_object_index, &new_position, NULL, NULL, NULL);

								*unswept_velocity = moving_object->object.translational_velocity;
								add_vectors3d(&moving_object->object.translational_velocity, &sweep_velocity, &moving_object->object.translational_velocity);
								scale_vector3d(&sweep_velocity, -1.0f, local_space_velocity);
							}

							result = true;
						}
					}
				}
				break;
			}
		}
	}

	return result;
}

bool object_get_early_mover_local_space_velcotiy(long object_index, real_vector3d *local_space_velocity, bool localized_physics_early_movers_only)
{
	match_assert(THIS_FILE, 450, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 451, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 452, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));
	match_assert(THIS_FILE, 453, local_space_velocity!=NULL);

	long ultimate_object_index = object_get_ultimate_parent(object_index);
	object_datum *moving_object = object_get(ultimate_object_index);
	bool result = false;

	if (moving_object->object.physics_flags.test(_object_was_in_local_physics_bit) || moving_object->object.physics_flags.test(_object_in_local_physics_bit))
	{
		long early_mover_object_index = moving_object->object.local_physics_space_object_index;

		for (long early_mover_array_index = 0; early_mover_array_index < g_object_early_movers_globals->object_index_count; early_mover_array_index++)
		{
			if (g_object_early_movers_globals->object_indexes[early_mover_array_index] == early_mover_object_index)
			{
				s_object_early_movers_globals::s_meta *meta = &g_object_early_movers_globals->meta[early_mover_array_index];
				object_datum *early_mover_object = object_get(early_mover_object_index);
				object_definition const *early_mover_object_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, early_mover_object->definition_index);

				if (!localized_physics_early_movers_only || match_assert_return(THIS_FILE, 473, early_mover_object_definition)->object.flags.test(_object_early_mover_localized_physics_bit))
				{
					if (meta->valid_frame_transform)
					{
						real_vector3d frame_relative_position;
						real_point3d position;

						object_get_origin(object_index, &position);
						vector_from_points3d(&meta->frame_center_of_mass, &position, &frame_relative_position);
						cross_product3d(&meta->frame_angular_velocity, &frame_relative_position, local_space_velocity);
						add_vectors3d(local_space_velocity, &meta->frame_linear_velocity, local_space_velocity);
						result = true;
					}
				}
			}
		}
	}

	return result;
}

bool early_mover_local_space_velcotiy(long early_mover_object_index, real_vector3d *local_space_velocity, bool localized_physics_early_movers_only)
{
	match_assert(THIS_FILE, 500, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 501, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 502, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	bool result = false;

	if (early_mover_object_index != NONE)
	{
		for (long early_mover_array_index = 0; early_mover_array_index < g_object_early_movers_globals->object_index_count; early_mover_array_index++)
		{
			if (g_object_early_movers_globals->object_indexes[early_mover_array_index] == early_mover_object_index)
			{
				s_object_early_movers_globals::s_meta *meta = &g_object_early_movers_globals->meta[early_mover_array_index];

				*local_space_velocity = meta->frame_linear_velocity;
				result = true;
				break;
			}
		}
	}

	return result;
}

bool object_is_valid_early_mover(long early_mover_object_index, bool localized_phyiscs_early_movers_only)
{
	match_assert(THIS_FILE, 529, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 530, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 531, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	bool found = false;

	if (early_mover_object_index != NONE)
	{
		for (long early_mover_array_index = 0; early_mover_array_index < g_object_early_movers_globals->object_index_count; early_mover_array_index++)
		{
			if (g_object_early_movers_globals->object_indexes[early_mover_array_index] == early_mover_object_index)
			{
				object_datum *early_mover_object = object_get(early_mover_object_index);
				object_definition const *early_mover_object_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, early_mover_object->definition_index);

				if (!localized_phyiscs_early_movers_only || match_assert_return(THIS_FILE, 545, early_mover_object_definition)->object.flags.test(_object_early_mover_localized_physics_bit))
				{
					found = true;
				}
				break;
			}
		}
	}

	return found;
}
