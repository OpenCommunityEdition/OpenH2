/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "effects/particle_system.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "objects/lights.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/rasterizer_transparent_geometry.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_first_person.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_primitive.h"
#include "render/render_section_visibility.h"
#include "render/render_submit.h"
#include "render/render_visible_geometry.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility_collection.h"

/* ---------- constants */

#define THIS_FILE "..\\render\\render_first_person.cpp"

/* ---------- globals */

s_lit_first_person_collection c_first_person_model_renderer::m_lit_collections[MAXIMUM_FIRST_PERSON_DYNAMIC_LIGHTS];
short c_first_person_model_renderer::m_visible_section_indices[MAXIMUM_VISIBLE_FIRST_PERSON_SECTIONS];
long c_first_person_model_renderer::m_number_of_visible_sections = 0;
long c_first_person_model_renderer::m_num_of_dynamic_lights = 0;

/* ---------- public code */

void c_first_person_model_renderer::begin_scene()
{
	m_num_of_dynamic_lights = 0;
	m_number_of_visible_sections = 0;

	for (long section_index = 0; section_index < MAXIMUM_VISIBLE_FIRST_PERSON_SECTIONS; section_index++)
	{
		m_visible_section_indices[section_index] = NONE;
	}

	for (long collection_index = 0; collection_index < MAXIMUM_FIRST_PERSON_DYNAMIC_LIGHTS; collection_index++)
	{
		m_lit_collections[collection_index].light_index = NONE;
		m_lit_collections[collection_index].section_count = 0;
	}

	m_num_of_dynamic_lights = 0;
}

bool c_first_person_model_renderer::render_visible_sections(long render_pass, bool fog)
{
	rasterizer_transparent_geometry_insert_marker();

	unsigned long visible_mask = render_pass == _render_pass_all ? NONE :
		(render_pass == _render_pass_second ? FLAG(_render_visible_section_second_pass_bit) : FLAG(_render_visible_section_first_pass_bit));
	e_collection_type visibility_collection_type = _visibility_collection_type_camera;

	c_render_primitive_list::get_primitive_list_by_type(visibility_collection_type)->add_marker();
	c_particle_system::submit_systems(!fog);
	render_submit_active_camo_groups(visible_mask, !fog);

	for (long index = 0; index < m_number_of_visible_sections; index++)
	{
		short section_index = m_visible_section_indices[index];

		if (section_index != NONE)
		{
			s_render_visible_section *visible_section = render_visible_geometry_get_section(section_index);

			if ((visible_section->flags & visible_mask)
				&& TEST_BIT(visible_section->flags, _render_visible_section_visible_bit)
				&& visible_section->alpha > 0
				&& visible_section->model_group_index == k_render_visible_section_model_group_none)
			{
				byte pixels_div_4 = render_visible_geometry_get_section_screen_pixels_div_4_private(section_index);
				long region_index = visible_section->region_index;
				long shader_effect_index = render_visible_geometry_get_section_effect_private(section_index);
				geometry_section *section = render_visible_geometry_get_geometry_section(section_index, TEST_BIT(visible_section->flags, _render_visible_section_instanced_geometry_bit), false);

				if (section)
				{
					for (long part_index = 0; part_index < section->parts.count; part_index++)
					{
						render_part_info info;

						if (render_visible_geometry_get_geometry_section_part_info(section_index, part_index, region_index, &info)
							&& render_visible_geometry_part_is_visible(section_index, part_index, visible_section->subpart_visible_bitvector))
						{
							long shader_index = info.shader_index;

							if (shader_effect_index != NONE)
							{
								shader_index = shader_effect_index;
							}

							if (shader_index != NONE)
							{
								render_create_section_part_render_primitive(visibility_collection_type, section_index, part_index,
									pixels_div_4, &info, shader_index, false, NONE, 0);
							}
						}
					}
				}
			}
		}
	}

	if (fog)
	{
		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_fog);
	}
	else
	{
		g_rasterizer_stencil_in_use = false;
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_sky);
		g_rasterizer_stencil_in_use = true;

		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_lightmap_indirect);
		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_environment_map);
		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_decal);
		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_selfillumination);
		render_scene_geometry_profile(_visibility_collection_type_camera, _render_layer_overlay);

		g_rasterizer_stencil_in_use = false;
		rasterizer_set_stencil_mode(_rasterizer_stencil_mode_none);
		g_rasterizer_stencil_in_use = true;

		rasterizer_transparent_geometry_draw();
		rasterizer_transparent_geometry_stop();
	}

	c_render_primitive_list::get_primitive_list_by_type(visibility_collection_type)->clear_marker();

	return true;
}

