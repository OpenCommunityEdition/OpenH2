#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#undef memset
#undef memcpy
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "creatures/creatures.h"
#include "cutscene/cinematics.h"
#include "game/game_globals.h"
#include "interface/first_person_weapons.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/render_models.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_globals.h"
#include "rasterizer/rasterizer_lights.h"
#include "rasterizer/rasterizer_profile.h"
#include "rasterizer/rasterizer_settings.h"
#include "rasterizer/dx9/rasterizer_dx9.h"
#include "rasterizer/dx9/rasterizer_dx9_submit.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "rasterizer/xbox/rasterizer_xbox_porn_dof.h"
#include "rasterizer/xbox/rasterizer_xbox_shadowbuffer.h"
#include "rasterizer/xbox/rasterizer_xbox_targets.h"
#include "render/render.h"
#include "render/render_cameras.h"
#include "render/render_debug.h"
#include "render/render_first_person.h"
#include "render/render_layers.h"
#include "render/render_light_suppression.h"
#include "render/render_lights.h"
#include "render/render_objects.h"
#include "render/render_primitive.h"
#include "render/render_section_visibility.h"
#include "render/render_submit.h"
#include "render/render_visible_geometry.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "visibility/visibility.h"
#include "visibility/visibility_collection.h"
#include "visibility/visibility_portal_traversal.h"
#include "visibility/visibility_projections_and_volumes.h"

#undef profile_enter
#undef profile_exit
void profile_enter(wchar_t const *name);
void profile_exit(void);
void profile_render_enter(wchar_t const *name);
void profile_render_exit(void);

class c_render_light_profile_scope
{
public:
	explicit c_render_light_profile_scope(wchar_t const *name)
	{
		profile_render_enter(name);
	}

	~c_render_light_profile_scope()
	{
		profile_render_exit();
	}
};

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\render\\render_lights.cpp"

#ifdef TAG_BUILD
#define NO_TAG_REFERENCE { (unsigned long)NONE, "", 0, NONE }
#else
#define NO_TAG_REFERENCE { (unsigned long)NONE, NONE }
#endif

enum
{
	MAXIMUM_RENDERED_LIGHTS = 128,
	MAXIMUM_RENDERED_LIGHTMAP_SHADOWS = 32,
	k_maximum_active_lights = 3,
	k_maximum_active_lightmap_shadows = 4
};

/* ---------- types */

struct s_oriented_bounding_box
{
	real_matrix4x3 matrix;
	real_vector3d extents;
};

/* ---------- prototypes */

static void render_cinematic_shadows(void);
long get_rendered_lights(c_static_array<s_incoming_light, MAXIMUM_RENDERED_LIGHTS> &lights);
static void force_orthogonal(real_vector3d *forward, real_vector3d *up);
static void render_light_add_parent_biped(c_visibility_collection *collection, long object_index, bool cast_shadows);
long get_rendered_lightmap_shadows(c_static_array<s_incoming_light, MAXIMUM_RENDERED_LIGHTMAP_SHADOWS> &shadows, c_index_collection *objects, long depth_range);
static bool render_lightmap_shadow(long object_index, short unused, real fade);
static bool obb_visible(s_oriented_bounding_box *obb);
void render_lightmap_shadow_calculate_radius(long object_index, real_point3d const *position, real_vector3d const *forward, real *frustum_radius, real *projected_radius);
static bool render_object_simple_lightmap_shadow_setup(void);
static void render_object_simple_lightmap_shadow(long object_index, real opacity);
static bool cinematic_lightmap_shadows_visible(void);

/* ---------- globals */

bool render_default_lighting_automatic = true;
bool render_light_traversal = true;
long render_light_restrict_by_light_index = NONE;

bool k_render_shadow_force_self_shadow;
bool k_render_debug_lightmap_shadows;
static bool simple_lightmap_shadow_needs_setup;
static bool simple_lightmap_shadow_available;
static bool cinematic_lightmap_shadow_enabled;
bool render_default_lighting;
bool render_default_lighting_at_console;
bool render_lights_specular_fade_disable;
bool debug_lights;
bool debug_light_passes;

c_environment_light_suppressor g_light_suppressors[k_number_of_player_windows];
static c_environment_light_suppressor g_lightmap_shadow_suppressors[k_number_of_player_windows];

/* ---------- code */

void enable_render_light_suppressor(void)
{
	render_light_suppressor_enabled = true;
}

void disable_render_light_suppressor(void)
{
	render_light_suppressor_enabled = false;
}

void global_render_light_flags_enable(void)
{
	match_assert(THIS_FILE, 93, render.__render_light_flags_are_enabled==false);

	render.__render_light_flags_are_enabled = true;
	render.__render_light_flags = 0;
}

void global_render_light_flags_disable(void)
{
	match_assert(THIS_FILE, 102, render.__render_light_flags_are_enabled==true);

	render.__render_light_flags_are_enabled = false;
	render.__render_light_flags = 0;
}

void global_render_light_set_flag(long flag, bool value)
{
	match_assert(THIS_FILE, 112, render.__render_light_flags_are_enabled==true);

	SET_FLAG(render.__render_light_flags, flag, value);
}

bool global_render_light_get_flag(long flag)
{
	match_assert(THIS_FILE, 120, render.__render_light_flags_are_enabled==true);

	return TEST_FLAG(render.__render_light_flags, flag);
}

bool render_light_requires_secondary_layer(void)
{
	return global_render_light_get_flag(_global_render_light_is_spherical_bit) && global_render_light_get_flag(_global_render_light_has_specular_bit);
}

long render_light_get_implementation_shadow_buffer_generate(bool skinned, bool first_person)
{
	long implementation = NONE;

	if (first_person)
	{
		implementation = NONE;
	}
	else if (skinned)
	{
		if (global_render_light_get_flag(_global_render_light_is_lightmap_bit) && !global_render_light_get_flag(_global_render_light_is_self_shadowing_bit))
		{
			implementation = _shadow_buffer_generate_implementation_skinned_lightmap;
		}
		else if (!global_render_light_get_flag(_global_render_light_is_cinematic_shadow_bit))
		{
			implementation = _shadow_buffer_generate_implementation_skinned;
		}
		else
		{
			implementation = _shadow_buffer_generate_implementation_skinned_cinematic_shadow;
		}
	}
	else
	{
		implementation = _shadow_buffer_generate_implementation_rigid;
	}

	return implementation;
}

