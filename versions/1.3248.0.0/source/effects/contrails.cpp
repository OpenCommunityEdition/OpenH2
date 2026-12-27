#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "cache/cache_files.h"
#include "effects/contrail_definitions.h"
#include "effects/contrails.h"
#include "math/random_math.h"
#include "models/render_models.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "physics/point_physics.h"
#include "saved_games/game_state_allocation.h"
#include "scenario/scenario.h"
#include "tag_files/tag_group_tags.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\effects\\contrails.cpp"

/* ---------- prototypes */

void contrail_next_frame(contrail_datum *contrail);
short contrail_compute_new_point_count(long contrail_index, real dt);
void contrail_add_points(long contrail_index, short contrail_point_count, bool force);
void contrail_update_points(long contrail_index, real dt);
#ifdef DEBUG
static void contrail_verify(long contrail_index);
#else
#define contrail_verify(contrail_index) ((void)0)
#endif
void contrail_delete_points(long contrail_index);

/* ---------- globals */

s_data_array *contrail_point_data = NULL;
s_data_array *contrail_data = NULL;

/* ---------- public code */

void contrails_initialize(void)
{
	contrail_data = data_new("contrail", MAXIMUM_CONTRAILS_PER_MAP, sizeof(contrail_datum), 0, THIS_FILE, 39, g_gamestate_allocation);
	contrail_point_data = data_new("contrail point", MAXIMUM_CONTRAIL_POINTS_PER_MAP, sizeof(contrail_point_datum), 0, THIS_FILE, 40, g_gamestate_allocation);

	if (contrail_data && contrail_point_data)
	{
	}
	else
	{
		contrails_dispose();
		match_vassert(THIS_FILE, 50, false, "couldn't allocate contrail globals");
	}
}

void contrails_dispose(void)
{
	if (contrail_point_data)
	{
		contrail_point_data = NULL;
	}

	if (contrail_data)
	{
		contrail_data = NULL;
	}
}

void contrails_initialize_for_new_map(void)
{
	data_make_valid(contrail_data);
	data_make_valid(contrail_point_data);
}

void contrails_dispose_from_old_map(void)
{
	data_make_invalid(contrail_point_data);
	data_make_invalid(contrail_data);
}

void contrails_reset(void)
{
	c_data_iterator<contrail_datum> contrail_iterator;

	contrail_iterator.begin(contrail_data);

	while (contrail_iterator.next())
	{
		if (contrail_iterator.get_datum()->object_index != NONE)
		{
			contrail_delete_points(contrail_iterator.get_index());
		}
		else
		{
			contrail_delete(contrail_iterator.get_index());
		}
	}
}

void contrails_initialize_for_new_structure_bsp(void)
{
	long contrail_index;

	for (contrail_index = data_next_index(contrail_data, NONE); contrail_index != NONE; contrail_index = data_next_index(contrail_data, contrail_index))
	{
		contrail_datum *contrail = contrail_get(contrail_index);
		short instance_index;

		for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
		{
			long contrail_point_index = contrail->first_contrail_point_indices[instance_index];

			while (contrail_point_index != NONE)
			{
				contrail_point_datum *point = contrail_point_get(contrail_point_index);

				if (point->location.cluster_index != NONE)
				{
					scenario_location_from_point(&point->location, &point->position);
				}

				contrail_point_index = point->next_contrail_point_index;
			}
		}
	}
}

long contrail_new(long definition_index, long object_index, short attachment_index)
{
	long contrail_index = NONE;

	match_assert(THIS_FILE, 158, object_index!=NONE);
	match_assert(THIS_FILE, 159, definition_index!=NONE);

	if (definition_index != NONE)
	{
		contrail_definition const *contrail_definition = contrail_definition_get(definition_index);

		match_assert(THIS_FILE, 164, contrail_definition);

		if (contrail_definition->bitmap.index != NONE)
		{
			contrail_index = datum_new(contrail_data);

			if (contrail_index != NONE)
			{
				contrail_datum *contrail = contrail_get(contrail_index);
				object_datum const *object = object_get(object_index);
				object_definition const *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
				object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 175, object_definition)->object.attachments, attachment_index, object_attachment_definition);
				short instance_index;

				contrail->flags = 0;
				contrail->definition_index = definition_index;
				contrail->object_index = object_index;
				contrail->attachment_index = attachment_index;
				contrail->density_function_reference = attachment->primary_scale_function_reference;
				contrail->sequence_index = NONE;
				contrail_next_frame(contrail);
				contrail->texture_offset_u = 0.0f;
				contrail->texture_offset_v = 0.0f;

				for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
				{
					contrail->contrail_point_counts[instance_index] = 0;
					contrail->first_contrail_point_indices[instance_index] = NONE;
				}

				if (object_get_function_value(contrail->object_index, contrail->density_function_reference, &contrail->density))
				{
					SET_FLAG(contrail->flags, _contrail_active_bit, true);
					contrail_add_points(contrail_index, 1, true);
				}
			}
		}
	}

	return contrail_index;
}

