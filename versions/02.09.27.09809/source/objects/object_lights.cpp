/* ---------- headers */

#include "cseries/cseries.h"
#include "bitmaps/bitmap_group.h"
#include "bitmaps/bitmaps.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/texture_cache.h"
#include "camera/observer.h"
#include "creatures/creature_definitions.h"
#include "creatures/creatures.h"
#include "cseries/profile.h"
#include "game/game_globals.h"
#include "geometry/geometry_definitions_new.h"
#include "math/color_math.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "objects/light_definitions.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_lights.h"
#include "objects/objects.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "rasterizer/rasterizer.h"
#include "rasterizer/rasterizer_vertex_buffers.h"
#include "rasterizer/rasterizer_vertex_definitions.h"
#include "rasterizer/xbox/rasterizer_xbox_bitmaps.h"
#include "rasterizer/xbox/rasterizer_xbox_main.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "render/render_prt.h"
#include "render/render_sky.h"
#include "scenario/scenario.h"
#include "scenario/sky_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_lightmap_definitions.h"
#include "structures/structures.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/vehicle_definitions.h"
#include "units/vehicles.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\objects\\object_lights.cpp"

enum
{
	NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS = 5
};

enum
{
	_fake_lightprobe_axis_forward = 0,
	_fake_lightprobe_axis_backward,
	_fake_lightprobe_axis_left,
	_fake_lightprobe_axis_right,
	k_number_of_fake_lightprobe_axes
};

enum
{
	_global_lighting_variables_all_objects_bit = 0,
	_global_lighting_variables_first_object_type_bit
};

/* ---------- macros */

#define PIN_REAL_RGB_COLOR(color) \
	(color).red = PIN((color).red, 0.0f, 1.0f); \
	(color).green = PIN((color).green, 0.0f, 1.0f); \
	(color).blue = PIN((color).blue, 0.0f, 1.0f)

#define DISTANT_LIGHTING_FAILED(result) \
	((result) == _distant_lighting_result_temporary_failure || \
	(result) == _distant_lighting_result_failure || \
	(result) == _distant_lighting_result_hit_but_failure)

/* ---------- types */

struct compressed_uv
{
	short u;
	short v;
};

struct compressed_vertex_color
{
	byte red;
	byte green;
	byte blue;
};

struct s_primary_light_variables
{
	real_rgb_color minimum_lightmap_color;
	real_rgb_color maximum_lightmap_color;
	real exclusion_angle_from_up;
	c_function_definition function;
};

struct s_secondary_light_variables
{
	real_rgb_color minimum_lightmap_color;
	real_rgb_color maximum_lightmap_color;
	real_rgb_color minimum_diffuse_color;
	real_rgb_color maximum_diffuse_color;
	real z_axis_rotation;
	c_function_definition function;
};

struct s_ambient_light_variables
{
	real_rgb_color minimum_lightmap_color;
	real_rgb_color maximum_lightmap_color;
	c_function_definition function;
};

struct s_lighting_variables
{
	unsigned long object_type_flags;
	real lightmap_brightness_offset;
	s_primary_light_variables primary_light;
	s_secondary_light_variables secondary_light;
	s_ambient_light_variables ambient_light;
	c_function_definition shadow_function;
};

struct s_global_lighting_variables
{
	tag_block lighting_variables;                 /* s_lighting_variables */
};

/* ---------- prototypes */

static long lights_flying_lighting_at_point(long flags, long object_index, real_point3d const *position, render_radiosity *radiosity);
static bool lights_get_cluster_data(structure_cluster_data const **cluster_data, geometry_lightmap_lookup const *geometry);
static void calculate_lightmap_uv(geometry_section const *section, long triangle_index, real s, real t, real *u, real *v);
static void calculate_diffuse_uv(geometry_section const *section, long triangle_index, real s, real t, real *u, real *v);
static bool sample_diffuse_color(long flags, long bitmap_group_index, real u, real v, real_rgb_color *diffuse_color);
static bool sample_radiosity(geometry_section const *section, long triangle_index, real s, real t, real_vector3d *radiosity);
static bool sample_lightmap_vert_color(geometry_section const *section, long triangle_index, real s, real t, real_rgb_color *lightmap_color);
static rasterizer_vertex_buffer *structure_lightmap_group_get_bucket_color_vb(structure_lightmap_group const *group, long index, bool instance, long section_index);
static bool sample_instance_vert_color(geometry_section const *section, rasterizer_vertex_buffer const *vertex_buffer, long triangle_index, real s, real t, real_rgb_color *lightmap_color);
static void real_vector3d_exclude_from_up_by_angle(real_vector3d *vector, real angle, real_vector3d *result);
static real light_attenuation(real radius, real distance);
inline bool sample_lightmap(geometry_lightmap_lookup const &geometry, real_rgb_color *lightmap_sample, real *lightmap_accuracy);

/* ---------- globals */

render_lighting const default_object_lighting =
{
	{ 0.2f, 0.2f, 0.2f },
	{ 0.0f, 0.0f, -1.0f },
	1.0f,
	1.0f,
	{
		{ { 1.0f, 1.0f, 1.0f }, { -0.577f, -0.577f, -0.577f } },
		{ { 0.4f, 0.4f, 0.5f }, { 0.0f, 0.0f, 1.0f } }
	}
};

static real_vector3d const lightmap_sample_raycast_down = { 0.0f, 0.0f, -10.0f };

static real_vector3d const lightmap_sample_raycast_sideways[NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS] =
{
	{ -10.0f, 0.0f, 0.0f },
	{ 10.0f, 0.0f, 0.0f },
	{ 0.0f, -10.0f, 0.0f },
	{ 0.0f, 10.0f, 0.0f },
	{ 0.0f, 0.0f, -40.0f }
};

real object_light_ambient_base = 0.03f;
real object_light_distant_light_base = 0.5f / 255.0f;
real object_light_ambient_scale = 0.8f;
real object_light_secondary_scale = 2.0f;
real object_light_secondary_direction_lerp = 0.5f;
real object_light_accuracy_lower_bound = 0.05f;
real object_light_accuracy_upper_bound = 0.95f;
real object_light_accuracy_exponent = 0.5f;
bool object_light_interpolate = true;
real_rgb_color object_light_fake_sun_color = { 0.4f, 0.4f, 0.36f };
bool object_light_new = true;
real object_light_ambient_brightness = 0.4f;
real object_light_primary_brightness = 0.8f;
real object_light_secondary_brightness = 0.8f;
real object_light_primary_exclusion_cone_lower_bound = 15.0f;
real object_light_primary_exclusion_cone_upper_bound = 30.0f;
real object_light_secondary_exclusion_cone_lower_bound = 15.0f;
real object_light_secondary_exclusion_cone_upper_bound = 80.0f;
real object_light_secondary_rotation = 5.0f;

static profile_section profile_section_distant_lighting_at_point_tv = { "distant_lighting_at_point_tv", NONE, true };
static profile_section profile_section_distant_lighting_at_point = { "distant_lighting_at_point", NONE, true };

bool debug_lightmap_sampling = false;
bool debug_object_lights = false;

/* ---------- code */

real object_get_self_illumination(long object_index)
{
	object_datum *object = object_get(object_index);
	real self_illumination = 0.0f;
	long object_attachment_count;
	s_object_attachment *object_attachment_references = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &object->object.attachments, sizeof(s_object_attachment), &object_attachment_count);

	for (long attachment_index = 0; attachment_index < object_attachment_count; attachment_index++)
	{
		if (object_attachment_references[attachment_index].attachment_type == _object_attachment_type_light && object_attachment_references[attachment_index].attachment_index != NONE)
		{
			light_datum *light = DATUM_GET(light_data, object_attachment_references[attachment_index].attachment_index, light_datum);

			self_illumination += real_rgb_color_brightness(&light->state.diffuse_color);
		}
	}

	if (object->object.first_child_object_index != NONE)
	{
		self_illumination += object_get_self_illumination(object->object.first_child_object_index);
	}

	if (object->object.next_object_index != NONE)
	{
		self_illumination += object_get_self_illumination(object->object.next_object_index);
	}

	return self_illumination;
}

void light_particle(real_point3d const *point, real_rgb_color *light_color, real_rgb_color *diffuse_color, bool block)
{
	*light_color = *global_real_rgb_grey;
	*diffuse_color = *global_real_rgb_grey;
}

bool lights_prepare_for_object_static(long object_index, bool ignore_non_prt_objects, render_radiosity *radiosity)
{
	bool failed = false;

	if (rasterizer_lightmaps_available())
	{
		long result;
		object_datum *object = object_get(object_index);
		object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		unsigned long flags = 0;
		bool lighting_is_current = false;

		if (!object->object.flags.test(_object_static_lighting_recompute_bit))
		{
			lighting_is_current = true;
		}

		match_assert(THIS_FILE, 436, radiosity);

		if (object->object.flags.test(_object_static_lighting_raycast_sideways_bit))
		{
			SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
		}

		if (definition->object.flags.test(_object_searches_lightmaps_on_failure_bit))
		{
			SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, true);
		}

		result = lights_distant_lighting_at_point(flags, object_index, ignore_non_prt_objects, &object->object.bounding_sphere_center, radiosity, NULL);

		if (DISTANT_LIGHTING_FAILED(result))
		{
			failed = true;
		}

		if (failed && TEST_FLAG(flags, _distant_lighting_raycast_sideways_bit))
		{
			SET_FLAG(flags, _distant_lighting_raycast_sideways_bit, false);

			result = lights_distant_lighting_at_point(flags, object_index, ignore_non_prt_objects, &object->object.bounding_sphere_center, radiosity, NULL);

			if (DISTANT_LIGHTING_FAILED(result))
			{
				failed = true;
			}
		}

		if (failed && result != _distant_lighting_result_hit_but_failure)
		{
			bool flying = false;

			if (definition->object.type == _object_type_vehicle)
			{
				vehicle_datum *vehicle = (vehicle_datum *)object_get_and_verify_type(object_index, _object_mask_vehicle);
				vehicle_definition *vehicle_definition = (::vehicle_definition *)tag_get(VEHICLE_DEFINITION_TAG, vehicle->definition_index);

				if (TEST_MASK(FLAG(vehicle_definition->vehicle.type), FLAG(_vehicle_type_human_plane) | FLAG(_vehicle_type_alien_fighter)))
				{
					flying = true;
				}
			}
			else if (definition->object.type == _object_type_biped)
			{
				if (biped_get_movement_type(object_index) == c_character_physics_component::_mode_flying)
				{
					flying = true;
				}
			}
			else if (definition->object.type == _object_type_creature)
			{
				creature_datum *creature = creature_get(object_index);
				creature_definition *creature_definition = (::creature_definition *)tag_get(CREATURE_DEFINITION_TAG, creature->definition_index);

				if (creature_definition->creature.physics.flags.test(s_character_physics_definition::_flying_bit))
				{
					flying = true;
				}
			}

			if (flying)
			{
				result = lights_flying_lighting_at_point(flags, object_index, &object->object.bounding_sphere_center, radiosity);

				if (DISTANT_LIGHTING_FAILED(result))
				{
					failed = true;
				}
				else
				{
					failed = false;
				}
			}
		}
	}

	return !failed;
}

