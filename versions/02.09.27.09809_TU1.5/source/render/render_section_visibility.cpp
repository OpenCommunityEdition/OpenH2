/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_windows.h"
#include "cseries/profile.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "objects/objects.h"
#include "physics/breakable_surfaces.h"
#include "physics/havok_utilities.h"
#include "rasterizer/rasterizer_debug.h"
#include "rasterizer/rasterizer_memory.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "render/render_debug.h"
#include "render/render_first_person.h"
#include "render/render_section_visibility.h"
#include "render/render_submit.h"
#include "render/render_visible_geometry.h"
#include "render/shader_extern_info.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_projections_and_volumes.h"

#include <stdio.h>
#ifdef OPENH2_NATIVE
/* port: report invalid section data through the native shell. */
#include <stdexcept>
#endif

#include <hkbase/hkBase.h>
#include <hkcollide2/hkCollide2.h>
#include <hkcollide2/algorithms/mopp/code/hkMoppCode.h>
#include <hkcollide2/algorithms/mopp/machine/hkMoppMachine.h>
#include <hkmath2/basetypes/hkSphere.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\render\\render_section_visibility.cpp"

enum
{
	k_visibility_frustum_plane_count = 6
};

/* ---------- prototypes */

static void render_section_visibility_debug_draw_subparts(long array_index);
static void render_section_visibility_compute_section_subparts_frustums(short array_index, short region_cluster_index);
static void render_section_visibility_compute_section_subparts_sphere(short array_index, real_point3d const *sphere_center, real sphere_radius);
static void convert_subpart_keys_to_subparts(long array_index, bool optimized, hkArray<hkShapeKey> &hits, hkArray<hkShapeKey> &partial_hits);
static void convert_part_keys_to_subparts(long array_index, bool optimized, hkArray<hkShapeKey> &hits, hkArray<hkShapeKey> &partial_hits);

/* ---------- globals */

bool visibility_debug_allow_part_mopp = true;

static profile_section havok_visibility_frustum_section = { "havok_visibility_frustum", NONE, true };
static profile_section havok_visibility_sphere_section = { "havok_visibility_sphere", NONE, true };

/* ---------- code */

void render_section_visibility_compute(void)
{
	c_visibility_collection *collection = render_visible_geometry_get_visibility_collection_private();
	e_collection_type type = collection->get_collection_type();
	long section_count = render_visible_geometry_get_section_count_private(type);
	word section_start_index = type == _visibility_collection_type_camera ? 0 : render_visible_geometry_get_light_section_start_private();

	for (word section_index = section_start_index; section_index < section_count; section_index++)
	{
		s_render_visible_section *render_visible_section = render_visible_geometry_get_section(section_index);

		if (!TEST_BIT(render_visible_section->flags, _render_visible_section_visible_bit)
			&& TEST_BIT(render_visible_section->flags, _render_visible_section_has_subpart_visibilty_bit))
		{
			match_assert(THIS_FILE, 86, render_visible_section->visibility_region_cluster_memory!=NONE);

			if (collection->get_collection_shape() == _visibility_collection_shape_sphere)
			{
				real_point3d collection_center = *collection->get_center();

				if (render_visible_section->world_transform)
				{
					matrix4x3_inverse_transform_point(render_visible_section->world_transform, &collection_center, &collection_center);
				}

				render_section_visibility_compute_section_subparts_sphere(section_index, &collection_center, collection->get_radius());
			}
			else if (TEST_BIT(render_visible_section->flags, _render_visible_section_has_region_cluster_memory_bit))
			{
				c_bit_vector_iterator iterator;
				long region_cluster_index;
				unsigned long *region_cluster_bitvector = render_visible_geometry_region_cluster_bitvector_get_private(section_index);

				iterator.begin(region_cluster_bitvector, MAXIMUM_CLUSTERS_PER_VISIBILITY_REGION);

				while (iterator.next_index(&region_cluster_index))
				{
					render_section_visibility_compute_section_subparts_frustums(section_index, (short)region_cluster_index);
				}
			}
			else
			{
				render_section_visibility_compute_section_subparts_frustums(section_index, render_visible_section->visibility_region_cluster_memory);
			}

			if (TEST_BIT(collection->get_flags(), _visibility_collection_render_debug_bit))
			{
				render_section_visibility_debug_draw_subparts(section_index);
			}
		}
	}
}

