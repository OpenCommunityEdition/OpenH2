/* ---------- headers */

#include "cache/cache_files.h"
#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "main/console.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/objects.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/rasterizer_primitive.h"
#include "rasterizer/xbox/rasterizer_xbox_shader_submit.h"
#include "render/render.h"
#include "render/render_layers.h"
#include "render/render_lights.h"
#include "render/render_objects.h"
#include "render/render_structure.h"
#include "render/render_submit.h"
#include "render/render_visibility.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"

#include "cseries/cseries_platform.h"

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\render\\render_lights.cpp"

enum
{
	default_lights_count = 2
};

/* ---------- prototypes */

static void render_dynamic_light(long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry, bool cast_shadows);

/* ---------- globals */

static light_definition const default_light_definitions[default_lights_count] =
{
	{
		FLAG(_light_no_specular_bit) | FLAG(_light_no_shadow_bit),
		{ { 0 }, _light_type_spherical, 0, 0.0f, 0.0f, { 0 }, { 40000.0f, 0.0f } },
		{ 0, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.9f, 0.9f, 0.8f }, 0, { 0.9f, 0.9f, 0.8f }, 1.0f, 1.0f },
		{ { 0, "", 0, NONE }, 1, 0, { 0 }, 1.0f },
		0, 0, 0.0f, 0.0f,
		0, 0, 0.0f, 0.0f,
		0, 0, 0.0f, 0.0f,
		{ 0 },
		{ 0, 0, 0, _light_falloff_geometry_spherical },
		{ 0.0f },
		{ 0, "", 0, NONE }
	},
	{
		FLAG(_light_no_specular_bit) | FLAG(_light_no_shadow_bit),
		{ { 0 }, _light_type_spherical, 0, 0.0f, 0.0f, { 0 }, { 40000.0f, 0.0f } },
		{ 0, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.2f, 0.2f, 0.3f }, 0, { 0.2f, 0.2f, 0.3f }, 1.0f, 1.0f },
		{ { 0, "", 0, NONE }, 1, 0, { 0 }, 1.0f },
		0, 0, 0.0f, 0.0f,
		0, 0, 0.0f, 0.0f,
		0, 0, 0.0f, 0.0f,
		{ 0 },
		{ 0, 0, 0, _light_falloff_geometry_spherical },
		{ 0.0f },
		{ 0, "", 0, NONE }
	}
};