static long lights_flying_lighting_at_point(long flags, long object_index, real_point3d const *position, render_radiosity *radiosity)
{
	collision_result collision;
	unsigned long collision_flags = FLAG(_collision_test_structure_bit) | FLAG(_collision_test_allow_early_out_bit);
	long result = _distant_lighting_result_failure;

	match_assert(THIS_FILE, 525, position && radiosity);

	if (render_sky_visible())
	{
		s_sky_definition *sky = scenario_get_sky_definition((short)render.visible_sky_index, NULL);

		if (sky)
		{
			real_vector3d direction = *global_zero_vector3d;
			real_rgb_color light_color = *global_real_rgb_black;
			bool hit_sky = false;
			real intensity = 0.0f;

			if (sky->lights.count > 0)
			{
				for (long sky_light_index = 0; sky_light_index < sky->lights.count; sky_light_index++)
				{
					s_sky_light *sky_light = TAG_BLOCK_GET_ELEMENT(&sky->lights, sky_light_index, s_sky_light);

					if (sky_light->radiosity.count > 0)
					{
						s_sky_light_radiosity *sky_light_radiosity = TAG_BLOCK_GET_ELEMENT(&sky_light->radiosity, 0, s_sky_light_radiosity);
						real_vector3d light_vector;

						vector3d_from_euler_angles2d(&light_vector, &sky_light->direction);
						point_from_line3d((real_point3d *)&direction, &light_vector, 1.0f, (real_point3d *)&direction);

						if (sky_light_index == 0)
						{
							light_color = sky_light_radiosity->color;
							intensity = sky_light_radiosity->power;
						}
						else if (sky_light_radiosity->power > 0.0f)
						{
							real interpolation = PIN(1.0f - intensity / sky_light_radiosity->power / ((real)sky_light_index + 2.0f), 0.0f, 1.0f);

							rgb_colors_interpolate(&light_color, 0, &light_color, &sky_light_radiosity->color, interpolation);
							intensity = intensity + sky_light_radiosity->power;
						}
					}
				}

				normalize3d(&direction);

				collision_log_begin_user(THIS_FILE, 572, _collision_user_structure_lighting);

				{
					real_vector3d vector;
					bool hit;

					scale_vector3d(&direction, 100.0f, &vector);
					hit = collision_test_vector(collision_flags, position, &vector, object_index, NONE, &collision);

					if (hit)
					{
						hit_sky = collision.material_index == NONE;
					}
				}

				collision_log_end_user(THIS_FILE, 585);

				if (!hit_sky)
				{
					light_color = sky->outdoor_ambient_color;
				}
			}
			else
			{
				light_color = sky->outdoor_ambient_color;
				direction.i = direction.j = direction.k = -1.0f;
				normalize3d(&direction);
			}

			radiosity->diffuse_color = 0xFF555555;
			radiosity->incident_radiosity_vector = direction;
			PIN_REAL_RGB_COLOR(light_color);
			radiosity->lightmap_color = real_rgb_color_to_pixel32(&light_color);
			result = _distant_lighting_result_success;
		}
	}

	return result;
}

void object_lights_setup_fake_lightprobe(long object_index, s_object_fake_lightprobe *fake_lightprobe)
{
	match_assert(THIS_FILE, 775, fake_lightprobe);

	long const maximum_samples = 64;
	long y_steps;
	long x_steps;
	render_radiosity samples[maximum_samples];
	real radius;
	real_point3d center;
	long sample_count;

	object_get_bounding_sphere(object_index, &center, &radius);
	y_steps = (long)square_root((real)maximum_samples);
	x_steps = y_steps;
	sample_count = 0;

	if (!render_debug_fake_lightprobes)
	{
		geometry_cache_flush();
		texture_cache_flush();
	}

	for (long y = 0; y < y_steps; y++)
	{
		for (long x = 0; x < x_steps; x++)
		{
			real_euler_angles2d euler_angles;
			real_vector3d ray_direction;

			euler_angles.pitch = (real)y / ((real)y_steps - 1.0f) * _pi * 0.85f - 0.5f * _pi * 0.85f;
			euler_angles.yaw = (real)x / (real)x_steps * (2.0f * _pi);
			vector3d_from_euler_angles2d(&ray_direction, &euler_angles);
			scale_vector3d(&ray_direction, radius * 4.0f, &ray_direction);

			if (lights_distant_lighting_at_point(
				FLAG(_distant_lighting_block_on_textures_bit) | FLAG(_distant_lighting_use_input_vector_bit),
				object_index,
				true,
				&center,
				&samples[sample_count],
				&ray_direction) == _distant_lighting_result_success)
			{
				if (render_debug_fake_lightprobes)
				{
					real_argb_color color;

					pixel32_to_real_argb_color(samples[sample_count].lightmap_color, &color);
					color.alpha = 1.0f;
					render_debug_vector(true, &center, &ray_direction, 1.0f, &color);
				}

				sample_count++;
			}

			/* All the columns are the same at the poles. */
			if (realcmp(euler_angles.pitch, -0.5f * _pi) || realcmp(euler_angles.pitch, 0.5f * _pi))
			{
				x = x_steps;
			}
		}
	}

	{
		real_euler_angles2d shadow_light_angles;
		long major_direction_index;
		real_euler_angles2d secondary_light_angles;
		real_rgb_color ambient;
		real_rgb_color primary_color;
		real_rgb_color secondary_color;
		real_euler_angles2d primary_light_angles;
		real scale;
		real total_accuracy = 0.0f;
		real shadow_opacity = 0.0f;
		real axis_weights[k_number_of_fake_lightprobe_axes] = { 0.0f, 0.0f, 0.0f, 0.0f };
		real_vector3d axis_directions[k_number_of_fake_lightprobe_axes] = { *global_forward3d, *global_backward3d, *global_left3d, *global_right3d };

		ambient.red = ambient.green = ambient.blue = 0.0f;
		primary_color.red = primary_color.green = primary_color.blue = 0.0f;
		secondary_color.red = secondary_color.green = secondary_color.blue = 0.0f;
		shadow_light_angles.pitch = shadow_light_angles.yaw = 0.0f;
		primary_light_angles.pitch = primary_light_angles.yaw = 0.0f;
		secondary_light_angles.pitch = secondary_light_angles.yaw = 0.0f;

		for (long sample_index = 0; sample_index < sample_count; sample_index++)
		{
			real weight;
			render_lighting lighting;
			real_euler_angles2d euler_angles;

			build_distant_lights(0, _object_type_biped, &samples[sample_index], &lighting);

			add_vectors3d((real_vector3d *)&lighting.ambient_color, (real_vector3d *)&ambient, (real_vector3d *)&ambient);
			add_vectors3d((real_vector3d *)&lighting.distant_lights[0].color, (real_vector3d *)&primary_color, (real_vector3d *)&primary_color);
			add_vectors3d((real_vector3d *)&lighting.distant_lights[1].color, (real_vector3d *)&secondary_color, (real_vector3d *)&secondary_color);

			euler_angles2d_from_vector3d(&euler_angles, &lighting.shadow_vector);
			shadow_light_angles.pitch += euler_angles.pitch;
			shadow_light_angles.yaw += euler_angles.yaw;
			euler_angles2d_from_vector3d(&euler_angles, &lighting.distant_lights[0].direction);
			primary_light_angles.pitch += euler_angles.pitch;
			primary_light_angles.yaw += euler_angles.yaw;
			euler_angles2d_from_vector3d(&euler_angles, &lighting.distant_lights[1].direction);
			secondary_light_angles.pitch += euler_angles.pitch;
			secondary_light_angles.yaw += euler_angles.yaw;

			total_accuracy += lighting.radiosity_accuracy;
			shadow_opacity += lighting.shadow_opacity;
			weight = 0.0f;

			if (lighting.distant_lights[0].direction.i > 0.0f)
			{
				axis_weights[_fake_lightprobe_axis_forward] += weight;
			}
			else
			{
				axis_weights[_fake_lightprobe_axis_backward] += weight;
			}

			if (lighting.distant_lights[0].direction.j > 0.0f)
			{
				axis_weights[_fake_lightprobe_axis_left] += weight;
			}
			else
			{
				axis_weights[_fake_lightprobe_axis_right] += weight;
			}
		}

		scale = 0.0f;

		if (sample_count > 0)
		{
			scale = 1.0f / (real)sample_count;
		}

		real axis_ratios[k_number_of_fake_lightprobe_axes] = { 0.0f, 0.0f, 0.0f, 0.0f };

		for (long axis_index = 0; axis_index < k_number_of_fake_lightprobe_axes; axis_index++)
		{
			for (long other_axis_index = 0; other_axis_index < k_number_of_fake_lightprobe_axes; other_axis_index++)
			{
				if (axis_index == other_axis_index)
				{
					continue;
				}

				axis_ratios[axis_index] += axis_weights[axis_index] / PIN(axis_weights[other_axis_index], _real_epsilon, 10000.0f);
			}
		}

		major_direction_index = NONE;

		for (long axis_index = 0; axis_index < k_number_of_fake_lightprobe_axes; axis_index++)
		{
			if (axis_ratios[axis_index] / 4.0f > 1.5f)
			{
				major_direction_index = axis_index;
			}
		}

		scale_vector3d((real_vector3d *)&ambient, scale, (real_vector3d *)&ambient);
		scale_vector3d((real_vector3d *)&primary_color, scale, (real_vector3d *)&primary_color);
		scale_vector3d((real_vector3d *)&secondary_color, scale, (real_vector3d *)&secondary_color);
		scale_vector2d((real_vector2d *)&shadow_light_angles, scale, (real_vector2d *)&shadow_light_angles);
		scale_vector2d((real_vector2d *)&primary_light_angles, scale, (real_vector2d *)&primary_light_angles);
		scale_vector2d((real_vector2d *)&secondary_light_angles, scale, (real_vector2d *)&secondary_light_angles);
		total_accuracy *= scale;
		shadow_opacity *= scale;

		fake_lightprobe->lighting.ambient_color = ambient;
		fake_lightprobe->lighting.distant_lights[0].color = primary_color;
		fake_lightprobe->lighting.distant_lights[1].color = secondary_color;
		vector3d_from_euler_angles2d(&fake_lightprobe->lighting.shadow_vector, &shadow_light_angles);
		vector3d_from_euler_angles2d(&fake_lightprobe->lighting.distant_lights[0].direction, &primary_light_angles);
		negate_vector3d(&fake_lightprobe->lighting.distant_lights[0].direction, &fake_lightprobe->lighting.distant_lights[1].direction);
		fake_lightprobe->lighting.radiosity_accuracy = 0.1f;
		fake_lightprobe->lighting.shadow_opacity = shadow_opacity;
		fake_lightprobe->lighting.cinematic_light_index = NONE;
	}
}