void render_light_set_cinematic_shadow(bool enable, long object_index, string_id marker_id, real radius)
{
	bool found = false;

	if (object_index != NONE)
	{
		long index;

		for (index = 0; index < render_globals.cinematic_shadow_count; index++)
		{
			if (render_globals.cinematic_shadows[index].object_index == object_index)
			{
				found = true;
				break;
			}
		}

		if (found)
		{
			if (enable)
			{
				s_render_cinematic_shadow *shadow = &render_globals.cinematic_shadows[index];

				shadow->marker_id = marker_id;
				shadow->radius = radius;
			}
			else
			{
				render_globals.cinematic_shadow_count--;

				if (index < render_globals.cinematic_shadow_count)
				{
					memcpy(&render_globals.cinematic_shadows[index], &render_globals.cinematic_shadows[render_globals.cinematic_shadow_count], sizeof(s_render_cinematic_shadow));
				}
			}
		}
		else if (enable)
		{
			if (render_globals.cinematic_shadow_count < NUMBEROF(render_globals.cinematic_shadows))
			{
				s_render_cinematic_shadow *shadow = &render_globals.cinematic_shadows[render_globals.cinematic_shadow_count++];

				shadow->object_index = object_index;
				shadow->marker_id = marker_id;
				shadow->radius = radius;
			}
			else
			{
				error(_error_silent, "ERROR: Ran out of cinematic shadow slots");
			}
		}
	}
}

void render_dynamic_light(long light_index, light_state const *state, long definition_index, long object_index, long ultimate_parent_object_index, light_geometry const *geometry, c_visibility_collection *collection, bool cast_shadows, real light_scale)
{
	real shadow_extrusion = 1024.0f;
	light_definition *definition = light_definition_get(definition_index);

	profile_enter(L"render_dynamic_light");

	render_submit_create_visible_render_primitives(_render_pass_all);

	if (cast_shadows)
	{
		c_render_primitive_list *primitive_list = c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_shadow_casting);

		cast_shadows = !primitive_list->layer_is_empty(_render_layer_shadow_buffer_generate);
	}

	rasterizer_light_begin(light_index, state, definition, geometry, shadow_extrusion, cast_shadows, light_scale);
	global_render_light_flags_enable();

	if (!cinematic_in_progress() && light_type_is_spherical(definition->geometry.geometry_type))
	{
		global_rasterizer_state.light.specular_color.red = 0.0f;
		global_rasterizer_state.light.specular_color.green = 0.0f;
		global_rasterizer_state.light.specular_color.blue = 0.0f;
	}

	global_render_light_set_flag(_global_render_light_is_spherical_bit, light_type_is_spherical(geometry->geometry_type));
	global_render_light_set_flag(_global_render_light_has_specular_bit,
		global_rasterizer_state.light.specular_color.red > 0.01f
		|| global_rasterizer_state.light.specular_color.green > 0.01f
		|| global_rasterizer_state.light.specular_color.blue > 0.01f);

	if (cast_shadows && !global_render_light_get_flag(_global_render_light_is_spherical_bit))
	{
		global_render_light_set_flag(_global_render_light_casts_shadows_bit, cast_shadows);
		global_render_light_set_flag(_global_render_light_is_self_shadowing_bit, cast_shadows);
		global_render_light_set_flag(_global_render_light_shadow_3_tap_bit,
			global_rasterizer_state.light.shadow_tap_fade > 0.0f && definition->geometry.shadow_tap_bias != _light_shadow_tap_bias_1_tap);
	}
	else
	{
		global_render_light_set_flag(_global_render_light_casts_shadows_bit, false);
		global_render_light_set_flag(_global_render_light_is_self_shadowing_bit, false);
		global_render_light_set_flag(_global_render_light_shadow_3_tap_bit, false);
	}

	global_render_light_set_flag(_global_render_light_is_lightmap_bit, false);

	if (global_render_light_get_flag(_global_render_light_casts_shadows_bit))
	{
		c_render_light_profile_scope scope(L"shadow_buffer_generate");
		rasterizer_shadowbuffer_begin(light_index, state, definition, geometry);
		profile_enter(L"rsgp_render_layer_shadow_buffer_generate");
		render_scene_geometry(_visibility_collection_type_light, _render_layer_shadow_buffer_generate, NONE);
		profile_exit();
	}

	if (global_render_light_get_flag(_global_render_light_casts_shadows_bit)
		|| global_render_light_get_flag(_global_render_light_has_specular_bit)
		|| TEST_FLAG(definition->flags, _light_render_first_person_only_bit))
	{
		c_render_light_profile_scope scope(L"shadow_buffer_apply");
		profile_enter(L"rsgp_render_layer_shadow_buffer_apply");
		render_scene_geometry(_visibility_collection_type_light, _render_layer_shadow_buffer_apply, NONE);
		profile_exit();
	}

	if (cinematic_in_progress() && global_render_light_get_flag(_global_render_light_casts_shadows_bit) && render_globals.cinematic_shadow_count > 0)
	{
		render_cinematic_shadows();
	}

	profile_render_enter(L"lightaccum_albedo");
	profile_enter(L"rsgp_render_layer_lightaccum_albedo");
	render_scene_geometry(_visibility_collection_type_light, _render_layer_lightaccum_albedo, NONE);
	profile_exit();
	profile_render_exit();
	profile_render_enter(L"lightaccum_diffuse");
	profile_enter(L"rsgp_render_layer_lightaccum_diffuse");
	render_scene_geometry(_visibility_collection_type_light, _render_layer_lightaccum_diffuse, NONE);
	profile_exit();
	profile_render_exit();

	if (render_light_requires_secondary_layer())
	{
		c_render_light_profile_scope scope(L"lightaccum_specular");
		profile_enter(L"rsgp_render_layer_lightaccum_specular");
		render_scene_geometry(_visibility_collection_type_light, _render_layer_lightaccum_specular, NONE);
		profile_exit();
	}

	rasterizer_light_end();
	global_render_light_flags_disable();
	profile_exit();
}

static void render_cinematic_shadows(void)
{
	bool rendered_cinematic_shadow = false;
	c_visibility_collection *collection = render_section_visibility_get_collection();
	c_index_collection *lit_objects = collection->get_objects();
	long original_model_group_count = render_section_visibility_get_model_group_count();
	long max_model_group_index = 0;

	for (long index = 0; index < render_globals.cinematic_shadow_count; index++)
	{
		long item_index = lit_objects->contains_index(render_globals.cinematic_shadows[index].object_index);

		if (item_index != NONE && TEST_FLAG(lit_objects->get_flags(item_index), _visible_item_lit_bit))
		{
			object_marker marker;
			real_rectangle3d projected_bounds;
			visibility_projection *projection = &collection->get_region()->projections[0];

			if (object_get_markers_by_string_id(render_globals.cinematic_shadows[index].object_index, render_globals.cinematic_shadows[index].marker_id, &marker, 1) > 0
				&& visibility_project_sphere(projection, &marker.matrix.position, render_globals.cinematic_shadows[index].radius, &projected_bounds))
			{
				c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_lit)->add_marker();

				projected_bounds.x0 = MAX(projected_bounds.x0, projection->volume.frustum_bounds.x0);
				projected_bounds.x1 = MIN(projected_bounds.x1, projection->volume.frustum_bounds.x1);
				projected_bounds.y0 = MAX(projected_bounds.y0, projection->volume.frustum_bounds.y0);
				projected_bounds.y1 = MIN(projected_bounds.y1, projection->volume.frustum_bounds.y1);

				if (rasterizer_debug_options.shadow_buffer_cinematic_debug)
				{
					visibility_draw_projected_box(&collection->get_region()->projections[0], &projected_bounds, global_real_argb_blue);
				}

				collection->create_render_visible_sections_from_object(item_index, false, &max_model_group_index, index + original_model_group_count, true);
				render_section_visibility_create_section_render_primitives(_visibility_collection_type_cinematic_shadow, FLAG(_render_visible_section_lit_bit), index + original_model_group_count);
				rasterizer_shadow_buffer_set_cinematic_shadow_projection(&projected_bounds, &projection->volume.frustum_bounds);

				profile_render_enter(L"cine_shadow_buffer_generate");
				profile_enter(L"rsgp_render_layer_shadow_buffer_generate");
				render_scene_geometry(_visibility_collection_type_light, _render_layer_shadow_buffer_generate, NONE);
				profile_exit();
				profile_render_exit();
				profile_render_enter(L"cine_shadow_buffer_apply");
				profile_enter(L"rsgp_render_layer_shadow_buffer_apply");
				render_scene_geometry(_visibility_collection_type_light, _render_layer_shadow_buffer_apply, NONE);
				profile_exit();
				profile_render_exit();

				c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_lit)->clear_marker();
				rendered_cinematic_shadow = true;
			}
		}
	}

	render_section_visibility_set_model_group_count(original_model_group_count);

	if (rendered_cinematic_shadow)
	{
		render_submit_create_visible_render_primitives(_render_pass_all);
	}
}

