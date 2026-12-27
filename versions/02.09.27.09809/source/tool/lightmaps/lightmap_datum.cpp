/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cseries/track_memory.h"
#include "devices/device_definitions.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "models/model_definitions.h"
#include "models/render_model_definitions.h"
#include "objects/object_scenario_definitions.h"
#include "objects/objects.h"
#include "objects/scenery_definitions.h"
#include "scenario/scenario.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "tool/lightmaps/lightmap_datum.h"
#include "tool/lightmaps/lightmap_intermediate_geometry.h"
#include "tool/lightmaps/lightmap_light.h"
#include "tool/lightmaps/lightmap_proxy.h"
#include "tool/lightmaps/lightmaps.h"
#include "tool/lightmaps/lightmaps_util.h"
#include "tool/lightmaps/nu_grid.h"
#include "tool/lightmaps/parametrized_geometry.h"
#include "tool/lightmaps/texture_atlas.h"

#include <stdio.h>
#include <vector>

/* ---------- constants */

#define THIS_FILE ".\\lightmaps\\lightmap_datum.cpp"

enum
{
	k_structure_grid_dimension = 5,
	k_scenery_object_grid_dimension = 4
};

/* _scenery_definition.lightmapping_policy; that of the scenario has the same names behind a default */
enum
{
	_scenery_lightmapping_policy_per_vertex = 0,
	_scenery_lightmapping_policy_per_pixel,
	_scenery_lightmapping_policy_dynamic
};

/* _device_definition.lightmap_flags */
enum
{
	_device_not_in_lightmaps_bit = 0,
	_device_not_in_light_probes_bit
};

/* ---------- prototypes */

c_texture_atlas *build_atlas(c_parameterized_geometry *parameterized_geometry, long section_index, geometry_section const *section, s_section_lightmap *lightmap);
static void add_instanced_geometry_to_world_proxy(c_world_proxy *world_proxy);

/* ---------- code */

void delete_unwanted_device_objects()
{
	c_object_iterator<object_datum const> device_iterator;

	device_iterator.begin(_object_mask_device, 0);
	while (device_iterator.next())
	{
		device_definition const *definition = device_definition_get(device_iterator.get_datum()->definition_index);

		if (global_lightmap_control.light_probes_only && TEST_FLAG(definition->device.lightmap_flags, _device_not_in_light_probes_bit)
			|| !global_lightmap_control.light_probes_only && TEST_FLAG(definition->device.lightmap_flags, _device_not_in_lightmaps_bit))
		{
			printf("deleted unwanted device object\n");
			object_delete_immediately(device_iterator.get_index());
		}
	}
}

void add_structure_to_world_proxy(c_world_proxy *world_proxy)
{
	c_lightmap_intermediate_geometry *geometry = match_new(THIS_FILE, 70, c_lightmap_intermediate_geometry);
	c_parameterized_geometry *parameterized_geometry = match_new(THIS_FILE, 71, c_parameterized_geometry);
	long cluster_count = global_structure_bsp_get()->clusters.count;
	long cluster_index;

	geometry->add_materials(&global_structure_bsp_get()->materials);
	lightmap_progress_new("importing structure");
	for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster const));
		bool unlit = lightmap_cluster_is_unlit(cluster_index);
		bool unrasterized = lightmap_cluster_is_unrasterized(cluster_index);

		geometry->add_section(&cluster_data->section, cluster_index, global_identity4x3, true, unlit, unrasterized);
		lightmap_progress_update(cluster_index, cluster_count);
	}
	lightmap_progress_done();
	geometry->add_sky_surfaces();
	geometry->finish_building(NULL, NONE);

	world_proxy->m_structure_proxy->m_grid = match_new(THIS_FILE, 92, c_nug)(k_structure_grid_dimension);
	parameterized_geometry->prepare(geometry);
	parameterized_geometry->parametrize();
	world_proxy->m_structure_proxy->m_parameterized_geometry = parameterized_geometry;

	for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
	{
		structure_bsp const *structure = global_structure_bsp_get();
		structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster const));
		c_cluster_proxy *cluster_proxy = match_new(THIS_FILE, 105, c_cluster_proxy)(world_proxy->m_structure_proxy);
		c_texture_atlas *atlas = build_atlas(parameterized_geometry, cluster_index, &cluster_data->section, cluster_proxy->m_lightmap);

		if (atlas)
		{
			cluster_proxy->m_lightmap->m_atlas = atlas;
			world_proxy->m_structure_proxy->m_sections.push_back(cluster_proxy);
		}
		else
		{
			world_proxy->m_structure_proxy->m_sections.push_back(NULL);
			match_delete(THIS_FILE, 118, cluster_proxy);
		}
	}

	world_proxy->m_structure_proxy->m_grid->add_geometry(geometry, NONE, true);
	c_nug *structure_grid = world_proxy->m_structure_proxy->m_grid;
	structure_grid->m_owner = world_proxy->m_structure_proxy;

	for (cluster_index = 0; cluster_index < cluster_count; cluster_index++)
	{
		c_cluster_proxy *section_proxy = world_proxy->m_structure_proxy->m_sections[cluster_index];

		if (section_proxy)
		{
			section_proxy->m_grid = match_new(THIS_FILE, 133, c_nug)(k_structure_grid_dimension);
			section_proxy->m_grid->add_geometry(geometry, cluster_index, false);
			if (section_proxy->m_grid->build(false))
			{
				section_proxy->m_grid->m_owner = section_proxy;
				world_proxy->m_structure_proxy->m_grid->add_element(section_proxy->m_grid);
			}
			else
			{
				match_delete(THIS_FILE, 143, section_proxy->m_grid);
				section_proxy->m_grid = NULL;
			}
		}
	}

	add_instanced_geometry_to_world_proxy(world_proxy);
}