static void render_section_visibility_debug_draw_subparts(long array_index)
{
	real_matrix4x3 temp;
	s_render_visible_section *render_visible_section = render_visible_geometry_get_section((short)array_index);
	geometry_section *geometry_section = render_visible_geometry_get_geometry_section((short)array_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
	geometry_compression_info *geometry_compression = NULL;

	if (render_visible_section->geometry_index != NONE)
	{
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_visible_section->geometry_index);

		geometry_compression = TAG_BLOCK_GET_ELEMENT(&render_model->compression_info, 0, geometry_compression_info);
	}

	match_assert(THIS_FILE, 147, render_visible_section->subpart_visible_bitvector);

	for (long subpart_index = 0; subpart_index < geometry_section->subparts.count; subpart_index++)
	{
		if (BIT_VECTOR_TEST_FLAG(render_visible_section->subpart_visible_bitvector, subpart_index))
		{
			geometry_subpart *subpart = TAG_BLOCK_GET_ELEMENT(&geometry_section->subparts, subpart_index, geometry_subpart);

			for (long triangle_index = 0; triangle_index < subpart->indices_length / 3; triangle_index++)
			{
				real_point3d triangle[3];

				for (long point_index = 0; point_index < 3; point_index++)
				{
					long index_index = subpart->indices_start_index + 3 * triangle_index + point_index;
					word *indices = TAG_BLOCK_GET_ELEMENT(&geometry_section->indices, 0, word);

					match_assert(THIS_FILE, 163, index_index>=0 && index_index<geometry_section->indices.count);

					long vertex_index = indices[index_index];

					rasterizer_get_geometry_section_vertex(geometry_section, geometry_compression, vertex_index, &triangle[point_index], NULL);
				}

				match_assert(THIS_FILE, 169, k_number_of_global_colors>=17);

				long col_index = ((unsigned long)geometry_section + subpart_index) % 14 + 3;

				match_assert(THIS_FILE, 171, col_index>=3 && col_index<=17);

				real_argb_color const *col = &global_real_argb_color_table[col_index];

				if (subpart->visibility_bounds_index != UNSIGNED_SHORT_MAX && render_visible_section->geometry_index != NONE)
				{
					geometry_visibility_bounds *visibility = TAG_BLOCK_GET_ELEMENT(&geometry_section->visibility_bounds, subpart->visibility_bounds_index, geometry_visibility_bounds);
					long object_index = render_visible_section->extern_info->context;
					long node_count = 0;

					match_assert(THIS_FILE, 181, object_index != NONE);

					render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_visible_section->geometry_index);
					render_model_node *node_definition = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, visibility->node_index, render_model_node);
					real_matrix4x3 *default_inverse_matrix = &node_definition->default_inverse_matrix;

					if (object_index)
					{
						real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_count);

						match_assert(THIS_FILE, 189, node_count!= 0 || visibility->node_index== NONE);

						if (node_count > 0 && visibility->node_index != NONE)
						{
							matrix4x3_multiply(&node_matrices[visibility->node_index], default_inverse_matrix, &temp);
							matrix4x3_transform_point(&temp, &triangle[0], &triangle[0]);
							matrix4x3_transform_point(&temp, &triangle[1], &triangle[1]);
							matrix4x3_transform_point(&temp, &triangle[2], &triangle[2]);
						}
					}
				}

				render_debug_triangle_outline(true, &triangle[0], &triangle[1], &triangle[2], col);
			}
		}
	}
}

geometry_section_info *render_visible_geometry_get_geometry_section_info(short array_index, bool instanced_geometry)
{
	s_render_visible_section *render_visible_section = render_visible_geometry_get_section(array_index);
	geometry_section_info *result;

	if (render_visible_section->geometry_index != NONE)
	{
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_visible_section->geometry_index);
		render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, render_visible_section->section_index, render_model_section);

		result = &section->section_info;
	}
	else
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();

		if (!instanced_geometry)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, render_visible_section->section_index, structure_cluster);

			result = &cluster->section_info;
		}
		else
		{
			structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, render_visible_section->lightmap_instance_index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

			result = &definition->section_info;
		}
	}

	return result;
}

geometry_section *render_visible_geometry_get_geometry_section(short array_index, bool instanced_geometry, bool load)
{
	s_render_visible_section *render_visible_section = render_visible_geometry_get_section(array_index);
	geometry_section *geometry_section = NULL;

	if (render_visible_section->geometry_index != NONE)
	{
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_visible_section->geometry_index);
		render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, render_visible_section->section_index, render_model_section);

		if (!load || geometry_cache_block_load(&section->block_info))
		{
			render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data);

			geometry_section = &section_data->section;
		}
	}
	else
	{
		structure_bsp *structure_bsp = global_structure_bsp_get();

		if (!instanced_geometry)
		{
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, render_visible_section->section_index, structure_cluster);

			if (!load || geometry_cache_block_load(&cluster->block_info))
			{
				structure_cluster_data *cluster_data = TAG_BLOCK_GET_ELEMENT(&cluster->cluster_data, 0, structure_cluster_data);

				geometry_section = &cluster_data->section;
			}
		}
		else
		{
			structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_instances, render_visible_section->lightmap_instance_index, structure_instanced_geometry_instance);
			structure_instanced_geometry_definition *definition = TAG_BLOCK_GET_ELEMENT(&structure_bsp->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

			if (!load || geometry_cache_block_load(&definition->block_info))
			{
				structure_cluster_data *render_data = TAG_BLOCK_GET_ELEMENT(&definition->render_data, 0, structure_cluster_data);

				geometry_section = &render_data->section;
			}
		}
	}

	return geometry_section;
}