void render_lights_profile_reset(long scene_light_count)
{
	global_profile_lights_total = 0;
	global_profile_lights_active = 0;
	global_profile_objects_lit = 0;
	global_profile_objects_shadow_casting = 0;
	global_profile_lights_total = scene_light_count;
}

bool render_light_is_active_according_to_first_third_person_flags(long light_index)
{
	bool active = false;

	if (light_index != NONE)
	{
		light_datum *light = light_get(light_index);
		light_definition *light_definition = light_definition_get(light->definition_index);
		match_assert(THIS_FILE, 626, light_definition);
		bool is_first_person_object = false;

		if (light->object_attachment_index != NONE)
		{
			is_first_person_object = render_object_is_first_person(light->attached_object_index);
		}

		if ((TEST_FLAG(light_definition->flags, _light_render_first_person_only_bit) && !is_first_person_object)
			|| (TEST_FLAG(light_definition->flags, _light_render_third_person_only_bit) && is_first_person_object))
		{
		}
		else
		{
			active = true;
		}
	}

	return active;
}

bool render_lights_should_render_light(long light_index, light_geometry *geometry)
{
	bool light_visible = false;
	bool light_renderable = false;
	bool result = true;

	match_assert(THIS_FILE, 657, geometry);

	if (light_index != NONE && light_potentially_visible(light_index))
	{
		light_datum *light = light_get(light_index);
		light_definition *definition = light_definition_get(light->definition_index);

		if (render_light_is_active_according_to_first_third_person_flags(light_index))
		{
			light_state *state = &light->state;

			bool geometry_initialized = false;

			light_renderable = light_build_render_geometry(light_index, geometry, true, &geometry_initialized);
			match_assert(THIS_FILE, 672, !light_renderable || geometry_initialized);
			light_visible = rasterizer_light_visible(light_index, state, definition, geometry);
		}

		if (light_renderable)
		{
			bool valid = light_geometry_is_valid(tag_name_strip_path(tag_get_name(light->definition_index)), definition, geometry);

			result = valid;
		}

		if (render.split_screen_lod.splitscreen_lights_only)
		{
			result &= TEST_FLAG(definition->flags, _light_render_in_splitscreen_bit);
		}

		if (TEST_FLAG(light->flags, _light_cinematic_only_bit))
		{
			result &= cinematic_in_progress();
		}

		result &= render_light_restrict_by_light_index == NONE || render_light_restrict_by_light_index == light_index;
		result &= (render_default_lighting_at_console && console_is_active()) == false;
		result &= light_renderable;
		result &= light_visible;
		result &= light->location.cluster_index != NONE
			|| (TEST_FLAG(definition->flags, _light_render_first_person_only_bit) && TEST_FLAG(definition->flags, _light_first_person_move_to_camera_bit));
	}
	else
	{
		result = false;
	}

	return result;
}

void render_light_visibility_postprocess(c_visibility_collection *collection, long light_index, long definition_index, long object_index, long ultimate_parent_object_index, bool spherical, bool *cast_shadows)
{
	light_datum *light = light_get(light_index);
	light_definition *light_definition = light_definition_get(definition_index);
	match_assert(THIS_FILE, 729, light_definition);

	if (TEST_FLAG(light_definition->flags, _light_environment_doesnt_cast_stencil_shadows_bit))
	{
		collection->postprocess_filter_force_lit_and_shadow_casting(true, false, false, true, true, NONE);
	}

	if (TEST_FLAG(light_definition->flags, _light_objects_dont_cast_stencil_shadows_bit))
	{
		collection->postprocess_filter_force_lit_and_shadow_casting(true, false, true, false, false, NONE);
	}

	if (TEST_FLAG(light_definition->flags, _light_ignore_parent_object_bit)
		|| TEST_FLAG(light_definition->flags, _light_dont_shadow_parent_bit)
		|| TEST_FLAG(light_definition->flags, _light_ignore_all_parents_bit))
	{
		bool lit = !TEST_FLAG(light_definition->flags, _light_ignore_parent_object_bit) || !TEST_FLAG(light_definition->flags, _light_ignore_all_parents_bit);
		bool shadow_casting = !TEST_FLAG(light_definition->flags, _light_dont_shadow_parent_bit) || !TEST_FLAG(light_definition->flags, _light_ignore_all_parents_bit);

		collection->postprocess_filter_force_lit_and_shadow_casting(lit, shadow_casting, true, false, false, object_index);

		if (object_index != ultimate_parent_object_index)
		{
			collection->postprocess_filter_force_lit_and_shadow_casting(lit, shadow_casting, true, false, false, ultimate_parent_object_index);
		}
	}
	else if (TEST_FLAG(light_definition->flags, _light_ignore_all_parents_bit))
	{
		collection->postprocess_filter_force_lit_and_shadow_casting(false, false, true, false, false, ultimate_parent_object_index);
	}

	if (collection->get_clusters()->get_count() > 0
		&& TEST_FLAG(light_definition->flags, _light_force_cast_environment_shadows_through_portals_bit)
		&& collection->get_clusters()->get_count() > 1)
	{
		light->state.shadow_fade = 1.0f;

		/* an original bug: this tests the pointer, so shadows are never forced on */
		if (!cast_shadows
			&& !spherical
			&& render_layer_enabled(_render_layer_shadow_buffer_generate)
			&& render_layer_enabled(_render_layer_shadow_buffer_apply))
		{
			*cast_shadows = collection->postprocess_filter_force_lit_and_shadow_casting(true, true, false, true, false, NONE);
		}
	}
}