void add_scenery_object_to_world_proxy(long scenery_object_index, c_world_proxy *world_proxy)
{
	scenario const *scenario = global_scenario_get();
	s_scenario_scenery const *scenery = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, scenery_object_index, s_scenario_scenery const);
	short palette_entry_index = scenery->header.palette_entry_index;
	long object_index = scenery->object.object_identifier.find_object_index();
	/* A stand-in, together with the tests in front of the three loops over the regions below that repeat the condition of the loop: they only
	   decide what the compiler inlines. What the original has instead is not known. */
	bool valid = palette_entry_index >= 0 && palette_entry_index < scenario->scenery_palette.count && object_index != NONE && !scenery->object.placement_flags.test((e_scenario_object_placement_flags)0);

	if (!valid)
	{
		return;
	}

	object_datum const *object = object_get(object_index);
	bool deleted = false;

	if (object->object.location.cluster_index != NONE)
	{
		c_lightmap_intermediate_geometry *intermediate_geometry = match_new(THIS_FILE, 268, c_lightmap_intermediate_geometry);
		scenario_object_palette_entry const *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, palette_entry_index, scenario_object_palette_entry const);
		scenery_definition const *definition = (scenery_definition const *)tag_get(SCENERY_DEFINITION_TAG, palette_entry->reference.index);
		bool gets_lightmap = false;
		long model_index;

		if (!scenery->scenery.lightmapping_policy && (definition->scenery.lightmapping_policy == _scenery_lightmapping_policy_per_vertex || definition->scenery.lightmapping_policy == _scenery_lightmapping_policy_per_pixel))
		{
			gets_lightmap = true;
		}
		else if (scenery->scenery.lightmapping_policy == _scenery_lightmapping_policy_per_pixel + 1)
		{
			gets_lightmap = true;
		}
		if (scenery->scenery.lightmapping_policy == _scenery_lightmapping_policy_per_vertex + 1 || !scenery->scenery.lightmapping_policy && definition->scenery.lightmapping_policy == _scenery_lightmapping_policy_dynamic)
		{
			deleted = true;
		}

		/* what is only in some kinds of games must leave no shadow */
		if (scenery->scenery.game_engine_flags)
		{
			gets_lightmap = false;
			deleted = true;
		}

		model_index = definition->object.model.index;
		if (model_index != NONE)
		{
			s_model_definition const *model = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, model_index);

			if (model->render_model.index != NONE)
			{
				c_scenario_object_proxy *object_proxy = match_new(THIS_FILE, 304, c_scenario_object_proxy);
				s_model_variant const *variant = NULL;
				render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);
				bool success = true;
				std::vector<string_id> handled_regions;
				real_matrix4x3 scenery_transform;

				if (model->variants.count)
				{
					variant = TAG_BLOCK_GET_ELEMENT(&model->variants, 0, s_model_variant const);
				}

				intermediate_geometry->add_materials(&render_model->materials);
				{
					real_vector3d forward;
					real_vector3d up;

					vectors3d_from_euler_angles3d(&forward, &up, &scenery->object.rotation);
					matrix4x3_from_point_and_vectors(&scenery_transform, &scenery->object.position, &forward, &up);
				}

				/* the regions of the variant, with the permutation of every state of damage */
				if (variant)
				{
					long variant_region_index = 0;

					if (variant_region_index < variant->regions.count)
					{
						for (; variant_region_index < variant->regions.count; variant_region_index++)
						{
							s_model_variant_region const *model_region = TAG_BLOCK_GET_ELEMENT(&variant->regions, variant_region_index, s_model_variant_region const);

							long region_index = 0;

							if (region_index < render_model->regions.count)
							{
								for (; region_index < render_model->regions.count; region_index++)
								{
									render_model_region const *region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region const);

									if (*(string_id const *)&region->name == model_region->region_name)
									{
										s_model_variant_permutation const *model_permutation;

										match_assert(THIS_FILE, 345, model_region->permutations.count);
										model_permutation = TAG_BLOCK_GET_ELEMENT(&model_region->permutations, 0, s_model_variant_permutation const);
										handled_regions.push_back(*(string_id const *)&region->name);
										for (long state_index = NONE; state_index < model_permutation->states.count; state_index++)
										{
											string_id permutation_name;
											word state_flags;

											if (state_index == NONE)
											{
												permutation_name = model_permutation->permutation_name;
												state_flags = FLAG(0);
											}
											else
											{
												s_model_variant_state const *state = TAG_BLOCK_GET_ELEMENT(&model_permutation->states, state_index, s_model_variant_state const);

												permutation_name = state->permutation_name;
												state_flags = (word)FLAG((byte)state->state);
											}

											long permutation_index = 0;

											if (permutation_index < region->permutations.count)
											{
												for (; permutation_index < region->permutations.count; permutation_index++)
												{
													render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permutation_index, render_model_permutation const);

													if (*(string_id const *)&permutation->name == permutation_name)
													{
														for (long level_of_detail = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - 1; level_of_detail >= 0; level_of_detail--)
														{
															long section_index = permutation->section_indices[level_of_detail];
															s_scenery_section *scenery_section = object_proxy->find_section(section_index);

															if (scenery_section)
															{
																scenery_section->level_of_detail_flags |= FLAG(level_of_detail);
																scenery_section->permutation_flags |= state_flags;
															}
															else
															{
																render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);
																s_scenery_section new_info;

																if (section->section_data.count > 0)
																{
																	render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data const);
																	bool unlit = lightmap_cluster_is_unlit(object->object.location.cluster_index);
																	bool unrasterized = lightmap_cluster_is_unrasterized(object->object.location.cluster_index);

																	success = intermediate_geometry->add_section(&section_data->section, section_index, &scenery_transform, false, unlit, unrasterized) && success;
																}
																new_info.region_index = (short)region_index;
																new_info.permutation_flags = state_flags;
																new_info.level_of_detail_flags = (word)FLAG(level_of_detail);
																new_info.section_index = (short)section_index;
																object_proxy->m_sections.push_back(new_info);
															}
														}
													}
												}
											}
										}
									}
								}
							}
						}
					}
				}

				/* and the regions of the model that the variant does not name */
				match_assert(THIS_FILE, 431, render_model->regions.count);
				for (long region_index = 0; region_index < render_model->regions.count; region_index++)
				{
					render_model_region const *r_model_region = TAG_BLOCK_GET_ELEMENT(&render_model->regions, region_index, render_model_region const);
					bool in_variant = false;

					for (unsigned long name_index = 0; name_index < handled_regions.size(); name_index++)
					{
						if (*(string_id const *)&r_model_region->name == handled_regions[name_index])
						{
							in_variant = true;
							break;
						}
					}

					if (!in_variant)
					{
						match_assert(THIS_FILE, 454, r_model_region->permutations.count);
						for (long permutation_index = 0; permutation_index < r_model_region->permutations.count; permutation_index++)
						{
							render_model_permutation const *permutation = TAG_BLOCK_GET_ELEMENT(&r_model_region->permutations, permutation_index, render_model_permutation const);

							for (long level_of_detail = NUMBER_OF_GEOMETRY_DETAIL_LEVELS - 1; level_of_detail >= 0; level_of_detail--)
							{
								long section_index = permutation->section_indices[level_of_detail];
								s_scenery_section *scenery_section = object_proxy->find_section(section_index);

								if (scenery_section)
								{
									scenery_section->level_of_detail_flags |= FLAG(level_of_detail);
								}
								else
								{
									render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);
									s_scenery_section new_info;

									if (section->section_data.count > 0)
									{
										render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data const);
										bool unlit = lightmap_cluster_is_unlit(object->object.location.cluster_index);
										bool unrasterized = lightmap_cluster_is_unrasterized(object->object.location.cluster_index);

										success = intermediate_geometry->add_section(&section_data->section, section_index, &scenery_transform, false, unlit, unrasterized) && success;
									}
									new_info.region_index = (short)region_index;
									new_info.permutation_flags = FLAG(0);
									new_info.level_of_detail_flags = (word)FLAG(level_of_detail);
									new_info.section_index = (short)section_index;
									object_proxy->m_sections.push_back(new_info);
								}
							}
						}
					}
				}

				if (success)
				{
					c_nug *global_nug = match_new(THIS_FILE, 525, c_nug)(k_scenery_object_grid_dimension);

					intermediate_geometry->finish_building(NULL, scenery_object_index);
					long section_count = object_proxy->m_sections.size();
					for (long scenery_section_index = 0; scenery_section_index < section_count; scenery_section_index++)
					{
						s_scenery_section const *scenery_section = &object_proxy->m_sections[scenery_section_index];
						c_nug *section_nug = match_new(THIS_FILE, 536, c_nug)(k_scenery_object_grid_dimension);

						section_nug->add_geometry(intermediate_geometry, scenery_section->section_index, false);
						if (!section_nug->build(false))
						{
							match_delete(THIS_FILE, 541, section_nug);
							section_nug = NULL;
						}
						if (section_nug)
						{
							section_nug->m_owner = object_proxy;
							object_proxy->m_section_grids.push_back(section_nug);
							global_nug->add_element(section_nug);
						}
					}

					if (!global_nug->build(false))
					{
						match_delete(THIS_FILE, 557, global_nug);
						global_nug = NULL;
					}

					if (gets_lightmap)
					{
						object_proxy->m_scenery_object_index = scenery_object_index;
						object_proxy->m_object_identifier = scenery->object.object_identifier;
						object_proxy->m_render_model_checksum = render_model->runtime_import_info_checksum;
						object_proxy->m_intermediate_geometry = intermediate_geometry;
						object_proxy->m_grid = global_nug;
						object_proxy->m_import_info_checksum = render_model->runtime_import_info_checksum;
						object_proxy->m_render_model_section_count = render_model->sections.count;
						object_proxy->m_position = scenery->object.position;
						object_proxy->m_cluster_index = object->object.location.cluster_index;
						if (object_proxy->m_cluster_index == NONE)
						{
							error(_error_silent, "###WARNING: couldn't find a cluster index for scenery object %d, setting to cluster 0\n", scenery_object_index);
							object_proxy->m_cluster_index = 0;
						}
						if (global_nug)
						{
							global_nug->m_owner = object_proxy;
							world_proxy->m_structure_proxy->m_grid->add_element(global_nug);
						}

						long lightmap_count = object_proxy->m_sections.size();
						for (long scenery_section_index = 0; scenery_section_index < lightmap_count; scenery_section_index++)
						{
							long section_index = object_proxy->m_sections[scenery_section_index].section_index;
							render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);

							if (section->section_data.count > 0)
							{
								render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data const);
								s_section_lightmap *lightmap = match_new(THIS_FILE, 601, s_section_lightmap);
								c_lightmap_vector<s_rasterized_vertex> *section_proxy_data = match_new(THIS_FILE, 602, c_lightmap_vector<s_rasterized_vertex>);

								lightmap->m_atlas = NULL;
								object_proxy->m_lightmaps.push_back(lightmap);
								object_proxy->m_vertices.push_back(section_proxy_data);
							}
							else
							{
								object_proxy->m_lightmaps.push_back(NULL);
								object_proxy->m_vertices.push_back(NULL);
							}
						}
						world_proxy->m_scenery_objects.push_back(object_proxy);
						object_proxy->activate_default_grids();
					}
					else if (!deleted)
					{
						if (global_nug)
						{
							world_proxy->m_structure_proxy->m_grid->add_element(global_nug);
							world_proxy->m_blocking_geometries.push_back(intermediate_geometry);
							world_proxy->m_blocking_grids.push_back(global_nug);
						}
						match_delete(THIS_FILE, 628, object_proxy);
					}
					else
					{
						match_delete(THIS_FILE, 633, intermediate_geometry);
						match_delete(THIS_FILE, 634, object_proxy);
						if (global_nug)
						{
							match_delete(THIS_FILE, 638, global_nug);
						}
					}
				}
				else
				{
					match_delete(THIS_FILE, 644, object_proxy);
				}
			}
		}

		if (deleted)
		{
			object_delete(object_index);
		}
	}
}