void render_section_visibility_create_section_render_primitives(e_collection_type collection_type, long section_flags, long model_group_index)
{
	long section_count = render_visible_geometry_get_section_count_private(collection_type);
	long section_start_index = collection_type == _visibility_collection_type_camera ? 0 : render_visible_geometry_get_light_section_start_private();

	match_assert(THIS_FILE, 302, model_group_index>=0 && model_group_index<=k_render_visible_section_model_group_none);

	for (long array_index = section_start_index; array_index < section_count; array_index++)
	{
		s_render_visible_section *render_visible_section = render_visible_geometry_get_section((short)array_index);

		if (TEST_BIT(render_visible_section->flags, _render_visible_section_first_person_bit))
		{
			if (collection_type == _visibility_collection_type_camera)
			{
				c_first_person_model_renderer::add_visible_section((short)array_index);
			}
			else
			{
				c_first_person_model_renderer::add_lit_section(render_visible_section);
			}
		}
		else if (TEST_MASK(render_visible_section->flags, section_flags)
			&& render_visible_section->model_group_index == model_group_index
			&& TEST_BIT(render_visible_section->flags, _render_visible_section_visible_bit)
			&& render_visible_section->alpha > 0)
		{
			byte pixels_div_4 = render_visible_geometry_get_section_screen_pixels_div_4_private(array_index);
			long region_index = render_visible_section->region_index;
			long section_effect_shader_index = render_visible_geometry_get_section_effect_private((short)array_index);
			geometry_section *geometry_section = render_visible_geometry_get_geometry_section((short)array_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);

			if (geometry_section)
			{
				for (long part_index = 0; part_index < geometry_section->parts.count; part_index++)
				{
					render_part_info info;

					if (debug_visible_section_info)
					{
						char text[256];

						sprintf(text, "created prim for array_index %d, model %d, sec %d, part %d", array_index, render_visible_section->geometry_index, render_visible_section->section_index, part_index);
						display_debug_string(text);
					}

					if (render_visible_geometry_get_geometry_section_part_info((short)array_index, (short)part_index, (short)region_index, &info)
						&& render_visible_geometry_part_is_visible(array_index, part_index, render_visible_section->subpart_visible_bitvector))
					{
						long shader_index = info.shader_index;

						if (section_effect_shader_index != NONE)
						{
							shader_index = section_effect_shader_index;
						}

						if (shader_index != NONE)
						{
							render_create_section_part_render_primitive(collection_type, array_index, part_index, pixels_div_4, &info, shader_index, model_group_index != k_render_visible_section_model_group_none, UNSIGNED_LONG_MAX, 0);
						}
					}
				}
			}
		}
	}
}

void render_section_visibility_create_group_render_primitives(e_collection_type collection_type, long section_flags, long model_group_index, unsigned long layer_mask, unsigned long additional_layers, unsigned long camouflaged_layer_mask, unsigned long camouflaged_additional_layers, bool use_section_effect)
{
	long section_count = render_visible_geometry_get_section_count_private(collection_type);
	long section_start_index = collection_type == _visibility_collection_type_camera ? 0 : render_visible_geometry_get_light_section_start_private();

	match_assert(THIS_FILE, 394, model_group_index>=0 && model_group_index<=k_render_visible_section_model_group_none);

	for (long array_index = section_start_index; array_index < section_count; array_index++)
	{
		s_render_visible_section *render_visible_section = render_visible_geometry_get_section((short)array_index);

		if (TEST_MASK(render_visible_section->flags, section_flags)
			&& render_visible_section->model_group_index == model_group_index
			&& TEST_BIT(render_visible_section->flags, _render_visible_section_visible_bit)
			&& render_visible_section->alpha > 0)
		{
			byte pixels_div_4 = render_visible_geometry_get_section_screen_pixels_div_4_private(array_index);
			long region_index = render_visible_section->region_index;
			long section_effect_shader_index = render_visible_geometry_get_section_effect_private((short)array_index);
			geometry_section *geometry_section = render_visible_geometry_get_geometry_section((short)array_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);

			if (geometry_section)
			{
				if (render_visible_section->extern_info->active_camo_amount == UNSIGNED_CHAR_MAX)
				{
					layer_mask = camouflaged_layer_mask;
					additional_layers = camouflaged_additional_layers;
				}

				for (long part_index = 0; part_index < geometry_section->parts.count; part_index++)
				{
					render_part_info info;

					if (render_visible_geometry_get_geometry_section_part_info((short)array_index, (short)part_index, (short)region_index, &info))
					{
						render_create_section_part_render_primitive(collection_type, array_index, part_index, pixels_div_4, &info,
							!use_section_effect && !TEST_BIT(render_visible_section->flags, _render_visible_section_sort_as_transparent_bit) ? NONE : section_effect_shader_index,
							model_group_index != k_render_visible_section_model_group_none, layer_mask, additional_layers);
					}
				}
			}
		}
	}
}