long get_rendered_lights(c_static_array<s_incoming_light, MAXIMUM_RENDERED_LIGHTS> &lights)
{
	long light_count = 0;
	long suppressor_index = PIN(render.player_window_index, 0, k_number_of_player_windows - 1);
	c_visibility_collection *camera_collection = visibility_collection_get_global_camera_collection();
	c_index_collection *camera_lights = camera_collection->get_lights();
	long visible_light_count = camera_lights->get_count();

	for (long index = 0; index < visible_light_count; index++)
	{
		long light_index = camera_lights->get_item(index);
		light_geometry geometry;

		if (light_index != NONE && render_lights_should_render_light(light_index, &geometry) && light_count < MAXIMUM_RENDERED_LIGHTS)
		{
			light_datum *light = light_get(light_index);
			light_definition *definition = light_definition_get(light->definition_index);
			long light_object_index = light->attached_object_index;
			long ultimate_parent_object_index = object_get_ultimate_parent(light_object_index);
			real_point3d center;
			real radius;

			light_get_bounding_sphere(light_index, &center, &radius);

			lights[light_count].light_index = light_index;
			lights[light_count].object_index = ultimate_parent_object_index;
			lights[light_count].scale = light->state.illumination_fade;
			lights[light_count].screen_size = render_projection_sphere_diameter_in_pixels(&render.projection, &center, radius);
			lights[light_count].attached_to_weapon = light_object_index != NONE && object_get_type(light_object_index) == _object_type_weapon;
			lights[light_count].first_person = render_object_is_first_person(ultimate_parent_object_index);
			lights[light_count].render_first_person_only = TEST_FLAG(definition->flags, _light_render_first_person_only_bit);
			lights[light_count].framerate_killer = TEST_FLAG(definition->flags, _light_framerate_killer_bit);
			light_count++;
		}
	}

	g_light_suppressors[suppressor_index].add_light_list(lights.get_elements(), light_count);
	light_count = g_light_suppressors[suppressor_index].get_light_render_list(lights.get_elements(), k_maximum_active_lights, 0.01f);

	return light_count;
}

