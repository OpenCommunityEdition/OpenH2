/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "models/model_definitions.h"
#include "objects/crate_definitions.h"
#include "objects/crates.h"
#include "objects/objects.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "physics/physics_models.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\objects\\crates.cpp"

/* ---------- public code */

bool crate_new(long crate_index, object_placement_data *data, bool *out_of_memory)
{
	crate_datum *crate = crate_get(crate_index);
	s_physics_model_instance instance;
	bool success = false;

	crate->crate.flags.clear();

	if (data->definition_index != NONE)
	{
		crate_definition *definition = (crate_definition *)tag_get(CRATE_DEFINITION_TAG, data->definition_index);
		match_assert(THIS_FILE, 31, definition);

		if (TEST_BIT(definition->crate.flags, _crate_definition_does_not_block_aoe_bit))
		{
			crate->crate.flags.set(_crate_does_not_block_aoe_bit, true);
		}

		if (definition->object.model.index != NONE)
		{
			s_model_definition *model_def = model_definition_get(definition->object.model.index);

			if (model_def->physics_model.index != NONE)
			{
				s_physics_model_definition *physics_model_def = (s_physics_model_definition *)tag_get(PHYSICS_MODEL_DEFINITION_TAG, model_def->physics_model.index);
				long rigid_body_count = physics_model_def->rigid_bodies.count;
				long rigid_body_index;
				bool any_rigid_bodies_bigger_than_small = false;

				for (rigid_body_index = 0; rigid_body_index < rigid_body_count; rigid_body_index++)
				{
					s_physics_model_rigid_body *rigid_body = TAG_BLOCK_GET_ELEMENT(&physics_model_def->rigid_bodies, rigid_body_index, s_physics_model_rigid_body);

					if (rigid_body->rigid_body_size != _rigid_body_size_tiny && rigid_body->rigid_body_size != _rigid_body_size_small)
					{
						any_rigid_bodies_bigger_than_small = true;
					}
				}

				if (!any_rigid_bodies_bigger_than_small)
				{
					crate->crate.flags.set(_crate_does_not_block_aoe_bit, true);
				}
			}
		}
	}

	if (physics_model_instance_new(&instance, crate_index))
	{
		if (instance.physics_model->rigid_bodies.count > 0)
		{
			success = true;
		}
		else
		{
			error(_error_category_objects, _error_delayed, "Could not construct crate object.  There are no rigid bodies described in the physics model (%s)", object_describe(crate_index));
		}
	}
	else
	{
		error(_error_category_objects, _error_delayed, "Could not construct crate object.  Make sure you have a model and physics model linked up to the object definition for (%s)", object_describe(crate_index));
	}

	return success;
}

bool crate_update(long crate_index)
{
	crate_datum *crate = crate_get(crate_index);
	bool awake = false;

	if (crate->object.physics_flags.test(_object_has_havok_shape_phantoms_bit))
	{
		if (crate->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = havok_component_get(crate->object.havok_component_index);

			havok_component->update_phantoms(1.0f);
			awake = true;
		}
	}

	if (!crate->object.physics_flags.test(_object_at_rest_bit))
	{
		crate->object.last_motion_time = game_time_get();
		awake = true;
	}

	return awake;
}

bool crate_compute_function_value(long crate_index, string_id function, real *value, bool *active)
{
	bool result = false;
	crate_datum *crate = crate_get(crate_index);

	if (crate->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = havok_component_get(crate->object.havok_component_index);

		match_assert(THIS_FILE, 123, active!=NULL);

		if (havok_component->compute_function_value(function, value, active))
		{
			result = true;
		}
	}

	return result;
}