void find_glowy_surfaces_in_section(geometry_section const *section, tag_block const *materials, real_matrix4x3 const *transform, bool checkerboard)
{
	match_assert(THIS_FILE, 739, section);
	match_assert(THIS_FILE, 740, materials);
	match_assert(THIS_FILE, 741, transform);

	if (!global_lightmap_control.disable_glowing_surfaces)
	{
		for (long part_index = 0; part_index < section->parts.count; part_index++)
		{
			geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part const);
			geometry_material const *material = TAG_BLOCK_GET_ELEMENT(materials, part->material_index, geometry_material const);
			word const *indices = TAG_BLOCK_GET_ELEMENT(&section->indices, part->indices_start_index, word const);
			long emissive_map_index = geometry_material_get_lightmap_emissive_map_index(material);

			if (geometry_material_get_lightmap_emissive_power(material) > 0.0f)
			{
				real_rgb_color gamma_emissive_color;
				real_linear_rgb_color linear_emissive_color;
				c_lightmap_light_glowing_surface_builder *glowing_surface_light_builder = match_new(THIS_FILE, 762, c_lightmap_light_glowing_surface_builder);

				match_assert(THIS_FILE, 764, glowing_surface_light_builder);
				geometry_material_get_lightmap_emissive_color(material, &gamma_emissive_color);
				color_degamma(&gamma_emissive_color, &linear_emissive_color);
				glowing_surface_light_builder->begin_glowing_material(emissive_map_index, geometry_material_get_lightmap_emissive_power(material), &linear_emissive_color, geometry_material_get_lightmap_half_life(material));
				for (long strip_index = 0; strip_index < part->indices_length; strip_index++)
				{
					real_point3d position;
					real_vector3d normal;
					real_point2d texcoord;

					matrix4x3_transform_point(transform, &TAG_BLOCK_GET_ELEMENT(&section->raw_vertices, indices[strip_index], geometry_vertex const)->point.position, &position);
					matrix4x3_transform_vector(transform, &TAG_BLOCK_GET_ELEMENT(&section->raw_vertices, indices[strip_index], geometry_vertex const)->normal, &normal);
					texcoord = TAG_BLOCK_GET_ELEMENT(&section->raw_vertices, indices[strip_index], geometry_vertex const)->texcoord;
					glowing_surface_light_builder->add_vertex(indices[strip_index], &position, &normal, &texcoord);
					if ((strip_index + 1) % k_vertices_per_triangle_count == 0)
					{
						glowing_surface_light_builder->add_triangle(strip_index, indices[strip_index - 2], indices[strip_index - 1], indices[strip_index]);
					}
				}
				glowing_surface_light_builder->end_glowing_material();
				glowing_surface_light_builder->build_lights(checkerboard);
				match_delete(THIS_FILE, 858, glowing_surface_light_builder);
			}
		}
	}
}