static light_state const default_light_states[default_lights_count] =
{
	{
		{ 2000.0f, 2000.0f, 2000.0f },
		{ 0.0f, 0.0f, 0.0f },
		0.0f,
		{ 0.0f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		1.0f,
		0.0f,
		1.0f,
		1.0f,
		{ 0.9f, 0.9f, 0.8f },
		{ 0.0f, 0.0f, 0.0f },
		2.0f,
		0.0f,
		1.0f,
		1.0f
	},
	{
		{ -2000.0f, -2000.0f, 500.0f },
		{ 0.0f, 0.0f, 0.0f },
		0.0f,
		{ 0.0f, 0.0f, 0.0f },
		{ 1.0f, 0.0f, 0.0f },
		{ 0.0f, 0.0f, 1.0f },
		1.0f,
		0.0f,
		1.0f,
		1.0f,
		{ 0.2f, 0.2f, 0.3f },
		{ 0.0f, 0.0f, 0.0f },
		2.0f,
		0.0f,
		1.0f,
		1.0f
	}
};

bool render_default_lighting_at_console = true;
bool render_default_lighting_automatic = true;
bool render_light_traversal = true;
long render_light_restrict_by_light_index = NONE;
bool debug_lights;
bool render_default_lighting;

/* ---------- code */

void render_lights(void)
{
	global_profile_lights_total = 0;
	global_profile_lights_active = 0;
	global_profile_objects_lit = 0;
	global_profile_objects_shadow_casting = 0;

	if (render_lights_enabled)
	{
		bool use_default_lighting = false;
		long scene_light_count;
		long scene_light_index;

		static profile_section profile_section_render_lights = { "render_lights", NONE, true };

		profile_enter(profile_section_render_lights);

		use_default_lighting = render_default_lighting ||
			(render_default_lighting_at_console && console_is_active()) ||
			(render_default_lighting_automatic && lights_get_static_light_count() == 0);
		scene_light_count = use_default_lighting ? default_lights_count : render_visibility_get_visible_light_count();
		global_profile_lights_total = scene_light_count;

		rasterizer_lights_begin();

		if (visibility_debug_subcluster_lighting_text_list)
		{
			console_clear();
		}

		for (scene_light_index = 0; scene_light_index < scene_light_count; scene_light_index++)
		{
			bool light_geometry_valid = true;
			long light_index;
			point_light *light;
			long light_parent_object_index;
			light_state const *state;
			long light_cluster_index;
			bool valid_geometry;
			light_definition const *definition;
			light_geometry geometry;
			long light_object_index;

			if (use_default_lighting)
			{
				light_index = NONE;
				light = NULL;

				match_assert(THIS_FILE, 313, (scene_light_index >= 0) && (scene_light_index < default_lights_count));

				state = &default_light_states[scene_light_index];
				light_cluster_index = NONE;
				definition = &default_light_definitions[scene_light_index];
				light_get_geometry_from_definition(definition, &geometry);
				light_build_intermediate_geometry(state, definition, &geometry);
				valid_geometry = true;
				light_object_index = NONE;
				light_parent_object_index = NONE;
			}
			else
			{
				light_index = render_visibility_get_visible_light(scene_light_index);
				light = light_get(light_index);
				state = &light->state;
				light_cluster_index = light->location.cluster_index;
				definition = light_definition_get(light->definition_index);
				valid_geometry = light_build_render_geometry(light_index, &geometry, true);

				if (valid_geometry)
				{
					light_geometry_valid = light_geometry_is_valid(tag_name_strip_path(tag_get_name(light->definition_index)), definition, &geometry);
				}

				light_object_index = light->object_index;
				light_parent_object_index = object_get_ultimate_parent(light_object_index);
			}

			{
				bool light_visible = rasterizer_light_visible(light_index, state, definition, &geometry);

				if (valid_geometry && light_visible && (render_light_restrict_by_light_index == NONE || render_light_restrict_by_light_index == light_index))
				{
					bool small_light = light_index != NONE && light != NULL && light->bounding_radius < 2.05f;
					bool traverse = light_index != NONE;

					traverse = traverse && render_light_traversal;

					if (light_geometry_valid && (light_cluster_index != NONE || !traverse))
					{
						bool visible = true;
						bool cast_shadows = !TEST_FLAG(definition->flags, _light_no_shadow_bit);

						if (debug_lights && light_index != NONE)
						{
							render_debug_light(small_light ? _debug_light_simple : _debug_light_normal, light_index, state, definition, &geometry);
						}

						render_visibility_light_begin(light_cluster_index, state, &geometry);

						if (light != NULL)
						{
							cast_shadows &= light->state.shadow_fade > 0.0f;
							visible = light->state.shadow_fade > 0.0f || light->state.illumination_fade > 0.0f;
						}

						if (small_light)
						{
							render_visibility_compute_lit_and_shadow_casting_objects_simple(definition, light_index);
							visible = true;
						}
						else if (traverse)
						{
							if (visible)
							{
								render_visibility_light_compute_lit_region(light->precomputed_structure_visibility_block_index);
								visible = render_visibility_find_visible_lit_region(cast_shadows);

								if (visible)
								{
									object_marker_begin();
									global_profile_lights_active++;

									if (visibility_debug_subcluster_lighting_text_list)
									{
										console_printf("light %d (%d)", scene_light_index, light_index);
									}

									render_visibility_find_lit_objects(definition, light_object_index, light_parent_object_index);

									if (cast_shadows)
									{
										render_visibility_find_shadow_casting_objects(definition, light_object_index, light_parent_object_index);
									}

									object_marker_end();
								}
							}
						}
						else
						{
							render_visibility_light_entire_visible_world(definition, light_object_index, light_parent_object_index);
							visible = true;
						}

						if (visible)
						{
							c_rasterizer_primitive_list::get_by_scene_type(_render_scene_type_lit)->reset();
							c_rasterizer_primitive_list::get_by_scene_type(_render_scene_type_shadow_casting)->reset();
							render_objects_submit_lit_objects(definition, light_object_index, light_parent_object_index);
							render_dynamic_light(light_index, state, definition, &geometry, cast_shadows);
						}

						render_visibility_light_end();
					}
					else
					{
						render_debug_light(_debug_light_outside_map, light_index, state, definition, &geometry);
					}
				}
			}
		}

		rasterizer_lights_end();

		profile_exit(profile_section_render_lights);
	}
}

static void render_dynamic_light(long light_index, light_state const *state, light_definition const *definition, light_geometry const *geometry, bool cast_shadows)
{
	real const maximum_depth = 1024.0f;

	static profile_section profile_section_render_dynamic_light = { "render_dynamic_light", NONE, true };

	profile_enter(profile_section_render_dynamic_light);

	rasterizer_light_begin(light_index, state, definition, geometry, maximum_depth);

	if (cast_shadows)
	{
		render_scene_geometry_profile(_render_scene_type_shadow_casting, _render_layer_stencil_shadow);
	}
#ifdef _XBOX
	else
	{
		rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
	}
#endif // _XBOX

	render_structure_build_lit_geometry();
	render_submit_scene(_render_scene_type_lit);

	render_scene_geometry_profile(_render_scene_type_lit, _render_layer_lightaccum_utility);
	render_scene_geometry_profile(_render_scene_type_lit, _render_layer_lightaccum);

	rasterizer_light_end();

	profile_exit(profile_section_render_dynamic_light);
}