void render_lights_new(void)
{
	c_static_array<s_incoming_light, MAXIMUM_RENDERED_LIGHTS> lights;
	long visible_light_count = get_rendered_lights(lights);
	long rendered_light_count = 0;
	real const minimum_scale = 0.07f;

	for (long index = 0; index < visible_light_count; index++)
	{
		bool light_casts_shadows = false;
		bool small_light = false;
		long light_index = lights[index].light_index;

		if (debug_light_suppressor == _debug_light_suppressor_lights)
		{
			c_static_string<256> str;
			real_point3d point;
			real radius;

			light_get_bounding_sphere(lights[index].light_index, &point, &radius);
			str.append_print("%d: %f, %f", index, lights[index].scale, lights[index].screen_size);
			render_debug_string_at_point(&point, str.get_string(), global_real_argb_yellow);
		}

		if (lights[index].scale > minimum_scale)
		{
			long object_index = NONE;
			long ultimate_parent_object_index = NONE;
			light_datum *light = light_get(light_index);
			light_definition *light_definition = light_definition_get(light->definition_index);
			match_assert(THIS_FILE, 905, light_definition);
			long light_collection_flags = 0;
			light_geometry geometry;
			bool geometry_initialized = false;

			if (light->object_attachment_index != NONE)
			{
				object_index = light->attached_object_index;
				ultimate_parent_object_index = object_get_ultimate_parent(object_index);

				if (TEST_FLAG(light_definition->flags, _light_render_first_person_only_bit) && !TEST_FLAG(light_definition->flags, _light_first_person_move_to_camera_bit))
				{
#ifndef TAG_BUILD
					first_person_weapon_adjust_light(object_index, object_get_attachment_marker_name(object_index, light->object_attachment_index), &light->state.position, &light->state.forward, &light->state.up);
#endif
					point_from_line3d(&light->state.position, &light->state.forward, 1.0f, &light->state.target_position);
					force_orthogonal(&light->state.forward, &light->state.up);
				}
			}

			light_build_render_geometry(light_index, &geometry, true, &geometry_initialized);
			match_assert(THIS_FILE, 934, geometry_initialized);
			rendered_light_count++;
			c_first_person_model_renderer::add_dynamic_light(light_index);

			c_visibility_collection *camera_collection = visibility_collection_get_global_camera_collection();
			c_visibility_collection *light_collection = visibility_collection_get_global_light_collection();

			c_visibility_collection *camera_collection_to_intersect = render.is_ui_view ? NULL : camera_collection;
			small_light = light->bounding_radius < 3.05f && !TEST_FLAG(light_definition->flags, _light_force_frustum_visibility_on_small_lights_bit);
			light_casts_shadows = !TEST_FLAG(light_definition->flags, _light_no_shadow_bit)
				&& render.split_screen_lod.light_shadows_enabled
				&& render_layer_enabled(_render_layer_shadow_buffer_generate)
				&& render_layer_enabled(_render_layer_shadow_buffer_apply)
				&& light->state.shadow_fade > 0.0f
				&& (stencilshadow_control.shadow_mode != _shadow_mode_shadow_buffer || !light_type_is_spherical(geometry.geometry_type));

			if (visibility_debug_light_cluster_intersections && visibility_debug_light_cluster_intersections_mode % 3 != 0)
			{
				SET_FLAG(light_collection_flags, _visibility_collection_render_debug_bit, true);
			}

			visibility_projection visibility_projections[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
			long first_cluster_index = light->location.cluster_index;

			if (first_cluster_index == NONE
				&& TEST_FLAG(light_definition->flags, _light_render_first_person_only_bit)
				&& TEST_FLAG(light_definition->flags, _light_first_person_move_to_camera_bit))
			{
				first_cluster_index = render.camera_cluster_index;
			}

			SET_FLAG(light_collection_flags, _visibility_collection_only_parent_bipeds_bit, TEST_FLAG(light_definition->flags, _light_only_on_parent_bipeds_bit));

			short projection_count;

			light_build_visibility_projections(&light->state, &geometry, visibility_projections, &projection_count);
			light_collection = c_visibility_collection::compute(_visibility_collection_type_light, light_collection_flags, visibility_projections, projection_count, &light->bounding_center, light->bounding_radius, camera_collection_to_intersect, false, 0.0f, first_cluster_index);
			global_profile_lights_active++;

			render_light_visibility_postprocess(light_collection, light_index, light->definition_index, object_index, ultimate_parent_object_index, light_type_is_spherical(geometry.geometry_type), &light_casts_shadows);

			if (TEST_FLAG(light_definition->flags, _light_only_on_parent_bipeds_bit))
			{
				render_light_add_parent_biped(light_collection, object_index, light_casts_shadows);
			}

			render_visible_geometry_create_sections_from_visibility(true);
			render_section_visibility_compute();
			render_dynamic_light(light_index, &light->state, light->definition_index, object_index, ultimate_parent_object_index, &geometry, light_collection, light_casts_shadows, lights[index].scale);
		}

		if ((debug_lights || debug_light_passes) && light_index != NONE)
		{
			light_geometry geometry;
			bool geometry_initialized = false;
			light_datum *light = light_get(light_index);
			light_definition *definition = light_definition_get(light->definition_index);

			if (light_build_render_geometry(light_index, &geometry, true, &geometry_initialized))
			{
				match_assert(THIS_FILE, 1020, geometry_initialized);
				small_light = light->bounding_radius < 3.05f;

				long debug_light_type = small_light ? _debug_light_simple : _debug_light_normal;

				render_debug_light(debug_light_type, light_index, &light->state, definition, &geometry);
			}
		}
	}

	render_lights_profile_reset(rendered_light_count);
}

static void force_orthogonal(real_vector3d *forward, real_vector3d *up)
{
	real_vector3d left;

	cross_product3d(up, forward, &left);
	normalize3d(&left);
	cross_product3d(forward, &left, up);
	normalize3d(up);
}

static void render_light_add_parent_biped(c_visibility_collection *collection, long object_index, bool cast_shadows)
{
	long flags = FLAG(_visible_item_lit_bit);

	SET_FLAG(flags, _visible_item_shadow_casting_bit, cast_shadows);

	while (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (object->object.object_identifier.get_type() == _object_type_biped || object->object.parent_object_index == NONE)
		{
			c_index_collection *objects = collection->get_objects();

			objects->add_to_collection(object_index, flags, NULL, NONE);
			break;
		}

		object_index = object->object.parent_object_index;
	}
}

long get_rendered_lightmap_shadows(c_static_array<s_incoming_light, MAXIMUM_RENDERED_LIGHTMAP_SHADOWS> &shadows, c_index_collection *objects, long depth_range)
{
	long shadow_count = 0;
	long count = objects->get_count();

	for (long index = 0; index < count; index++)
	{
		long lightmap_shadow_object_index = objects->get_item(index);
		word visible_object_flags = objects->get_flags(index);
		real lightmap_shadow_alpha;
		bool use_simple_lightmap_shadows;

		match_assert(THIS_FILE, 1741, lightmap_shadow_object_index!=NONE);

		if (depth_range == _render_scene_depth_range_all
			|| (depth_range == _render_scene_depth_range_far && TEST_FLAG(visible_object_flags, _visible_item_in_far_bit))
			|| (depth_range == _render_scene_depth_range_near && TEST_FLAG(visible_object_flags, _visible_item_in_near_bit)))
		{
			bool should_cast_shadow = render_object_should_cast_lightmap_shadows(lightmap_shadow_object_index, &lightmap_shadow_alpha, &use_simple_lightmap_shadows);

			if (should_cast_shadow && shadow_count < MAXIMUM_RENDERED_LIGHTMAP_SHADOWS)
			{
				real_point3d center;
				real radius;

				object_get_bounding_sphere(lightmap_shadow_object_index, &center, &radius);

				shadows[shadow_count].light_index = lightmap_shadow_object_index;
				shadows[shadow_count].object_index = lightmap_shadow_object_index;
				shadows[shadow_count].scale = lightmap_shadow_alpha;
				shadows[shadow_count].screen_size = render_projection_sphere_diameter_in_pixels(&render.projection, &center, radius);
				shadows[shadow_count].first_person = render_object_is_first_person(lightmap_shadow_object_index);
				shadows[shadow_count].attached_to_weapon = false;
				shadows[shadow_count].render_first_person_only = false;
				shadow_count++;
			}
		}
	}

	long maximum_shadow_count = k_maximum_active_lightmap_shadows;
	long player_index = PIN(render.player_window_index, 0, k_number_of_player_windows - 1);

	g_lightmap_shadow_suppressors[player_index].add_light_list(shadows.get_elements(), shadow_count);
	shadow_count = g_lightmap_shadow_suppressors[player_index].get_light_render_list(shadows.get_elements(), maximum_shadow_count, 0.005f);

	return shadow_count;
}

void hs_disable_cinematic_lightmap_shadow(void)
{
	cinematic_lightmap_shadow_enabled = false;
}

void hs_enable_cinematic_lightmap_shadow(void)
{
	cinematic_lightmap_shadow_enabled = true;
}

void render_lightmap_shadows(long depth_range)
{
	if (stencilshadow_control.lightmap_shadow_darkening > 0.0f
		&& stencilshadow_control.lightmap_shadow_extrusion > 0.0f
		&& rasterizer_lightmaps_available()
		&& render_objects_enabled
		&& render_layer_enabled(_render_layer_shadow_buffer_generate)
		&& render_layer_enabled(_render_layer_shadow_buffer_apply)
		&& cinematic_lightmap_shadows_visible())
	{
		global_rasterizer_state.light.rendering_lightmap_shadows = true;

		c_visibility_collection *collection = visibility_collection_get_global_camera_collection();

		simple_lightmap_shadow_needs_setup = true;

		c_index_collection *objects = collection->get_objects();
		c_static_array<s_incoming_light, MAXIMUM_RENDERED_LIGHTMAP_SHADOWS> lightmap_shadows;
		long shadow_count = get_rendered_lightmap_shadows(lightmap_shadows, objects, depth_range);
		long shadows_drawn = 0;

		for (long index = 0; index < shadow_count; index++)
		{
			if (debug_light_suppressor == _debug_light_suppressor_lightmap_shadows)
			{
				c_static_string<256> str;
				real_point3d point;
				real radius;

				object_get_bounding_sphere(lightmap_shadows[index].object_index, &point, &radius);
				str.append_print("%d: %f, %f", index, lightmap_shadows[index].scale, lightmap_shadows[index].screen_size);
				render_debug_string_at_point(&point, str.get_string(), global_real_argb_yellow);
			}

			if (render_lightmap_shadow(lightmap_shadows[index].object_index, 0, lightmap_shadows[index].scale))
			{
				shadows_drawn++;
			}
		}

		simple_lightmap_shadow_needs_setup = false;
		global_rasterizer_state.light.rendering_lightmap_shadows = false;
	}
}

static bool render_lightmap_shadow(long object_index, short unused, real fade)
{
	bool rendered = false;
	object_datum *object = object_get(object_index);
	real lightmap_shadow_alpha = 0.0f;
	bool first_person = false;
	bool use_simple_lightmap_shadows;
	bool should_cast_lightmap_shadows = render_object_should_cast_lightmap_shadows(object_index, &lightmap_shadow_alpha, &use_simple_lightmap_shadows);

	lightmap_shadow_alpha *= fade;

	if (should_cast_lightmap_shadows
		&& object->object.parent_object_index == NONE
		&& render.split_screen_lod.light_shadows_enabled
		&& render_object_should_be_visible(object_index, &first_person))
	{
		if (!use_simple_lightmap_shadows)
		{
			light_state *state;
			light_definition *definition;
			light_geometry geometry;
			real projected_radius = MAX(object->object.bounding_sphere_radius, 0.0002f);
			real frustum_radius = projected_radius;
			s_oriented_bounding_box culling_obb;
			bool self_shadow = false;
			bool cast_on_objects = false;
			render_lighting const *lighting = object_get_cached_render_lighting(object_index);
			bool with_child_objects = object->object.object_identifier.get_type() != _object_type_vehicle;

			if (lighting && lighting->shadow_opacity > 0.0f)
			{
				static light_state shadow_state =
				{
					{ 0.0f, 0.0f, 0.0f },
					{ 0.0f, 0.0f, 0.0f },
					0.0f,
					{ 0.0f, 0.0f, 0.0f },
					{ 0.0f, 0.0f, -1.0f },
					{ 0.0f, 1.0f, 0.0f },
					1.0f,
					0.0f,
					1.0f,
					1.0f,
					{ 0.9f, 0.9f, 0.8f },
					{ 0.0f, 0.0f, 0.0f },
					2.0f,
					{ 0.0f, 0.0f },
					1.0f,
					1.0f,
					1.0f
				};
				static light_definition shadow_definition =
				{
					FLAG(_light_no_specular_bit) | FLAG(_light_no_shadow_bit) | FLAG(_light_environment_doesnt_cast_stencil_shadows_bit),
					{
						_light_type_projective, 0,
						0.0f, 0.0f,
						0.0f,
						0, 0,
						{ 0.0f, 0.0f },
						{ 2.0f, 1.0f, 1.0f / 180.0f, 1.5f, 2.0f }
					},
					{
						0,
						0.0f, 0.0f,
						{ 0.0f, 0.0f, 0.0f },
						{ 0.0f, 0.0f, 0.0f },
						{ 1.0f, 1.0f, 1.0f },
						{ 1.0f, 1.0f, 1.0f },
						1.0f, 1.0f
					},
					{ NO_TAG_REFERENCE, 1, 0, 1.0f },
					{ 0, 0, 0, 1 },
					NO_TAG_REFERENCE,
					0.0f,
					NO_TAG_REFERENCE,
					{ _light_default_lightmap_setting_dynamic, 0, 0.0f, 1.0f }
				};

				real const minimum_visible_opacity = 0.09f;

				rasterizer_profile_insert_section_begin("lightmap_shadow", global_real_argb_yellow);

				lightmap_shadow_alpha *= lighting->shadow_opacity;

				if (lightmap_shadow_alpha > minimum_visible_opacity)
				{
					render_lightmap_shadow_calculate_radius(object_index, &object->object.bounding_sphere_center, &lighting->shadow_vector, &frustum_radius, &projected_radius);

					shadow_state.target_position = object->object.bounding_sphere_center;
					shadow_state.position = shadow_state.target_position;
					shadow_state.forward = lighting->shadow_vector;
					normalize3d(&shadow_state.forward);

					shadow_definition.geometry.frustum.falloff_distance = rasterizer_debug_options.lightmap_shadow_falloff_scale * projected_radius
						+ MAX(ABS(shadow_state.forward.i), ABS(shadow_state.forward.j));
					shadow_definition.geometry.frustum.cutoff_distance = (rasterizer_debug_options.lightmap_shadow_cutoff_scale * projected_radius
						+ shadow_definition.geometry.frustum.falloff_distance);

					if (self_shadow)
					{
						point_from_line3d(&shadow_state.position, &shadow_state.forward, -projected_radius, &shadow_state.position);
					}
					else
					{
						shadow_definition.geometry.frustum.falloff_distance -= projected_radius;
						shadow_definition.geometry.frustum.cutoff_distance -= projected_radius;
					}

					shadow_definition.geometry.frustum.near_width = 2.0f * frustum_radius;

					real dot = dot_product3d(global_left3d, &shadow_state.forward);

					if (fabs(dot) < 0.9f)
					{
						cross_product3d(&shadow_state.forward, global_left3d, &shadow_state.up);
					}
					else
					{
						cross_product3d(&shadow_state.forward, global_backward3d, &shadow_state.up);
					}

					normalize3d(&shadow_state.up);

					state = &shadow_state;
					definition = &shadow_definition;
					light_get_geometry_from_definition(definition, &geometry);
					light_build_intermediate_geometry(state, definition, &geometry);

					culling_obb.extents.i = (shadow_definition.geometry.frustum.cutoff_distance / 2.0f);
					culling_obb.extents.j = geometry.intermediate.frustum.size.i / 2.0f;
					culling_obb.extents.k = geometry.intermediate.frustum.size.j / 2.0f;

					real_point3d top_edge_center;
					real_vector3d obb_offset;

					culling_obb.matrix.forward = shadow_state.forward;
					culling_obb.matrix.up = shadow_state.up;
					cross_product3d(&shadow_state.up, &shadow_state.forward, &culling_obb.matrix.left);
					point_from_line3d(&shadow_state.target_position, &culling_obb.matrix.forward, -culling_obb.extents.i, &top_edge_center);
					vector_from_points3d(&top_edge_center, &state->position, &obb_offset);
					point_from_line3d(&shadow_state.target_position, &obb_offset, 1.0f, &culling_obb.matrix.position);
					culling_obb.matrix.scale = 1.0f;

					if (k_render_debug_lightmap_shadows)
					{
						real_rectangle3d bounds;

						bounds.x0 = -culling_obb.extents.i;
						bounds.x1 = culling_obb.extents.i;
						bounds.y0 = -culling_obb.extents.j;
						bounds.y1 = culling_obb.extents.j;
						bounds.z0 = -culling_obb.extents.k;
						bounds.z1 = culling_obb.extents.k;
						render_debug_box_outline_oriented(true, &bounds, &culling_obb.matrix, global_real_argb_yellow);
					}

					if (visibility_debug_light_cluster_intersections && visibility_debug_light_cluster_intersections_mode % 3 != 1)
					{
						render_debug_light(_debug_light_simple, NONE, state, definition, &geometry);
					}

					if (obb_visible(&culling_obb))
					{
						global_rasterizer_state.light.valid = false;
						shadow_state.shadow_fade = lightmap_shadow_alpha;

						c_visibility_collection *camera_collection = visibility_collection_get_global_camera_collection();
						c_visibility_collection *light_collection = visibility_collection_get_global_light_collection();
						real radius = sqrt(culling_obb.extents.i * culling_obb.extents.i + culling_obb.extents.j * culling_obb.extents.j + culling_obb.extents.k * culling_obb.extents.k);

						{
							long flags = 0;

							if (visibility_debug_light_cluster_intersections && visibility_debug_light_cluster_intersections_mode % 3 != 1)
							{
								flags = FLAG(_visibility_collection_render_debug_bit);
							}

							visibility_projection visibility_projections[MAXIMUM_PROJECTIONS_PER_VISIBILITY_REGION];
							short projection_count;

							light_build_visibility_projections(state, &geometry, visibility_projections, &projection_count);
							c_visibility_collection::compute(_visibility_collection_type_lightmap_shadow, flags, visibility_projections, projection_count, &culling_obb.matrix.position, render_light_suppressor_enabled ? radius : 0.5f * radius, camera_collection, false, 0.0f, object->object.location.cluster_index);
						}

						light_collection->postprocess_filter_isolate_shadowing_object(object_index, self_shadow, !self_shadow && !cast_on_objects ? 0 : NONE);
						render_visible_geometry_create_sections_from_visibility(with_child_objects);
						render_section_visibility_compute();
						global_render_light_flags_enable();

						if (light_collection->get_clusters()->get_count() > 0)
						{
							render_object_globals.lightmap_shadow_light_definition = definition;

							global_render_light_set_flag(_global_render_light_is_spherical_bit, false);
							global_render_light_set_flag(_global_render_light_has_specular_bit, false);
							global_render_light_set_flag(_global_render_light_casts_shadows_bit, true);
							global_render_light_set_flag(_global_render_light_shadow_3_tap_bit, false);
							global_render_light_set_flag(_global_render_light_is_lightmap_bit, true);
							global_render_light_set_flag(_global_render_light_is_self_shadowing_bit, self_shadow);

							rasterizer_light_begin(NONE, state, definition, &geometry, stencilshadow_control.lightmap_shadow_extrusion, true, 1.0f);
							rasterizer_shadowbuffer_begin(NONE, state, definition, &geometry);
							global_rasterizer_state.light.shadow_fade = lightmap_shadow_alpha;

							profile_enter(L"lightmap_shadow_build_and_submit");

							render_submit_create_visible_render_primitives(_render_pass_all);
							profile_exit();

							bool shadow_buffer_generate_empty = c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_shadow_casting)->layer_is_empty(_render_layer_shadow_buffer_generate);
							bool shadow_buffer_apply_empty = c_render_primitive_list::get_primitive_list_by_type(_render_primitive_list_type_lit)->layer_is_empty(_render_layer_shadow_buffer_apply);

							if (!shadow_buffer_generate_empty && !shadow_buffer_apply_empty)
							{
								profile_enter(L"rsgp_render_layer_shadow_buffer_generate");
								render_scene_geometry(_visibility_collection_type_lightmap_shadow, _render_layer_shadow_buffer_generate, NONE);
								profile_exit();

								if (!self_shadow)
								{
									rasterizer_shadow_blur();
								}

								profile_enter(L"rsgp_render_layer_shadow_buffer_apply");
								render_scene_geometry(_visibility_collection_type_lightmap_shadow, _render_layer_shadow_buffer_apply, NONE);
								profile_exit();
							}

							rasterizer_light_end();
						}

						rasterizer_profile_insert_section_end();
						global_render_light_flags_disable();
						rendered = true;
					}
				}
			}

			simple_lightmap_shadow_needs_setup = true;
			simple_lightmap_shadow_available = false;
		}
		else
		{
			if (simple_lightmap_shadow_needs_setup)
			{
				if (render_object_simple_lightmap_shadow_setup())
				{
					simple_lightmap_shadow_available = true;
					simple_lightmap_shadow_needs_setup = false;
				}
				else
				{
					simple_lightmap_shadow_available = false;
				}
			}

			if (simple_lightmap_shadow_available)
			{
				render_object_simple_lightmap_shadow(object_index, lightmap_shadow_alpha);
			}
		}
	}

	return rendered;
}