void c_first_person_model_renderer::create_dynamic_light_render_primitives(long collection_index, long render_pass)
{
	e_collection_type collection_type = _visibility_collection_type_light;

	c_render_primitive_list::reset_primitive_list(collection_type);

	if (m_lit_collections[collection_index].section_count > 0)
	{
		long first_section_index = render_section_visibility_get_camera_sections_last_count();

		render_section_visibility_append_lit_sections(m_lit_collections[collection_index].sections, m_lit_collections[collection_index].section_count);

		unsigned long visible_mask = render_pass == _render_pass_all ? NONE :
			(render_pass == _render_pass_second ? FLAG(_render_visible_section_second_pass_bit) : FLAG(_render_visible_section_first_pass_bit));

		for (long index = 0; index < m_lit_collections[collection_index].section_count; index++)
		{
			long section_index = first_section_index + index;
			s_render_visible_section *visible_section = &m_lit_collections[collection_index].sections[index];

			if ((visible_section->flags & visible_mask)
				&& TEST_BIT(visible_section->flags, _render_visible_section_visible_bit)
				&& visible_section->alpha > 0
				&& visible_section->model_group_index == k_render_visible_section_model_group_none)
			{
				byte pixels_div_4 = render_visible_geometry_get_section_screen_pixels_div_4_private(section_index);
				long region_index = visible_section->region_index;
				long shader_effect_index = render_visible_geometry_get_section_effect_private(section_index);
				geometry_section *section = render_visible_geometry_get_geometry_section(section_index, TEST_BIT(visible_section->flags, _render_visible_section_instanced_geometry_bit), false);

				if (section)
				{
					for (long part_index = 0; part_index < section->parts.count; part_index++)
					{
						render_part_info info;

						if (render_visible_geometry_get_geometry_section_part_info(section_index, part_index, region_index, &info)
							&& render_visible_geometry_part_is_visible(section_index, part_index, visible_section->subpart_visible_bitvector))
						{
							long shader_index = info.shader_index;

							if (shader_effect_index != NONE)
							{
								shader_index = shader_effect_index;
							}

							if (shader_index != NONE)
							{
								render_create_section_part_render_primitive(collection_type, section_index, part_index,
									pixels_div_4, &info, shader_index, true, NONE, 0);
							}
						}
					}
				}
			}
		}
	}
}

bool c_first_person_model_renderer::render_lit_sections(long render_pass)
{
	real shadow_extrusion = 1024.0f;

	for (long collection_index = 0; collection_index < m_num_of_dynamic_lights; collection_index++)
	{
		if (m_lit_collections[collection_index].section_count > 0)
		{
			static profile_section profile_section_render_dynamic_light = { "render_dynamic_light", NONE, true };
			profile_enter(profile_section_render_dynamic_light);

			long light_index = m_lit_collections[collection_index].light_index;
			light_datum *light = DATUM_GET(light_data, light_index, light_datum);
			light_definition *light_definition = (struct light_definition *)tag_get(LIGHT_DEFINITION_TAG, light->definition_index);
			long light_object_index = NONE;
			long ultimate_parent_object_index = NONE;
			light_geometry geometry;
			bool geometry_initialized = false;

			light_build_render_geometry(light_index, &geometry, true, &geometry_initialized);
			match_assert(THIS_FILE, 248, geometry_initialized);

			if (light->object_attachment_index != NONE)
			{
				light_object_index = light->attached_object_index;
				ultimate_parent_object_index = object_get_ultimate_parent(light_object_index);
			}

			create_dynamic_light_render_primitives(collection_index, render_pass);

			rasterizer_light_begin(light_index, &light->state, light_definition, &geometry, shadow_extrusion, false, 1.0f);
			global_render_light_flags_enable();
			global_render_light_set_flag(_global_render_light_is_spherical_bit, light_type_is_spherical(geometry.geometry_type));
			global_render_light_set_flag(_global_render_light_has_specular_bit,
				global_rasterizer_state.light.specular_color.red > 0.0f
				|| global_rasterizer_state.light.specular_color.green > 0.0f
				|| global_rasterizer_state.light.specular_color.blue > 0.0f);
			global_render_light_set_flag(_global_render_light_casts_shadows_bit, false);
			global_render_light_set_flag(_global_render_light_is_self_shadowing_bit, false);
			global_render_light_set_flag(_global_render_light_shadow_3_tap_bit, false);
			global_render_light_set_flag(_global_render_light_is_lightmap_bit, false);

			render_scene_geometry_profile(_visibility_collection_type_light, _render_layer_shadow_buffer_apply);
			render_scene_geometry_profile(_visibility_collection_type_light, _render_layer_lightaccum_albedo);
			render_scene_geometry_profile(_visibility_collection_type_light, _render_layer_lightaccum_diffuse);

			if (render_light_requires_secondary_layer())
			{
				render_scene_geometry_profile(_visibility_collection_type_light, _render_layer_lightaccum_specular);
			}

			rasterizer_light_end();
			global_render_light_flags_disable();

			profile_exit(profile_section_render_dynamic_light);
		}
	}

	return true;
}

bool c_first_person_model_renderer::render_transparency()
{
	rasterizer_transparent_geometry_draw();
	rasterizer_transparent_geometry_stop();
	rasterizer_transparent_geometry_clear_marker();

	return true;
}