long lights_distant_lighting_from_geometry(geometry_lightmap_lookup &geometry, render_radiosity *radiosity, unsigned long flags, bool ignore_transparent_surfaces)
{
	long result = _distant_lighting_result_failure;

	match_assert(THIS_FILE, 987, geometry.object_index!=NONE || geometry.instance_index!=NONE || geometry.cluster_index!=NONE);

	if (geometry.object_index == NONE)
	{
		structure_cluster_data const *cluster_data = NULL;
		bool success = lights_get_cluster_data(&cluster_data, &geometry);

		if (success)
		{
			geometry_part *part = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.parts, geometry.part_index, geometry_part);
			bool transparent = geometry_part_type_is_transparent(part->type);

			if (transparent)
			{
				if (ignore_transparent_surfaces)
				{
					radiosity->diffuse_color = 0xFF404040;
					radiosity->lightmap_color = 0xFF404040;
					radiosity->incident_radiosity_vector.i = 0.0f;
					radiosity->incident_radiosity_vector.j = 0.0f;
					radiosity->incident_radiosity_vector.k = -1.0f;
				}

				return _distant_lighting_result_success;
			}
			else
			{
				long lightmap_bitmap_index = NONE;
				long color_palette_index = NONE;
				long diffuse_map_index = NONE;
				real lu, lv, du, dv;
				bool per_vertex_lighting;
				bool instanced_geometry;
				structure_lightmap *lightmap;
				structure_lightmap_group *lightmap_group;
				geometry_material *material;
				real_vector3d radiosity_vector;
				real_rgb_color diffuse_color;
				real_rgb_color lightmap_color;
				real accuracy;
				bool diffuse_sampled;

				lu = lv = du = dv = 0.0f;
				instanced_geometry = false;
				lightmap = global_structure_lightmap_get();
				lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);
				per_vertex_lighting = false;

				if (geometry.instance_index != NONE)
				{
					structure_instanced_geometry_instance *instance = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->instanced_geometry_instances, geometry.instance_index, structure_instanced_geometry_instance);

					if (instance->lightmapping_policy != _instanced_geometry_lightmapping_policy_per_pixel)
					{
						per_vertex_lighting = true;
					}
					else
					{
						structure_lightmap_render_info *render_info = TAG_BLOCK_GET_ELEMENT(&lightmap_group->instance_render_infos, geometry.instance_index, structure_lightmap_render_info);

						color_palette_index = render_info->palette_index;
						lightmap_bitmap_index = render_info->bitmap_index;
						per_vertex_lighting = false;
					}

					instanced_geometry = true;
				}
				else
				{
					structure_lightmap_render_info *render_info = TAG_BLOCK_GET_ELEMENT(&lightmap_group->cluster_render_infos, geometry.cluster_index, structure_lightmap_render_info);

					color_palette_index = render_info->palette_index;
					lightmap_bitmap_index = render_info->bitmap_index;
					instanced_geometry = false;
					per_vertex_lighting = false;
				}

				material = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->materials, part->material_index, geometry_material);
				diffuse_map_index = geometry_material_get_diffuse_map_index(material);
				radiosity_vector = *global_up3d;
				diffuse_color = *global_real_rgb_pink;
				lightmap_color = *global_real_rgb_yellow;

				if (!per_vertex_lighting)
				{
					calculate_lightmap_uv(&cluster_data->section, geometry.triangle_index, geometry.s, geometry.t, &lu, &lv);
					result = sample_lightmap_color(flags, lightmap_bitmap_index, color_palette_index, lu, lv, &lightmap_color, &accuracy);
				}
				else
				{
					rasterizer_vertex_buffer *color_vertex_buffer = structure_lightmap_group_get_bucket_color_vb(lightmap_group, geometry.instance_index, true, NONE);

					if (color_vertex_buffer)
					{
						sample_instance_vert_color(&cluster_data->section, color_vertex_buffer, geometry.triangle_index, geometry.s, geometry.t, &lightmap_color);
						result = _distant_lighting_result_success;
					}
					else
					{
						result = _distant_lighting_result_temporary_failure;
					}
				}

				calculate_diffuse_uv(&cluster_data->section, geometry.triangle_index, geometry.s, geometry.t, &du, &dv);
				diffuse_sampled = sample_diffuse_color(flags, diffuse_map_index, du, dv, &diffuse_color);

				if (!diffuse_sampled)
				{
					diffuse_color.red = diffuse_color.green = diffuse_color.blue = 0.5f;
				}

				sample_radiosity(&cluster_data->section, geometry.triangle_index, geometry.s, geometry.t, &radiosity_vector);

				PIN_REAL_RGB_COLOR(diffuse_color);
				PIN_REAL_RGB_COLOR(lightmap_color);
				radiosity->diffuse_color = real_rgb_color_to_pixel32(&diffuse_color);
				radiosity->lightmap_color = real_rgb_color_to_pixel32(&lightmap_color);
				radiosity->incident_radiosity_vector = radiosity_vector;
			}
		}
	}
	else if (geometry.section_index != NONE)
	{
		render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, geometry.render_model_index);
		render_model_section *render_model_section = TAG_BLOCK_GET_ELEMENT(&render_model->sections, geometry.section_index, ::render_model_section);
		render_model_section_data *section_data = TAG_BLOCK_GET_ELEMENT(&render_model_section->section_data, 0, render_model_section_data);
		geometry_section *section = &section_data->section;
		word *triangle_indices = TAG_BLOCK_GET_ELEMENT(&section->indices, geometry.strip_index, word);
		bool prt_sampled = false;
		bool lightmap_sampled;
		real_vector3d prt_radiosity;
		real_rgb_color prt_color;
		real_vector3d lightmap_radiosity;
		real_rgb_color lightmap_color;
		real interpolated_texture_coordinate_u;
		real interpolated_texture_coordinate_v;
		geometry_part *part;
		geometry_material *material;
		long diffuse_map_index;
		real_rgb_color diffuse_color;
		bool diffuse_available;

		if (render_model->prt_info.count > 0)
		{
			prt_info *prt_info = TAG_BLOCK_GET_ELEMENT(&render_model->prt_info, 0, ::prt_info);
			rasterizer_vertex_buffer *vertex_buffer = c_prt_manager::get_pca_weights_vb_new(prt_info, geometry.object_index, geometry.section_index);

			if (vertex_buffer)
			{
				byte *vertices = (byte *)vertex_buffer->base_address + vertex_buffer->actual_vertex_offset_bytes;
				bool compressed = vertex_buffer->type == _rasterizer_vertex_declaration_pca_weights_compressed;
				bool sampled = false;

				if (!compressed)
				{
					s_pca_vertex *pca_vertex0 = (s_pca_vertex *)vertices + triangle_indices[0];
					s_pca_vertex *pca_vertex1 = (s_pca_vertex *)vertices + triangle_indices[1];
					s_pca_vertex *pca_vertex2 = (s_pca_vertex *)vertices + triangle_indices[2];

					sampled = c_prt_manager::sample_prt_lighting(geometry.object_index, geometry.region_index, pca_vertex0, pca_vertex1, pca_vertex2, geometry.node_index, geometry.s, geometry.t, &prt_radiosity, &prt_color);
				}
				else
				{
					s_compressed_pca_vertex *cvertex0 = (s_compressed_pca_vertex *)vertices + triangle_indices[0];
					s_compressed_pca_vertex *cvertex1 = (s_compressed_pca_vertex *)vertices + triangle_indices[1];
					s_compressed_pca_vertex *cvertex2 = (s_compressed_pca_vertex *)vertices + triangle_indices[2];
					s_pca_vertex pca_vertex0;
					s_pca_vertex pca_vertex1;
					s_pca_vertex pca_vertex2;

					pca_vertex0.cluster_index = cvertex0->cluster_index;
					pca_vertex0.weights[0] = uncompress_int16_to_real(cvertex0->weights[0]);
					pca_vertex0.weights[1] = uncompress_int16_to_real(cvertex0->weights[1]);
					pca_vertex0.weights[2] = uncompress_int16_to_real(cvertex0->weights[2]);
					pca_vertex0.weights[3] = uncompress_int16_to_real(cvertex0->weights[3]);
					pca_vertex1.cluster_index = cvertex1->cluster_index;
					pca_vertex1.weights[0] = uncompress_int16_to_real(cvertex1->weights[0]);
					pca_vertex1.weights[1] = uncompress_int16_to_real(cvertex1->weights[1]);
					pca_vertex1.weights[2] = uncompress_int16_to_real(cvertex1->weights[2]);
					pca_vertex1.weights[3] = uncompress_int16_to_real(cvertex1->weights[3]);
					pca_vertex2.cluster_index = cvertex2->cluster_index;
					pca_vertex2.weights[0] = uncompress_int16_to_real(cvertex2->weights[0]);
					pca_vertex2.weights[1] = uncompress_int16_to_real(cvertex2->weights[1]);
					pca_vertex2.weights[2] = uncompress_int16_to_real(cvertex2->weights[2]);
					pca_vertex2.weights[3] = uncompress_int16_to_real(cvertex2->weights[3]);

					sampled = c_prt_manager::sample_prt_lighting(geometry.object_index, geometry.region_index, &pca_vertex0, &pca_vertex1, &pca_vertex2, geometry.node_index, geometry.s, geometry.t, &prt_radiosity, &prt_color);
				}

				if (sampled)
				{
					result = _distant_lighting_result_success;
					prt_sampled = true;
				}
				else
				{
					result = _distant_lighting_result_temporary_failure;
					prt_sampled = false;
				}
			}
			else
			{
				result = _distant_lighting_result_temporary_failure;
				prt_sampled = false;
			}
		}

		lightmap_sampled = false;
		lightmap_sampled = sample_lightmap_vert_color(section, geometry.triangle_index, geometry.s, geometry.t, &lightmap_color);
		lightmap_sampled = lightmap_sampled && sample_radiosity(section, geometry.triangle_index, geometry.s, geometry.t, &lightmap_radiosity);

		if (prt_sampled && lightmap_sampled)
		{
			real prt_intensity = prt_color.red * 0.3f + prt_color.green * 0.59f + prt_color.blue * 0.11f;
			real lightmap_intensity = lightmap_color.red * 0.3f + lightmap_color.green * 0.59f + lightmap_color.blue * 0.11f;

			if (prt_intensity > k_real_epsilon && lightmap_intensity > k_real_epsilon)
			{
				real_rgb_color result_color;
				real prt_radiosity_magnitude;
				real lightmap_radiosity_magnitude;

				result_color.red = prt_color.red + lightmap_color.red;
				result_color.green = prt_color.green + lightmap_color.green;
				result_color.blue = prt_color.blue + lightmap_color.blue;
				PIN_REAL_RGB_COLOR(result_color);
				radiosity->lightmap_color = real_rgb_color_to_pixel32(&result_color);

				lightmap_radiosity_magnitude = magnitude3d(&lightmap_radiosity);

				if (lightmap_radiosity_magnitude > k_real_epsilon)
				{
					scale_vector3d(&lightmap_radiosity, 1.0f / lightmap_radiosity_magnitude, &lightmap_radiosity);
				}

				prt_radiosity_magnitude = magnitude3d(&prt_radiosity);

				if (prt_radiosity_magnitude > k_real_epsilon)
				{
					scale_vector3d(&prt_radiosity, 1.0f / prt_radiosity_magnitude, &prt_radiosity);
				}

				scale_vector3d(&lightmap_radiosity, lightmap_intensity, &lightmap_radiosity);
				scale_vector3d(&prt_radiosity, prt_intensity, &prt_radiosity);
				add_vectors3d(&prt_radiosity, &lightmap_radiosity, &radiosity->incident_radiosity_vector);
				normalize3d(&radiosity->incident_radiosity_vector);
				scale_vector3d(&radiosity->incident_radiosity_vector, MAX(prt_radiosity_magnitude, lightmap_radiosity_magnitude), &radiosity->incident_radiosity_vector);
			}
			else if (prt_intensity > k_real_epsilon)
			{
				PIN_REAL_RGB_COLOR(prt_color);
				radiosity->lightmap_color = real_rgb_color_to_pixel32(&prt_color);
				radiosity->incident_radiosity_vector = prt_radiosity;
			}
			else
			{
				PIN_REAL_RGB_COLOR(lightmap_color);
				radiosity->lightmap_color = real_rgb_color_to_pixel32(&lightmap_color);
				radiosity->incident_radiosity_vector = lightmap_radiosity;
			}
		}
		else if (prt_sampled)
		{
			PIN_REAL_RGB_COLOR(prt_color);
			radiosity->lightmap_color = real_rgb_color_to_pixel32(&prt_color);
			radiosity->incident_radiosity_vector = prt_radiosity;
		}
		else if (lightmap_sampled)
		{
			PIN_REAL_RGB_COLOR(lightmap_color);
			radiosity->lightmap_color = real_rgb_color_to_pixel32(&lightmap_color);
			radiosity->incident_radiosity_vector = lightmap_radiosity;
		}
		else
		{
			radiosity->lightmap_color = 0;
			radiosity->diffuse_color = 0;
			radiosity->incident_radiosity_vector = *global_up3d;
		}

		calculate_diffuse_uv(section, geometry.triangle_index, geometry.s, geometry.t, &interpolated_texture_coordinate_u, &interpolated_texture_coordinate_v);
		part = TAG_BLOCK_GET_ELEMENT(&section->parts, geometry.part_index, geometry_part);
		material = TAG_BLOCK_GET_ELEMENT(&render_model->materials, part->material_index, geometry_material);
		diffuse_map_index = geometry_material_get_diffuse_map_index(material);
		diffuse_available = sample_diffuse_color(0, diffuse_map_index, interpolated_texture_coordinate_u, interpolated_texture_coordinate_v, &diffuse_color);

		if (diffuse_available)
		{
			PIN_REAL_RGB_COLOR(diffuse_color);
			radiosity->diffuse_color = real_rgb_color_to_pixel32(&diffuse_color);
		}
		else
		{
			radiosity->diffuse_color = 0xFFC0C0D0;
		}
	}

	return result;
}

