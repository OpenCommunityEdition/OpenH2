/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\visibility\\visibility_collection_filters.cpp"

/* ---------- public code */

void c_visibility_collection::postprocess_filter_isolate_shadowing_object(long object_index, bool self_shadows, long shadow_receiving_object_types)
{
	if (object_index != NONE)
	{
		object_datum const *object = object_get(object_index);
		struct object_definition const *object_definition = (struct object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

		if (object_definition->object.model.index != NONE)
		{
			short not_shadow_casting_mask = ~FLAG(_visible_item_shadow_casting_bit);
			short not_lit_mask = ~FLAG(_visible_item_lit_bit);

			for (long index = 0; index < m_objects->get_count(); index++)
			{
				if (m_objects->get_item((short)index) == object_index)
				{
					s_model_definition const *model = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
					short flags = model->render_model.index != NONE ? m_objects->get_flags((short)index) : 0;

					if (!self_shadows)
					{
						flags &= not_lit_mask;
					}
					m_objects->set_flags((short)index, flags);
				}
				else
				{
					long item_flags = m_objects->get_flags((short)index) & not_shadow_casting_mask;
					long item_index = m_objects->get_item((short)index);
					object_datum const *object = object_get(item_index);
					long render_model_index = NONE;
					long collision_model_index = NONE;
					bool is_prt_and_lightmapped = object_is_prt_and_lightmapped(item_index, &render_model_index, &collision_model_index);

					if (!(FLAG(object->object.object_identifier.get_type()) & shadow_receiving_object_types) && !is_prt_and_lightmapped)
					{
						item_flags &= not_lit_mask;
					}
					m_objects->set_flags((short)index, (short)item_flags);
				}
			}

			for (long index = 0; index < m_clusters->get_count(); index++)
			{
				short flags = m_clusters->get_flags((short)index) & not_shadow_casting_mask;

				m_clusters->set_flags((short)index, flags);
			}

			for (long index = 0; index < m_instanced_geometries->get_count(); index++)
			{
				short flags = m_instanced_geometries->get_flags((short)index) & not_shadow_casting_mask;

				m_instanced_geometries->set_flags((short)index, flags);
			}
		}
		else
		{
			m_clusters->clear_collection();
		}
	}
}

void c_visibility_collection::postprocess_filter_overwrite_index_lists(long *cluster_indices, long cluster_count, long *light_indices, long light_count, long *object_indices, long object_count, long *instance_indices, long instance_count, bool append)
{
	long index;
	long total_count;

	if (cluster_count > 0)
	{
		match_assert(THIS_FILE, 130, false);
		match_assert(THIS_FILE, 131, cluster_indices);
	}

	if (light_count > 0)
	{
		match_assert(THIS_FILE, 137, light_indices);

		total_count = append ? m_lights->get_count() + light_count : light_count;
		if (total_count > m_maximums.k_collection_maximum_lights)
		{
			total_count -= total_count - m_maximums.k_collection_maximum_lights;
		}
		match_assert(THIS_FILE, 146, total_count>0);

		if (!append)
		{
			m_lights->clear_collection();
		}
		for (index = 0; index < light_count; index++)
		{
			m_lights->add_to_collection(light_indices[index], 0, NULL, NONE);
		}
	}

	if (object_count > 0)
	{
		match_assert(THIS_FILE, 161, object_indices);

		total_count = append ? m_objects->get_count() + object_count : object_count;
		if (total_count > m_maximums.k_collection_maximum_objects)
		{
			total_count -= total_count - m_maximums.k_collection_maximum_objects;
		}
		match_assert(THIS_FILE, 170, total_count>0);

		if (!append)
		{
			m_objects->clear_collection();
		}
		for (index = 0; index < object_count; index++)
		{
			m_objects->add_to_collection(object_indices[index], 0, NULL, NONE);
		}
	}

	if (instance_count > 0)
	{
		match_assert(THIS_FILE, 187, false);
		match_assert(THIS_FILE, 188, instance_indices);
	}

	m_clusters->clear_collection();
	m_instanced_geometries->clear_collection();
}

bool c_visibility_collection::postprocess_filter_force_lit_and_shadow_casting(bool lit, bool shadow_casting, bool objects, bool clusters, bool instances, long item)
{
	bool result = false;

	if (clusters)
	{
		for (long index = 0; index < m_clusters->get_count(); index++)
		{
			if (item == NONE || item == m_clusters->get_item((short)index))
			{
				short flags = m_clusters->get_flags((short)index);

				flags = shadow_casting ? flags | FLAG(_visible_item_shadow_casting_bit) : flags & ~FLAG(_visible_item_shadow_casting_bit);
				flags = lit ? flags | FLAG(_visible_item_lit_bit) : flags & ~FLAG(_visible_item_lit_bit);
				m_clusters->set_flags((short)index, flags);
			}
		}
		result = true;
	}

	if (objects)
	{
		for (long index = 0; index < m_objects->get_count(); index++)
		{
			if (item == NONE || item == m_objects->get_item((short)index))
			{
				short flags = m_objects->get_flags((short)index);

				flags = shadow_casting ? flags | FLAG(_visible_item_shadow_casting_bit) : flags & ~FLAG(_visible_item_shadow_casting_bit);
				flags = lit ? flags | FLAG(_visible_item_lit_bit) : flags & ~FLAG(_visible_item_lit_bit);
				m_objects->set_flags((short)index, flags);
			}
		}
		result = true;
	}

	if (instances)
	{
		for (long index = 0; index < m_instanced_geometries->get_count(); index++)
		{
			if (item == NONE || item == m_instanced_geometries->get_item((short)index))
			{
				short flags = m_instanced_geometries->get_flags((short)index);

				flags = shadow_casting ? flags | FLAG(_visible_item_shadow_casting_bit) : flags & ~FLAG(_visible_item_shadow_casting_bit);
				flags = lit ? flags | FLAG(_visible_item_lit_bit) : flags & ~FLAG(_visible_item_lit_bit);
				m_instanced_geometries->set_flags((short)index, flags);
			}
		}
		result = true;
	}

	return result;
}
