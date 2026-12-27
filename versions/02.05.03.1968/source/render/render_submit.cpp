/* ---------- headers */

#include <stdio.h>
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "effects/particle_system.h"
#include "geometry/geometry_definitions_new.h"
#include "interface/interface.h"
#include "math/real_math.h"
#include "models/model_skinning.h"
#include "models/render_model_definitions.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_models.h"
#include "rasterizer/rasterizer_text.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/xbox/rasterizer_xbox_environment.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_models.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_transparent_geometry.h"
#include "render/render.h"
#include "render/render_lod.h"
#include "render/render_structure.h"
#include "render/render_submit.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "shaders/shader_setup.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_submit.cpp"

/* ---------- types */

struct s_rasterizer_transparent_geometry_node_data
{
	s_rasterizer_model *model;
	s_model_skinning_matrix node_matrix;
	render_model_section const *section;
	render_model_section_data const *section_data;
	long part_index;
};

struct s_rasterizer_transparent_environment_node_data
{
	long shader_index;
	s_render_structure_material_strip *strip;
};

/* ---------- prototypes */

static void render_submit_models(long scene_type);
static void render_submit_model(long scene_type, long rendered_model_index);
static void render_submit_environment(long scene_type);

#ifdef _XBOX
static void transparent_geometry_node_draw(byte *user_data);
static void transparent_environment_node_draw(byte *user_data);
#endif // _XBOX

/* ---------- globals */

char const *render_scene_type_names[] =
{
	"VISIBLE",
	"LIT"
};

char const *geometry_type_names[k_render_submit_geometry_type_count] =
{
	"MODELS",
	"ENVIRONMENT",
	"TRANSPARENT",
	"SHADOWS",
	"PARTICLES",
	"SKY"
};

unsigned long g_render_submit_profile[k_renders_submit_profile_type_count][k_render_submit_geometry_type_count][k_render_submit_attribute_count];
bool render_submit_unordered_enabled;
long global_lighting_model;
bool render_submit_profile_enabled;

/* ---------- code */

void render_submit_dynamic_geometry(long scene_type, long shader_index, long global_lighting_model_index, rasterizer_primitive_rasterize_function rasterize, long user_data)
{
	long pass_count = 1;
	c_rasterizer_primitive_list *primitive_list = c_rasterizer_primitive_list::get_by_scene_type(scene_type);
	long pass;

	match_assert(THIS_FILE, 63, primitive_list!=NULL);

	pass = 0;
	while (pass_count)
	{
		primitive_list->add_primitive(shader_index, global_lighting_model_index, rasterize, user_data, pass);
		pass_count--;
		pass++;
	}
}

void render_submit_scene(long scene_type)
{
	global_lighting_model = 0;

	if (render_submit_unordered_enabled)
	{
		render_submit_models(scene_type);
		render_submit_environment(scene_type);
		c_particle_system::submit_systems(scene_type);
	}
	else
	{
		render_submit_environment(scene_type);
		render_submit_models(scene_type);
		c_particle_system::submit_systems(scene_type);
	}
}

void render_submit_profile_reset(void)
{
	csmemset(g_render_submit_profile, 0, sizeof(g_render_submit_profile));
}

void render_submit_profile_increment(long scene_type, long geom_type, long attribute)
{
	match_assert(THIS_FILE, 119, scene_type>=0 && scene_type<NUMBER_OF_RENDER_SCENE_TYPES);
	match_assert(THIS_FILE, 120, geom_type>=0 && geom_type<k_render_submit_geometry_type_count);
	match_assert(THIS_FILE, 121, attribute>=0 && attribute<k_render_submit_attribute_count);

	g_render_submit_profile[scene_type][geom_type][attribute] += 1;
}

void render_submit_profile_add(long scene_type, long geom_type, long attribute, long amount)
{
	match_assert(THIS_FILE, 132, scene_type>=0 && scene_type<NUMBER_OF_RENDER_SCENE_TYPES);
	match_assert(THIS_FILE, 133, geom_type>=0 && geom_type<k_render_submit_geometry_type_count);
	match_assert(THIS_FILE, 134, attribute>=0 && attribute<k_render_submit_attribute_count);
	match_assert(THIS_FILE, 135, amount>= 0);

	g_render_submit_profile[scene_type][geom_type][attribute] += amount;
}

unsigned long render_submit_profile_get(long scene_type, long geom_type, long attribute)
{
	match_assert(THIS_FILE, 145, scene_type>=0 && scene_type<NUMBER_OF_RENDER_SCENE_TYPES);
	match_assert(THIS_FILE, 146, geom_type>=0 && geom_type<k_render_submit_geometry_type_count);
	match_assert(THIS_FILE, 147, attribute>=0 && attribute<k_render_submit_attribute_count);

	return g_render_submit_profile[scene_type][geom_type][attribute];
}