static void render_section_visibility_compute_section_subparts_frustums(short array_index, short region_cluster_index)
{
	s_render_visible_section *render_visible_section = render_visible_geometry_get_section(array_index);
	geometry_section *geometry_section = render_visible_geometry_get_geometry_section(array_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
	c_visibility_collection *collection = render_visible_geometry_get_visibility_collection_private();
	s_visibility_region const *region = collection->get_region();

	match_assert(THIS_FILE, 461, region_cluster_index>=0 && region_cluster_index<region->cluster_count);

	visibility_cluster const *cluster = visibility_region_get_cluster(region, region_cluster_index);

	if (geometry_section_has_subpart_mopp(geometry_section))
	{
		bool use_part_mopp = render_section_visibility_get_collection()->get_collection_type() == _visibility_collection_type_camera
			&& TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit)
			&& geometry_section_has_part_mopp(geometry_section);
		bool optimized = geometry_section->mopp_reorder_table.count != 0;
		hkMoppCode *code;

		use_part_mopp &= visibility_debug_allow_part_mopp;

		if (!use_part_mopp)
		{
			code = mopp_code_data_get_mopp_code(&geometry_section->visibility_mopp_code, 0);
		}
		else
		{
			code = mopp_code_data_get_mopp_code(&geometry_section->visibility_mopp_code, 0);

			long part_mopp_offset = align_address(code->getSize(), 4);

			code = mopp_code_data_get_mopp_code(&geometry_section->visibility_mopp_code, part_mopp_offset);
		}

		match_assert(THIS_FILE, 490, code->getReferenceCount()==1);

		hkInplaceArray<hkShapeKey, 1024> hits;
		hkInplaceArray<hkShapeKey, 1024> partial_hits;
		hkInplaceArray<hkShapeKey, 2048> all_hits;
		hkInplaceArray<hkShapeKey, 2048> all_partial_hits;
		hkMoppPlanesQueryInput query_input;

		query_input.m_numPlanes = k_visibility_frustum_plane_count;

		hkVector4 planes[k_visibility_frustum_plane_count];

		query_input.m_planes = planes;

		hits.clear();
		partial_hits.clear();
		all_hits.clear();
		all_partial_hits.clear();

		for (long projection_index = 0; projection_index < region->projection_count; projection_index++)
		{
			for (long volume_index = 0; volume_index < cluster->volume_counts[projection_index]; volume_index++)
			{
				visibility_volume const *volume = visibility_region_get_cluster_volume(region, cluster, projection_index, volume_index);

				for (long plane_index = 0; plane_index < k_visibility_frustum_plane_count; plane_index++)
				{
					real_plane3d plane = volume->world_planes[plane_index];

					if (render_visible_section->world_transform)
					{
						matrix4x3_inverse_transform_plane(render_visible_section->world_transform, &plane, &plane);
					}

					planes[plane_index].set(plane.n.i, plane.n.j, plane.n.k, -plane.d);
				}

				profile_enter(havok_visibility_frustum_section);

				if (!optimized)
				{
					hkMoppUsingFloatAabbVirtualMachine_queryPlanes(code, query_input, &partial_hits, &hits);
				}
				else
				{
					hkMoppUsingFloatAabbVirtualMachine_queryPlanesOptimized(code, query_input, &partial_hits, &hits);
				}

				profile_exit(havok_visibility_frustum_section);
			}

			if (!use_part_mopp)
			{
				convert_subpart_keys_to_subparts(array_index, optimized, hits, partial_hits);
			}
			else
			{
				convert_part_keys_to_subparts(array_index, optimized, hits, partial_hits);
			}
		}
	}
	else
	{
		real_matrix4x3 matrices[MAXIMUM_NODES_PER_MODEL];
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_visible_section->geometry_index);
		unsigned long *subpart_visibility_bitvector = render_visible_section->subpart_visible_bitvector;
		long object_index = render_visible_section->extern_info->context;
		long node_count;

		match_assert(THIS_FILE, 556, subpart_visibility_bitvector);
		match_assert(THIS_FILE, 557, object_index != NONE);

		real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_count);

		match_assert(THIS_FILE, 560, node_count==render_model->nodes.count);

		for (long node_index = 0; node_index < node_count; node_index++)
		{
			render_model_node *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

			matrix4x3_multiply(&node_matrices[node_index], &node->default_inverse_matrix, &matrices[node_index]);
		}

		for (long subpart_index = 0; subpart_index < geometry_section->subparts.count; subpart_index++)
		{
			if (!BIT_VECTOR_TEST_FLAG(subpart_visibility_bitvector, subpart_index))
			{
				geometry_subpart *subpart = TAG_BLOCK_GET_ELEMENT(&geometry_section->subparts, subpart_index, geometry_subpart);
				geometry_visibility_bounds *visibility = TAG_BLOCK_GET_ELEMENT(&geometry_section->visibility_bounds, subpart->visibility_bounds_index, geometry_visibility_bounds);
				real_point3d center;
				bool fully_contained = false;

				match_assert(THIS_FILE, 582, visibility->node_index>=0 && visibility->node_index<node_count);

				matrix4x3_transform_point(&matrices[visibility->node_index], &visibility->position, &center);

				if (visibility_region_test_sphere(region, region_cluster_index, &center, visibility->radius, &fully_contained))
				{
					SET_BIT(render_visible_section->flags, _render_visible_section_visible_bit, true);
					BIT_VECTOR_SET_FLAG(subpart_visibility_bitvector, subpart_index, true);
				}
			}
		}
	}
}