static bool lights_get_cluster_data(structure_cluster_data const **cluster_data, geometry_lightmap_lookup const *geometry)
{
	bool result = false;
	structure_bsp *structure = global_structure_bsp_get();
	structure_instanced_geometry_definition *definition = NULL;
	structure_instanced_geometry_instance *instance = NULL;

	match_assert(THIS_FILE, 621, cluster_data);

	if (geometry->instance_index != NONE)
	{
		instance = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_instances, geometry->instance_index, structure_instanced_geometry_instance);
		definition = TAG_BLOCK_GET_ELEMENT(&structure->instanced_geometry_definitions, instance->definition_block_index, structure_instanced_geometry_definition);

		if (geometry_cache_block_load(&definition->block_info))
		{
			result = true;
			*cluster_data = TAG_BLOCK_GET_ELEMENT(&definition->render_data, 0, structure_cluster_data);
		}
	}
	else if (geometry->object_index != NONE)
	{
	}
	else
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, geometry->cluster_index, structure_cluster);

		if (geometry_cache_block_load(&cluster->block_info))
		{
			result = true;
			*cluster_data = structure_bsp_cluster_get_cached_data(cluster);
		}
	}

	return result;
}

long lights_distant_lighting_at_point(long flags, long object_index, bool ignore_non_prt_objects, real_point3d const *position, render_radiosity *radiosity, real_vector3d *override_direction)
{
	long lighting_result = _distant_lighting_result_failure;
	long vector_count = 0;
	real_vector3d const *sample_vectors;

	profile_enter(profile_section_distant_lighting_at_point);

	if (TEST_FLAG(flags, _distant_lighting_raycast_sideways_bit))
	{
		sample_vectors = lightmap_sample_raycast_sideways;
		vector_count = NUMBER_OF_LIGHTMAP_SAMPLE_RAYCASTS_SIDEWAYS;
	}
	else if (TEST_FLAG(flags, _distant_lighting_use_input_vector_bit))
	{
		match_assert(THIS_FILE, 1377, override_direction!=NULL);

		sample_vectors = override_direction;
		vector_count = 1;
	}
	else
	{
		sample_vectors = &lightmap_sample_raycast_down;
		vector_count = 1;
	}

	if (rasterizer_lightmaps_available())
	{
		real_point3d raycast_origin;
		real_point3d sample_point;
		geometry_lightmap_lookup geometry;
		bool success;
		long vector_index;

		for (vector_index = 0; vector_index < vector_count && lighting_result == _distant_lighting_result_failure; vector_index++)
		{
			point_from_line3d(position, &sample_vectors[vector_index], -0.001f, &raycast_origin);

			profile_enter(profile_section_distant_lighting_at_point_tv);
			success = structure_test_vector(&raycast_origin, &sample_vectors[vector_index], &sample_point, object_index, true, ignore_non_prt_objects, &geometry);
			profile_exit(profile_section_distant_lighting_at_point_tv);

			if (success)
			{
				if (render_debug_object_lighting || render_debug_object_lighting_refresh)
				{
					real_point3d raycast_end;

					point_from_line3d(&raycast_origin, &sample_vectors[vector_index], 1.0f, &raycast_end);
					render_debug_sphere(true, &raycast_origin, 0.5f, global_real_argb_white);
					render_debug_line(true, &raycast_origin, &raycast_end, global_real_argb_green);
				}

				lighting_result = lights_distant_lighting_from_geometry(geometry, radiosity, flags, ignore_non_prt_objects);
			}
			else if (render_debug_object_lighting || render_debug_object_lighting_refresh)
			{
				real_point3d raycast_end;

				point_from_line3d(&raycast_origin, &sample_vectors[vector_index], 1.0f, &raycast_end);
				render_debug_sphere(true, &raycast_origin, 0.5f, global_real_argb_white);
				render_debug_line(true, &raycast_origin, &raycast_end, global_real_argb_red);
			}
		}
	}

	profile_exit(profile_section_distant_lighting_at_point);

	return lighting_result;
}