void render_lightmap_shadow_calculate_radius(long object_index, real_point3d const *position, real_vector3d const *forward, real *frustum_radius, real *projected_radius)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		real axis_distance = 0.0f;
		real projected_distance = 0.0f;

		{
			real_vector3d delta;
			real_vector3d projected_delta;

			vector_from_points3d(position, &object->object.bounding_sphere_center, &delta);

			real dot = dot_product3d(&delta, forward);

			scale_vector3d(forward, dot, &projected_delta);
			subtract_vectors3d(&delta, &projected_delta, &delta);
			axis_distance = magnitude3d(&delta);
			projected_distance = magnitude3d(&projected_delta);
		}

		if (axis_distance + object->object.bounding_sphere_radius > *frustum_radius)
		{
			*frustum_radius = axis_distance + object->object.bounding_sphere_radius;
		}

		if (projected_distance + object->object.bounding_sphere_radius > *projected_radius)
		{
			*projected_radius = projected_distance + object->object.bounding_sphere_radius;
		}

		if (object->object.next_object_index != NONE)
		{
			render_lightmap_shadow_calculate_radius(object->object.next_object_index, position, forward, frustum_radius, projected_radius);
		}

		if (object->object.first_child_object_index != NONE)
		{
			render_lightmap_shadow_calculate_radius(object->object.first_child_object_index, position, forward, frustum_radius, projected_radius);
		}
	}
}