static void render_section_visibility_compute_section_subparts_sphere(short array_index, real_point3d const *sphere_center, real sphere_radius)
{
	s_render_visible_section *render_visible_section = render_visible_geometry_get_section(array_index);
	geometry_section *geometry_section = render_visible_geometry_get_geometry_section(array_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
	real_point3d local_center = *sphere_center;

	if (geometry_section)
	{
		match_assert(THIS_FILE, 619, sphere_center);

		if (geometry_section_has_subpart_mopp(geometry_section))
		{
			bool optimized = geometry_section->mopp_reorder_table.count != 0;
			hkInplaceArray<hkShapeKey, 512> hits;
			hkInplaceArray<hkShapeKey, 512> partial_hits;
			hkMoppCode *code = mopp_code_data_get_mopp_code(&geometry_section->visibility_mopp_code, 0);
			hkVector4 position;
			hkSphere sphere;

			match_assert(THIS_FILE, 625, code->getReferenceCount()==1);

			position.set(sphere_center->x, sphere_center->y, sphere_center->z, 0.0f);
			sphere.setPosition(position);
			sphere.setRadius(sphere_radius);

			profile_enter(havok_visibility_sphere_section);

			if (!optimized)
			{
				hkMoppUsingFloatAabbVirtualMachine_querySphere(code, sphere, &partial_hits, &hits);
			}
			else
			{
				hkMoppUsingFloatAabbVirtualMachine_querySphereOptimized(code, sphere, &partial_hits, &hits);
			}

			profile_exit(havok_visibility_sphere_section);

			convert_subpart_keys_to_subparts(array_index, optimized, hits, partial_hits);
		}
		else
		{
			unsigned long *subpart_visibility_bitvector = render_visible_section->subpart_visible_bitvector;

			match_assert(THIS_FILE, 649, subpart_visibility_bitvector);

			long last_node_index = NONE;

			for (long subpart_index = 0; subpart_index < geometry_section->subparts.count; subpart_index++)
			{
				if (!BIT_VECTOR_TEST_FLAG(subpart_visibility_bitvector, subpart_index))
				{
					bool visible = true;
					geometry_subpart *subpart = TAG_BLOCK_GET_ELEMENT(&geometry_section->subparts, subpart_index, geometry_subpart);

					if (subpart->visibility_bounds_index != UNSIGNED_SHORT_MAX)
					{
						geometry_visibility_bounds *visibility = TAG_BLOCK_GET_ELEMENT(&geometry_section->visibility_bounds, subpart->visibility_bounds_index, geometry_visibility_bounds);
						real_point3d center = visibility->position;

						if (render_visible_section->geometry_index != NONE)
						{
							long object_index = render_visible_section->extern_info->context;

							match_assert(THIS_FILE, 669, object_index != NONE);

							if (object_index != NONE && visibility->node_index != NONE && visibility->node_index != last_node_index)
							{
								long node_count = 0;
								real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_count);

								match_assert(THIS_FILE, 678, node_count!= 0);

								if (node_count)
								{
									render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_visible_section->geometry_index);
									render_model_node *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, visibility->node_index, render_model_node);
									real_matrix4x3 *inverse_matrix = &node->default_inverse_matrix;
									real_matrix4x3 matrix;

									matrix4x3_multiply(&node_matrices[visibility->node_index], inverse_matrix, &matrix);
									matrix4x3_inverse_transform_point(&matrix, sphere_center, &local_center);
									last_node_index = visibility->node_index;
								}
							}
						}

						visible = point_in_sphere(&center, &local_center, visibility->radius + sphere_radius);
					}

					if (visible)
					{
						SET_BIT(render_visible_section->flags, _render_visible_section_visible_bit, true);
						BIT_VECTOR_SET_FLAG(subpart_visibility_bitvector, subpart_index, true);
					}
				}
			}
		}
	}
}