void build_scenery_object_lights(long scenery_object_index)
{
	scenario const *scenario = global_scenario_get();
	s_scenario_scenery const *scenery = TAG_BLOCK_GET_ELEMENT(&scenario->scenery, scenery_object_index, s_scenario_scenery const);
	short palette_entry_index = scenery->header.palette_entry_index;
	long object_index = scenery->object.object_identifier.find_object_index();

	if (palette_entry_index >= 0 && palette_entry_index < scenario->scenery_palette.count && object_index != NONE && !scenery->object.placement_flags.test((e_scenario_object_placement_flags)0))
	{
		object_datum const *object = object_get(object_index);

		if (!scenery->scenery.game_engine_flags)
		{
			scenario_object_palette_entry const *palette_entry = TAG_BLOCK_GET_ELEMENT(&scenario->scenery_palette, palette_entry_index, scenario_object_palette_entry const);
			long model_index = ((scenery_definition const *)tag_get(SCENERY_DEFINITION_TAG, palette_entry->reference.index))->object.model.index;

			if (model_index != NONE)
			{
				long render_model_index = ((s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, model_index))->render_model.index;

				if (render_model_index != NONE)
				{
					render_model_definition const *render_model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, render_model_index);
					real_matrix4x3 scenery_transform;
					real_vector3d forward;
					real_vector3d up;

					vectors3d_from_euler_angles3d(&forward, &up, &scenery->object.rotation);
					matrix4x3_from_point_and_vectors(&scenery_transform, &scenery->object.position, &forward, &up);
					for (long section_index = 0; section_index < render_model->sections.count; section_index++)
					{
						render_model_section const *section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, section_index, render_model_section const);

						if (section->section_data.count > 0)
						{
							render_model_section_data const *section_data = TAG_BLOCK_GET_ELEMENT(&section->section_data, 0, render_model_section_data const);

							find_glowy_surfaces_in_section(&section_data->section, &render_model->materials, &scenery_transform, lightmap_cluster_is_unlit(object->object.location.cluster_index));
						}
					}
				}
			}
		}
	}
}