inline bool sample_lightmap(
	geometry_lightmap_lookup const &geometry,
	real_rgb_color *lightmap_sample,
	real *lightmap_accuracy)
{
	bool result = false;

	match_assert(THIS_FILE, 135, geometry.object_index!=NONE || geometry.instance_index!=NONE || geometry.cluster_index!=NONE);

	if (geometry.object_index == NONE)
	{
		structure_cluster_data const *cluster_data = NULL;
		bool success = lights_get_cluster_data(&cluster_data, &geometry);

		if (success)
		{
			long lightmap_bitmap_index = NONE;
			long lightmap_page_index = NONE;
			long diffuse_map_index = NONE;
			real lu, lv, du, dv;
			bool is_instance;
			structure_lightmap const *lightmap;
			structure_lightmap_group const *lightmap_group;
			geometry_part const *part;
			geometry_material const *material;
			real_rgb_color lightmap_color;
			real accuracy;
			long lightmap_result;

			lu = lv = du = dv = 0.0f;
			is_instance = false;

			lightmap = global_structure_lightmap_get();
			lightmap_group = TAG_BLOCK_GET_ELEMENT(&lightmap->groups, 0, structure_lightmap_group);

			if (geometry.instance_index != NONE)
			{
				structure_lightmap_render_info const *instance_info = TAG_BLOCK_GET_ELEMENT(&lightmap_group->instance_render_infos, geometry.instance_index, structure_lightmap_render_info);

				lightmap_page_index = instance_info->palette_index;
				lightmap_bitmap_index = instance_info->bitmap_index;
				is_instance = true;
			}
			else
			{
				structure_lightmap_render_info const *cluster_info = TAG_BLOCK_GET_ELEMENT(&lightmap_group->cluster_render_infos, geometry.cluster_index, structure_lightmap_render_info);

				lightmap_page_index = cluster_info->palette_index;
				lightmap_bitmap_index = cluster_info->bitmap_index;
				is_instance = false;
			}

			part = TAG_BLOCK_GET_ELEMENT(&cluster_data->section.parts, geometry.part_index, geometry_part);
			material = TAG_BLOCK_GET_ELEMENT(&global_structure_bsp_get()->materials, part->material_index, geometry_material);
			diffuse_map_index = geometry_material_get_diffuse_map_index(material);

			lightmap_color = *global_real_rgb_grey;
			calculate_lightmap_uv(&cluster_data->section, geometry.triangle_index, geometry.s, geometry.t, &lu, &lv);
			lightmap_result = sample_lightmap_color(0, lightmap_bitmap_index, lightmap_page_index, lu, lv, &lightmap_color, &accuracy);

			if (lightmap_result == _distant_lighting_result_success)
			{
				result = true;
				*lightmap_accuracy = accuracy;
				PIN_REAL_RGB_COLOR(lightmap_color);
				*lightmap_sample = lightmap_color;
			}
		}
	}

	return result;
}

long lights_distant_lighting_from_collision(
	collision_result const *collision,
	render_radiosity *radiosity)
{
	long lighting_result = _distant_lighting_result_failure;
	geometry_lightmap_lookup geometry;
	bool success = structure_get_geometry(collision, &geometry);

	if (success)
	{
		lighting_result = lights_distant_lighting_from_geometry(geometry, radiosity, 0, false);
	}

	return lighting_result;
}

void calculate_lightmap_uv(
	geometry_section const *section,
	long triangle_index,
	real s,
	real t,
	real *u,
	real *v)
{
	rasterizer_vertex_buffer const *vertex_buffer = NULL;
	bool compressed = false;

	/* an original bug: when no buffer has the type, the last one is used in its place; also in sample_radiosity and sample_lightmap_vert_color */
	for (long i = 3; i < section->vertex_buffers.count; i++)
	{
		vertex_buffer = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, i, rasterizer_vertex_buffer);

		if (vertex_buffer->type == _rasterizer_vertex_declaration_secondary_texcoord)
		{
			break;
		}
		else if (vertex_buffer->type == _rasterizer_vertex_declaration_secondary_texcoord_compressed)
		{
			compressed = true;
			break;
		}
	}

	if (vertex_buffer)
	{
		word const *indices = TAG_BLOCK_GET_ELEMENT(&section->indices, triangle_index * 3, word);

		if (!compressed)
		{
			real_point2d const *uv0 = &((real_point2d const *)vertex_buffer->base_address)[indices[0]];
			real_point2d const *uv1 = &((real_point2d const *)vertex_buffer->base_address)[indices[1]];
			real_point2d const *uv2 = &((real_point2d const *)vertex_buffer->base_address)[indices[2]];

			*u = shade_scalar(uv0->x, uv1->x, uv2->x, s, t);
			*v = shade_scalar(uv0->y, uv1->y, uv2->y, s, t);
		}
		else
		{
			real_point2d real_uv0;
			real_point2d real_uv1;
			real_point2d real_uv2;

			real_uv0.x = uncompress_int16_to_real(((compressed_uv const *)vertex_buffer->base_address)[indices[0]].u);
			real_uv0.y = uncompress_int16_to_real(((compressed_uv const *)vertex_buffer->base_address)[indices[0]].v);
			real_uv1.x = uncompress_int16_to_real(((compressed_uv const *)vertex_buffer->base_address)[indices[1]].u);
			real_uv1.y = uncompress_int16_to_real(((compressed_uv const *)vertex_buffer->base_address)[indices[1]].v);
			real_uv2.x = uncompress_int16_to_real(((compressed_uv const *)vertex_buffer->base_address)[indices[2]].u);
			real_uv2.y = uncompress_int16_to_real(((compressed_uv const *)vertex_buffer->base_address)[indices[2]].v);

			*u = shade_scalar(real_uv0.x, real_uv1.x, real_uv2.x, s, t);
			*v = shade_scalar(real_uv0.y, real_uv1.y, real_uv2.y, s, t);
		}
	}
}

void calculate_diffuse_uv(
	geometry_section const *section,
	long triangle_index,
	real s,
	real t,
	real *u,
	real *v)
{
	rasterizer_vertex_buffer const *diffuse_vb = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, 1, rasterizer_vertex_buffer);
	word const *indices = TAG_BLOCK_GET_ELEMENT(&section->indices, triangle_index * 3, word);
	byte const *vertices = (byte const *)diffuse_vb->base_address + diffuse_vb->default_vertex_offset_bytes;

	if (diffuse_vb->type == _rasterizer_vertex_declaration_texcoord)
	{
		real_point2d const *uv0 = &((real_point2d const *)vertices)[indices[0]];
		real_point2d const *uv1 = &((real_point2d const *)vertices)[indices[1]];
		real_point2d const *uv2 = &((real_point2d const *)vertices)[indices[2]];

		*u = shade_scalar(uv0->x, uv1->x, uv2->x, s, t);
		*v = shade_scalar(uv0->y, uv1->y, uv2->y, s, t);
	}
	else
	{
		real_point2d real_uv0;
		real_point2d real_uv1;
		real_point2d real_uv2;
		compressed_uv const *uv0 = &((compressed_uv const *)vertices)[indices[0]];
		compressed_uv const *uv1 = &((compressed_uv const *)vertices)[indices[1]];
		compressed_uv const *uv2 = &((compressed_uv const *)vertices)[indices[2]];

		real_uv0.x = uncompress_int16_to_real(uv0->u);
		real_uv0.y = uncompress_int16_to_real(uv0->v);
		real_uv1.x = uncompress_int16_to_real(uv1->u);
		real_uv1.y = uncompress_int16_to_real(uv1->v);
		real_uv2.x = uncompress_int16_to_real(uv2->u);
		real_uv2.y = uncompress_int16_to_real(uv2->v);

		*u = shade_scalar(real_uv0.x, real_uv1.x, real_uv2.x, s, t);
		*v = shade_scalar(real_uv0.y, real_uv1.y, real_uv2.y, s, t);
	}

	*u = PIN(*u, -1000.0f, 1000.0f);
	*v = PIN(*v, -1000.0f, 1000.0f);
}

long sample_lightmap_color(
	long flags,
	long bitmap_index,
	long palette_index,
	real u,
	real v,
	real_rgb_color *lightmap_color,
	real *accuracy)
{
	long result = _distant_lighting_result_temporary_failure;

	if (global_structure_lightmap_get() && global_structure_lightmap_get()->groups.count > 0)
	{
		structure_lightmap_group const *lightmap_group = TAG_BLOCK_GET_ELEMENT(&global_structure_lightmap_get()->groups, 0, structure_lightmap_group);

		if (lightmap_group->bitmap_group.index != NONE)
		{
			bitmap_data fake_bitmap;
			bitmap_data *bitmap = bitmap_group_try_and_get_bitmap(lightmap_group->bitmap_group.index, (short)bitmap_index);
			bitmap_data *source = NULL;

			if (TEST_BIT(flags, _distant_lighting_block_on_textures_bit) && bitmap && !texture_cache_bitmap_high_resolution_loaded(bitmap))
			{
				texture_cache_bitmap_high_resolution_load(bitmap);
			}

			if (bitmap && !texture_cache_bitmap_loaded(bitmap, 0.0f))
			{
				if (!bitmap->base_address)
				{
					texture_cache_bitmap_precache(bitmap, 0.0f);
					result = _distant_lighting_result_temporary_failure;
				}
				else
				{
					result = _distant_lighting_result_success;
					source = bitmap;
				}
			}
			else if (bitmap)
			{
				if (texture_cache_bitmap_high_resolution_loaded(bitmap))
				{
					source = bitmap;
					result = _distant_lighting_result_success;
				}
				else
				{
					texture_cache_bitmap_high_resolution_precache(bitmap);

					if (rasterizer_build_fake_bitmap_from_texture(texture_cache_bitmap_loaded(bitmap, 0.0f), &fake_bitmap))
					{
						result = _distant_lighting_result_hit_but_failure;
						source = &fake_bitmap;
					}
				}
			}

			if (source)
			{
				real_point2d point;
				unsigned long pixel;

				point.x = u;
				point.y = v;
				pixel = bitmap_2d_get_pixel(source, &point, 1.0f);

				if (source->format == _bitmap_format_p8)
				{
					pixel = rasterizer_sample_hack_palette(palette_index, pixel);
				}

				pixel32_to_real_rgb_color(pixel, lightmap_color);
			}
			else
			{
				lightmap_color->red = lightmap_color->green = lightmap_color->blue = 0.0f;
			}
		}
	}

	return result;
}