static bool obb_visible(s_oriented_bounding_box *obb)
{
	enum
	{
		k_box_edge_count = 12
	};

	match_assert(THIS_FILE, 1248, obb);

	c_visibility_collection *camera_collection = visibility_collection_get_global_camera_collection();
	s_visibility_region const *region = camera_collection->get_region();
	real_point3d vertices[k_box_edge_count][2];
	real_point3d linear_vertices[k_box_edge_count * 2];
	real_rectangle3d bounds;
	real_rectangle3d projected_bounds;

	bounds.x0 = -obb->extents.i;
	bounds.x1 = obb->extents.i;
	bounds.y0 = -obb->extents.j;
	bounds.y1 = obb->extents.j;
	bounds.z0 = -obb->extents.k;
	bounds.z1 = obb->extents.k;
	rectangle3d_build_edges(&bounds, k_box_edge_count, vertices);

	for (long edge_index = 0; edge_index < k_box_edge_count; edge_index++)
	{
		matrix4x3_transform_point(&obb->matrix, &vertices[edge_index][0], &linear_vertices[edge_index * 2]);
		matrix4x3_transform_point(&obb->matrix, &vertices[edge_index][1], &linear_vertices[edge_index * 2 + 1]);
	}

	bool visible = visibility_project_connected_points_clipped(&region->projections[0], region->projections[0].near_distance, linear_vertices, k_box_edge_count * 2, NULL, NULL, 0, &projected_bounds, true, false, false);
	visible &= rectangle_intersects_rectangle2d(&region->projections[0].volume.frustum_bounds, (real_rectangle2d const *)&projected_bounds);

	return visible;
}

static bool render_object_simple_lightmap_shadow_setup(void)
{
	bool success = false;
	bool texture_missing = rasterizer_set_texture_direct_non_blocking(0, global_rasterizer_data->glow.index, 0);

	if (!texture_missing)
	{
		rasterizer_shader_submit_reset();
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_ADDRESSW, D3DTADDRESS_CLAMP);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXANISOTROPY, 1);
		rasterizer_submit_sampler_state(0, D3DSAMP_MIPMAPLODBIAS, 0);
		rasterizer_submit_sampler_state(0, D3DSAMP_MAXMIPLEVEL, 0);
		rasterizer_set_target(global_rasterizer_state.rasterizer_target, 0, true);

		rasterizer_submit_renderstate(D3DRS_CULLMODE, D3DCULL_NONE);
		rasterizer_submit_renderstate(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL);
		rasterizer_submit_renderstate(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
		rasterizer_submit_renderstate(D3DRS_ZENABLE, D3DZB_TRUE);
		rasterizer_submit_renderstate(D3DRS_DEPTHBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_SLOPESCALEDEPTHBIAS, 0);
		rasterizer_submit_renderstate(D3DRS_ZWRITEENABLE, FALSE);
		if (!g_rasterizer_stencil_in_use)
		{
			rasterizer_submit_renderstate(D3DRS_STENCILENABLE, FALSE);
		}
		rasterizer_submit_renderstate(D3DRS_ALPHABLENDENABLE, TRUE);
		rasterizer_submit_renderstate(D3DRS_ALPHATESTENABLE, FALSE);
		rasterizer_submit_renderstate(D3DRS_SRCBLEND, D3DBLEND_ZERO);
		rasterizer_submit_renderstate(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		rasterizer_submit_renderstate(D3DRS_BLENDOP, D3DBLENDOP_ADD);

		success = true;
	}

	return success;
}