void build_structure_lights()
{
	long cluster_count = global_structure_bsp_get()->clusters.count;
	long instance_count;

	for (long cluster_index = 0; cluster_index < cluster_count; cluster_index++)
	{
		structure_bsp const *structure_bsp = global_structure_bsp_get();
		structure_cluster_data const *cluster_data = structure_bsp_cluster_get_cached_data(TAG_BLOCK_GET_ELEMENT(&structure_bsp->clusters, cluster_index, structure_cluster const));

		find_glowy_surfaces_in_section(&cluster_data->section, &structure_bsp->materials, global_identity4x3, lightmap_cluster_is_unlit(cluster_index));
	}

	instance_count = global_structure_bsp_get()->instanced_geometry_instances.count;
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance const);
		structure_instanced_geometry_definition const *definition = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition const);
		structure_cluster_data const *render_data = TAG_BLOCK_GET_ELEMENT(&definition->render_data, 0, structure_cluster_data const);
		bool unlit;

		if (!global_lightmap_control.world_proxy->m_instanced_geometries[instance_index])
		{
			unlit = false;
		}
		else
		{
			unlit = global_lightmap_control.world_proxy->m_instanced_geometries[instance_index]->m_unlit;
		}


		find_glowy_surfaces_in_section(&render_data->section, &global_structure_bsp_get()->materials, &instance->world_transform, unlit);
	}
}