void contrail_delete(long contrail_index)
{
	contrail_delete_points(contrail_index);
	datum_delete(contrail_data, contrail_index);
}

void contrails_update(real dt)
{
	long contrail_index;

	for (contrail_index = data_next_index(contrail_data, NONE); contrail_index != NONE; contrail_index = data_next_index(contrail_data, contrail_index))
	{
		contrail_datum *contrail = contrail_get(contrail_index);
		real contrail_dt = dt - contrail->expired_dt;

		contrail_verify(contrail_index);
		contrail->expired_dt = 0.0f;

		if (contrail->object_index != NONE)
		{
			bool active = object_get_function_value(contrail->object_index, contrail->density_function_reference, &contrail->density);

			if (active != TEST_FLAG(contrail->flags, _contrail_active_bit))
			{
				real density = contrail->density;

				contrail->density = 0.0f;
				contrail_add_points(contrail_index, 1, true);
				contrail->density = density;
			}

			SET_FLAG(contrail->flags, _contrail_active_bit, active);

			if (active)
			{
				contrail_add_points(contrail_index, contrail_compute_new_point_count(contrail_index, dt), true);
			}
		}

		if (contrail_dt > 0.0f)
		{
			contrail_definition const *contrail_definition = contrail_definition_get(contrail->definition_index);

			match_assert(THIS_FILE, 283, contrail_definition);

			if (contrail_definition->texture_animation_u > 0.0f || contrail_definition->texture_animation_v > 0.0f)
			{
				real remaining_dt = contrail_dt;
				real frame_period = 1.0f;

				if (contrail_definition->frames_per_second > 0.0f)
				{
					frame_period = 1.0f / contrail_scale_value(contrail->density, contrail_definition->frames_per_second, contrail_definition->scale_flags, _contrail_animation_rate_scales_bit);
				}
				else
				{
					contrail->frame_time += remaining_dt;
					remaining_dt = 0.0f;
				}

				while (remaining_dt > 0.0f)
				{
					real frame_span = frame_period - contrail->frame_time;

					if (frame_span <= remaining_dt)
					{
						contrail_next_frame(contrail);
						remaining_dt -= frame_span;
					}
					else
					{
						contrail->frame_time += remaining_dt;
						remaining_dt = 0.0f;
					}
				}

				contrail->texture_offset_u -= contrail_scale_value(contrail->density, contrail_definition->texture_animation_u, contrail_definition->scale_flags, _contrail_texture_animation_u_bit) * contrail_dt;
				contrail->texture_offset_v += contrail_scale_value(contrail->density, contrail_definition->texture_animation_v, contrail_definition->scale_flags, _contrail_texture_animation_v_bit) * contrail_dt;
			}

			contrail_update_points(contrail_index, dt);

			short instance_index;

			for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
			{
				match_assert(THIS_FILE, 331, ((contrail->contrail_point_counts[instance_index])>0) == (contrail->first_contrail_point_indices[instance_index]!=NONE));

				if (contrail->first_contrail_point_indices[instance_index] != NONE)
				{
					break;
				}
			}

			contrail_verify(contrail_index);

			if (instance_index == MAXIMUM_INSTANCES_PER_CONTRAIL && contrail->object_index == NONE)
			{
				contrail_delete(contrail_index);
			}
		}
	}
}

/* ---------- private code */

__declspec(noinline) short contrail_compute_new_point_count(long contrail_index, real dt)
{
	contrail_datum *contrail = contrail_get(contrail_index);
	contrail_definition const *contrail_definition = contrail_definition_get(contrail->definition_index);

	match_assert(THIS_FILE, 406, contrail_definition);

	short new_point_count = 0;
	real time_between_points = 1.0f / contrail_scale_value(contrail->density, contrail_definition->point_generation_rate, contrail_definition->scale_flags, _contrail_point_generation_rate_bit);

	while (dt != 0.0f)
	{
		if (contrail->time_until_point <= dt)
		{
			dt -= contrail->time_until_point;
			contrail->time_until_point = time_between_points;
			new_point_count++;
		}
		else
		{
			contrail->time_until_point -= dt;
			dt = 0.0f;
		}
	}

	return new_point_count;
}

#ifdef DEBUG
static void contrail_verify(long contrail_index)
{
}
#endif

void contrail_delete_points(long contrail_index)
{
	contrail_datum *contrail = contrail_get(contrail_index);
	short instance_index;

	for (instance_index = 0; instance_index < MAXIMUM_INSTANCES_PER_CONTRAIL; instance_index++)
	{
		long contrail_point_index = contrail->first_contrail_point_indices[instance_index];

		while (contrail_point_index != NONE)
		{
			long next_contrail_point_index = contrail_point_get(contrail_point_index)->next_contrail_point_index;

			datum_delete(contrail_point_data, contrail_point_index);
			contrail_point_index = next_contrail_point_index;
		}

		contrail->contrail_point_counts[instance_index] = 0;
		contrail->first_contrail_point_indices[instance_index] = NONE;
	}
}

void contrails_dispose_from_old_structure_bsp(void)
{
}