void render_submit_profile_render(void)
{
	unsigned long totals[k_render_submit_attribute_count] = { 0, 0, 0, 0 };

	if (render_submit_profile_enabled)
	{
		char buffer[8192];

		interface_set_bitmap_text_draw_mode(0, NONE, 0, 0, 5, 0);
		strcpy(buffer, "");

		for (long scene_type = 0; scene_type <= _render_scene_type_lit; scene_type++)
		{
			sprintf(buffer + strlen(buffer), "%s|n", render_scene_type_names[scene_type]);
			sprintf(buffer + strlen(buffer), "%12s % 8s% 8s% 8s% 8s|n", "", "count", "prims", "calls", "indices");
			for (long geom_type = 0; geom_type < k_render_submit_geometry_type_count; geom_type++)
			{
				sprintf(buffer + strlen(buffer), "%12s ", geometry_type_names[geom_type]);
				for (long attribute = 0; attribute < k_render_submit_attribute_count; attribute++)
				{
					sprintf(buffer + strlen(buffer), "% 8d", render_submit_profile_get(scene_type, geom_type, attribute));
					totals[attribute] += render_submit_profile_get(scene_type, geom_type, attribute);
				}
				sprintf(buffer + strlen(buffer), "|n");
			}
			sprintf(buffer + strlen(buffer), "|n");
		}

		sprintf(buffer + strlen(buffer), "%12s % 8s% 8s% 8s% 8s|n", "", "count", "prims", "calls", "indices");
		sprintf(buffer + strlen(buffer), "%12s ", "TOTALS");
		for (long attribute = 0; attribute < k_render_submit_attribute_count; attribute++)
		{
			sprintf(buffer + strlen(buffer), "% 8d", totals[attribute]);
		}
		sprintf(buffer + strlen(buffer), "|n");

		rasterizer_draw_string(NULL, NULL, NULL, 0, buffer);
	}
}

/* ---------- private code */

static void render_submit_models(long scene_type)
{
	static profile_section profile_section_render_submit_models = { "render_submit_models", NONE, true };

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_submit);
	profile_enter(profile_section_render_submit_models);

	if (render_objects_enabled)
	{
		render_lod_rendered_models_iterate(scene_type, render_submit_model);
	}

	profile_exit(profile_section_render_submit_models);
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_submit);
}