/* Makes a chart for every part of a section. Returns NULL if nothing in the section gets a lightmap. */
c_texture_atlas *build_atlas(c_parameterized_geometry *parameterized_geometry, long section_index, geometry_section const *section, s_section_lightmap *lightmap)
{
	c_texture_atlas *atlas = NULL;
	c_lightmap_vector<long> parameterized_section_triangle_indices;

	match_assert(THIS_FILE, 876, parameterized_geometry);
	match_assert(THIS_FILE, 877, section);

	c_lightmap_intermediate_geometry const *intermediate_geometry = parameterized_geometry->m_intermediate_geometry;
	long object_index = intermediate_geometry->m_object_index;
	long intermediate_triangle_count = intermediate_geometry->m_triangles.size();

	for (long intermediate_triangle_index = 0; intermediate_triangle_index < intermediate_triangle_count; intermediate_triangle_index++)
	{
		c_lightmap_intermediate_triangle const *intermediate_triangle = &parameterized_geometry->m_intermediate_geometry->m_triangles.begin()[intermediate_triangle_index];

		if (parameterized_geometry->m_intermediate_geometry->m_mesh_triangles.begin()[intermediate_triangle_index].test_flag(c_lightmap_mesh_triangle::_opaque_bit))
		{
			long parameterized_triangle_index = parameterized_geometry->m_intermediate_triangle_triangle_indices[intermediate_triangle_index];

			long triangle_section_index = intermediate_triangle->m_section_index;

			if (section_index == triangle_section_index)
			{
				parameterized_section_triangle_indices.push_back(parameterized_triangle_index);
			}
		}
	}

	long section_triangle_count = parameterized_section_triangle_indices.size();

	if (parameterized_section_triangle_indices.size() > 0)
	{
		atlas = match_new(THIS_FILE, 927, c_texture_atlas);

		long part_count = section->parts.count;

		atlas->m_section_index = section_index;
		atlas->m_parameterized_geometry = parameterized_geometry;
		atlas->m_object_index = object_index;

		for (long part_index = 0; part_index < part_count; part_index++)
		{
			c_lightmap_vector<long> parameterized_part_triangle_indices;
			geometry_part const *part = TAG_BLOCK_GET_ELEMENT(&section->parts, part_index, geometry_part const);
			long part_triangle_count;

			for (long section_triangle_num = 0; section_triangle_num < section_triangle_count; section_triangle_num++)
			{
				long triangle_index = parameterized_section_triangle_indices[section_triangle_num];
				c_parameterized_triangle const *triangle = &parameterized_geometry->m_triangles[triangle_index];
				c_lightmap_intermediate_triangle const *intermediate_triangle = &parameterized_geometry->m_intermediate_geometry->m_triangles[triangle->m_intermediate_triangle_index];

				long triangle_part_index = intermediate_triangle->m_part_index;

				if (triangle_part_index == part_index)
				{
					parameterized_part_triangle_indices.push_back(triangle_index);
				}
			}

			part_triangle_count = parameterized_part_triangle_indices.size();
			if (parameterized_part_triangle_indices.size() > 0)
			{
				c_lightmap_vector<long> parameterized_vertex_indices_to_chart_indices(parameterized_geometry->m_vertices.size(), NONE);
				c_texture_chart *chart = match_new(THIS_FILE, 961, c_texture_chart);
				c_texture_chart_reference *part_proxy = match_new(THIS_FILE, 964, c_texture_chart_reference);

				lightmap->m_chart_references.push_back(part_proxy);
				chart->m_parameterized_triangle_triangle_indices.resize(parameterized_geometry->m_triangles.size(), NONE);
				chart->m_material_index = part->material_index;
				chart->m_parameterized_geometry = parameterized_geometry;
				chart->m_atlas = atlas;

				for (long part_triangle_num = 0; part_triangle_num < part_triangle_count; part_triangle_num++)
				{
					long triangle_index = parameterized_part_triangle_indices[part_triangle_num];
					c_parameterized_triangle const *triangle = &parameterized_geometry->m_triangles[triangle_index];
					c_lightmap_intermediate_triangle const *intermediate_triangle = &parameterized_geometry->m_intermediate_geometry->m_triangles[triangle->m_intermediate_triangle_index];
					c_texture_chart_triangle new_triangle;
					long chart_triangle_index = chart->m_triangles.size();

					for (long corner = 0; corner < k_vertices_per_triangle_count; corner++)
					{
						long vertex_index = triangle->m_vertex_indices[corner];
						c_parameterized_vertex const *vertex = &parameterized_geometry->m_vertices[vertex_index];

						if (parameterized_vertex_indices_to_chart_indices[vertex_index] == NONE)
						{
							s_texture_chart_vertex new_vertex;
							long chart_vertex_index = chart->m_vertices.size();

							new_vertex.point = vertex->m_point;
							new_vertex.parameterized_vertex_index = vertex_index;
							chart->m_vertices.push_back(new_vertex);
							parameterized_vertex_indices_to_chart_indices[vertex_index] = chart_vertex_index;
						}
						new_triangle.m_vertex_indices[corner] = parameterized_vertex_indices_to_chart_indices[vertex_index];
					}

					new_triangle.m_parameterized_triangle_index = triangle_index;
					new_triangle.m_strip_index = intermediate_triangle->m_strip_index;
					new_triangle.m_section_solid_triangle_index = intermediate_triangle->m_section_solid_triangle_index;
					chart->m_triangles.push_back(new_triangle);
					chart->m_parameterized_triangle_triangle_indices[triangle_index] = chart_triangle_index;
				}

				chart->build_subcharts();
				atlas->m_charts.push_back(chart);
				part_proxy->m_chart = chart;
			}
			else
			{
				lightmap->m_chart_references.push_back(NULL);
			}
		}
	}

	return atlas;
}