bool sample_diffuse_color(
	long flags,
	long bitmap_group_index,
	real u,
	real v,
	real_rgb_color *diffuse_color)
{
	bool success = true;
	bitmap_data low_resolution_bitmap;
	bitmap_data *bitmap = bitmap_group_index != NONE ? bitmap_group_try_and_get_bitmap(bitmap_group_index, 0) : NULL;
	bitmap_data *source = NULL;

	if (TEST_BIT(flags, _distant_lighting_block_on_textures_bit) && bitmap && !texture_cache_bitmap_high_resolution_loaded(bitmap))
	{
		texture_cache_bitmap_high_resolution_load(bitmap);
	}

	if (bitmap && !texture_cache_bitmap_loaded(bitmap, 0.0f))
	{
		if (!bitmap->base_address)
		{
			texture_cache_bitmap_precache(bitmap, 0.0f);
		}
		else
		{
			source = bitmap;
		}
	}
	else if (bitmap)
	{
		if (rasterizer_build_fake_bitmap_from_texture(texture_cache_bitmap_loaded(bitmap, 0.0f), &low_resolution_bitmap))
		{
			source = &low_resolution_bitmap;
		}
	}

	if (source)
	{
		real_point2d point;

		point.x = u;
		point.y = v;
		pixel32_to_real_rgb_color(bitmap_2d_get_pixel(source, &point, 1.0f), diffuse_color);
	}
	else
	{
		diffuse_color->red = diffuse_color->green = diffuse_color->blue = 0.0f;
		success = false;
	}

	return success;
}

bool sample_radiosity(
	geometry_section const *section,
	long triangle_index,
	real s,
	real t,
	real_vector3d *radiosity)
{
	bool success = false;
	rasterizer_vertex_buffer const *vertex_buffer = NULL;

	for (long i = 3; i < section->vertex_buffers.count; i++)
	{
		vertex_buffer = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, i, rasterizer_vertex_buffer);

		if (vertex_buffer->type == _rasterizer_vertex_declaration_incident_radiosity_compressed)
		{
			break;
		}
	}

	if (vertex_buffer)
	{
		real_vector3d vector0;
		real_vector3d vector1;
		real_vector3d vector2;
		word const *indices = TAG_BLOCK_GET_ELEMENT(&section->indices, triangle_index * 3, word);
		unsigned long compressed_radiosity_0 = ((unsigned long const *)vertex_buffer->base_address)[indices[0]];
		unsigned long compressed_radiosity_1 = ((unsigned long const *)vertex_buffer->base_address)[indices[1]];
		unsigned long compressed_radiosity_2 = ((unsigned long const *)vertex_buffer->base_address)[indices[2]];

		uncompress_int32_to_real_vector3d(compressed_radiosity_0, &vector0);
		uncompress_int32_to_real_vector3d(compressed_radiosity_1, &vector1);
		uncompress_int32_to_real_vector3d(compressed_radiosity_2, &vector2);
		shade_vector3d(&vector0, &vector1, &vector2, s, t, radiosity);
		success = true;
	}

	return success;
}

bool sample_lightmap_vert_color(
	geometry_section const *section,
	long triangle_index,
	real s,
	real t,
	real_rgb_color *lightmap_color)
{
	bool success = false;
	rasterizer_vertex_buffer const *vertex_buffer = NULL;
	bool color_compressed = false;

	for (long i = 3; i < section->vertex_buffers.count; i++)
	{
		vertex_buffer = TAG_BLOCK_GET_ELEMENT(&section->vertex_buffers, i, rasterizer_vertex_buffer);

		if (vertex_buffer->type == _rasterizer_vertex_declaration_color)
		{
			break;
		}
		else if (vertex_buffer->type == _rasterizer_vertex_declaration_color_compressed)
		{
			color_compressed = true;
			break;
		}
	}

	if (vertex_buffer)
	{
		word const *indices = TAG_BLOCK_GET_ELEMENT(&section->indices, triangle_index * 3, word);
		real_rgb_color color0;
		real_rgb_color color1;
		real_rgb_color color2;

		if (!color_compressed)
		{
			pixel32 pixel_color0 = ((pixel32 const *)vertex_buffer->base_address)[indices[0]];
			pixel32 pixel_color1 = ((pixel32 const *)vertex_buffer->base_address)[indices[1]];
			pixel32 pixel_color2 = ((pixel32 const *)vertex_buffer->base_address)[indices[2]];

			pixel32_to_real_rgb_color(pixel_color0, &color0);
			pixel32_to_real_rgb_color(pixel_color1, &color1);
			pixel32_to_real_rgb_color(pixel_color2, &color2);
		}
		else
		{
			compressed_vertex_color pixel_color0 = ((compressed_vertex_color const *)vertex_buffer->base_address)[indices[0]];
			compressed_vertex_color pixel_color1 = ((compressed_vertex_color const *)vertex_buffer->base_address)[indices[1]];
			compressed_vertex_color pixel_color2 = ((compressed_vertex_color const *)vertex_buffer->base_address)[indices[2]];

			color0.red = pixel_color0.red / 255.0f;
			color0.green = pixel_color0.green / 255.0f;
			color0.blue = pixel_color0.blue / 255.0f;
			color1.red = pixel_color1.red / 255.0f;
			color1.green = pixel_color1.green / 255.0f;
			color1.blue = pixel_color1.blue / 255.0f;
			color2.red = pixel_color2.red / 255.0f;
			color2.green = pixel_color2.green / 255.0f;
			color2.blue = pixel_color2.blue / 255.0f;
		}

		lightmap_color->red = shade_scalar(color0.red, color1.red, color2.red, s, t);
		lightmap_color->green = shade_scalar(color0.green, color1.green, color2.green, s, t);
		lightmap_color->blue = shade_scalar(color0.blue, color1.blue, color2.blue, s, t);
		success = true;
	}

	return success;
}

rasterizer_vertex_buffer *structure_lightmap_group_get_bucket_color_vb(
	structure_lightmap_group const *group,
	long index,
	bool instance,
	long section_index)
{
	rasterizer_vertex_buffer *vertex_buffer = NULL;
	structure_lightmap_bucket_reference const *bucket_reference = NULL;
	word const *offset_element;
	long offset = 0;

	if (instance)
	{
		match_assert(THIS_FILE, 1845, index >=0 && index < group->instance_bucket_references.count);
		bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->instance_bucket_references, index, structure_lightmap_bucket_reference);
		offset_element = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, 0, word);
	}
	else
	{
		match_assert(THIS_FILE, 1851, index >=0 && index < group->scenery_object_bucket_references.count);
		bucket_reference = TAG_BLOCK_GET_ELEMENT(&group->scenery_object_bucket_references, index, structure_lightmap_bucket_reference);
		offset_element = TAG_BLOCK_GET_ELEMENT(&bucket_reference->section_offsets, section_index, word);
	}

	if (bucket_reference)
	{
		structure_lightmap_geometry_bucket *bucket = TAG_BLOCK_GET_ELEMENT(&group->geometry_buckets, bucket_reference->bucket_index, structure_lightmap_geometry_bucket);

		if (TEST_BIT(bucket->flags, _structure_lightmap_geometry_bucket_color_bit) && geometry_cache_block_load(&bucket->block_info))
		{
			tag_block const *bucket_data = TAG_BLOCK_GET_ELEMENT(&bucket->bucket_data, 0, tag_block);

			vertex_buffer = TAG_BLOCK_GET_ELEMENT(bucket_data, 1, rasterizer_vertex_buffer);

			if (vertex_buffer->type == _rasterizer_vertex_declaration_color)
			{
				offset = *offset_element * sizeof(pixel32);
			}
			else
			{
				offset = *offset_element * sizeof(compressed_vertex_color);
			}

			vertex_buffer->actual_vertex_offset_bytes = offset;
			vertex_buffer->default_vertex_offset_bytes = offset;
		}
	}

	return vertex_buffer;
}

bool sample_instance_vert_color(
	geometry_section const *section,
	rasterizer_vertex_buffer const *vertex_buffer,
	long triangle_index,
	real s,
	real t,
	real_rgb_color *lightmap_color)
{
	bool success = false;

	if (vertex_buffer)
	{
		word const *indices = TAG_BLOCK_GET_ELEMENT(&section->indices, triangle_index * 3, word);
		byte const *color_data = (byte const *)vertex_buffer->base_address + vertex_buffer->actual_vertex_offset_bytes;
		real_rgb_color color0;
		real_rgb_color color1;
		real_rgb_color color2;

		if (vertex_buffer->type == _rasterizer_vertex_declaration_color)
		{
			pixel32 pixel_color0 = ((pixel32 const *)color_data)[indices[0]];
			pixel32 pixel_color1 = ((pixel32 const *)color_data)[indices[1]];
			pixel32 pixel_color2 = ((pixel32 const *)color_data)[indices[2]];

			pixel32_to_real_rgb_color(pixel_color0, &color0);
			pixel32_to_real_rgb_color(pixel_color1, &color1);
			pixel32_to_real_rgb_color(pixel_color2, &color2);
		}
		else
		{
			compressed_vertex_color pixel_color0 = ((compressed_vertex_color const *)color_data)[indices[0]];
			compressed_vertex_color pixel_color1 = ((compressed_vertex_color const *)color_data)[indices[1]];
			compressed_vertex_color pixel_color2 = ((compressed_vertex_color const *)color_data)[indices[2]];

			color0.red = pixel_color0.red / 255.0f;
			color0.green = pixel_color0.green / 255.0f;
			color0.blue = pixel_color0.blue / 255.0f;
			color1.red = pixel_color1.red / 255.0f;
			color1.green = pixel_color1.green / 255.0f;
			color1.blue = pixel_color1.blue / 255.0f;
			color2.red = pixel_color2.red / 255.0f;
			color2.green = pixel_color2.green / 255.0f;
			color2.blue = pixel_color2.blue / 255.0f;
		}

		lightmap_color->red = shade_scalar(color0.red, color1.red, color2.red, s, t);
		lightmap_color->green = shade_scalar(color0.green, color1.green, color2.green, s, t);
		lightmap_color->blue = shade_scalar(color0.blue, color1.blue, color2.blue, s, t);
		success = true;
	}

	return success;
}