static void render_submit_model(long scene_type, long rendered_model_index)
{
	u_render_submit_model_part model_part;
	s_rasterizer_model *model;
	render_model_definition *definition;

	model_part.rendered_model_index = rendered_model_index;
	model = rendered_model_get_rasterizer_model(rendered_model_index);
	definition = render_model_definition_get(model->render_model_index);
	model->diameter_in_pixels = render_projection_sphere_diameter_in_pixels(&render.projection, &model->object_node_matrices->position, 1.0f);

	match_assert(THIS_FILE, 330, model->object_node_matrices);

	render_submit_profile_increment(scene_type, _render_submit_geometry_type_models, _render_submit_attribute_count);

	for (long region_index = 0; region_index < definition->regions.count; region_index++)
	{
		model_part.region_index = region_index;
		model_part.section_index = model->region_section_indices[region_index];

		render_model_section *section = TAG_BLOCK_GET_ELEMENT(&definition->sections, model_part.section_index, render_model_section);

		if (section->section_info.total_vertex_count > 0 && section->section_info.total_triangle_count > 0 && section->section_info.total_part_count > 0)
		{
			render_model_section_data const *section_data = render_model_section_get_cached_section_data(section);

			for (long part_index = 0; part_index < section_data->geometry.parts.count; part_index++)
			{
				model_part.part_index = part_index;

				geometry_part *part = TAG_BLOCK_GET_ELEMENT(&section_data->geometry.parts, part_index, geometry_part);
				geometry_material *material = TAG_BLOCK_GET_ELEMENT(&definition->materials, part->material_index, geometry_material);

				if (!geometry_part_type_is_shadow_only(part->type))
				{
					if (material->shader.index == NONE)
					{
						static bool warn = true;

						if (warn)
						{
							warn = false;
							char const *name = model->object_index != NONE ? tag_get_name(model->render_model_index) : "(NONE)";
							error(_error_silent, "### WARNING model '%s' missing shader for part index #%d", name, model_part.part_index);
						}
						continue;
					}

					if (!geometry_part_type_is_transparent(part->type) || section->section_info.geometry_classification_OLD != _geometry_classification_rigid)
					{
						render_submit_profile_increment(scene_type, _render_submit_geometry_type_models, _render_submit_attribute_primitives);
						render_submit_dynamic_geometry(scene_type, material->shader.index, global_lighting_model, rasterize_model_part, model_part.user_data);
					}
#ifdef _XBOX
					else if (scene_type == _render_scene_type_visible)
					{
						s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
						long global_lighting_model_index = shader_setup_get_global_lighting_model_index(material->shader.index, global_lighting_model);

						if (global_lighting_model_index != NONE)
						{
							s_shader_postprocess_global_lighting_model *lighting_model = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, global_lighting_model, s_shader_postprocess_global_lighting_model);
							s_shader_postprocess_layer *layer = TAG_BLOCK_GET_ELEMENT(&lighting_model->layers, _render_layer_transparent, s_shader_postprocess_layer);

							if (layer->passes.count > 0)
							{
								s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

								if (node)
								{
									s_rasterizer_transparent_geometry_node_data *node_data;
									s_model_skinning_matrix const *node_matrix;
									real_point3d center_point;
									real_vector3d vector;
									s_model_skinning *skinning = NULL;

									skinning = rasterizer_model_get_skinning(model);
									node_matrix = model_skinning_get_node_matrix(skinning, section->rigid_node_index, NULL);
									node_data = (s_rasterizer_transparent_geometry_node_data *)node->render_func_data;
									center_point.x = node_matrix->x.l;
									center_point.y = node_matrix->y.l;
									center_point.z = node_matrix->z.l;

									match_assert(THIS_FILE, 426, sizeof(s_rasterizer_transparent_geometry_node_data)<=k_rasterizer_transparent_node_data_size);

									vector_from_points3d(&global_window_parameters.camera.position, &center_point, &vector);

									node_data->section = section;
									node_data->section_data = section_data;
									node_data->part_index = part_index;
									node_data->node_matrix = *node_matrix;
									node_data->model = model;

									node->sort_layer = 0;
									node->sort_order = 0;
									node->render_func = transparent_geometry_node_draw;
									node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &vector);
									node->centroid = center_point;
								}
							}
						}
					}
#endif // _XBOX
				}
			}
		}
	}
}

#ifdef _XBOX

static void transparent_geometry_node_draw(byte *user_data)
{
	s_shader_setup_data setup_result;
	s_rasterizer_transparent_geometry_node_data *data = (s_rasterizer_transparent_geometry_node_data *)user_data;
	geometry_part *part = TAG_BLOCK_GET_ELEMENT(&data->section_data->geometry.parts, data->part_index, geometry_part);
	render_model_definition *definition = render_model_definition_get(data->model->render_model_index);
	geometry_material *material = TAG_BLOCK_GET_ELEMENT(&definition->materials, part->material_index, geometry_material);

	match_assert(THIS_FILE, 253, part->type==_geometry_part_type_transparent);

	long index = shader_setup_get_global_lighting_model_index(material->shader.index, global_lighting_model);

	if (index != NONE)
	{
		match_assert(THIS_FILE, 258, data->model);

		rasterizer_submit_stipple(data->model->model_alpha / 255.0f);
		rasterizer_transparent_geometry_TIMBITS(&data->section_data->geometry, &data->section->section_info, part, NULL, material->shader.index, 0);

		IDirect3DDevice8_SetVertexData4f(global_d3d_device, 12, data->node_matrix.x.i, data->node_matrix.x.j, data->node_matrix.x.k, data->node_matrix.x.l);
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, 13, data->node_matrix.y.i, data->node_matrix.y.j, data->node_matrix.y.k, data->node_matrix.y.l);
		IDirect3DDevice8_SetVertexData4f(global_d3d_device, 14, data->node_matrix.z.i, data->node_matrix.z.j, data->node_matrix.z.k, data->node_matrix.z.l);

		shader_setup(material->shader.index, index, _render_layer_transparent, 0, 0, 0.0f, &setup_result);
		rasterizer_shader_submit(&setup_result);

		render_submit_profile_increment(_render_scene_type_visible, _render_submit_geometry_type_transparent, _render_submit_attribute_count);
		render_submit_profile_increment(_render_scene_type_visible, _render_submit_geometry_type_transparent, _render_submit_attribute_primitives);
		render_submit_profile_increment(_render_scene_type_visible, _render_submit_geometry_type_transparent, _render_submit_attribute_calls);
		render_submit_profile_add(_render_scene_type_visible, _render_submit_geometry_type_transparent, _render_submit_attribute_indices, part->indices_length);

		rasterizer_submit_indices(D3DPT_TRIANGLESTRIP, TAG_BLOCK_GET_ELEMENT(&data->section_data->geometry.strip_indices, part->strip_start_index, word), part->indices_length, material->shader.index);
		global_d3d_device->SetVertexShaderInput(0, 0, NULL);
	}
}