#ifdef OPENH2_NATIVE
/* port: check a whole query before publishing any part of its visibility. */
static void check_visibility_keys(short array_index, geometry_section *section, bool parts, bool optimized,
	hkArray<hkShapeKey> &hits, hkArray<hkShapeKey> &partial_hits)
{
	s_render_visible_section *visible = render_visible_geometry_get_section(array_index);
	geometry_section_info *info = render_visible_geometry_get_geometry_section_info(array_index,
		TEST_BIT(visible->flags, _render_visible_section_instanced_geometry_bit));
	long subpart_count = section->subparts.count;
	long count = parts ? section->parts.count : subpart_count;
	if (hits.getSize() < 0 || partial_hits.getSize() < 0 || !visible->subpart_visible_bitvector ||
		subpart_count < 0 || subpart_count > info->total_subpart_count ||
		count < 0 || count > SHORT_MAX || (parts && count && !section->parts.address))
		throw std::runtime_error("Invalid section visibility");

	if (optimized && (hits.getSize() % 2 || !section->mopp_reorder_table.address ||
		section->mopp_reorder_table.count < 2 * (parts ? subpart_count + count : count)))
		throw std::runtime_error("Invalid visibility table");

	auto check_index = [=](unsigned long index)
	{
		if (index >= (unsigned long)count)
			throw std::runtime_error("Invalid visibility index");
		if (parts)
		{
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(&section->parts, index, geometry_part);
			if (part->subpart_count < 0 || (part->subpart_count && (part->first_subpart_index < 0 ||
				part->subpart_count > subpart_count - part->first_subpart_index)))
				throw std::runtime_error("Invalid visible part");
		}
	};

	for (long i = 0; i < partial_hits.getSize(); i++)
		check_index(partial_hits[i]);
	for (long i = 0; i < hits.getSize(); i += optimized ? 2 : 1)
	{
		if (!optimized)
		{
			check_index(hits[i]);
			continue;
		}

		if (hits[i] >= (unsigned long)count || hits[i + 1] >= (unsigned long)count)
			throw std::runtime_error("Invalid visibility key");
		auto reorder = parts ? geometry_section_get_mopp_part_reorder_element : geometry_section_get_mopp_subpart_reorder_element;
		auto order = parts ? geometry_section_get_mopp_part_order_element : geometry_section_get_mopp_subpart_order_element;
		long first = *reorder(section, (short)hits[i]);
		long last = *reorder(section, (short)hits[i + 1]);
		if (first > last || last >= count)
			throw std::runtime_error("Invalid visibility range");
		for (long index = first; index <= last; index++)
			check_index(*order(section, (short)index));
	}
}
#endif