static void render_object_simple_lightmap_shadow(long object_index, real opacity)
{
	creature_datum *creature = creature_get(object_index);
	collision_result collision;
	unsigned long collision_flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_ignore_invisible_surfaces_bit);

	collision_log_begin_user(THIS_FILE, 1674, _collision_user_creature_lightmap_shadows);

	if (opacity > 0.05f && collision_test_vector(collision_flags, &creature->object.bounding_sphere_center, global_down3d, NONE, NONE, &collision))
	{
		real const radius_scale = 0.35f;
		real const z_bias = 0.001f;
		real quad_size = creature->object.bounding_sphere_radius * radius_scale;
		real_point2d quad_offsets[4] =
		{
			{ -1.0f, -1.0f },
			{ 1.0f, -1.0f },
			{ 1.0f, 1.0f },
			{ -1.0f, 1.0f }
		};
		real_matrix4x3 matrix;
		real_point3d quad_verts[4];

		matrix4x3_rotation_from_vectors(&matrix, &creature->object.forward, &creature->object.up);

		for (long index = 0; index < 4; index++)
		{
			quad_verts[index].x = (real)(quad_offsets[index].x * quad_size);
			quad_verts[index].y = (real)(quad_offsets[index].y * quad_size);
			quad_verts[index].z = 0.0f;
			matrix4x3_transform_point(&matrix, &quad_verts[index], &quad_verts[index]);
			point_from_line3d(&quad_verts[index], (real_vector3d const *)&collision.point, 1.0f, &quad_verts[index]);
			quad_verts[index].z += z_bias;
		}

		real_argb_color black = *global_real_argb_black;

		black.alpha = (1.0f - collision.t) * opacity;

		if (TRUE)
		{
			render_debug_polygon(quad_verts, 4, &black);
		}
	}

	collision_log_end_user(THIS_FILE, 1719);
}

static bool cinematic_lightmap_shadows_visible(void)
{
	if (cinematic_in_progress())
	{
		return cinematic_lightmap_shadow_enabled;
	}
	else
	{
		return true;
	}
}

long render_light_get_implementation_shadow_buffer_apply(bool specular, bool receives_shadows, bool first_person)
{
	long implementation = NONE;

	if (rasterizer_debug_options.force_specular)
	{
		specular = true;
	}

	if (global_render_light_get_flag(_global_render_light_is_spherical_bit))
	{
		implementation = NONE;

		match_assert(THIS_FILE, 215, !global_render_light_get_flag(_global_render_light_is_lightmap_bit));
		match_assert(THIS_FILE, 216, !global_render_light_get_flag(_global_render_light_casts_shadows_bit));
		match_assert(THIS_FILE, 217, !global_render_light_get_flag(_global_render_light_is_self_shadowing_bit));
		match_assert(THIS_FILE, 218, !global_render_light_get_flag(_global_render_light_shadow_3_tap_bit));
	}
	else if (TEST_FLAG(global_rasterizer_state.light.definition->flags, _light_render_first_person_only_bit))
	{
		implementation = _shadow_buffer_apply_implementation_no_shadow;
	}
	else if (global_render_light_get_flag(_global_render_light_casts_shadows_bit) && receives_shadows)
	{
		if (first_person)
		{
			implementation = _shadow_buffer_apply_implementation_no_shadow;
		}
		else if (global_render_light_get_flag(_global_render_light_is_cinematic_shadow_bit))
		{
			implementation = _shadow_buffer_apply_implementation_cinematic;
		}
		else if (global_render_light_get_flag(_global_render_light_is_lightmap_bit))
		{
			if (global_render_light_get_flag(_global_render_light_is_self_shadowing_bit))
			{
				implementation = _shadow_buffer_apply_implementation_lightmap_self_shadow;
			}
			else
			{
				implementation = _shadow_buffer_apply_implementation_lightmap;
			}
		}
		else if (global_render_light_get_flag(_global_render_light_shadow_3_tap_bit))
		{
			implementation = _shadow_buffer_apply_implementation_3_tap;
		}
		else
		{
			implementation = _shadow_buffer_apply_implementation_1_tap;
		}
	}
	else if (global_render_light_get_flag(_global_render_light_has_specular_bit) && specular)
	{
		implementation = _shadow_buffer_apply_implementation_no_shadow;
	}
	else
	{
		implementation = NONE;
	}

	return implementation;
}

long render_light_get_implementation_lightaccum(bool specular, bool receives_shadows, bool first_person)
{
	long implementation = NONE;

	match_assert(THIS_FILE, 275, !global_render_light_get_flag(_global_render_light_is_lightmap_bit));

	if (rasterizer_debug_options.force_specular)
	{
		specular = true;
	}

	if (global_render_light_get_flag(_global_render_light_is_spherical_bit))
	{
		implementation = _lightaccum_implementation_spherical;

		match_assert(THIS_FILE, 287, !global_render_light_get_flag(_global_render_light_casts_shadows_bit));
		match_assert(THIS_FILE, 288, !global_render_light_get_flag(_global_render_light_is_self_shadowing_bit));
		match_assert(THIS_FILE, 289, !global_render_light_get_flag(_global_render_light_shadow_3_tap_bit));
	}
	else if (TEST_FLAG(global_rasterizer_state.light.definition->flags, _light_render_first_person_only_bit))
	{
		implementation = _lightaccum_implementation_first_person;
	}
	else if (global_render_light_get_flag(_global_render_light_has_specular_bit) && specular)
	{
		implementation = _lightaccum_implementation_specular;
	}
	else if (global_render_light_get_flag(_global_render_light_casts_shadows_bit) && receives_shadows)
	{
		implementation = _lightaccum_implementation_shadowed;
	}
	else
	{
		implementation = _lightaccum_implementation_diffuse;
	}

	return implementation;
}

long render_light_get_implementation_lightaccum_specular(bool specular, bool receives_shadows)
{
	long implementation = NONE;

	match_assert(THIS_FILE, 319, !global_render_light_get_flag(_global_render_light_is_lightmap_bit));

	if (rasterizer_debug_options.force_specular)
	{
		specular = true;
	}

	if (global_render_light_get_flag(_global_render_light_is_spherical_bit) && global_render_light_get_flag(_global_render_light_has_specular_bit) && specular)
	{
		implementation = _lightaccum_specular_implementation_spherical;
	}
	else
	{
		implementation = NONE;
	}

	return implementation;
}