static void add_instanced_geometry_to_world_proxy(c_world_proxy *world_proxy)
{
	structure_bsp const *structure = global_structure_bsp_get();
	long definition_count = structure->instanced_geometry_definitions.count;
	long instance_count;
	long cluster_count;

	for (long definition_index = 0; definition_index < definition_count; definition_index++)
	{
		structure_instanced_geometry_definition const *definition_block = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, definition_index, structure_instanced_geometry_definition const);
		geometry_section const *section = &TAG_BLOCK_GET_ELEMENT(&definition_block->render_data, 0, structure_cluster_data const)->section;
		s_instanced_geometry_definition *definition_proxy = NULL;
		c_lightmap_intermediate_geometry *geometry = match_new(THIS_FILE, 1060, c_lightmap_intermediate_geometry);

		geometry->add_materials(&global_structure_bsp_get()->materials);
		geometry->add_section(section, 0, global_identity4x3, true, false, false);
		geometry->finish_building(NULL, NONE);
		if (geometry->has_triangles())
		{
			definition_proxy = match_new(THIS_FILE, 1075, s_instanced_geometry_definition);
			definition_proxy->m_parameterized_geometry = match_new(THIS_FILE, 1077, c_parameterized_geometry);
			definition_proxy->m_section = section;
			definition_proxy->m_parameterized_geometry->prepare(geometry);
			definition_proxy->m_parameterized_geometry->parametrize();
			definition_proxy->m_grid = match_new(THIS_FILE, 1084, c_nug)(k_structure_grid_dimension);
			definition_proxy->m_grid->add_geometry(geometry, NONE, false);
			if (!definition_proxy->m_grid->build(false))
			{
				match_delete(THIS_FILE, 1090, definition_proxy->m_grid);
				definition_proxy->m_grid = NULL;
			}
		}
		else
		{
			match_delete(THIS_FILE, 1098, geometry);
		}
		world_proxy->m_instanced_geometry_definitions.push_back(definition_proxy);
	}

	instance_count = structure->instanced_geometry_instances.count;
	for (long instance_index = 0; instance_index < instance_count; instance_index++)
	{
		structure_instanced_geometry_instance const *instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, instance_index, structure_instanced_geometry_instance const);
		s_instanced_geometry_definition *definition = world_proxy->m_instanced_geometry_definitions[instance->definition_block_index];
		c_poop_instance_proxy *instance_proxy = NULL;

		if (definition)
		{
			instance_proxy = match_new(THIS_FILE, 1115, c_poop_instance_proxy);
			instance_proxy->m_transform = instance->world_transform;
			instance_proxy->m_lightmap = match_new(THIS_FILE, 1118, s_section_lightmap);
			instance_proxy->m_definition_index = instance->definition_block_index;
			instance_proxy->m_only_for_light_probes = TEST_FLAG(instance->flags, 0);
			if (instance->lightmapping_policy == _instanced_geometry_lightmapping_policy_per_vertex)
			{
				instance_proxy->m_per_vertex = true;
			}
			else
			{
				definition->m_has_per_pixel_instance = true;
			}
			instance_proxy->m_lightmap->m_atlas = build_atlas(definition->m_parameterized_geometry, 0, definition->m_section, instance_proxy->m_lightmap);
			if (definition->m_grid)
			{
				instance_proxy->m_grid_element = match_new(THIS_FILE, 1137, c_nug_instance);
				instance_proxy->m_grid_element->m_nug = definition->m_grid;
				instance_proxy->m_grid_element->m_transform = instance_proxy->m_transform;
				instance_proxy->m_grid_element->m_owner = instance_proxy;
				world_proxy->m_structure_proxy->m_grid->add_element(instance_proxy->m_grid_element);
			}

			/* until a cluster that gets light has it */
			instance_proxy->m_unlit = true;
			instance_proxy->m_unrasterized = true;
		}
		world_proxy->m_instanced_geometries.push_back(instance_proxy);
	}

	cluster_count = structure->clusters.count;
	for (long cluster_index = 0; cluster_index < cluster_count; cluster_index++)
	{
		structure_cluster const *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, cluster_index, structure_cluster const);
		long cluster_instance_count = cluster->instanced_geometry_indices.count;

		for (long cluster_instance_num = 0; cluster_instance_num < cluster_instance_count; cluster_instance_num++)
		{
			short instance_index = *TAG_BLOCK_GET_ELEMENT(&cluster->instanced_geometry_indices, cluster_instance_num, short const);
			c_poop_instance_proxy *proxy = world_proxy->m_instanced_geometries[instance_index];

			if (proxy)
			{
				proxy->m_cluster_indices.push_back(cluster_index);
				if (!lightmap_cluster_is_unlit(cluster_index))
				{
					proxy->m_unlit = false;
				}
				if (!lightmap_cluster_is_unrasterized(cluster_index))
				{
					proxy->m_unrasterized = false;
				}
			}
		}
	}
}