static void convert_subpart_keys_to_subparts(long array_index, bool optimized, hkArray<hkShapeKey> &hits, hkArray<hkShapeKey> &partial_hits)
{
	s_render_visible_section *render_visible_section = render_visible_geometry_get_section((short)array_index);
	geometry_section *geometry_section = render_visible_geometry_get_geometry_section((short)array_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
	unsigned long *subpart_visibility_bitvector = render_visible_section->subpart_visible_bitvector;

#ifdef OPENH2_NATIVE
	/* port: validate the query before setting any visibility bits. */
	check_visibility_keys((short)array_index, geometry_section, false, optimized, hits, partial_hits);
#endif
	match_assert(THIS_FILE, 718, subpart_visibility_bitvector);

	if (hits.getSize() > 0 || partial_hits.getSize() > 0)
	{
		SET_BIT(render_visible_section->flags, _render_visible_section_visible_bit, true);
	}

	for (long key_count = 0; key_count < hits.getSize(); key_count++)
	{
		if (!optimized)
		{
			word subpart_index = (word)hits[key_count];

			match_assert(THIS_FILE, 728, subpart_index>=0 && subpart_index<geometry_section->subparts.count);

			BIT_VECTOR_SET_FLAG(subpart_visibility_bitvector, subpart_index, true);
		}
		else
		{
			/* a pair of keys is a range */
			match_assert(THIS_FILE, 734, key_count+1<hits.getSize());
			match_assert(THIS_FILE, 736, hits[key_count]>=0 && hits[key_count]<geometry_section->subparts.count);
			match_assert(THIS_FILE, 737, hits[key_count+1]>=0 && hits[key_count+1]<geometry_section->subparts.count);

			word start_index = *geometry_section_get_mopp_subpart_reorder_element(geometry_section, (short)hits[key_count]);
			word end_index = *geometry_section_get_mopp_subpart_reorder_element(geometry_section, (short)hits[key_count + 1]);

			match_assert(THIS_FILE, 742, start_index<=end_index);

			for (long index = start_index; index <= end_index; index++)
			{
				word real_subpart_index = *geometry_section_get_mopp_subpart_order_element(geometry_section, (short)index);

				match_assert(THIS_FILE, 747, real_subpart_index>=0 && real_subpart_index<geometry_section->subparts.count);

				BIT_VECTOR_SET_FLAG(subpart_visibility_bitvector, real_subpart_index, true);
			}

			key_count++;
		}
	}

	for (long partial_key_count = 0; partial_key_count < partial_hits.getSize(); partial_key_count++)
	{
		word subpart_index = (word)partial_hits[partial_key_count];

		match_assert(THIS_FILE, 759, subpart_index>=0 && subpart_index<geometry_section->subparts.count);

		BIT_VECTOR_SET_FLAG(subpart_visibility_bitvector, subpart_index, true);
	}
}

static void convert_part_keys_to_subparts(long array_index, bool optimized, hkArray<hkShapeKey> &hits, hkArray<hkShapeKey> &partial_hits)
{
	s_render_visible_section *render_visible_section = render_visible_geometry_get_section((short)array_index);
	geometry_section *geometry_section = render_visible_geometry_get_geometry_section((short)array_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
	unsigned long *subpart_visibility_bitvector = render_visible_section->subpart_visible_bitvector;

#ifdef OPENH2_NATIVE
	/* port: validate the query before setting any visibility bits. */
	check_visibility_keys((short)array_index, geometry_section, true, optimized, hits, partial_hits);
#endif
	match_assert(THIS_FILE, 776, subpart_visibility_bitvector);

	if (hits.getSize() > 0 || partial_hits.getSize() > 0)
	{
		SET_BIT(render_visible_section->flags, _render_visible_section_visible_bit, true);
	}

	for (long key_count = 0; key_count < hits.getSize(); key_count++)
	{
		if (!optimized)
		{
			word part_index = (word)hits[key_count];
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry_section->parts, part_index, geometry_part);

			for (long subpart_index = part->first_subpart_index; subpart_index < part->first_subpart_index + part->subpart_count; subpart_index++)
			{
				match_assert(THIS_FILE, 790, subpart_index>=0 && subpart_index<geometry_section->subparts.count);

				BIT_VECTOR_SET_FLAG(subpart_visibility_bitvector, subpart_index, true);
			}
		}
		else
		{
			/* a pair of keys is a range */
			match_assert(THIS_FILE, 796, key_count+1<hits.getSize());

			word start_index = *geometry_section_get_mopp_part_reorder_element(geometry_section, (short)hits[key_count]);
			word end_index = *geometry_section_get_mopp_part_reorder_element(geometry_section, (short)hits[key_count + 1]);

			match_assert(THIS_FILE, 801, start_index<=end_index);

			for (long index = start_index; index <= end_index; index++)
			{
				word real_part_index = *geometry_section_get_mopp_part_order_element(geometry_section, (short)index);
				geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry_section->parts, real_part_index, geometry_part);

				for (long subpart_index = part->first_subpart_index; subpart_index < part->first_subpart_index + part->subpart_count; subpart_index++)
				{
					match_assert(THIS_FILE, 810, subpart_index>=0 && subpart_index<geometry_section->subparts.count);

					BIT_VECTOR_SET_FLAG(subpart_visibility_bitvector, subpart_index, true);
				}
			}

			key_count++;
		}
	}

	for (long partial_key_count = 0; partial_key_count < partial_hits.getSize(); partial_key_count++)
	{
		long part_index = partial_hits[partial_key_count];
		geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry_section->parts, part_index, geometry_part);

		match_assert(THIS_FILE, 824, part_index>=0 && part_index<geometry_section->parts.count);

		for (long subpart_index = part->first_subpart_index; subpart_index < part->first_subpart_index + part->subpart_count; subpart_index++)
		{
			match_assert(THIS_FILE, 828, subpart_index>=0 && subpart_index<geometry_section->subparts.count);

			BIT_VECTOR_SET_FLAG(subpart_visibility_bitvector, subpart_index, true);
		}
	}
}