bool get_chocolate_mountain_lighting(
	long flags,
	long object_type,
	render_radiosity *radiosity,
	render_lighting *lighting,
	real_rgb_color *diffuse_color,
	real_rgb_color *lightmap_color,
	s_global_lighting_variables *global_lighting)
{
	match_assert(THIS_FILE, 2021, radiosity && lighting && diffuse_color && lightmap_color && global_lighting);

	s_lighting_variables const *lighting_model = NULL;
	bool result = false;

	for (long i = 0; i < global_lighting->lighting_variables.count; i++)
	{
		s_lighting_variables const *variables = TAG_BLOCK_GET_ELEMENT(&global_lighting->lighting_variables, i, s_lighting_variables);

		if (TEST_BIT(variables->object_type_flags, object_type + _global_lighting_variables_first_object_type_bit) ||
			TEST_BIT(variables->object_type_flags, _global_lighting_variables_all_objects_bit))
		{
			match_vwarn(THIS_FILE, 2033, !lighting_model, "Two lighting models with same object type\n");
			lighting_model = variables;
		}
	}

	if (lighting_model)
	{
		real_rgb_color light_color = *lightmap_color;
		real_vector3d radiosity_vector = radiosity->incident_radiosity_vector;
		real radiosity_accuracy = magnitude3d(&radiosity->incident_radiosity_vector);
		real lightmap_offset = lighting_model->lightmap_brightness_offset;

		lighting->radiosity_accuracy = radiosity_accuracy;
		normalize3d(&radiosity_vector);
		light_color.red += lightmap_offset;
		light_color.green += lightmap_offset;
		light_color.blue += lightmap_offset;

		/* primary light */
		{
			real_rgb_color primary_color;

			primary_color.red = PIN(light_color.red, lighting_model->primary_light.minimum_lightmap_color.red, lighting_model->primary_light.maximum_lightmap_color.red);
			primary_color.green = PIN(light_color.green, lighting_model->primary_light.minimum_lightmap_color.green, lighting_model->primary_light.maximum_lightmap_color.green);
			primary_color.blue = PIN(light_color.blue, lighting_model->primary_light.minimum_lightmap_color.blue, lighting_model->primary_light.maximum_lightmap_color.blue);
			lighting->distant_lights[0].color = primary_color;
			real_vector3d_exclude_from_up_by_angle(&radiosity_vector, k_degrees_to_radians * lighting_model->primary_light.exclusion_angle_from_up, &lighting->distant_lights[0].direction);
			negate_vector3d(&lighting->distant_lights[0].direction, &lighting->distant_lights[0].direction);
		}

		/* secondary light */
		{
			real secondary_brightness = 2.0f;
			real squared_accuracy = radiosity_accuracy * radiosity_accuracy;
			real_rgb_color secondary_lightmap_color;
			real_rgb_color clamped_diffuse_color;

			secondary_lightmap_color.red = PIN(light_color.red, lighting_model->secondary_light.minimum_lightmap_color.red, lighting_model->secondary_light.maximum_lightmap_color.red);
			secondary_lightmap_color.green = PIN(light_color.green, lighting_model->secondary_light.minimum_lightmap_color.green, lighting_model->secondary_light.maximum_lightmap_color.green);
			secondary_lightmap_color.blue = PIN(light_color.blue, lighting_model->secondary_light.minimum_lightmap_color.blue, lighting_model->secondary_light.maximum_lightmap_color.blue);
			clamped_diffuse_color.red = PIN(diffuse_color->red, lighting_model->secondary_light.minimum_diffuse_color.red, lighting_model->secondary_light.maximum_diffuse_color.red);
			clamped_diffuse_color.green = PIN(diffuse_color->green, lighting_model->secondary_light.minimum_diffuse_color.green, lighting_model->secondary_light.maximum_diffuse_color.green);
			clamped_diffuse_color.blue = PIN(diffuse_color->blue, lighting_model->secondary_light.minimum_diffuse_color.blue, lighting_model->secondary_light.maximum_diffuse_color.blue);

			lighting->distant_lights[1].color.red = secondary_brightness * secondary_lightmap_color.red * clamped_diffuse_color.red;
			lighting->distant_lights[1].color.green = secondary_brightness * secondary_lightmap_color.green * clamped_diffuse_color.green;
			lighting->distant_lights[1].color.blue = secondary_brightness * secondary_lightmap_color.blue * clamped_diffuse_color.blue;
			lighting->distant_lights[1].color.red = lighting->distant_lights[1].color.red * squared_accuracy;
			lighting->distant_lights[1].color.green = lighting->distant_lights[1].color.green * squared_accuracy;
			lighting->distant_lights[1].color.blue = lighting->distant_lights[1].color.blue * squared_accuracy;
			lighting->distant_lights[1].color.red = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.red + lighting->distant_lights[1].color.red;
			lighting->distant_lights[1].color.green = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.green + lighting->distant_lights[1].color.green;
			lighting->distant_lights[1].color.blue = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.blue + lighting->distant_lights[1].color.blue;
			lighting->distant_lights[1].direction = lighting->distant_lights[0].direction;
			negate_vector3d(&lighting->distant_lights[1].direction, &lighting->distant_lights[1].direction);
			rotate_vector_about_axis(
				&lighting->distant_lights[1].direction,
				global_up3d,
				sine(k_degrees_to_radians * lighting_model->secondary_light.z_axis_rotation),
				cosine(k_degrees_to_radians * lighting_model->secondary_light.z_axis_rotation));
		}

		lighting->ambient_color.red = PIN(light_color.red, lighting_model->ambient_light.minimum_lightmap_color.red, lighting_model->ambient_light.maximum_lightmap_color.red);
		lighting->ambient_color.green = PIN(light_color.green, lighting_model->ambient_light.minimum_lightmap_color.green, lighting_model->ambient_light.maximum_lightmap_color.green);
		lighting->ambient_color.blue = PIN(light_color.blue, lighting_model->ambient_light.minimum_lightmap_color.blue, lighting_model->ambient_light.maximum_lightmap_color.blue);

		/* shadow */
		{
			real shadow_k = -0.75f;
			real brightness;
			real primary_scale;
			real secondary_scale;

			negate_vector3d(&radiosity_vector, &lighting->shadow_vector);
			if (lighting->shadow_vector.k > shadow_k)
			{
				lighting->shadow_vector.k = PIN(lighting->shadow_vector.k, -1.0f, shadow_k);
				normalize3d(&lighting->shadow_vector);
			}

			brightness = (0.3f * lightmap_color->red + 0.59f * lightmap_color->green + 0.11f * lightmap_color->blue) * 2.0f;
			brightness = PIN(brightness, 0.0f, 1.0f);
			lighting->shadow_opacity = lighting_model->shadow_function.map_to_output_range(lighting_model->shadow_function.evaluate(brightness, 1.0f));

			primary_scale = lighting_model->primary_light.function.map_to_output_range(lighting_model->primary_light.function.evaluate(radiosity_accuracy, 1.0f));
			secondary_scale = lighting_model->secondary_light.function.map_to_output_range(lighting_model->secondary_light.function.evaluate(radiosity_accuracy, 1.0f));
			scale_vector3d((real_vector3d *)&lighting->distant_lights[0].color, primary_scale, (real_vector3d *)&lighting->distant_lights[0].color);
			scale_vector3d((real_vector3d *)&lighting->distant_lights[1].color, secondary_scale, (real_vector3d *)&lighting->distant_lights[1].color);
		}

		/* ambient light */
		{
			real brightness = real_rgb_color_brightness(&light_color);
			real ambient_maximum = 1.4f;
			real multiplier = 1.0f - (radiosity_accuracy * 0.1f + 0.6f);
			real ambient_scale = lighting_model->ambient_light.function.map_to_output_range(lighting_model->ambient_light.function.evaluate(brightness, 1.0f));

			multiplier = ambient_scale * ambient_maximum * multiplier;
			scale_vector3d((real_vector3d *)&lighting->ambient_color, multiplier, (real_vector3d *)&lighting->ambient_color);
		}

		result = true;
	}

	return result;
}

void real_vector3d_exclude_from_up_by_angle(
	real_vector3d *vector,
	real angle,
	real_vector3d *result)
{
	real cosine_angle = cosine(angle);
	real k = fabs(vector->k);

	*result = *vector;
	if (k > cosine_angle)
	{
		result->k = vector->k < 0.0f ? -cosine_angle : cosine_angle;
	}

	if ((fabs(result->i) < 0.01f && fabs(result->j) < 0.01f) || realcmp(normalize2d((real_vector2d *)result), 0.0f))
	{
		result->i = 1.0f;
		result->j = 0.0f;
	}

	normalize2d((real_vector2d *)result);
	scale_vector2d((real_vector2d *)result, square_root(1.0f - result->k * result->k), (real_vector2d *)result);
	match_assert(THIS_FILE, 2006, realcmp(magnitude3d(result), 1.f));
}