#endif // _XBOX

static void render_submit_environment(long scene_type)
{
	static profile_section profile_section_render_submit_environment = { "render_submit_environment", NONE, true };

	profile_attribute_enter_private(_profile_system_render, _profile_render_subsystem_submit);
	profile_enter(profile_section_render_submit_environment);

	if (render_environment_enabled)
	{
		render_submit_profile_increment(scene_type, _render_submit_geometry_type_environment, _render_submit_attribute_count);

		s_render_structure_built_geometry *built_geometry = render_structure_get_built_geometry(scene_type);
		structure_bsp *structure = global_structure_bsp_get();

		for (long strip_index = 0; strip_index < built_geometry->material_strip_count; strip_index++)
		{
			s_render_structure_material_strip *strip = &built_geometry->material_strips[strip_index];
			structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, strip->cluster_index, structure_cluster);
			structure_cluster_data const *data = structure_bsp_cluster_get_cached_data(cluster);
			geometry_part *geometry_part = TAG_BLOCK_GET_ELEMENT(&data->geometry.parts, strip->part_index, struct geometry_part);
			real_point3d point;

			rectangle3d_compute_nearest_point(&cluster->bounds, &render.camera.position, &point);
			built_geometry->diameter_in_pixels = render_projection_sphere_diameter_in_pixels(&render.projection, &point, 1.0f);

			if (!geometry_part_type_is_shadow_only(geometry_part->type))
			{
				geometry_material *material = TAG_BLOCK_GET_ELEMENT(&structure->materials, geometry_part->material_index, geometry_material);

				if (material->shader.index != NONE)
				{
					if (!geometry_part_type_is_transparent(geometry_part->type))
					{
						render_submit_profile_increment(scene_type, _render_submit_geometry_type_environment, _render_submit_attribute_primitives);
						render_submit_dynamic_geometry(scene_type, material->shader.index, global_lighting_model, rasterize_environment_strip, (long)strip);
					}
#ifdef _XBOX
					else if (scene_type == _render_scene_type_visible)
					{
						s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, material->shader.index);
						long global_lighting_model_index = shader_setup_get_global_lighting_model_index(material->shader.index, global_lighting_model);

						if (global_lighting_model_index != NONE)
						{
							s_shader_postprocess_global_lighting_model *lighting_model = TAG_BLOCK_GET_ELEMENT(&shader->postprocess_definition, global_lighting_model, s_shader_postprocess_global_lighting_model);
							s_shader_postprocess_layer *layer = TAG_BLOCK_GET_ELEMENT(&lighting_model->layers, _render_layer_transparent, s_shader_postprocess_layer);

							if (layer->passes.count > 0)
							{
								s_rasterizer_transparent_node *node = rasterizer_transparent_geometry_new_node();

								if (node)
								{
									s_rasterizer_transparent_environment_node_data *node_data = (s_rasterizer_transparent_environment_node_data *)node->render_func_data;
									real_vector3d vector;

									match_assert(THIS_FILE, 529, sizeof(s_rasterizer_transparent_environment_node_data)<=k_rasterizer_transparent_node_data_size);

									vector_from_points3d(&global_window_parameters.camera.position, &geometry_part->position, &vector);

									node_data->shader_index = material->shader.index;
									node_data->strip = strip;

									node->sort_layer = 0;
									node->sort_order = 0;
									node->render_func = transparent_environment_node_draw;
									node->z_sort = -dot_product3d(&global_window_parameters.camera.forward, &vector);
									node->centroid = geometry_part->position;
								}
							}
						}
					}
#endif // _XBOX
				}
			}
		}
	}

	profile_exit(profile_section_render_submit_environment);
	profile_attribute_exit_private(_profile_system_render, _profile_render_subsystem_submit);
}

#ifdef _XBOX

static void transparent_environment_node_draw(byte *user_data)
{
	s_rasterizer_transparent_environment_node_data *data = (s_rasterizer_transparent_environment_node_data *)user_data;
	long global_lighting_model_index = shader_setup_get_global_lighting_model_index(data->shader_index, global_lighting_model);

	if (global_lighting_model_index != NONE)
	{
		rasterize_environment_strip(data->shader_index, _render_scene_type_visible, global_lighting_model_index, _render_layer_transparent, 0, (long)data->strip);
	}
}

#endif // _XBOX