inline bool render_visible_geometry_get_geometry_section_part_info(short array_index, short part_index, short region_index, render_part_info *part_info)
{
	s_render_visible_section *render_visible_section = render_visible_geometry_get_section(array_index);
	geometry_section *geometry_section = render_visible_geometry_get_geometry_section(array_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
	bool valid = false;

	if (geometry_section)
	{
		geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry_section->parts, part_index, geometry_part);
		geometry_material *material = NULL;

		valid = true;
		part_info->zsort_offset = 0.0f;
		part_info->lod_mipmap_magic_number = part->lod_mipmap_magic_number > 0.0f ? part->lod_mipmap_magic_number : 1.0f;

		if (render_visible_section->geometry_index != NONE)
		{
			render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_visible_section->geometry_index);

			material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, part->material_index, geometry_material);
		}
		else
		{
			structure_bsp *structure = global_structure_bsp_get();

			material = TAG_BLOCK_GET_ELEMENT(&structure->materials, part->material_index, geometry_material);

			long instance_index = render_visible_section->lightmap_instance_index == MASK(k_packed_lightmap_instance_bit_count) ? NONE : render_visible_section->lightmap_instance_index;
			long breakable_surface_index = (byte)material->breakable_surface_index == UNSIGNED_CHAR_MAX ? NONE : (byte)material->breakable_surface_index;

			valid = breakable_surface_extant(instance_index, breakable_surface_index);
		}

		part_info->shader_index = material->shader.index;
		part_info->sort_plane_valid = false;

		if (valid)
		{
			if (render_visible_section->geometry_index != NONE)
			{
				if (render_visible_section->section_index != UNSIGNED_CHAR_MAX)
				{
					render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_visible_section->geometry_index);
					render_model_section *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, render_visible_section->section_index, render_model_section);
					s_model_skinning *skinning = (s_model_skinning *)rasterizer_memory_get(render_visible_section->skinning_memory_index);

					if (section->rigid_node_index != NONE)
					{
						s_model_skinning_matrix const *rigid_node_matrix = NULL;

						if (TEST_BIT(render_model->flags, _render_model_force_node_maps_bit))
						{
							rigid_node_matrix = model_skinning_get_rigid_region_matrix(skinning, region_index);
						}
						else
						{
							rigid_node_matrix = model_skinning_get_node_matrix(skinning, section->rigid_node_index, NULL);
						}

						match_assert(THIS_FILE, 900, rigid_node_matrix);

						part_info->position.x = rigid_node_matrix->x.l;
						part_info->position.y = rigid_node_matrix->y.l;
						part_info->position.z = rigid_node_matrix->z.l;
					}
					else
					{
						match_assert(THIS_FILE, 908, skinning->base_node_matrix_count>0);

						part_info->position.x = skinning->matrices[0].x.l;
						part_info->position.y = skinning->matrices[0].y.l;
						part_info->position.z = skinning->matrices[0].z.l;
					}

					if (render_visible_section->model_zsort_offset_enum)
					{
						real const zsort_offset_scale = 0.001f;

						part_info->zsort_offset = (render_visible_section->model_zsort_offset_enum - 5) * zsort_offset_scale;
					}
				}
				else
				{
					valid = false;
				}
			}
			else if (TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit))
			{
				structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, render_visible_section->lightmap_instance_index, structure_instanced_geometry_instance);
				real_plane3d const *sort_plane = rasterizer_transparent_geometry_lookup_sort_plane(instance->definition_block_index, part_index, true);

				part_info->sort_plane_valid = sort_plane != NULL;

				if (part_info->sort_plane_valid)
				{
					part_info->sort_plane = *sort_plane;
				}

				part_info->position = instance->world_bounding_sphere_center;

				if (part_info->sort_plane_valid)
				{
					matrix4x3_transform_plane(&instance->world_transform, &part_info->sort_plane, &part_info->sort_plane);
				}
			}
			else
			{
				real_plane3d const *sort_plane = rasterizer_transparent_geometry_lookup_sort_plane((short)render_visible_section->section_index, part_index, false);

				part_info->sort_plane_valid = sort_plane != NULL;

				if (part_info->sort_plane_valid)
				{
					part_info->sort_plane = *sort_plane;
				}

				part_info->position = part->position;
			}
		}
	}

	return valid;
}

bool render_visible_geometry_part_is_visible(long array_index, long part_index, unsigned long *subpart_bitvector)
{
	bool visible = true;
	s_render_visible_section *render_visible_section = render_visible_geometry_get_section((short)array_index);

	if (TEST_BIT(render_visible_section->flags, _render_visible_section_has_subpart_visibilty_bit))
	{
		match_assert(THIS_FILE, 1001, subpart_bitvector);

		visible = false;

		geometry_section *geometry_section = render_visible_geometry_get_geometry_section((short)array_index, TEST_BIT(render_visible_section->flags, _render_visible_section_instanced_geometry_bit), false);
		geometry_part *part = TAG_BLOCK_GET_ELEMENT(&geometry_section->parts, part_index, geometry_part);

		for (long subpart_index = part->first_subpart_index; subpart_index < part->first_subpart_index + part->subpart_count && !visible; subpart_index++)
		{
			visible = BIT_VECTOR_TEST_FLAG(subpart_bitvector, subpart_index);
		}
	}

	return visible;
}