void build_distant_lights(
	long flags,
	long object_type,
	render_radiosity *radiosity,
	render_lighting *lighting)
{
	real_rgb_color diffuse_color;
	real_rgb_color lightmap_color;
	real_rgb_color minimum_color = { 0.0f, 0.0f, 0.0f };
	real radiosity_accuracy = magnitude3d(&radiosity->incident_radiosity_vector);
	bool character_or_weapon = false;
	scenario *scenario = global_scenario_get();
	bool used_global_lighting = false;
	s_global_lighting_variables *global_lighting = NULL;
	real_vector3d radiosity_vector;

	if (object_type == _object_type_biped || object_type == _object_type_vehicle || object_type == _object_type_weapon)
	{
		character_or_weapon = true;
	}

	radiosity_vector = radiosity->incident_radiosity_vector;
	lighting->radiosity_accuracy = normalize3d(&radiosity_vector);
	pixel32_to_real_rgb_color(radiosity->diffuse_color, &diffuse_color);
	pixel32_to_real_rgb_color(radiosity->lightmap_color, &lightmap_color);

	if (scenario->global_lighting.index != NONE)
	{
		global_lighting = (s_global_lighting_variables *)tag_get(GLOBAL_LIGHTING_VARIABLES_TAG, scenario->global_lighting.index);
	}
	else
	{
		global_lighting = (s_global_lighting_variables *)tag_get(GLOBAL_LIGHTING_VARIABLES_TAG, scenario_get_game_globals()->default_global_lighting.index);
	}

	if (global_lighting)
	{
		used_global_lighting = get_chocolate_mountain_lighting(flags, object_type, radiosity, lighting, &diffuse_color, &lightmap_color, global_lighting);
	}

	if (!used_global_lighting)
	{
		lighting->distant_lights[0].color = lightmap_color;
		/* an original bug: the angle is in degrees, the function takes radians; the cosine is negative and the light always gets the same slope, turned upside down */
		real_vector3d_exclude_from_up_by_angle(&radiosity_vector, object_light_primary_exclusion_cone_lower_bound, &lighting->distant_lights[0].direction);
		negate_vector3d(&lighting->distant_lights[0].direction, &lighting->distant_lights[0].direction);

		/* secondary light */
		{
			real secondary_brightness = 2.0f;
			real intensity = 1.0f;
			real squared_accuracy = radiosity_accuracy * radiosity_accuracy;
			real_rgb_color clamped_diffuse_color = diffuse_color;

			clamped_diffuse_color.red = PIN(clamped_diffuse_color.red, 0.25, 0.75);
			clamped_diffuse_color.green = PIN(clamped_diffuse_color.green, 0.25, 0.75);
			clamped_diffuse_color.blue = PIN(clamped_diffuse_color.blue, 0.25, 0.75);

			lighting->distant_lights[1].color.red = PIN(intensity * secondary_brightness * lightmap_color.red * clamped_diffuse_color.red, 0.0f, 1.0f);
			lighting->distant_lights[1].color.green = PIN(intensity * secondary_brightness * lightmap_color.green * clamped_diffuse_color.green, 0.0f, 1.0f);
			lighting->distant_lights[1].color.blue = PIN(intensity * secondary_brightness * lightmap_color.blue * clamped_diffuse_color.blue, 0.0f, 1.0f);
			lighting->distant_lights[1].color.red = MAX(lighting->distant_lights[1].color.red, minimum_color.red);
			lighting->distant_lights[1].color.green = MAX(lighting->distant_lights[1].color.green, minimum_color.green);
			lighting->distant_lights[1].color.blue = MAX(lighting->distant_lights[1].color.blue, minimum_color.blue);
			lighting->distant_lights[1].color.red = lighting->distant_lights[1].color.red * squared_accuracy;
			lighting->distant_lights[1].color.green = lighting->distant_lights[1].color.green * squared_accuracy;
			lighting->distant_lights[1].color.blue = lighting->distant_lights[1].color.blue * squared_accuracy;
			lighting->distant_lights[1].color.red = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.red + lighting->distant_lights[1].color.red;
			lighting->distant_lights[1].color.green = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.green + lighting->distant_lights[1].color.green;
			lighting->distant_lights[1].color.blue = (1.0f - squared_accuracy) * lighting->distant_lights[0].color.blue + lighting->distant_lights[1].color.blue;
			lighting->distant_lights[1].direction = lighting->distant_lights[0].direction;
			negate_vector3d(&lighting->distant_lights[1].direction, &lighting->distant_lights[1].direction);
			rotate_vector_about_axis(
				&lighting->distant_lights[1].direction,
				global_up3d,
				sine(k_degrees_to_radians * object_light_secondary_rotation),
				cosine(k_degrees_to_radians * object_light_secondary_rotation));
		}

		lighting->ambient_color = lightmap_color;
		negate_vector3d(&radiosity_vector, &lighting->shadow_vector);
		lighting->shadow_vector.k = lighting->shadow_vector.k * 2.0f;
		normalize3d(&lighting->shadow_vector);

		/* ambient light */
		{
			real ambient_minimum = 0.7f;
			real ambient_maximum = 1.18f;
			real brightness = real_rgb_color_brightness(&lightmap_color);
			real multiplier;
			real ambient_brightness;

			if (!character_or_weapon)
			{
				ambient_minimum = 0.7f;
				ambient_maximum = 0.75f;
			}

			multiplier = 1.0f - (radiosity_accuracy * 0.1f + 0.6f);
			ambient_brightness = (ambient_maximum - ambient_minimum) * brightness + ambient_minimum;
			multiplier = multiplier * ambient_brightness;
			scale_vector3d((real_vector3d *)&lighting->ambient_color, multiplier, (real_vector3d *)&lighting->ambient_color);
		}

		scale_vector3d((real_vector3d *)&lighting->distant_lights[0].color, radiosity_accuracy * 0.05f + 0.4f, (real_vector3d *)&lighting->distant_lights[0].color);
		scale_vector3d((real_vector3d *)&lighting->distant_lights[1].color, 0.4f - radiosity_accuracy * 0.05f, (real_vector3d *)&lighting->distant_lights[1].color);
		lighting->shadow_opacity = 1.0f;
	}

	PIN_REAL_RGB_COLOR(lighting->distant_lights[0].color);
	PIN_REAL_RGB_COLOR(lighting->distant_lights[1].color);
	PIN_REAL_RGB_COLOR(lighting->ambient_color);
}

void find_lights_for_object_in_cluster(
	long object_index,
	long cluster_index,
	real_point3d const *point,
	real radius,
	long *light_indices,
	real *light_brightnesses,
	real *light_attenuations,
	long *light_count,
	long maximum_count)
{
	long light_index;
	long iterator;

	for (light_index = cluster_get_first_light(&iterator, cluster_index);
		light_index != NONE;
		light_index = cluster_get_next_light(&iterator))
	{
		if (light_unmarked(light_index))
		{
			light_datum const *light = DATUM_GET(light_data, light_index, light_datum const);

			if (light->attached_object_index != object_index ||
				!TEST_BIT(((light_definition const *)tag_get(LIGHT_DEFINITION_TAG, light->definition_index))->flags, _light_ignore_parent_object_bit))
			{
				real distance = distance3d(&light->state.position, point);

				if (radius + light->bounding_radius > distance)
				{
					real attenuation = light_attenuation(light->bounding_radius, distance);
					real brightness = real_rgb_color_brightness(&light->state.diffuse_color) * attenuation;
					long slot;

					if (*light_count < maximum_count)
					{
						slot = *light_count;
						*light_count = *light_count + 1;
					}
					else
					{
						long smallest_index = NONE;
						real smallest_brightness = k_real_max;

						for (slot = 0; slot < *light_count; slot++)
						{
							if (light_brightnesses[slot] < smallest_brightness)
							{
								smallest_brightness = light_brightnesses[slot];
								smallest_index = slot;
							}
						}

						if (brightness > smallest_brightness)
						{
							slot = smallest_index;
						}
					}

					if (slot < maximum_count)
					{
						light_indices[slot] = light_index;
						light_brightnesses[slot] = brightness;
						light_attenuations[slot] = attenuation;
					}
				}
			}

			light_mark(light_index);
		}
	}
}

real light_attenuation(
	real radius,
	real distance)
{
	return 1.0f - (distance * distance) / (radius * radius);
}

void object_lights_debug_render(void)
{
	if (debug_lightmap_sampling)
	{
		render_debug_spray(lightmap_sample_debug_spray_proc, FLAG(_collision_test_structure_bit), 20, 20, NULL);
	}
}

void lightmap_sample_debug_spray_proc(
	collision_result *collision,
	void *userdata)
{
	real_point3d point;
	real_point3d collision_point;
	geometry_lightmap_lookup geometry;
	real_vector3d const *sample_vectors;

	point_from_line3d(&collision->point, global_up3d, 0.1f, &point);
	sample_vectors = &lightmap_sample_raycast_down;

	if (global_structure_lightmap_get() && structure_test_vector(&point, &lightmap_sample_raycast_down, &collision_point, NONE, true, true, &geometry))
	{
		real_rgb_color color;
		real radiosity_accuracy;
		real_argb_color point_color;
		real distance;
		real scale;

		sample_lightmap(geometry, &color, &radiosity_accuracy);
		point_color.alpha = 1.0f;
		point_color.red = color.red;
		point_color.green = color.green;
		point_color.blue = color.blue;
		distance = distance3d(&render.camera.position, &collision->point);
		scale = distance * 0.01;
		render_debug_point(true, &collision->point, scale, &point_color);
	}
}

bool lightmap_sample_at_collision(
	collision_result const *collision,
	real_rgb_color *lightmap_color)
{
	bool success = false;
	geometry_lightmap_lookup geometry;
	real radiosity_accuracy;

	match_assert(THIS_FILE, 2553, collision);
	match_assert(THIS_FILE, 2554, lightmap_color);

	*lightmap_color = global_real_argb_black->rgb;
	radiosity_accuracy = 0.0f;

	if (global_structure_lightmap_get() && structure_render_surface_from_point_and_leaf(collision, &geometry, false))
	{
		/* an original bug: the result is not kept, so the function always returns false and decals never take the brightness of the lightmap */
		sample_lightmap(geometry, lightmap_color, &radiosity_accuracy);
	}

	return success;
}
